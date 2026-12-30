#!/bin/bash
# SPDX-License-Identifier: EUPL-1.2
# Offline build and VM tests. Only disposable disk files, no host devices or network.
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
[[ $EUID != 0 && ! -L out ]] || { echo "Use a regular account and a local out directory" >&2; exit 1; }
mkdir -p out
result=$(mktemp -d "$PWD/out/live-XXXXXXXX")
echo "REaOS: $result"
common=(--unshare-all --new-session --die-with-parent --clearenv --dev /dev --proc /proc
        --symlink usr/bin /bin --symlink usr/lib /lib --symlink usr/lib64 /lib64
        --tmpfs /tmp --tmpfs /work --chdir /work --setenv HOME /tmp
        --setenv PATH /opt/usr/lib/llvm-21/bin:/opt/usr/bin:/usr/bin
        --setenv LD_LIBRARY_PATH /opt/usr/lib/x86_64-linux-gnu)
compile=(--ro-bind /usr /usr --ro-bind /etc/mke2fs.conf /etc/mke2fs.conf --symlink "$(readlink -f /usr/bin/awk)" /etc/alternatives/awk)
testvm=(--ro-bind /usr/sbin/e2fsck /usr/sbin/e2fsck --ro-bind /usr/bin /usr/bin --ro-bind /usr/lib /usr/lib --ro-bind /usr/lib64 /usr/lib64)
check_args=()
if (( $# )); then
    if [[ $# != 2 || $1 != --brave || ! -f $2 || -L $2 ]]; then
        echo "Usage: bash scripts/live-check.sh [--brave path/to/brave-browser_1.101.68_amd64.deb]" >&2
        exit 2
    fi
    compile+=(--ro-bind "$(realpath "$2")" /input/brave.deb)
    check_args+=(--brave)
fi
share=/usr/share
if [[ -n ${REAOS_TOOLCHAIN:-} ]]; then
    common+=(--ro-bind "$REAOS_TOOLCHAIN" /opt)
    compile+=(--setenv LIVE_CC /work/scripts/live-musl --setenv MUSL_NOTICE /opt/usr/share/doc/musl/copyright)
    share="$REAOS_TOOLCHAIN/usr/share"
fi
for dir in OVMF qemu seabios; do
    testvm+=(--ro-bind "$share/$dir" "/usr/share/$dir")
done
sources=(arch branding drivers include kernel scripts userspace vdso defconfig tinyconfig Makefile Kconfig LICENSE NOTICE)
for src in "${sources[@]}"; do
    [[ ! -L "$src" ]] || exit 1
    compile+=(--ro-bind "$PWD/$src" "/source/$src")
done
rev=$(git rev-parse --short HEAD 2>/dev/null || echo unknown)
if ! git diff --quiet HEAD -- "${sources[@]}" 2>/dev/null; then rev+=+; fi
bwrap "${common[@]}" "${compile[@]}" --bind "$result" /artifacts --setenv REAOS_GITREV "$rev" \
    bash -ec 'cp -a /source/. .; make -s -j2 ARCH=x86_64 live
              cp build/{REaOS.iso,reaos.elf,REaOS-home.img,SHA256SUMS} /artifacts/
              cd /artifacts && sha256sum REaOS-home.img >> SHA256SUMS
              if [[ -f /input/brave.deb ]]; then sha256sum brave.img >> SHA256SUMS; fi'
bwrap "${common[@]}" "${testvm[@]}" --ro-bind "$PWD/tests/desktop_boot.py" /work/boot.py \
    --bind "$result" /artifacts python3 /work/boot.py /artifacts/REaOS.iso "${check_args[@]}"
(cd "$result" && sha256sum -c SHA256SUMS)
if (( ${#check_args[@]} )); then
    printf '%s\n' "$rev" > "$result/brave-validated"
    echo "REaOS: python3 scripts/run-desktop.py --brave"
else
    printf '%s\n' "$rev" > "$result/validated"
    echo "REaOS: python3 scripts/run-desktop.py"
fi
