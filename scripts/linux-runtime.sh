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
if [[ -f /input/brave.deb ]]; then
    python3 scripts/brave-image.py
    exit 0
fi
xml=usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml
proto="/$xml"
if [[ -f /opt/$xml ]]; then proto="/opt/$xml"; fi
for kind in server client; do
    wayland-scanner "$kind-header" "$proto" "build/xdg-$kind.h"
done
wayland-scanner private-code "$proto" build/xdg-shell.c
cp "$proto" "$iso/xdg-shell.xml"
flags=(-O2 -Wall -Wextra -s -Ibuild build/xdg-shell.c)
gcc "${flags[@]}" userspace/linux/{window,pixels}.c -o "$root/usr/bin/pixels" -lwayland-client
gcc "${flags[@]}" userspace/desktop.c userspace/desktop/*.c -o "$root/bin/desktop" -lwayland-server
