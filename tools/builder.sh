#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export VBOX_USER_HOME="$PWD/out/registry"
mkdir -p out/buildvm
cd out/buildvm
umask 077
vm=REaOS-Builder
vbox() { VBoxManage "$@"; }
case "$1" in
prepare)
    [[ ! -e builder.vdi && ! -e "$vm" ]]
    if [[ ! -f disk.raw ]]; then
        base=https://cloud.debian.org/images/cloud/trixie/latest
        curl -fSL "$base/SHA512SUMS" -o SHA512SUMS
        curl -fSL "$base/debian-13-generic-amd64.tar.xz" -o debian-13-generic-amd64.tar.xz
        grep ' debian-13-generic-amd64.tar.xz$' SHA512SUMS | sha512sum -c
        tar --sparse -xJkf debian-13-generic-amd64.tar.xz disk.raw
    fi
    ssh-keygen -t ed25519 -N '' -f buildkey
    printf 'instance-id: rea-builder-v1\nlocal-hostname: rea-builder\n' > meta-data
    printf '#cloud-config\nssh_pwauth: false\nssh_authorized_keys:\n  - %s\n' "$(cat buildkey.pub)" > user-data
    mformat -i seed.img -C -T 32768 -v CIDATA ::
    mcopy -i seed.img user-data meta-data ::
    vbox convertfromraw disk.raw builder.vdi
    vbox modifymedium disk "$PWD/builder.vdi" --resize 12288
    vbox convertfromraw seed.img seed.vdi
    vbox createvm --name "$vm" --ostype Debian_64 --basefolder "$PWD" --register
    vbox modifyvm "$vm" --memory 3072 --cpus 2 --ioapic on --nic1 nat --natpf1 "build,tcp,127.0.0.1,22482,,22" --boot1 disk --boot2 none --boot3 none --boot4 none --uart1 0x3f8 4 --uartmode1 file "$PWD/serial.log"
    vbox storagectl "$vm" --name SATA --add sata
    for pair in 0:builder 1:seed; do
        vbox storageattach "$vm" --storagectl SATA --port "${pair%:*}" --device 0 --type hdd --medium "$PWD/${pair#*:}.vdi"
    done
    ;;
start) vbox startvm "$vm" --type headless ;;
setup|build|stop)
    conn=(-i "$PWD/buildkey" -o IdentitiesOnly=yes -o UserKnownHostsFile="$PWD/known_hosts" -o StrictHostKeyChecking=accept-new -o ConnectTimeout=8 -p 22482 debian@127.0.0.1)
    if [[ $1 = stop ]]; then ssh "${conn[@]}" sudo poweroff; exit; fi
    if [[ $1 = setup ]]; then
        ssh "${conn[@]}" 'set -eu
            sudo apt-get update
            sudo apt-get install -y curl ca-certificates make nasm xorriso mtools binutils python3 python3-pil fonts-dejavu-core
            curl --proto "=https" --tlsv1.2 -fsS https://sh.rustup.rs -o rust-init
            sh rust-init -y --profile minimal --default-toolchain 1.90.0
            . "$HOME/.cargo/env"
            rustup target add x86_64-unknown-none x86_64-unknown-uefi
            rustup component add rustfmt'
    else
        cd ../..
        tar -cf - Cargo.toml Makefile boot kernel crates desktop apps installer tools | ssh "${conn[@]}" 'set -eu
            . "$HOME/.cargo/env"
            dest=$(mktemp -d)
            cd "$dest"
            tar -xf -
            make >&2
            tar -cf - out/REaOS-v0.0.1-x86_64.iso out/data.img out/SHA256SUMS' | tar -xf - out/REaOS-v0.0.1-x86_64.iso out/data.img out/SHA256SUMS
    fi
    ;;
*) exit 2 ;;
esac
