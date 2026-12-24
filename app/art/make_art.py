#!/usr/bin/env python3
"""Makes the menu pictures in ../romfs/ and ../icon.jpg from DockView's icon. Needs Pillow and rsvg-convert."""
import io, os, subprocess
from PIL import Image, ImageEnhance
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, "..", "romfs"); os.makedirs(OUT, exist_ok=True)
SVG = open(os.path.join(HERE, "dockview.svg")).read()
BLUE, RED, DARK = (10, 185, 230), (255, 60, 40), (11, 12, 18)

def draw(svg, px): return Image.open(io.BytesIO(subprocess.run(["rsvg-convert", "-w", str(px), "-h", str(px)], input=svg.encode(), capture_output=True, check=True).stdout)).convert("RGBA")
def save(im, name): im.save(os.path.join(OUT, name), optimize=True)

def glow(colour, px=520):
    side = 130                                  # smooth enough, and small in memory while it is made
    im = Image.new("RGBA", (side, side)); mid = (side - 1) / 2
    im.putdata([(*colour, round(105 * max(0, 1 - (((x - mid) ** 2 + (y - mid) ** 2) ** .5) / mid) ** 2)) for y in range(side) for x in range(side)])
    return im.resize((px, px), Image.BICUBIC)

plain = SVG.replace('<rect x="6" y="6" width="116" height="116" rx="28" fill="url(#g)"/>', "").replace('viewBox="0 0 128 128"', 'viewBox="20 20 88 88"'); assert plain.count("<rect") == 0
save(draw(plain, 330), "half.png")
save(glow(BLUE), "glow_blue.png"); save(glow(RED), "glow_red.png")
bg = Image.new("RGB", (1, 720)); bg.putdata([tuple(round(a + (b - a) * y / 719) for a, b in zip((17, 18, 27), DARK)) for y in range(720)]); save(bg.resize((1280, 720)), "bg.png")
on = draw(SVG, 74); save(on, "on.png")
grey = ImageEnhance.Brightness(on.convert("LA").convert("RGBA")).enhance(.55); grey.putalpha(on.getchannel("A")); save(grey, "off.png")
icon = Image.new("RGB", (256, 256), DARK); big = draw(SVG.replace('viewBox="0 0 128 128"', 'viewBox="10 10 108 108"'), 256); icon.paste(big, (0, 0), big)
icon.save(os.path.join(HERE, "..", "icon.jpg"), quality=93, subsampling=0)
print({f: os.path.getsize(os.path.join(OUT, f)) for f in sorted(os.listdir(OUT))})
