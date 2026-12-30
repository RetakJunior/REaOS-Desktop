# SPDX-License-Identifier: EUPL-1.2
"""Build the X.Org session from pinned, prebuilt Linux packages, offline."""
import hashlib
from pathlib import Path
from linux_elf import dependencies
import os
import tempfile
import urllib.request
import shutil
import subprocess
import sys

# Ubuntu amd64, resolute. Package paths are relative to archive.ubuntu.com/ubuntu.
PACKAGES = {
    "pool/universe/x/xfe/xfe_2.1.1-1_amd64.deb":
        "8c14d758ada1e5adbd75cfc8c578be254252a7afc54862bdfe7f3cc55ba2ae52",
    "pool/universe/x/xfe/xfe-themes_2.1.1-1_all.deb":
        "6bef17a25329ef9ea306e6ca617d9ff058c408659a53168f0ba91ad7ac9b87ae",
    "pool/universe/f/fox1.6/libfox-1.6-0_1.6.57-1build6_amd64.deb":
        "182a707daf1e2d3452b2a9c66c31628c16d136083208b3869f11e0cd2e8a209b",
    "pool/universe/x/xbitmaps/xbitmaps_1.1.1-2.2build1_all.deb":
        "672d1aa56dcb8aedb9baa2e5d35b68a0eaf70763d4bd890020d0dd0c6497be42",
    "pool/universe/x/xfonts-75dpi/xfonts-75dpi_1.0.5build1_all.deb":
        "ab75b8d058b35b3c850c6945e599969fd53023bd7cf0c83e0a359edf52c7f324",
    "pool/universe/x/xorg-server/xvfb_21.1.22-1ubuntu1.3_amd64.deb":
        "e46d389ef552dfd557df22a49a1071fef2ab499951633e9857ebb763d7ae7d24",
    "pool/universe/x/xterm/xterm_407-1ubuntu1_amd64.deb":
        "152cef8061050bb3428e3078208bc94187b57a6885a851094c26ad77e9db9169",
    "pool/universe/j/jwm/jwm_2.4.6-2build1_amd64.deb":
        "a2dcfa49afb99006a6c5c6caae449215ae1bbeba9755a5996871fb63bd74f135",
    "pool/universe/x/x11-apps/x11-apps_7.7+11build4_amd64.deb":
        "f22231c5b84e61bf571bce721d91845ca2b3b92212d72aba0ba5aeac09d57422",
    "pool/main/x/x11-utils/x11-utils_7.7+7build1_amd64.deb":
        "3a0c0837b22aaa643a2e1d6eb509c0e3e2732b16c5eecd1b18d0885aaa17f973",
}

def download():
    # An explicit preparation step. The actual live build always runs offline.
    if os.geteuid()==0 or Path("out").is_symlink() or Path("out/x11").is_symlink():
        raise SystemExit("Use a local checkout and a regular account")
    folder=Path("out/x11")
    folder.mkdir(parents=True,exist_ok=True)
    brave = Path("out/brave-test")
    if brave.is_symlink():
        raise SystemExit("Expected a local out/brave-test directory")
    brave.mkdir(exist_ok=True)
    downloads = [("https://archive.ubuntu.com/ubuntu/"+url, folder/(Path(url).name.split("_")[0]+".deb"), digest)
                 for url, digest in PACKAGES.items()]
    downloads.append(("https://brave-browser-apt-release.s3.brave.com/pool/main/b/brave-browser/brave-browser_1.101.68_amd64.deb",
                      brave/"brave.deb", "b42cd44a50005c4bae9779ce6376051336722da3de0672fb5260d9c472a0cb25"))
    for url,dest,digest in downloads:
        if not dest.exists() and not dest.is_symlink():
            with tempfile.TemporaryDirectory(dir=folder) as work:
                path=Path(work)/"package"
                with urllib.request.urlopen(url,timeout=120) as src:
                    with path.open("xb") as target:
                        shutil.copyfileobj(src,target)
                if hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
                    raise SystemExit(f"Unexpected checksum for {url}")
                os.link(path,dest)
        if dest.is_symlink() or not dest.is_file() or hashlib.sha256(dest.read_bytes()).hexdigest()!=digest:
            raise SystemExit(f"Unexpected file at {dest}, preserving it")
        print(f"{dest} OK")


def build(root):
    pkg = Path("build/xpackages")
    for url, digest in PACKAGES.items():
        name = Path(url).name.split("_")[0]
        deb = Path("/input/linux") / (name + ".deb")
        with deb.open("rb") as f:
            if hashlib.file_digest(f, "sha256").hexdigest() != digest:
                raise SystemExit(f"Unexpected package: {name}")
        subprocess.run(["dpkg-deb", "-x", deb, pkg], check=True)
    for folder in ["usr/lib/X11/xedit", "etc/X11/app-defaults", "usr/share/doc", "etc/xfe", "usr/share/xfe", "usr/share/fonts/X11/75dpi", "usr/include/X11/bitmaps"]:
        shutil.copytree(pkg/folder,root/folder,dirs_exist_ok=True,symlinks=True)
    subprocess.run(["mkfontdir", root/"usr/share/fonts/X11/75dpi"], check=True)
    for binary in "xfe xfw xfi Xvfb jwm xterm xcalc xclock xedit xeyes xlogo xmag xwininfo xprop xdpyinfo xmessage xfontsel xload".split():
        shutil.copy(pkg/"usr/bin"/binary,root/"usr/bin")
    for binary in "xkbcomp bash busybox".split():
        shutil.copy(Path("/usr/bin")/binary,root/"usr/bin")
    for cmd in "ls cat uname date id df env echo pwd mkdir cp mv rm grep ps top head tail touch sleep clear vi find sort wc free".split():
        (root/"usr/bin"/cmd).symlink_to("busybox")
    for folder in ["usr/share/X11/locale","usr/share/X11/xkb","usr/share/terminfo","usr/share/fonts/X11/misc"]:
        shutil.copytree("/"+folder,root/folder,symlinks=True)
    for entry in ["usr/share/X11/XErrorDB","usr/share/X11/rgb.txt"]:
        shutil.copy("/"+entry,root/entry)
    for font in ("DejaVuSans","DejaVuSans-Bold","DejaVuSansMono","DejaVuSansMono-Bold"):
        shutil.copy("/usr/share/fonts/truetype/dejavu/"+font+".ttf",root/"usr/share/fonts")
    lib=root/"lib/x86_64-linux-gnu"
    # Resolve DT_NEEDED statically, without running package code.
    pending=[p for p in (root/"usr/bin").iterdir() if not p.is_symlink()]
    shutil.copy(pkg/"usr/lib/x86_64-linux-gnu/libFOX-1.6.so.0",lib)
    pending.append(lib/"libFOX-1.6.so.0")
    for name in ("libgtk-3.so.0","libnssckbi.so","libsoftokn3.so","libfreebl3.so","libasound.so.2"):
        shutil.copy(Path("/usr/lib/x86_64-linux-gnu")/name,lib/name)
        pending.append(lib/name)
    pending.extend([root/"bin/desktop",root/"bin/sh"])
    count = dependencies(lib, pending)
    print(f"Linux desktop: {count} ELF files", flush=True)

if __name__=="__main__":
    if sys.argv[1:]==["--download"]:
        download()
    elif len(sys.argv)==2:
        build(Path(sys.argv[1]))
    else:
        raise SystemExit("Usage: python3 scripts/linux-apps.py --download")
