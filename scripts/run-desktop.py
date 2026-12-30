#!/usr/bin/env python3
# SPDX-License-Identifier: EUPL-1.2
"""Start a REaOS live build with one private, reusable home file."""
import argparse
import fcntl
import hashlib
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "out"
PROFILE = OUT / "REaOS-home.img"


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def validate_image(path):
    info = path.lstat()
    require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and
            info.st_uid == os.getuid() and info.st_size == 128*1024*1024,
            "Yalnızca 128 MiB boyutunda özel bir REaOS imajı kullanılabilir.")
    with path.open("rb") as stream:
        data = stream.read(2048)
    require(data.startswith(b"REaOS home volume v1\n") and
            data[1080:1082] == b"\x53\xef" and data[1144:1158] == b"REAOS_HOME_V1\0",
            "Disk kimliği doğrulanamadı. Mevcut dosya korunuyor.")


def find_build(path, brave=False):
    stamp = "linux-validated" if brave else "validated"
    if path is None:
        candidates = [p for p in OUT.glob("live-*")
                      if not p.is_symlink() and (p / stamp).is_file()]
        require(candidates, "Önce bash scripts/live-check.sh --linux ile denemeyi derleyin."
                if brave else "Önce bash scripts/live-check.sh ile bir sürüm derleyin.")
        path = max(candidates, key=lambda p: (p / stamp).stat().st_mtime)
    path = path.absolute()
    require(path.parent == OUT and not path.is_symlink() and path.is_dir(),
            "Projenin out dizinindeki bir derlemeyi seçin.")
    require((path / stamp).is_file(), "Seçilen kip için doğrulanmış bir derleme gerekli.")
    iso = path / "REaOS.iso"
    require(not iso.is_symlink() and iso.is_file(), "ISO bulunamadı.")
    with iso.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    require(digest+"  REaOS.iso" in (path / "SHA256SUMS").read_text().splitlines(),
            "ISO sağlama toplamı eşleşmiyor.")
    return iso


def display_options(check):
    if check:
        return ["--setenv", "SDL_VIDEODRIVER", "dummy"]
    wayland = os.environ.get("WAYLAND_DISPLAY", "")
    runtime = os.environ.get("XDG_RUNTIME_DIR", "")
    if runtime and re.fullmatch(r"wayland-[0-9]+", wayland):
        socket = Path(runtime) / wayland
        if socket.is_socket():
            return ["--ro-bind", str(socket), "/run/user/wayland-0",
                    "--setenv", "WAYLAND_DISPLAY", "wayland-0",
                    "--setenv", "XDG_RUNTIME_DIR", "/run/user",
                    "--setenv", "SDL_VIDEODRIVER", "wayland"]
    display = os.environ.get("DISPLAY", "")
    match = re.fullmatch(r":([0-9]+)(?:\.[0-9]+)?", display)
    require(match, "Yerel X11 veya Wayland oturumu gerekli.")
    socket = "/tmp/.X11-unix/X" + match[1]
    args = ["--ro-bind", socket, socket, "--setenv", "DISPLAY", display,
            "--setenv", "SDL_VIDEODRIVER", "x11"]
    auth = Path(os.environ.get("XAUTHORITY", Path.home() / ".Xauthority"))
    if auth.is_file():
        args += ["--ro-bind", str(auth), "/tmp/Xauthority", "--setenv", "XAUTHORITY", "/tmp/Xauthority"]
    return args


def command(iso, image, check, brave=False, log=None):
    # Only the regular home image is writable. The lab image is read-only. No /home, block device, host network,
    # shared folder, USB, host audio or KVM. SDL uses the local display socket.
    args = ["bwrap", "--unshare-all", "--new-session", "--die-with-parent", "--clearenv",
            "--dev", "/dev", "--proc", "/proc", "--tmpfs", "/tmp",
            "--ro-bind", "/usr/bin", "/usr/bin", "--ro-bind", "/usr/lib", "/usr/lib",
            "--ro-bind", "/usr/lib64", "/usr/lib64", "--symlink", "usr/lib", "/lib",
            "--symlink", "usr/lib64", "/lib64", "--symlink", "usr/bin", "/bin",
            "--setenv", "PATH", "/opt/usr/bin:/usr/bin", "--setenv", "HOME", "/tmp",
            "--setenv", "SDL_AUDIODRIVER", "dummy", "--setenv", "SDL_RENDER_DRIVER", "software"]
    tools = Path(os.environ.get("REAOS_TOOLCHAIN", OUT / "toolchain"))
    if (tools / "usr/bin/qemu-system-x86_64").is_file():
        lib = "/opt/usr/lib/x86_64-linux-gnu"
        args += ["--ro-bind", str(tools.resolve()), "/opt", "--setenv", "LD_LIBRARY_PATH", lib,
                 "--setenv", "QEMU_MODULE_DIR", lib+"/qemu"]
        for d in ("qemu", "seabios"):
            args += ["--ro-bind", str(tools.resolve()/"usr/share"/d), "/usr/share/"+d]
    else:
        args += ["--ro-bind", "/usr/share", "/usr/share"]
    if not check and Path("/usr/share/X11").is_dir():
        args += ["--ro-bind", "/usr/share/X11", "/usr/share/X11"]
    args += display_options(check)
    args += ["--ro-bind", str(iso), "/boot/live.iso"]
    if brave:
        args += ["--ro-bind", str(image), "/disk/brave.img"]
        disk = "if=none,id=home,format=raw,readonly=on,file=/disk/brave.img"
        serial = "REAOS-BRAVE-TEST"
    else:
        args += ["--bind", str(image), "/disk/home.img"]
        disk = "if=none,id=home,format=raw,cache=writethrough,file=/disk/home.img"
        serial = "REAOS-HOME-V1"
    if check:
        args += ["--bind", str(log), "/disk/boot.log"]
    args += ["qemu-system-x86_64", "-name", "REaOS Desktop", "-nodefaults", "-no-user-config",
             "-machine", "pc,accel=tcg", "-cpu", "max", "-smp", "2", "-m", "3072" if brave else "1024",
             "-sandbox", "on,obsolete=deny,elevateprivileges=deny,spawn=deny,resourcecontrol=deny",
             "-nic", "none", "-vga", "std", "-display", "sdl,gl=off", "-boot", "d",
             "-cdrom", "/boot/live.iso", "-drive",
             disk, "-device", "virtio-blk-pci,disable-modern=on,drive=home,serial="+serial,
             "-monitor", "stdio" if check else "none", "-serial", "file:/disk/boot.log" if check else "none"]
    return args


def test_launcher(iso, image, directory, brave=False):
    log = directory / "boot.log"
    log.touch(exist_ok=False)
    with subprocess.Popen(command(iso, image, True, brave, log), stdin=subprocess.PIPE,
                          stdout=subprocess.DEVNULL) as vm:
        try:
            end = time.monotonic()+70
            while time.monotonic() < end and vm.poll() is None:
                text = log.read_text(errors="replace")
                if "REaOS desktop ready" in text:
                    require(("storage=ram" if brave else "storage=disk") in text, "Beklenmeyen disk kipi.")
                    vm.stdin.write(b"system_powerdown\n")
                    vm.stdin.flush()
                    require(vm.wait(timeout=20) == 0, "Kapanış hatası.")
                    print("SDL açılış testi geçti.")
                    return
                time.sleep(.2)
            raise SystemExit("SDL ile açılış başarısız.")
        finally:
            if vm.poll() is None:
                vm.kill()
                vm.wait()


def main():
    p = argparse.ArgumentParser()
    p.add_argument("build", type=Path, nargs="?")
    p.add_argument("--check", action="store_true", help="use dummy SDL and a disposable copy")
    p.add_argument("--linux", "--brave", dest="brave", action="store_true", help="X.Org and Linux applications, no home disk")
    args = p.parse_args()
    require(os.geteuid() != 0 and not OUT.is_symlink(), "Normal kullanıcı ve yerel out dizini gerekli.")
    os.umask(0o077)
    iso = find_build(args.build, args.brave)
    if args.brave:
        disk = iso.parent / "brave.img"
        require(disk.is_file() and not disk.is_symlink() and disk.stat().st_size == 640*1024*1024,
                "Brave deneme diski bulunamadı.")
        with disk.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        require(digest+"  brave.img" in (iso.parent/"SHA256SUMS").read_text().splitlines(),
                "Brave imajı doğrulanamadı.")
        if args.check:
            with tempfile.TemporaryDirectory(dir=OUT) as temp:
                test_launcher(iso, disk, Path(temp), brave=True)
            return
        raise SystemExit(subprocess.call(command(iso, disk, False, brave=True)))
    seed = iso.parent / "REaOS-home.img"
    if args.check or not os.path.lexists(PROFILE):
        validate_image(seed)
        with seed.open("rb") as f:
            digest = hashlib.file_digest(f, "sha256").hexdigest()
        require(digest+"  REaOS-home.img" in (iso.parent/"SHA256SUMS").read_text().splitlines(),
                "Ev diski şablonunun sağlama toplamı eşleşmiyor.")
        with tempfile.TemporaryDirectory(dir=OUT) as temp:
            fresh = Path(temp) / "home.img"
            shutil.copyfile(seed, fresh)
            if args.check:
                test_launcher(iso, fresh, Path(temp))
                return
            os.link(fresh, PROFILE)
    validate_image(PROFILE)
    with PROFILE.open("rb") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise SystemExit("Ev diski başka bir oturumda açık.")
        print("REaOS Ev:", PROFILE, flush=True)
        raise SystemExit(subprocess.call(command(iso, PROFILE, False)))


if __name__ == "__main__":
    main()
