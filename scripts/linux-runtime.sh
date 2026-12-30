#!/bin/bash
# SPDX-License-Identifier: EUPL-1.2
# Linux x86-64 ABI for the live session. No downloads or host ldconfig cache.
set -euo pipefail
root=$1
iso=$2
mkdir -p "$root"/{lib64,lib/x86_64-linux-gnu,usr/bin}
cp -L /usr/lib64/ld-linux-x86-64.so.2 "$root/lib64/"
for lib in libc.so.6 libffi.so.8 libwayland-client.so.0 libwayland-server.so.0; do
    cp -L "/usr/lib/x86_64-linux-gnu/$lib" "$root/lib/x86_64-linux-gnu/"
done
for pkg in libc6 libffi8 libwayland-client0 libwayland-server0; do
    cp "/usr/share/doc/$pkg/copyright" "$iso/$pkg-NOTICE"
done
xml=usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml
proto="/$xml"
if [[ -f /opt/$xml ]]; then proto="/opt/$xml"; fi
for kind in server client; do
    wayland-scanner "$kind-header" "$proto" "build/xdg-$kind.h"
done
wayland-scanner private-code "$proto" build/xdg-shell.c
cp "$proto" "$iso/xdg-shell.xml"
flags=(-O2 -Wall -Wextra -s -Ibuild build/xdg-shell.c)
if [[ -f /input/brave.deb ]]; then
    flags+=(-DREAOS_BRAVE_LAB)
    gcc "${flags[@]}" -I/opt/usr/include/libpng16 userspace/linux/{window,brave-check}.c \
        -o "$root/usr/bin/brave-lab" -lwayland-client -l:libpng16.so.16
    for lib in libpng16.so.16 libm.so.6 libz.so.1; do
        cp -L "/usr/lib/x86_64-linux-gnu/$lib" "$root/lib/x86_64-linux-gnu/"
    done
    cp userspace/linux/brave.html "$root/usr/share/reaos/"
    mkdir -p "$root/etc/fonts" "$root/usr/share/fonts" "$root/usr/share/glib-2.0/schemas"
    cp /usr/share/fonts/truetype/dejavu/DejaVuSans{,-Bold}.ttf "$root/usr/share/fonts/"
    cp /usr/share/glib-2.0/schemas/gschemas.compiled "$root/usr/share/glib-2.0/schemas/"
    echo '<fontconfig><dir>/usr/share/fonts</dir><cachedir>/tmp/browser/cache</cachedir></fontconfig>' > "$root/etc/fonts/fonts.conf"
    python3 scripts/brave-image.py
else
    gcc "${flags[@]}" userspace/linux/{window,pixels}.c -o "$root/usr/bin/pixels" -lwayland-client
fi
gcc "${flags[@]}" userspace/desktop.c userspace/desktop/*.c -o "$root/bin/desktop" -lwayland-server
