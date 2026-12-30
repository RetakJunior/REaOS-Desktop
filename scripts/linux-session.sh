#!/bin/bash
# SPDX-License-Identifier: EUPL-1.2
set -euo pipefail
root=$1
mkdir -p "$root"/{etc/fonts,var/lib/xkb,tmp/.X11-unix,home,usr/share/fonts}
chmod 1777 "$root/tmp/.X11-unix" "$root/var/lib/xkb"
mkdir -p "$root/usr/share/glib-2.0/schemas"
cp /usr/share/glib-2.0/schemas/gschemas.compiled "$root/usr/share/glib-2.0/schemas/"
cp /usr/bin/dash "$root/bin/sh"
cp branding/786143.jpg branding/xaribulbul.png userspace/linux/jwm.xml "$root/usr/share/reaos/"
echo '<fontconfig><dir>/usr/share/fonts</dir><cachedir>/tmp/browser/cache</cachedir></fontconfig>' > "$root/etc/fonts/fonts.conf"
printf 'root:x:0:0:root:/root:/bin/sh\nreaos:x:1000:1000:REaOS:/home/reaos:/usr/bin/bash\n' > "$root/etc/passwd"
printf 'root:x:0:\nreaos:x:1000:\n' > "$root/etc/group"
gcc -O2 -Wall -Wextra -s -DREAOS_X11 userspace/desktop.c userspace/desktop/paint.c userspace/linux/xsession.c \
    -o "$root/bin/desktop" -lX11 -l:libXtst.so.6
python3 scripts/linux-apps.py "$root"
# Xfe's packaged defaults reference Firefox. Only Brave is bundled here.
sed -i 's/firefox,firefox,/brave,brave,/g' "$root/etc/xfe/xferc"
cat > "$root/usr/bin/brave" <<'LAUNCH'
#!/bin/sh
export LD_LIBRARY_PATH=/mnt/lib
if [ "$#" -eq 0 ]; then set -- file:///usr/share/reaos/786143.jpg; fi
exec /mnt/brave/brave --ozone-platform=x11 --disable-gpu --disable-background-networking --disable-sync --disable-component-update --no-default-browser-check --no-first-run --user-data-dir=/tmp/browser/profile --window-size=950,660 "$@"
LAUNCH
chmod 755 "$root/usr/bin/brave"
cat > "$root/usr/bin/terminal" <<'LAUNCH'
#!/bin/sh
exec xterm -title 'XTerm - Bash' -geometry 78x21+70+78 -fa 'DejaVu Sans Mono' -fs 12 -bg '#11213a' -fg '#bdece2' -e /usr/bin/bash --norc --noprofile -i
LAUNCH
chmod 755 "$root/usr/bin/terminal"
