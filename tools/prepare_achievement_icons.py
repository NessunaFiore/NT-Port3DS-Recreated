"""gfx/nt3ds_achievements.t3s from the user's "Imagenes de logros" folder (kept out of Git).

Frame 2*id is Locked.jpg and 2*id+1 is Unlocked.jpg, for ids 0..43. Run by hand after the
folder changes."""
import re
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ICONS = ROOT / "achievement_icons"
OUT = ROOT / "gfx" / "nt3ds_achievement_sprites"
COUNT = 44  # ids 44..58 (Y.C. and C skins) have no icon

def key(name):
    return re.sub(r"[^a-z0-9?!]", "", name.lower())

data = (ROOT / "data" / "nt_achievement_data.c").read_text(encoding="utf-8")
names = re.findall(r'^    \{[01], \{"((?:[^"\\]|\\.)*)"', data, re.M)
assert len(names) >= COUNT
folders = {key(p.name): p for p in ICONS.iterdir() if p.is_dir()}
OUT.mkdir(parents=True, exist_ok=True)
lines, missing = ["--atlas -f rgb565 -z auto"], []
for i in range(COUNT):
    folder = folders.get(key(names[i]))
    for state, stem in enumerate(("Locked", "Unlocked")):
        source = folder / (stem + ".jpg") if folder else None
        if source and source.is_file():
            image = Image.open(source).convert("RGB").resize((64, 64), Image.LANCZOS)
        else:
            missing.append((i, names[i], stem))
            image = Image.new("RGB", (64, 64), (0, 0, 0))
        image.save(OUT / f"ach_{i:02d}_{state}.png")
        lines.append(f"nt3ds_achievement_sprites/ach_{i:02d}_{state}.png")
(ROOT / "gfx" / "nt3ds_achievements.t3s").write_text("\n".join(lines) + "\n", encoding="utf-8",
                                                     newline="\n")
print("missing:", missing)
