# REaOS canlı sürümü

Tercih edilen yol proje kökünden `bash scripts/live-check.sh` komutudur. Yönetici izni istemez. Çevrimdışı derlemede kaynak ağacı salt okunur, çalışma alanı geçici ve yazılabilir çıktılar yalnızca yeni bir dizindedir. QEMU TCG iki çekirdek ve 1 GiB RAM kullanır. Sanal DVD ve yalnızca test için oluşturulan imaj kopyaları kullanılır. Kişisel Ev diski testlere bağlanmaz. BIOS ve UEFI testlerinde ekran görüntüleri ve seri günlük kaydedilir.

Gereksinimler Linux x86_64, GCC, glibc geliştirme dosyaları, libffi8, libwayland-dev, libwayland-bin (wayland-scanner), wayland-protocols (kararlı xdg-shell XML), Bubblewrap, Bash, GNU Make, mawk, Clang, ld.lld, llvm-nm, musl-gcc, CPIO, GRUB i386-pc ve x86_64-efi modülleri, grub-mkrescue, mtools, xorriso, e2fsprogs (mke2fs ve e2fsck), Python 3.11 veya üstü, Pillow (FreeType ve JPEG desteği), DejaVu Sans (fonts-dejavu-core), QEMU x86 (pencereli kullanım için SDL modülü), SeaBIOS ve OVMF 4M. Betik Debian/Ubuntu dizin düzenini kullanır. İsteğe bağlı `REAOS_TOOLCHAIN` salt okunur bir dizindir. Bu durumda LLVM 21, musl başlıkları, statik kitaplık, QEMU, SeaBIOS, OVMF ve xorriso bu dizinin usr altından okunur.

Bu sürümün Linux kullanıcı alanı Debian/Ubuntu amd64 dizin düzenindeki glibc, libffi ve libwayland kitaplıklarını imaja kopyalar. Başka bir dağıtım kullanıyorsanız önce `scripts/linux-runtime.sh` içindeki yolları kontrol edin. `REAOS_TOOLCHAIN` altında varsa `usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml` tercih edilir. [Linux uygulamaları](BRAVE.md) ayrıca hazırlanır ve kendi salt okunur diskini kullanır.

Başarılı bir testten sonra `python3 scripts/run-desktop.py` son doğrulanmış sürümü açar. Belirli bir sürümü seçmek için çıktıda görünen `out/live-...` dizinini argüman olarak verin. `--check` seçeneği SDL'yi görünmez ekranla ve yeni bir disk kopyasıyla sınar. Depolama ve yedekleme için [Ev diski kılavuzuna](STORAGE.md) bakın. `out/toolchain` varsa başlatıcı bunu kendiliğinden algılar. Derlemeye bu dizini vermek için `REAOS_TOOLCHAIN="$PWD/out/toolchain" bash scripts/live-check.sh` kullanın.

## X.Org ve Linux uygulamaları

İlk komut paketleri HTTPS üzerinden proje altına indirir. Sonraki iki komut sanal makineyi ağsız çalıştırır. Yerel araç dizini kullanıyorsanız ikinci komutun başına `REAOS_TOOLCHAIN="$PWD/out/toolchain"` ekleyin.

```bash
python3 scripts/linux-apps.py --download
bash scripts/live-check.sh --linux
python3 scripts/run-desktop.py --linux --check
python3 scripts/run-desktop.py --linux
```

Bu kip ayrıca dpkg-deb, GNU readelf, file ve libmagic veritabanı, X11 geliştirme başlıkları, libXtst.so.6, XKB verileri ve xkbcomp, mkfontdir, xfonts-base, X11 rgb.txt, Bash, Dash, BusyBox, terminfo, derlenmiş GLib şemaları, Adwaita simgeleri, MIME önbelleği, GdkPixbuf SVG yükleyicisi, GTK3, NSS, ALSA ve paketlerin dinamik kitaplıklarını kullanır. Yapı Ubuntu 26.04 uyumlu amd64 dizinlerini bekler. `scripts/linux_elf.py` doğrudan ve dolaylı ELF bağımlılıklarını okur. Paket kurulum betikleri çalıştırılmaz. [Sürümler, paket ekleme ve sınırlar](BRAVE.md)

## Diğer derleme hedefleri

Yalnızca ayrı bir derleme ortamında `make ARCH=x86_64 live` ile aynı çekirdeği ve programları paketleyebilirsiniz. Bu hedef dağıtım paketleri indirmez. `build/REaOS.iso`, `build/reaos.elf` ve yoksa `build/REaOS-home.img` üretir. Klasik `iso` ve `test` hedefleri farklı, kapsamlı ve ağ gerektiren laboratuvar işlemleridir.

Aşağıdaki eski kaynak yönergeleri farklı geliştirme ortamları içindir. Ana makinede kurulum, disk oluşturma veya GRUB değişikliği yapmayın.

# Building and installing REaOS

This is the kernel build: how to compile REaOS, install it next to other
kernels in `/boot`, and export its headers. To put a distribution on top of
it, read `docs/DISTRO.md` after this.

## Requirements

For the kernel alone (`make kernel`):

- GNU make, a POSIX shell, `sed`, `awk`, `gzip`
- `clang` and `ld.lld` (the kernel is built with `clang --target=ARCH-none-elf`)
- `llvm-nm` (the build embeds a symbol table for panic messages)

Nothing is downloaded. Checked with clang 19.1 and the matching ld.lld.

The vDSO (a small user-mode shared object built into the kernel) is linked
with the musl cross compiler when `MUSL_CC_<ARCH>` names one that exists, and
with `clang --target=ARCH-linux-gnu -fuse-ld=lld` otherwise.

For the test userland and the ISO (`make initramfs`, `make all`, `make iso`,
`make test`), also:

- a musl C compiler for the target (`MUSL_CC_X86_64`, `MUSL_CC_AARCH64`,
  `MUSL_CC_MIPS32`; the defaults point at `~/opt/<arch>-linux-musl-cross`;
  on a musl host such as Alpine, `MUSL_CC_X86_64=gcc` works)
- a glibc `gcc` (x86_64; on a musl host the Makefile fetches a Debian glibc
  sysroot instead)
- `wget`, `tar`, `cpio`, `python3`, network access on the first run: the
  first build downloads and builds BusyBox, bash, curl, CPython, dropbear,
  strace, mbedTLS and Alpine, Debian and Arch packages into `.cache/`
- `grub-mkrescue` (with `xorriso`) for `make iso`
- `qemu-system-x86_64` (or `-aarch64`, `-mips`) to run it

## Configure

The build is configured by `.config` (`KEY=value` lines). A missing `.config`
is copied from `defconfig`, the full build.

    make defconfig      # .config <- defconfig (full build)
    make tinyconfig     # .config <- tinyconfig (minimal bootable core)

Edit `.config` by hand to change an option; there is no `menuconfig`. The next
build regenerates `include/generated/autoconf.h` from it.

## Build the kernel

`ARCH` defaults to `x86_64`; give it on every command line.

    make ARCH=x86_64 kernel        # -> build/reaos.elf
    make ARCH=x86_64 -j$(nproc) kernel

`make kernel` builds `build/reaos.elf` and nothing else. `make` with no target
only generates the configuration header; ask for a target.

Other targets:

    make ARCH=x86_64 all           # initramfs + kernel
    make ARCH=x86_64 initramfs     # build/initramfs.cpio (test userland)
    make ARCH=x86_64 iso           # reaos.iso: GRUB + kernel + initramfs
    make help                      # the list of targets
    make kernelrelease             # the release, e.g. 0.0.2
    make clean

The kernel is a multiboot2 ELF. On x86_64 it is loaded by GRUB's `multiboot2`
command, not by `linux`: it has no Linux bzImage header and no EFI stub.

## Install

    make ARCH=x86_64 kernel
    sudo make install

`make install` builds nothing and runs nothing (no `update-grub`, no
initramfs generator). It copies:

| File | From |
|---|---|
| `$(DESTDIR)$(INSTALL_PATH)/reaos-VERSION` | `build/reaos.elf` |
| `$(DESTDIR)$(INSTALL_PATH)/System.map-reaos-VERSION` | `llvm-nm -n build/reaos.elf` (or `nm`), skipped when neither reads the image |

`INSTALL_PATH` defaults to `/boot`, `DESTDIR` to empty. `VERSION` is
`make kernelrelease`. It fails if `build/reaos.elf` is not built.

To add a GRUB menu entry, install `scripts/grub/40_reaos` as
`/etc/grub.d/40_reaos` (mode 0755) and run `update-grub` (Debian) or
`grub-mkconfig -o /boot/grub/grub.cfg`. See `docs/DISTRO.md`.

## Headers

    make headers_install                         # -> ./usr/include/reaos/*.h
    make headers_install INSTALL_HDR_PATH=/usr   # -> /usr/include/reaos/*.h

REaOS keeps the Linux system call ABI (numbers, structures, ioctls, errno
values). A distribution builds glibc or musl, and everything else, against the
Linux 6.6 UAPI headers it already has (`linux-libc-dev` on Debian,
`linux-headers` on Alpine). REaOS does not replace them, and its
`headers_install` does not write a `linux/` directory.

`headers_install` exports only what REaOS adds or defines itself, from
`include/uapi`, as `<reaos/*.h>`:

| Header | Content |
|---|---|
| `reaos/asess.h` | agent sessions: the `asess` system call |
| `reaos/claim.h` | claims: which process uses which part of the machine |
| `reaos/reaos_prctl.h` | REaOS-only `prctl` options (the `0x5258xxxx` range), such as `PR_REAOS_UNAME_LINUX` |
| `reaos/rescue.h` | the kernel's rescue network channel |
| `reaos/vdso.h` | the vDSO data page layout |
| `reaos/limits.h` | REaOS's `PATH_MAX`, `NAME_MAX`, `ARG_MAX`, `MAX_ARG_STRLEN` |
| `reaos/kvm.h` | the part of the Linux KVM API REaOS implements (same numbers as `<linux/kvm.h>`) |
| `reaos/landlock.h` | Landlock, same as `<linux/landlock.h>` |

`include/uapi/types.h` is not exported (it is the kernel's own fixed-width
types and would clash with the C library's); the installed headers include
`<stdint.h>` instead, and each compiles on its own with a glibc or musl
compiler.

## Cross builds

The Makefile builds three architectures. All use the same clang; set `ARCH`
and, where there is more than one, `BOARD`:

| ARCH | BOARD | Output | State |
|---|---|---|---|
| `x86_64` | (one) | `build/reaos.elf` (multiboot2) | main target |
| `aarch64` | `raspi4` (default) | `build/reaos.elf`; `make image` -> `kernel8.img` | in the tree, not working yet (README) |
| `aarch64` | `virt` | `build/reaos.elf` and `build/reaos.bin` | as above |
| `mips32` | `malta` (default) | `build/reaos.elf` | in the tree |
| `mips32` | `bcm63168` | `build/reaos.elf` (started from RAM by a serial loader) | in the tree |

    make ARCH=aarch64 BOARD=virt kernel
    make ARCH=mips32 kernel

Objects of different architectures share `build/`: run `make clean` between
them, or give each its own directory with `BUILD_DIR=build-aarch64`.
`make kernel` was checked for `x86_64`, `aarch64` (`virt`, `raspi4`) and
`mips32` (`malta`); `bcm63168` was not built for this document.

## Test in QEMU

x86_64, with the test userland:

    make ARCH=x86_64 qemu-iso      # boots reaos.iso, console on this terminal
    make ARCH=x86_64 test          # the whole test suite, PASS/FAIL lines

Quit QEMU with `Ctrl-A` then `X`.

Your own kernel and initramfs, through GRUB (as `make iso` does):

    mkdir -p iso/boot/grub
    cp build/reaos.elf iso/boot/reaos.elf
    cp my-initramfs.cpio iso/boot/initramfs.cpio
    cat > iso/boot/grub/grub.cfg <<'EOF'
    set timeout=0
    menuentry "REaOS" {
      multiboot2 /boot/reaos.elf
      module2 /boot/initramfs.cpio
    }
    EOF
    grub-mkrescue -o my.iso iso
    qemu-system-x86_64 -enable-kvm -cpu host -m 2G -serial stdio -cdrom my.iso

`-enable-kvm -cpu host` needs `/dev/kvm`; without it use `-cpu max` (slower).
The serial port is the kernel console. The initramfs format is described in
`docs/DISTRO.md`.

For aarch64 `virt` and mips32 `malta`, `make ARCH=... qemu` starts QEMU with
`-kernel` and `-initrd` (not checked for this document).
