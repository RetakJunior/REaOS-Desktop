"""Cold boot acceptance run. Always uses NEW Check guests, never Desktop."""
import os
from pathlib import Path
import subprocess
import sys
import time

base = Path(__file__).resolve().parents[1]
os.environ["REAOS_PROFILE"] = "Check"

def scenario(mode):
    folder = base / "out" / ("REaOS-Check-" + mode)
    def vm(*args):
        subprocess.run([sys.executable, base/"tools/vm.py", mode, *args], check=True)
    def expect(marker, timeout=40):
        deadline = time.monotonic() + timeout
        log = folder/"serial.log"
        while time.monotonic() < deadline:
            text = log.read_text(errors="replace") if log.exists() else ""
            if any(m in text for m in ("PANIC", " FAIL", "WORKER FAULT")):
                raise RuntimeError(text)
            if marker in text:
                return text
            time.sleep(0.3)
        raise TimeoutError(marker)
    def boot(stage, source):
        log = folder/"serial.log"
        if log.exists():
            log.rename(folder/(stage+"-previous.log"))
        vm("start")
        text = expect("SCREEN OK")
        for marker in (source, "DATA OK", "IDT PIT MMU OK", "UEFI" if mode=="efi" else "BIOS"):
            if marker not in text:
                raise RuntimeError(text)
        if stage!="live" and ("THEME FOUND" not in text or "NOTE FOUND" not in text):
            raise RuntimeError(text)
    def keys(seq):
        vm("key", *seq.split())
    def screenshot(name):
        time.sleep(1)
        vm("screen")
        (folder/"screen.png").rename(folder/(name+".png"))
    vm("create")
    boot("live","LIVE")
    keys("02 82 3f bf 04 84 3d bd 2a 13 93 aa 12 92 1e 9e 2a 18 98 1f 9f aa 39 b9 27 a7 28 a8 1a 9a 1d 1f 9f 9d")
    expect("SAVE OK")
    screenshot("before")
    vm("stop")
    boot("setup","LIVE")
    keys("03 83 25 a5")
    expect("INSTALL OK", 300)
    vm("stop")
    vm("eject")
    boot("installed","DISK")
    keys("3e be 1c 9c")
    expect("Not Defteri")
    screenshot("after")
    keys("39 b9 18 98 25 a5 1d 1f 9f 9d")
    expect("SAVE OK")
    vm("stop")
    boot("reboot","DISK")
    keys("3d bd")
    expect("Not Defteri")
    screenshot("updated")
    keys("3b bb 23 a3 12 92 26 a6 19 99 1c 9c 3c bc 04 84 4e ce 05 85 1c 9c 40 c0 03 83")
    expect("Görev Yöneticisi")
    screenshot("tasks")
    vm("stop")
    print(mode, "Check before, after, updated and tasks screenshots in",folder)

for firmware in ("bios","efi"):
    scenario(firmware)
