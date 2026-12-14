"""Offline converter for the help text icons of GTALCS.PPSSPP.FusionFix.

The help boxes, subtitles and mission text of Liberty City Stories use the font
texture font1, whose last row holds the button pictures. This adds a font1 entry
to every set file in the plugin's icons folder, drawn from the PPSSPP replacement
art in textures/GTAVCS/replacements/buttons/<set>. The other entries are kept.

All 16 colours of the font are in use, but a few dark greys are nearly the same:
the letters share the remaining ones, which frees colours for the pictures.

--original is the raster of font1 as the game loads it: 256x256, 4-bit, swizzled,
followed by its palette.

usage: python tools/gamepad-icons/lcs.py --original font1.raw [--preview out.png]
"""
import argparse, glob, os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import png
from convert import ROOT, SETS, decode, distance, encode, quantize, resize, runs

ART = os.path.join(ROOT, 'textures', 'GTAVCS', 'replacements', 'buttons')
ICONS = os.path.join(ROOT, 'data', 'GTALCS.PPSSPP.FusionFix', 'memstick', 'PSP', 'PLUGINS', 'GTALCS.PPSSPP.FusionFix', 'icons')
NAME = b'font1'
INFO = {'levels': 1, 'w': 256, 'h': 256, 'stride': 128, 'depth': 4, 'flags': 0x4504, 'bytes': 32832}
TOP, CELL = 240, 16
# Art file, width and height of the game's own picture inside its 16x16 cell.
CELLS = [('triangle', 15, 15), ('square', 15, 15), ('cross', 15, 15), ('circle', 15, 15), ('left', 13, 15), ('down', 14, 13), ('right', 12, 15)]
# Colours the letters hardly use or can share with a neighbour.
FREE = [2, 3, 5, 9, 11, 12, 13, 14]


def picture(folder, name, width, height):
    """The art without its empty border, as large as fits into the game's picture."""
    file = next(f for f in glob.glob(os.path.join(ART, folder, '*.png')) if os.path.basename(f).lower() == f'btn_{name}_psp.png')
    art = png.read(file)
    ys, xs = np.where(art[..., 3] > 127)
    art = art[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    scale = min(width / art.shape[1], height / art.shape[0])
    w, h = round(art.shape[1] * scale), round(art.shape[0] * scale)
    small = resize(np.repeat(np.repeat(art, h, 0), w, 1), h, w)
    cell = np.zeros((CELL, CELL, 4))
    x, y = (width - w) // 2, (height - h + 1) // 2
    cell[y:y + h, x:x + w] = small
    return cell


def palette(pixels, pal):
    """Start from the colours the letters lack the most, so that every button keeps its own one."""
    pal = pal.astype(np.float64).copy()
    known = [k for k in range(16) if k not in FREE]
    chroma = np.ptp(pixels[:, :3], axis=1) * pixels[:, 3] / 255.0
    for k in FREE:
        pal[k] = pixels[(distance(pixels, pal[known]).min(1) * (16.0 + chroma)).argmax()]
        known.append(k)
    return quantize(pixels, pal, FREE)


def entries(blob):
    at = 0
    while at < len(blob):
        start, count = at, struct.unpack_from('<I', blob, at + 44)[0]
        at += 48
        for _ in range(count):
            at = (at + 8 + struct.unpack_from('<I', blob, at + 4)[0] + 3) & ~3
        yield blob[start:at]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--original', required=True)
    ap.add_argument('--preview')
    a = ap.parse_args()
    raw = open(a.original, 'rb').read()
    assert len(raw) == INFO['bytes']
    (index,), pal, lay, pal_off = decode(raw, INFO)
    kept = [k for k in range(16) if k not in FREE]
    shared = np.arange(16)
    shared[FREE] = np.array(kept)[distance(pal[FREE].astype(float), pal[kept].astype(float)).argmin(1)]
    previews = []
    for code, folder in SETS:
        row = np.concatenate([picture(folder, *cell) for cell in CELLS], 1)
        colours = palette(row.reshape(-1, 4), pal)
        out = shared[index].astype(np.uint8)
        out[TOP:TOP + CELL, :row.shape[1]] = distance(row.reshape(-1, 4), colours).argmin(1).reshape(row.shape[:2])
        new = encode([out], colours, lay, pal_off, INFO['bytes'])
        changed = runs(raw, new)
        entry = NAME.ljust(32, b'\0') + struct.pack('<BBBBhHII', 8, 8, INFO['depth'], INFO['levels'], INFO['stride'],
                                                    INFO['flags'], INFO['bytes'], len(changed))
        for offset, data in changed:
            entry += struct.pack('<II', offset, len(data)) + data
            entry += b'\0' * (-len(entry) % 4)
        path = os.path.join(ICONS, code + '.bin')
        blob = b''.join(e for e in entries(open(path, 'rb').read()) if e[:32].rstrip(b'\0') != NAME) + entry
        open(path, 'wb').write(blob)
        print(code, len(blob), 'bytes')
        previews.append(colours[out][TOP - 40:TOP + CELL])
    if a.preview:
        img = np.concatenate(previews, 0)
        alpha = img[..., 3:4] / 255.0
        png.write(a.preview, (img[..., :3] * alpha + 90 * (1 - alpha)).astype(np.uint8))


if __name__ == '__main__':
    main()
