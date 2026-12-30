# SPDX-License-Identifier: EUPL-1.2
"""Build the X.Org session from pinned, prebuilt Linux packages, offline."""
import configparser
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import xml.etree.ElementTree as ET

from linux_elf import dependencies

PACKAGES = json.loads(Path(__file__).with_name("linux-packages.json").read_text())
BRAVE_URL = "https://brave-browser-apt-release.s3.brave.com/pool/main/b/brave-browser/brave-browser_1.101.68_amd64.deb"
BRAVE_SHA = "b42cd44a50005c4bae9779ce6376051336722da3de0672fb5260d9c472a0cb25"


def package_name(url):
    name = Path(url).name.split("_")[0]
    if not re.fullmatch(r"[a-z0-9][a-z0-9.+-]+", name):
        raise ValueError(f"Invalid Debian package name: {name}")
    return name


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def download():
    # Only this explicit preparation step needs the network.
    folder = Path("out/x11")
    brave = Path("out/brave-test")
    if os.geteuid() == 0 or any(p.is_symlink() for p in (Path("out"), folder, brave)):
        raise SystemExit("Use a local checkout and a regular account")
    folder.mkdir(parents=True, exist_ok=True)
    brave.mkdir(exist_ok=True)
    downloads = [("https://archive.ubuntu.com/ubuntu/" + url, folder / (package_name(url) + ".deb"),
                  meta["sha256"]) for url, meta in PACKAGES.items()]
    downloads.append((BRAVE_URL, brave / "brave.deb", BRAVE_SHA))
    for url, dest, expected in downloads:
        if not dest.exists() and not dest.is_symlink():
            with tempfile.TemporaryDirectory(dir=folder) as work:
                path = Path(work) / "package"
                with urllib.request.urlopen(url, timeout=120) as src, path.open("xb") as target:
                    shutil.copyfileobj(src, target)
                if digest(path) != expected:
                    raise SystemExit(f"Unexpected checksum for {url}")
                os.link(path, dest)
        if dest.is_symlink() or not dest.is_file() or digest(dest) != expected:
            raise SystemExit(f"Unexpected file at {dest}, preserving it")
        print(f"{dest} OK")


def import_desktop(pkg, root, filename, menu):
    # Accept a simple graphical executable and optional file placeholders.
    # Never interpolate arbitrary .desktop command text in a shell command.
    if not re.fullmatch(r"[\w.-]+\.desktop", filename):
        raise ValueError(filename)
    entry = pkg / "usr/share/applications" / filename
    cfg = configparser.ConfigParser(interpolation=None, strict=False)
    cfg.optionxform = str
    cfg.read(entry, encoding="utf-8")
    app = cfg["Desktop Entry"]
    match = re.fullmatch(r"(?:/usr/bin/)?([a-zA-Z0-9][\w.+-]*)(?:\s+%[fFuU])?", app["Exec"])
    if not match or app["Type"] != "Application" or app.getboolean("Terminal", fallback=False):
        raise ValueError(f"Unsupported launcher: {filename}")
    name = match[1]
    binary = pkg / "usr/bin" / name
    target = root / "usr/bin" / name
    if target.exists() or target.is_symlink() or binary.is_symlink() or not os.access(binary, os.X_OK):
        raise ValueError(f"Invalid or duplicate executable: {name}")
    with binary.open("rb") as f:
        ident = f.read(20)
        if ident[:6] != b"\x7fELF\x02\x01" or ident[18:] != b"\x3e\x00":
            raise ValueError(f"Expected x86_64 ELF: {name}")
    shutil.copy(binary, target)
    (root / "usr/share/applications").mkdir(exist_ok=True)
    shutil.copy(entry, root / "usr/share/applications" / filename)
    data = pkg / "usr/share" / name
    if data.is_dir() and not data.is_symlink():
        shutil.copytree(data, root / "usr/share" / name, symlinks=True)
    program = ET.Element("Program", label=app["Name"])
    program.text = "/usr/bin/" + name
    menu.insert(list(menu).index(menu.find("Exit")), program)
    print(f"Linux launcher: {app['Name']} -> {program.text}", flush=True)


def build(root):
    pkg = Path("build/xpackages")
    config = root / "usr/share/reaos/jwm.xml"
    jwm = ET.parse(config)
    for url, meta in PACKAGES.items():
        name = package_name(url)
        deb = Path("/input/linux") / (name + ".deb")
        if digest(deb) != meta["sha256"]:
            raise SystemExit(f"Unexpected package: {name}")
        subprocess.run(["dpkg-deb", "-x", deb, pkg], check=True)
        if "desktop" in meta:
            import_desktop(pkg, root, meta["desktop"], jwm.find("RootMenu"))
    jwm.write(config, encoding="utf-8", xml_declaration=True)
    # Xfe resolves a shortcut relative to the directory that contains it.
    shortcuts = root / "home/reaos/Uygulamalar"
    shortcuts.mkdir(parents=True)
    for program in jwm.findall("RootMenu/Program"):
        name = Path(program.text.split()[0]).name
        (shortcuts / name).symlink_to("../../../usr/bin/" + name)
    # Xfe checks whether an executable is binary or a text script via file -i.
    (root / "usr/lib/file").mkdir(parents=True, exist_ok=True)
    shutil.copy("/usr/lib/file/magic.mgc", root / "usr/lib/file")
    (root / "usr/share/misc").mkdir(exist_ok=True)
    (root / "usr/share/misc/magic.mgc").symlink_to("../../lib/file/magic.mgc")
    for folder in ("usr/share/icons/hicolor", "usr/share/pixmaps"):
        if (pkg / folder).is_dir():
            shutil.copytree(pkg / folder, root / folder, symlinks=True)
    (root / "usr/share/icons/hicolor").mkdir(parents=True, exist_ok=True)
    shutil.copy("/usr/share/icons/hicolor/index.theme", root / "usr/share/icons/hicolor")
    icons = "usr/share/icons/Adwaita"
    shutil.copytree("/" + icons, root / icons, ignore=shutil.ignore_patterns("cursors"), symlinks=True)
    for folder in ("usr/lib/X11/xedit", "etc/X11/app-defaults", "usr/share/doc",
                   "etc/xfe", "usr/share/xfe", "usr/share/fonts/X11/75dpi", "usr/include/X11/bitmaps"):
        shutil.copytree(pkg / folder, root / folder, dirs_exist_ok=True, symlinks=True)
    subprocess.run(["mkfontdir", root / "usr/share/fonts/X11/75dpi"], check=True)
    binaries = ("xfe xfw xfi Xvfb jwm xterm xcalc xclock xedit xeyes xlogo xmag "
                "xwininfo xprop xdpyinfo xmessage xfontsel xload")
    for binary in binaries.split():
        shutil.copy(pkg / "usr/bin" / binary, root / "usr/bin")
    for binary in ("xkbcomp", "bash", "busybox", "file"):
        shutil.copy(Path("/usr/bin") / binary, root / "usr/bin")
    tools = ("ls cat uname date id df env echo pwd mkdir cp mv rm grep ps top "
             "head tail touch sleep clear vi find sort wc free")
    for cmd in tools.split():
        (root / "usr/bin" / cmd).symlink_to("busybox")
    for folder in ("usr/share/X11/locale", "usr/share/X11/xkb", "usr/share/terminfo",
                   "usr/share/fonts/X11/misc"):
        shutil.copytree("/" + folder, root / folder, symlinks=True)
    for entry in ("usr/share/X11/XErrorDB", "usr/share/X11/rgb.txt"):
        shutil.copy("/" + entry, root / entry)
    for font in ("DejaVuSans", "DejaVuSans-Bold", "DejaVuSansMono", "DejaVuSansMono-Bold"):
        shutil.copy("/usr/share/fonts/truetype/dejavu/" + font + ".ttf", root / "usr/share/fonts")
    lib = root / "lib/x86_64-linux-gnu"
    # Resolve DT_NEEDED statically, without running package code.
    pending = [p for p in (root / "usr/bin").iterdir() if not p.is_symlink()]
    shutil.copy(pkg / "usr/lib/x86_64-linux-gnu/libFOX-1.6.so.0", lib)
    pending.append(lib / "libFOX-1.6.so.0")
    for name in ("libgtk-3.so.0", "libnssckbi.so", "libsoftokn3.so", "libfreebl3.so", "libasound.so.2"):
        shutil.copy(Path("/usr/lib/x86_64-linux-gnu") / name, lib / name)
        pending.append(lib / name)
    # Use Ubuntu LTS GdkPixbuf with in-process PNG and JPEG support. Newer
    # releases require the Glycin service stack, absent from the guest.
    pixlib = "libgdk_pixbuf-2.0.so.0"
    shutil.copy(pkg / "usr/lib/x86_64-linux-gnu" / pixlib, lib / pixlib)
    pending.append(lib / pixlib)
    # GTK loads icon decoders dynamically, outside DT_NEEDED.
    pixbuf = Path("usr/lib/x86_64-linux-gnu/gdk-pixbuf-2.0/2.10.0")
    plugin = pixbuf / "loaders/libpixbufloader_svg.so"
    (root / plugin.parent).mkdir(parents=True, exist_ok=True)
    shutil.copy(Path("/") / plugin, root / plugin)
    cache = (Path("/") / pixbuf / "loaders.cache").read_text()
    svg = next(block for block in cache.split("\n\n") if plugin.name in block)
    (root / pixbuf / "loaders.cache").write_text(svg + "\n\n")
    (root / "usr/share/mime").mkdir(exist_ok=True)
    shutil.copy("/usr/share/mime/mime.cache", root / "usr/share/mime")
    pending.extend([root / plugin, root / "bin/desktop", root / "bin/sh"])
    count = dependencies(lib, pending)
    print(f"Linux desktop: {count} ELF files", flush=True)


if __name__ == "__main__":
    if sys.argv[1:] == ["--package-names"]:
        print(*(package_name(url) for url in PACKAGES), sep="\n")
    elif sys.argv[1:] == ["--download"]:
        download()
    elif len(sys.argv) == 2:
        build(Path(sys.argv[1]))
    else:
        raise SystemExit("Usage: python3 scripts/linux-apps.py --download")
