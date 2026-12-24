"""Draws fonts/fntM1/fntM1.png from cc.yal.7w7.block (FUENTE NT), using the glyph boxes of fntM1.yy."""
import json
import re
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
FONT_DIR = ROOT / "ref" / "fonts" / "fntM1"
TTF = ROOT / "FUENTE NT" / "cc.yal.7w7.block.ttf"


def best_size(glyphs):
    """The pixel size at which a capital A matches the box in the .yy."""
    wanted = glyphs["65"]
    for size in range(6, 33):
        box = ImageFont.truetype(str(TTF), size).getmask("A", mode="1").getbbox()
        if box and box[2] - box[0] == wanted["w"] and box[3] - box[1] == wanted["h"]:
            return size
    raise SystemExit("no pixel size of the font matches fntM1.yy")


def main():
    text = (FONT_DIR / "fntM1.yy").read_text(encoding="utf-8")
    glyphs = json.loads(re.sub(r",(\s*[}\]])", r"\1", text))["glyphs"]
    size = best_size(glyphs)
    font = ImageFont.truetype(str(TTF), size)
    width = max(g["x"] + g["w"] for g in glyphs.values())
    height = max(g["y"] + g["h"] for g in glyphs.values())
    atlas = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    top = font.getbbox("A", mode="1")[1]
    for code, g in glyphs.items():
        cell = Image.new("1", (g["w"], g["h"]), 0)
        char = chr(int(code))
        if len(char.upper()) == 1:
            char = char.upper()  # the game's font draws small letters as capitals
        left = font.getbbox(char, mode="1")[0]
        ImageDraw.Draw(cell).text((-left, -top), char, font=font, fill=1)
        atlas.paste((255, 255, 255, 255), (g["x"], g["y"]), cell)
    atlas.save(FONT_DIR / "fntM1.png")
    print(f"fntM1.png: {len(glyphs)} glyphs, size {size}, {width}x{height}")


if __name__ == "__main__":
    main()
