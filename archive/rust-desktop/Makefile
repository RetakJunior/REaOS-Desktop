SHELL := /bin/bash
NAME := REaOS-v0.0.1-x86_64.iso
.PHONY: all
all:
	@test "$$(cat /sys/class/dmi/id/product_name)" = VirtualBox
	mkdir -p out/cd
	python3 tools/font.py
	cp /usr/share/doc/fonts-dejavu-core/copyright out/cd/FONT-LICENSE
	RUSTFLAGS="-C relocation-model=static -C link-arg=-Tapps/link.ld" cargo build -p rea-apps --target x86_64-unknown-none --release
	objcopy -O binary target/x86_64-unknown-none/release/rea-apps out/apps.bin
	RUSTFLAGS="-C relocation-model=static -C link-arg=-Tkernel/link.ld" cargo build -p rea-kernel --target x86_64-unknown-none --release
	objcopy -O binary target/x86_64-unknown-none/release/rea-kernel out/kernel.bin
	nasm -f bin boot/bios/start.asm -o out/cd/bios.img
	test "$$(stat -c%s out/cd/bios.img)" -le 458752
	cargo build -p rea-efi --target x86_64-unknown-uefi --release
	mformat -C -i out/cd/efi.img -T 16384 -h 16 -s 32 -v REAEFI ::
	mmd -i out/cd/efi.img ::/EFI ::/EFI/BOOT
	mcopy -i out/cd/efi.img target/x86_64-unknown-uefi/release/rea-efi.efi ::/EFI/BOOT/BOOTX64.EFI
	xorriso -as mkisofs -V REAOS_001 -b bios.img -no-emul-boot -boot-load-size 4 -boot-info-table -eltorito-alt-boot -e efi.img -no-emul-boot -o out/$(NAME) out/cd
	mformat -C -i out/data.img -T 131072 -h 16 -s 32 -c 1 -F -N 0x52454131 -v READATA ::
	cd out && sha256sum $(NAME) data.img > SHA256SUMS
