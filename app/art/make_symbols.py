#!/usr/bin/env python3
"""Makes the menu's symbols: white here, the app gives them their colour. Needs Pillow and rsvg-convert."""
import io, os, subprocess
from PIL import Image
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "romfs")
SYMBOLS = [   # the same order as Page in ui.h
    "<circle cx='50' cy='50' r='34'/><path d='M34 51l11 11 21-23'/>",
    "<path d='M14 32h38M72 32h14M14 68h14M48 68h38'/><circle cx='62' cy='32' r='10'/><circle cx='38' cy='68' r='10'/>",
    "<rect x='16' y='16' width='68' height='68' rx='12'/><circle cx='37' cy='38' r='7'/><path d='M18 74l22-20 14 12 12-10 18 16'/>",
    "<circle cx='50' cy='34' r='17'/><path d='M18 84c2-20 15-28 32-28s30 8 32 28'/>",
    "<circle cx='50' cy='50' r='36'/><path d='M39 40c1-15 23-14 22 0-1 9-11 9-11 18M50 70v2'/>"]
def draw(px, width):
    sheet = Image.new("RGBA", (px * len(SYMBOLS), px))
    for i, s in enumerate(SYMBOLS):
        svg = f"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><g fill='none' stroke='#fff' stroke-width='{width}' stroke-linecap='round' stroke-linejoin='round'>{s}</g></svg>"
        png = subprocess.run(["rsvg-convert", "-w", str(px), "-h", str(px)], input=svg.encode(), capture_output=True, check=True).stdout
        sheet.paste(Image.open(io.BytesIO(png)).convert("RGBA"), (i * px, 0))
    return sheet
draw(104, 6).save(os.path.join(OUT, "symbols_big.png"), optimize=True)
draw(36, 8).save(os.path.join(OUT, "symbols_small.png"), optimize=True)
