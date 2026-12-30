# SPDX-License-Identifier: EUPL-1.2
"""Stage a pinned vendor build in the private live-check sandbox. Never run it here."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

DEB = Path("/input/brave.deb")
SHA256 = "b42cd44a50005c4bae9779ce6376051336722da3de0672fb5260d9c472a0cb25"
LIB = Path("/usr/lib/x86_64-linux-gnu")


def dependencies(libs, entries):
    # Resolve ELF DT_NEEDED statically. Never use ldd on the browser.
    libs.mkdir()
    queue = list(entries)
    for entry in queue:
        dynamic = subprocess.check_output(["readelf", "-dW", entry], text=True)
        for name in re.findall(r"\(NEEDED\).*?\[([^]/]+)\]", dynamic):
            if (libs / name).exists():
                continue
            shutil.copy(LIB / name, libs / name)
            queue.append(libs / name)
    print(f"Brave 1.101.68 + {len(list(libs.iterdir()))} libraries", flush=True)


def build():
    if os.geteuid() == 0 or DEB.is_symlink() or not DEB.is_file():
        raise SystemExit("Use live-check.sh with a regular .deb")
    with DEB.open("rb") as src:
        if hashlib.file_digest(src, "sha256").hexdigest() != SHA256:
            raise SystemExit("Unexpected Brave .deb SHA-256")
    os.umask(0o022)
    with tempfile.TemporaryDirectory(dir=".") as work:
        temp = Path(work)
        subprocess.run(["dpkg-deb", "-x", DEB, temp / "pkg"], check=True)
        tree = temp / "root"
        tree.mkdir()
        app = tree / "brave"
        (temp / "pkg/opt/brave.com/brave").rename(app)
        (app / "chrome-sandbox").chmod(0o755)
        dependencies(tree / "lib", [app / "brave", app / "chrome_crashpad_handler"])
        with Path("/artifacts/brave.img").open("xb+") as f:
            f.truncate(640 * 1024 * 1024)
            subprocess.run([
                "/usr/sbin/mke2fs", "-q", "-t", "ext2", "-b", "4096", "-I", "256",
                "-m", "0", "-L", "REAOS_BRAVE", "-O", "none,filetype,sparse_super,large_file", "-d", tree,
                f"/proc/self/fd/{f.fileno()}",
            ], pass_fds=(f.fileno(),), check=True)


if __name__ == "__main__":
    build()
