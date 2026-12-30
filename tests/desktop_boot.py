"""Cold-boot desktop tests with an optical drive and private disposable image copies."""
import argparse
from pathlib import Path
import os
import re
import hashlib
import shutil
import subprocess
import tempfile
import time


def run(iso, firmware, phase, disk=None):
    folder = Path(tempfile.mkdtemp(prefix=f"{firmware}-{phase}-", dir=iso.parent))
    print(folder, flush=True)
    serial = folder / "boot.log"
    command = [
        "qemu-system-x86_64", "-no-user-config", "-nodefaults", "-no-reboot",
        "-machine", "pc,accel=tcg", "-cpu", "max", "-m", "3072" if phase == "linux" else "1024", "-smp", "2",
        "-nic", "none", "-display", "none", "-vga", "std", "-boot", "d",
        "-sandbox", "on,obsolete=deny,elevateprivileges=deny,spawn=deny,resourcecontrol=deny",
        "-serial", "file:boot.log", "-monitor", "stdio", "-cdrom", str(iso),
    ]
    if phase == "linux":
        image = iso.parent / "brave.img"
        if not image.is_file() or image.is_symlink() or disk is not None:
            raise ValueError("Dedicated read-only Brave volume required")
        command += ["-drive", f"if=none,id=lab,format=raw,readonly=on,file={image}",
                    "-device", "virtio-blk-pci,disable-modern=on,drive=lab,serial=REAOS-BRAVE-TEST"]
    if disk:
        if not disk.is_file() or disk.is_symlink() or disk.parent.parent != iso.parent:
            raise ValueError("Only a disposable test image may be attached")
        serial_id = "OTHER" if phase == "foreign" else "REAOS-HOME-V1"
        command += ["-drive", f"if=none,id=home,format=raw,cache=writethrough,file={disk}",
                    "-device", "virtio-blk-pci,disable-modern=on,drive=home,serial="+serial_id]
    if firmware == "uefi":
        for part in ("CODE", "VARS"):
            fd = Path("/usr/share/OVMF") / f"OVMF_{part}_4M.fd"
            command += ["-drive", f"if=pflash,format=raw,file={fd},readonly=on"]

    with subprocess.Popen(command, cwd=folder, stdin=subprocess.PIPE,
                          stdout=subprocess.DEVNULL, text=True) as vm:
        offset = 0

        def expect(marker, seconds=12):
            nonlocal offset
            end = time.monotonic() + seconds
            while time.monotonic() < end:
                text = serial.read_text(errors="replace") if serial.exists() else ""
                if vm.poll() is not None or "PANIC" in text or "FAIL " in text:
                    raise RuntimeError(text[-600:])
                match = text.find(marker, offset)
                if match >= 0:
                    offset = match + len(marker)
                    return text
                time.sleep(.08)
            raise TimeoutError(f"{marker}: {text[-600:]}")

        def monitor(line):
            vm.stdin.write(line+"\n")
            vm.stdin.flush()

        def press(key, delay=.13):
            monitor("sendkey "+key+" 30")
            time.sleep(delay)

        def keys(line, delay=.085):
            for char in line:
                named = {" ": "spc", "/": "slash", "-": "minus", "_": "shift-minus",
                         "\n": "ret", ".": "dot", "+": "shift-equal"}
                press(named.get(char, "shift-"+char.lower() if char.isupper() else char), delay)

        def move(x, y):
            nonlocal px, py
            # Small deltas avoid saturating a PS/2 packet.
            while (px, py) != (x, y):
                dx = max(-90, min(90, x-px))
                dy = max(-90, min(90, y-py))
                monitor(f"mouse_move {dx} {dy}")
                px += dx
                py += dy
                time.sleep(.045)
            time.sleep(.12)

        def click(x, y, twice=False, button=1):
            move(x, y)
            for _ in range(1+twice):
                monitor(f"mouse_button {button}")
                time.sleep(.06)
                monitor("mouse_button 0")
                time.sleep(.095)

        def drag(x, y, dx, dy):
            move(x, y)
            monitor("mouse_button 1")
            time.sleep(.12)
            move(x+dx, y+dy)
            monitor("mouse_button 0")
            time.sleep(.17)

        def capture(name):
            time.sleep(.35)
            monitor("screendump pending.ppm")
            pending = folder / "pending.ppm"
            end = time.monotonic() + 5
            while not pending.is_file() or pending.stat().st_size < w*h*3 + len(f"P6\n{w} {h}\n255\n"):
                if time.monotonic() >= end:
                    raise TimeoutError(f"Incomplete QEMU capture for {name}")
                time.sleep(.05)
            with pending.replace(folder / f"{name}.ppm").open("rb") as ppm:
                assert ppm.readline() == b"P6\n"
                assert ppm.readline().split() == [str(w).encode(), str(h).encode()]
                assert ppm.readline() == b"255\n"
                data = ppm.read()
                assert len(data) == w*h*3
                return data

        def poweroff():
            click(55, h-27)
            expect("desktop: menu")
            click(254, bar-34)
            expect("desktop: power dialog")
            capture("power")
            click(w//2+120, bar//2+55)
            if vm.wait(timeout=18):
                raise RuntimeError("QEMU shutdown failed")
            log = serial.read_text(errors="replace")
            assert "init: poweroff" in log and "PANIC" not in log, log[-500:]

        try:
            ready = expect("REaOS desktop ready", 85 if phase == "linux" else 50)
            mode = re.search(r"ready (\d+)x(\d+)x(\d+) mouse=1", ready)
            assert mode, ready[-350:]
            w, h, depth = map(int, mode.groups())
            print(f"{firmware} {w}x{h}x{depth}", flush=True)
            px, py = w//2, h//2
            bar = h-54
            attached = phase in ("write", "restore")
            assert ("REaOS home: persistent" if attached else "REaOS home: ram") in ready
            assert ("storage=disk" if attached else "storage=ram") in ready
            if phase == "linux":
                assert "X11 ready: The X.Org Foundation" in ready and (w, h) == (1280, 800)
                expect("X11 focus: XTerm", 40)
                time.sleep(2.5)
                click(206, 200)
                for line in ("uname -a", "id", "ls /usr/bin"):
                    keys(line + "\n")
                    time.sleep(1)
                assert capture("xterm").count(bytes.fromhex("bdece2")) > 850, "no terminal output"
                for cmd, app in (("lxtask", "Lxtask"),
                                 ("gpicview /usr/share/reaos/786143.jpg", "Gpicview")):
                    keys(cmd + "\n", .12)
                    expect("X11 focus: " + app, 25)
                    time.sleep(3)
                    capture(app.lower())
                    press("alt-f4")
                    expect("X11 focus: XTerm", 20)
                    time.sleep(.7)
                print("LXTask and GPicView PASS", flush=True)
                for x, app, name in ((454, "XCalc", "xcalc"), (397, "Xedit", "xedit"), (312, "Xfe", "xfe")):
                    click(x, 776)
                    expect("X11 focus: " + app, 25)
                    time.sleep(1.5)
                    if name == "xedit":
                        click(180, 275)
                        keys("reaos linux")
                    capture(name)
                print("XTerm, XCalc, Xedit, Xfe PASS", flush=True)

                click(277, 200, twice=True)
                time.sleep(2)
                capture("shortcuts")
                click(260, 240, twice=True)
                expect("X11 focus: L3afpad", 35)
                time.sleep(2)
                capture("l3afpad")
                press("alt-f4", 1)
                expect("X11 focus: Xfe", 20)
                print("Xfe double-click L3afpad PASS", flush=True)

                # Match visible text from the pinned build's QEMU capture.
                # The masks cover only the URL and version number, never the
                # per-session values farther down on the page.
                def text_mask(frame, x, y, width, height):
                    strip = b"".join(frame[(i*w+x)*3:(i*w+x+width)*3] for i in range(y, y+height))
                    mask = bytes(max(p) < 128 for p in zip(strip[::3], strip[1::3], strip[2::3]))
                    return hashlib.sha256(mask).hexdigest()

                click(142, 776)
                expect("X11 focus: Brave", 100)
                end = time.monotonic() + 55
                while time.monotonic() < end:
                    time.sleep(2)
                    frame = capture("brave")
                    area = b"".join(frame[(y*w+140)*3:(y*w+850)*3] for y in range(220, 620))
                    pixels = zip(area[::3], area[1::3], area[2::3])
                    if sum(r < 100 and g > 110 and b > 170 for r, g, b in pixels) > 75000:
                        break
                else:
                    raise TimeoutError(f"Missing JPEG in Brave, see {folder}")
                time.sleep(5)
                for _ in range(2):
                    press("ctrl-l", 2)
                    press("ctrl-a", .6)
                    keys("brave", .22)
                    press("shift-semicolon", .25)
                    keys("//version\n", .22)
                    end = time.monotonic() + 45
                    matched = False
                    while time.monotonic() < end:
                        time.sleep(2)
                        frame = capture("brave-version")
                        url = text_mask(frame, 260, 82, 118, 20)
                        if url != "046c1ff43fc4e30acff7e410069fde8996585a1516ac36b0705071f516859995":
                            continue
                        # Brave's first-run information bar can shift the page.
                        if any(text_mask(frame, 274, y, 238, 17) ==
                               "d044db70642a222a4c917e8fd32c2c73e9ab42ff0e9a200c9407350aab011dff"
                               for y in range(125, 200)):
                            matched = True
                            break
                    if matched:
                        break
                else:
                    raise TimeoutError(f"Missing brave://version or version line, see {folder}")
                press("alt-f4", 1)
                press("f12")
                assert vm.wait(timeout=20) == 0
                log = serial.read_text(errors="replace")
                assert "init: poweroff" in log and "PANIC" not in log, log[-500:]
                print("Brave Linux X11: local JPEG + address bar navigation PASS", flush=True)
                return
            if phase in ("foreign", "invalid", "ram"):
                if phase != "ram":
                    assert "REaOS home: rejected image" in ready
                press("ctrl-n")
                expect("desktop: open Not Defteri")
                keys("ram\n")
                press("ctrl-s")
                expect("desktop: saved 4 bytes")
                poweroff()
                print(f"{firmware} {phase} PASS", flush=True)
                return
            if phase == "restore":
                assert "background=1 icons=0 keyboard=tr" in ready
                assert capture("restored")[:3] == bytes.fromhex("10213c")
                click(w-202, h-30)
                expect("desktop: storage view")
                capture("storage")
                click((w-478)//2+395, (bar-330)//2+68)
                click((w-478)//2+395, (bar-330)//2+239)
                expect("desktop: keymap us")
                press("f12")
                expect("/ $ ")
                for cmd, reply in [
                    ("cat /proc/mounts", "/dev/vda /root ext3 rw,nosuid,nodev,noexec"),
                    ("ls /root", "belgeler/"),
                    ("cat /root/belgeler/ikinci.txt", "test\nv3\n"),
                    ("cat /root/Not.txt", "reaos live\n"),
                    ("cat /root/ikinci.txt", "test\nv3\n"),
                ]:
                    keys(cmd+"\n")
                    expect("\n"+reply)
                    expect("/ $ ")
                capture("readback")
                keys("desktop\n")
                expect("REaOS desktop ready")
                px, py = w//2, h//2
                poweroff()
                print(f"{firmware} {phase} PASS", flush=True)
                return
            desktop = capture("desktop")
            assert len(set(desktop[::301])) > 110, "wallpaper missing"
            # A separate Linux ELF, with its own PID and a real wl_shm buffer.
            # Check pixels inside cells, away from cursor and window decorations.
            click(65, 625, twice=True)
            expect("desktop: open Piksel Atölyesi")
            identity = expect(" uid=1000")
            assert re.search(r"pixels: Linux +/ +glibc [0-9.]+ +/ +Wayland +/ +PID [0-9]+ uid=1000", identity)
            expect("wayland: frame 656x445")
            wx, wy = (w-660)//2-min(w//10,105), (bar-488)//2-28

            def sample(name, x, y, rgb):
                data = capture(name)
                pos = ((wy+y)*w+wx+x)*3
                assert data[pos:pos+3] == bytes.fromhex(rgb), (name, data[pos:pos+3].hex())

            sample("pixels", 165, 219, "ffa08b")
            click(wx+607, wy+70)
            sample("blank", 165, 219, "ffffff")
            drag(wx+165, wy+219, 140, 90)
            sample("stroke", 165, 219, "74edc5")
            keys("z")
            sample("undo", 165, 219, "ffffff")
            click(wx+598, wy+20)
            expect("desktop: maximize Piksel Atölyesi")
            expect(f"wayland: frame {w-4}x{bar-43}")
            click(w-62, 20)
            expect("desktop: restore Piksel Atölyesi")
            expect("wayland: frame 656x445")
            press("ctrl-w")
            expect("desktop: close Piksel Atölyesi")
            click(473, h-30)
            expect("wayland: frame 656x445")
            press("alt-f4")
            expect("desktop: close Piksel Atölyesi")
            click(60, 48, twice=True)
            expect("desktop: open Dosyalar")
            x = max(16, (w-640)//2-min(w//10,105))
            y = max(12, (bar-415)//2-28)
            click(x+570, y+64)
            expect("desktop: mkdir ok")
            press("f2")
            keys("belgeler\n")
            expect("desktop: renamed")
            capture("files")
            click(x+220, y+170, twice=True)
            expect("desktop: open Not Defteri")
            expect("desktop: preview")
            capture("welcome")
            press("alt-f4")
            expect("desktop: close Not Defteri")
            drag(x+150, y+20, 40, 22)
            expect("desktop: move Dosyalar")
            x, y = x+40, y+22
            drag(x+632, y+407, 24, 20)
            expect("desktop: resize Dosyalar")
            click(x+664-62, y+20)
            expect("desktop: maximize Dosyalar")
            click(w-62, 20)
            expect("desktop: restore Dosyalar")
            click(x+664-100, y+20)
            expect("desktop: minimize Dosyalar")
            click(166, h-30)
            expect("desktop: open Dosyalar")
            press("ctrl-n")
            expect("desktop: open Not Defteri")
            keys("reaos live\n")
            press("ctrl-s")
            expect("desktop: saved 11 bytes")
            press("ctrl-w")
            expect("desktop: close Not Defteri")
            press("ctrl-n")
            expect("desktop: text 11 bytes")
            expect("desktop: open Not Defteri")
            nx = min(w-540-16, (w-540)//2+min(w//10, 105))
            ny = min(bar-366-12, (bar-366)//2+28)
            click(nx+362, ny+64)
            keys("ikinci\n")
            expect("desktop: new note")
            keys("test\n")
            press("ctrl-s")
            expect("desktop: saved 5 bytes")
            keys("v3\n")
            press("ctrl-s")
            expect("desktop: saved 8 bytes")
            press("ctrl-w")
            expect("desktop: close Not Defteri")
            click(x+220, y+238)
            press("ctrl-c")
            click(x+220, y+138, twice=True)
            press("ctrl-v")
            expect("desktop: pasted")
            capture("copied")
            # Launch the image's native uname through its file association.
            click(x+58, y+176)
            click(x+240, y+304, twice=True)
            expect("desktop: open Terminal")
            time.sleep(.5)
            keys("cat /root/Not.txt\n")
            terminal = capture("terminal")
            # Text must extend below the input. An empty terminal cannot pass.
            x0, y0 = (w-min(720, w-32))//2, (bar-370)//2
            output = b"".join(terminal[((y0+row)*w+x0+12)*3:((y0+row)*w+x0+610)*3]
                              for row in range(125, 210))
            assert output.count(bytes.fromhex("e1eeff")) > 130, "missing shell output"
            press("ctrl-d")
            click(48, h-26)
            expect("desktop: menu")
            capture("launcher")
            click(147, bar-326)
            keys("hes\n")
            expect("desktop: open Hesap Makinesi")
            keys("17+25\n")
            capture("calculator")
            press("ctrl-w")
            expect("desktop: close Hesap Makinesi")
            click(w-230, 70, button=2)
            click(w-170, 174)
            expect("desktop: open Ayarlar")
            ax, ay = (w-478)//2, (bar-330)//2
            click(w-202, h-30)
            expect("desktop: storage view")
            capture("volume")
            click(ax+395, ay+68)
            click(ax+212, ay+105)
            dark = capture("settings")
            assert dark[:3] == bytes.fromhex("10213c")
            click(ax+80, ay+105)
            click(ax+286, ay+239)
            expect("desktop: keymap tr")
            click(ax+395, ay+239)
            expect("desktop: keymap us")
            press("ctrl-w")
            expect("desktop: close Ayarlar")
            keys("6")
            expect("desktop: open Sistem")
            capture("system")
            sx = min(w-484-16, (w-484)//2+min(w//10, 105))
            sy = max(12, min(bar-338-12, (bar-338)//2+28))
            click(sx+393, sy+95)
            expect("desktop: processes")
            capture("processes")
            press("f12")
            expect("REaOS shell", 50)
            expect("/ $ ")
            keys("uname -a\n")
            expect("REaOS 0.0.4")
            expect("/ $ ")
            keys("cat /root/Not.txt\n")
            expect("cat /root/Not.txt\nreaos live\n")
            expect("/ $ ")
            keys("cat /root/ikinci.txt\n")
            expect("cat /root/ikinci.txt\ntest\nv3\n")
            expect("/ $ ")
            keys("cat /etc/os-release\n")
            expect('NAME="REaOS"')
            expect("/ $ ")
            keys("test_mmapshared\n")
            expect("\nOK\n")
            expect("/ $ ")
            keys("test_compatfs /tmp\n")
            expect("test_compatfs /tmp\nOK\n")
            expect("/ $ ")
            capture("console")
            keys("desktop\n")
            expect("REaOS desktop ready")
            px, py = w//2, h//2
            click(w-65, h-28)
            cal = capture("calendar")
            at = ((h-54-290)*w+w-282)*3
            assert cal[at:at+3] == bytes.fromhex("10213c")
            press("esc")
            keys("5")
            expect("desktop: open Ayarlar")
            click(ax+212, ay+105)
            click(ax+395, ay+182)
            click(ax+286, ay+239)
            expect("desktop: keymap tr")
            poweroff()
        finally:
            if vm.poll() is None:
                vm.kill()
                vm.wait()
    print(f"{firmware} {phase} PASS", flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("iso", type=Path)
    p.add_argument("--linux", "--brave", action="store_true")
    args = p.parse_args()
    if os.geteuid() == 0 or args.iso.is_symlink() or not args.iso.is_file():
        p.error("unprivileged user and regular ISO file required")
    iso = args.iso.resolve()
    if args.linux:
        run(iso, "bios", "linux")
        raise SystemExit(0)
    seed = iso.parent / "REaOS-home.img"
    if not seed.is_file() or seed.is_symlink():
        p.error("fresh REaOS-home.img required")

    def digest(path):
        with path.open("rb") as f:
            return hashlib.file_digest(f, "sha256").digest()

    original = digest(seed)
    for mode in ("bios", "uefi"):
        with tempfile.TemporaryDirectory(prefix="volume-", dir=iso.parent) as work:
            disk = Path(work) / "home.img"
            shutil.copyfile(seed, disk)
            run(iso, mode, "write", disk)
            assert digest(disk) != original
            run(iso, mode, "restore", disk)
            subprocess.run(["/usr/sbin/e2fsck", "-fn", str(disk)], check=True)
    run(iso, "bios", "ram")
    for phase in ("foreign", "invalid"):
        with tempfile.TemporaryDirectory(prefix="reject-", dir=iso.parent) as work:
            disk = Path(work) / "home.img"
            shutil.copyfile(seed, disk)
            if phase == "invalid":
                with disk.open("r+b") as f:
                    f.write(b"invalid")
            before = digest(disk)
            run(iso, "bios", phase, disk)
            assert digest(disk) == before, "rejected disk changed"
    assert digest(seed) == original, "seed changed"
