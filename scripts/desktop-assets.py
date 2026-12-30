# SPDX-License-Identifier: EUPL-1.2
"""Pack the live UI's RGB wallpaper, glyph masks and launcher icons for fbdev."""
import sys
from pathlib import Path
from struct import pack
from PIL import Image, ImageDraw, ImageFont

out = Path(sys.argv[1])
out.mkdir(parents=True)
with Image.open("branding/786143.jpg") as wall, (out / "wall.rgb").open("wb") as f:
    f.write(pack("<II", *wall.size))
    f.write(wall.convert("RGB").tobytes())

fonts = Path("/usr/share/fonts/truetype/dejavu")
with (out / "type.raw").open("wb") as f:
    for size, variant in [(12, ""), (14, ""), (14, "-Bold"), (20, "-Bold")]:
        font = ImageFont.truetype(str(fonts / f"DejaVuSans{variant}.ttf"), size)
        for cp in range(384):
            tile = Image.new("L", (24, 26))
            c = chr(cp) if cp >= 32 else "?"
            ImageDraw.Draw(tile).text((1, size), c, font=font, fill=255, anchor="ls")
            f.write(bytes([round(font.getlength(c))]))
            f.write(tile.tobytes())


def icon(name):
    # Logical 48-unit launcher glyphs, rendered in each size used by the shell.
    if name == "orchid":
        return Image.open("branding/xaribulbul.png").convert("RGBA")
    tile = Image.new("RGBA", (192, 192))
    ctx = ImageDraw.Draw(tile)

    def box(x, y, w, h, r, color):
        ctx.rounded_rectangle((4*x, 4*y, 4*(x+w)-1, 4*(y+h)-1), r*4, fill=color)

    def line(points, color, width):
        ctx.line([(4*x, 4*y) for x, y in points], fill=color, width=4*width, joint="curve")

    if name == "files":
        box(2, 7, 21, 18, 4, "#ffba36")
        box(2, 12, 44, 29, 4, "#e88d1e")
        box(5, 15, 38, 17, 2, "white")
        box(2, 19, 44, 23, 4, "#ffcd53")
        box(3, 19, 42, 3, 1, "#ffe596")
        box(31, 34, 10, 3, 1, "#fff2c6")
    elif name == "term":
        box(2, 5, 44, 38, 6, "#b6d3e9")
        box(4, 7, 40, 34, 5, "#11213a")
        line([(11, 16), (19, 24), (11, 32)], "#63f5cf", 3)
        box(22, 30, 13, 3, 1, "white")
    elif name == "notes":
        box(6, 4, 36, 41, 6, "#56b5fa")
        box(8, 6, 32, 37, 4, "#f4faff")
        box(8, 6, 32, 8, 3, "#64ceff")
        for x in range(14, 38, 10):
            box(x-1, 2, 3, 8, 1, "#304570")
        for y in (20, 26, 32):
            box(14, y, 20 if y != 32 else 13, 2, 1, "#5293dd")
    elif name == "calc":
        box(6, 2, 36, 44, 7, "#604abf")
        box(7, 3, 34, 41, 6, "#8972f6")
        box(11, 7, 26, 10, 2, "#eef3ff")
        for y in (21, 29, 37):
            for x in (11, 20, 29):
                box(x, y, 7, 5, 2, "#ffd484" if x == 29 else "white")
    elif name == "prefs":
        box(3, 3, 42, 42, 11, "#039e96")
        box(4, 4, 40, 39, 10, "#10c1b1")
        for y, x in [(14, 17), (24, 31), (34, 21)]:
            box(10, y-1, 28, 2, 1, "#09536a")
            box(x-4, y-4, 8, 8, 4, "white")
    elif name == "pixels" and Path("/input/brave.deb").is_file():
        box(3, 3, 42, 42, 11, "#ff6233")
        for x in (8, 17):
            ctx.ellipse((4*x, 32, 4*(48-x), 160), outline="white", width=8)
        for y in (18, 30):
            line([(10, y), (38, y)], "white", 2)
    elif name == "pixels":
        box(3, 3, 42, 42, 11, "#272059")
        for i, color in enumerate(("#67ebce", "#bda4ff", "#ff73a7", "#ffc551")):
            box(10+(i%2)*15, 10+(i//2)*15, 13, 13, 3, color)
    elif name == "system":
        box(20, 32, 8, 10, 1, "#afcde5")
        box(12, 40, 24, 4, 2, "#edf6fc")
        box(1, 5, 46, 31, 5, "#edf6fc")
        box(4, 8, 40, 24, 3, "#186bca")
        line([(8, 22), (15, 22), (19, 15), (24, 26), (28, 19), (32, 22), (40, 22)], "#8cfaff", 2)
    else:
        raise ValueError(name)
    return tile


with (out / "icons.raw").open("wb") as f:
    for name in ("files", "term", "notes", "calc", "prefs", "system", "pixels", "orchid"):
        tile = icon(name)
        for side in (16, 24, 32, 48):
            f.write(tile.resize((side, side), Image.Resampling.LANCZOS).tobytes("raw", "BGRA"))
