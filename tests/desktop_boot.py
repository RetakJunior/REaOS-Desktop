"""REaOS C kernel smoke test. Only an optical drive, no network or host mounts."""
import argparse
from pathlib import Path
import os
import subprocess
import tempfile
import time


def run(iso, firmware):
    folder = Path(tempfile.mkdtemp(prefix=firmware+"-", dir=iso.parent))
    print(folder, flush=True)
    serial = folder / "boot.log"
    command = [
        "qemu-system-x86_64", "-no-user-config", "-nodefaults", "-no-reboot",
        "-machine", "pc,accel=tcg", "-cpu", "max", "-m", "1024", "-smp", "2",
        "-nic", "none", "-display", "none", "-vga", "std", "-boot", "d",
        "-sandbox", "on,obsolete=deny,elevateprivileges=deny,spawn=deny,resourcecontrol=deny",
        "-serial", "file:boot.log", "-monitor", "stdio", "-cdrom", str(iso),
    ]
    if firmware == "uefi":
        for part in ("CODE", "VARS"):
            fd = Path("/usr/share/OVMF") / f"OVMF_{part}_4M.fd"
            command += ["-drive", f"if=pflash,format=raw,file={fd},readonly=on"]

    with subprocess.Popen(command, cwd=folder, stdin=subprocess.PIPE,
                          stdout=subprocess.DEVNULL, text=True) as vm:
        def expect(marker, seconds=15):
            end = time.monotonic() + seconds
            while time.monotonic() < end:
                text = serial.read_text(errors="replace") if serial.exists() else ""
                if (marker == "REaOS desktop 0" and "REaOS shell" in text) or vm.poll() is not None or "PANIC" in text or "FAIL " in text:
                    raise RuntimeError(text[-600:])
                if marker in text:
                    return
                time.sleep(.1)
            raise TimeoutError(f"{marker}: {text[-600:]}")

        def monitor(line):
            vm.stdin.write(line+"\n")
            vm.stdin.flush()

        def keys(line):
            for char in line:
                key = {" ": "spc", "/": "slash", "-": "minus", "_": "shift-minus", "\n": "ret"}.get(char, char)
                monitor("sendkey "+key+" 25")
                time.sleep(.07)

        try:
            expect("REaOS desktop 0", 50)
            monitor("screendump desktop.ppm")
            time.sleep(.35)
            for page in ("2", "3"):
                keys(page)
                expect("REaOS desktop "+page)
                monitor("screendump page"+page+".ppm")
                time.sleep(.25)
            keys("1")
            expect("REaOS shell", 50)
            keys("uname -a\n")
            expect("REaOS 0.0.1")
            keys("cat /etc/os-release\n")
            expect('NAME="REaOS"')
            keys("test_mmapshared\n")
            expect("\nOK\n")
            keys("test_compatfs /tmp\n")
            expect("test_compatfs /tmp\nOK\n")
            monitor("screendump console.ppm")
            time.sleep(.4)
            monitor("quit")
            if vm.wait(timeout=5):
                raise RuntimeError("QEMU exit")
        finally:
            if vm.poll() is None:
                vm.kill()
                vm.wait()
    print(f"{firmware} PASS", flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("iso", type=Path)
    args = p.parse_args()
    if os.geteuid() == 0 or args.iso.is_symlink() or not args.iso.is_file():
        p.error("unprivileged user and regular ISO file required")
    for mode in ("bios", "uefi"):
        run(args.iso.resolve(), mode)
