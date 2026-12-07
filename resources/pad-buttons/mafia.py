"""Build Mafia's controller font atlas from the shared button artwork.

Usage: python resources/pad-buttons/mafia.py [GTAIV.EFLC.FusionFix checkout]
"""
import sys
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
ICONS = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT.parent / "GTAIV.EFLC.FusionFix") / "textures/pc/textures/buttons_360.wtd"
# Cells of the Xbox set with light shapes, and the same buttons with dark shapes (Steam Controller icons)
DARK = {4: "sc_lb_butt", 5: "sc_rb_butt", 6: "sc_lt_butt", 7: "sc_rt_butt", 10: "sc_back_butt", 11: "sc_start_butt"}


def build():
    atlas = Image.new("RGBA", (512, 1024))
    for row, family in enumerate(("xbox", "playstation", "nintendo")):
        source = Image.open(ROOT / "textures/RWGTA/ButtonIcons" / f"pad_{family}.png").convert("RGBA")
        atlas.alpha_composite(source.crop((0, 0, 512, 256)), (0, row * 256))
    # Fourth set: the Xbox icons for paper backgrounds
    atlas.paste(atlas.crop((0, 0, 512, 256)), (0, 768))
    for cell, name in DARK.items():
        icon = Image.open(ICONS / f"{name}.dds").convert("RGBA").resize((64, 64), Image.Resampling.LANCZOS)
        atlas.paste(icon, (cell % 8 * 64, 768 + cell // 8 * 64))
    output = ROOT / "data/Mafia.FusionFix/scripts/Mafia.FusionFix/buttons.dds"
    output.parent.mkdir(parents=True, exist_ok=True)
    atlas.save(output, format="DDS", pixel_format="DXT5")
    print(f"{output}: {output.stat().st_size} bytes")


if __name__ == "__main__":
    build()
