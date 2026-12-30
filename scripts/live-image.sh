#!/bin/bash
# SPDX-License-Identifier: EUPL-1.2
# Make a small, offline x86-64 image from the native kernel and programs.
set -euo pipefail
[[ -f build/reaos.elf && -f userspace/init.c ]]
grub-file --is-x86-multiboot2 build/reaos.elf
stage=$(mktemp -d build/live-XXXXXXXX)
umask 022
root="$stage/root"
iso="$stage/cd"
mkdir -p "$root"/{bin,dev,etc,proc,sys,tmp,mnt,root,run} "$iso/boot/grub"
chmod 1777 "$root/tmp"
chmod 700 "$root/root"
cp branding/Baslangic.txt "$root/root/"
python3 scripts/desktop-assets.py "$root/usr/share/reaos"
cp /usr/share/doc/fonts-dejavu-core/copyright "$iso/FONT-NOTICE"
bash scripts/linux-runtime.sh "$root" "$iso"
for cmd in init sh uname test_mmapshared test_compatfs; do
    "${LIVE_CC:-musl-gcc}" -static -Os -s -Wall "userspace/$cmd.c" -o "$root/bin/$cmd"
done
if [[ -d /input/linux ]]; then bash scripts/linux-session.sh "$root"; fi
touch "$root/etc/reaos-live"
sh scripts/os-release.sh > "$root/etc/os-release"
cp LICENSE NOTICE "$iso/"
cp "${MUSL_NOTICE:-/usr/share/doc/musl/copyright}" "$iso/MUSL-NOTICE"
cp /usr/share/doc/grub2-common/copyright "$iso/GRUB-NOTICE"
cp build/reaos.elf "$iso/boot/"
(cd "$root" && find . -print0 | LC_ALL=C sort -z | cpio --null --quiet -o --owner=0:0 -H newc) > "$iso/boot/initramfs.cpio"
sed -e 's/@CMDLINE@/quiet reaos.splash=1 reaos.safe reaos.disk.rw=serial:REAOS-HOME-V1/g' -e 's/set timeout=5/set timeout=2/' scripts/iso-grub.cfg.in > "$iso/boot/grub/grub.cfg"
grub-mkrescue -o "$stage/REaOS.iso" "$iso" -- -volid REAOS_LIVE
mv "$stage/REaOS.iso" build/REaOS.iso
# The seed is a separate build artifact. Never replace a user's working volume.
if [[ -e build/REaOS-home.img || -L build/REaOS-home.img ]]; then
    echo "Preserving existing build/REaOS-home.img" >&2
else
    (cd build && python3 ../scripts/create-home.py)
fi
(cd build && sha256sum REaOS.iso reaos.elf > SHA256SUMS)
