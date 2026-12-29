# SPDX-License-Identifier: EUPL-1.2
"""Create one fresh REaOS home volume in an isolated build directory."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

SIZE = 128 * 1024 * 1024
MARKER = b"REaOS home volume v1\n"


def create():
    if os.geteuid() == 0:
        raise SystemExit("Run as an unprivileged user")
    os.umask(0o077)
    target = Path("REaOS-home.img")
    with tempfile.TemporaryDirectory(dir=".") as stage:
        seed = Path(stage) / "seed"
        seed.mkdir()
        shutil.copyfile(Path(__file__).resolve().parents[1] / "branding/Baslangic.txt", seed / "Baslangic.txt")
        # Never pass an existing path or a device to the filesystem builder.
        # The open descriptor pins a brand-new regular file until publication.
        image = Path(stage) / "new.img"
        with image.open("xb+") as f:
            f.truncate(SIZE)
            subprocess.run([
                "/usr/sbin/mke2fs", "-q", "-t", "ext3", "-b", "4096", "-I", "256",
                "-L", "REAOS_HOME_V1", "-m", "0", "-O", "none,has_journal,filetype,sparse_super,large_file",
                "-E", "lazy_itable_init=0,lazy_journal_init=0", "-d", str(seed),
                f"/proc/self/fd/{f.fileno()}",
            ], pass_fds=(f.fileno(),), check=True)
            f.seek(0)
            f.write(MARKER)
            f.flush()
            os.fsync(f.fileno())
        # An existing profile, including a symlink, is a hard failure.
        os.link(image, target)


if __name__ == "__main__":
    create()
