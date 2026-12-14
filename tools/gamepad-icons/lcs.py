"""Offline converter for the help text icons and the controller picture of GTALCS.PPSSPP.FusionFix.

The help boxes, subtitles and mission text of Liberty City Stories use the font
texture font1, whose last row holds the button pictures. This writes the entries of
font1 and of the controller picture in every set file in the plugin's icons folder,
drawn from the PPSSPP replacement art in textures/GTAVCS/replacements/buttons/<set>.
The other entries are kept.

All 16 colours of the font are in use, but a few dark greys are nearly the same:
the letters share the remaining ones, which frees colours for the pictures.

The original rasters come from a running game: --originals points at a folder with
font1.raw, fe_controller_new.raw and an info.json, as for convert.py.

usage: python tools/gamepad-icons/lcs.py --originals DIR [--preview out.png]
"""
import argparse, glob, json, os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import png
from convert import ROOT, SETS, convert, decode, encode, entry, paint, palette, resize, share

ART = os.path.join(ROOT, 'textures', 'GTAVCS', 'replacements', 'buttons')
ICONS = os.path.join(ROOT, 'data', 'GTALCS.PPSSPP.FusionFix', 'memstick', 'PSP', 'PLUGINS', 'GTALCS.PPSSPP.FusionFix', 'icons')
FONT, CONTROLLER = 'font1', 'fe_controller_new'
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
    small[small[..., 3] < 64] = 0  # the font has no faint colours, they would become specks
    cell = np.zeros((CELL, CELL, 4))
    x, y = (width - w) // 2, (height - h + 1) // 2
    cell[y:y + h, x:x + w] = small
    return cell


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
    ap.add_argument('--originals', required=True)
    ap.add_argument('--preview')
    a = ap.parse_args()
    info = json.load(open(os.path.join(a.originals, 'info.json')))
    raw = {name: open(os.path.join(a.originals, name + '.raw'), 'rb').read() for name in (FONT, CONTROLLER)}
    (index,), pal, lay, pal_off = decode(raw[FONT], info[FONT])
    shared = share(pal, FREE)
    previews = []
    for code, folder in SETS:
        cells = [picture(folder, *cell) for cell in CELLS]
        row = np.concatenate(cells, 1)
        owner = np.repeat(np.arange(len(cells)), CELL)[None].repeat(CELL, 0)
        colours, own = palette(row, owner, len(cells), pal, FREE)
        out = shared[index].astype(np.uint8)
        out[TOP:TOP + CELL, :row.shape[1]] = paint(row, owner, colours, own)
        font = encode([out], colours, lay, pal_off, info[FONT]['bytes'])
        art = png.read(os.path.join(ART, folder, CONTROLLER + '.png'))
        controller = convert(CONTROLLER, info[CONTROLLER], raw[CONTROLLER], art, None)[0]
        new = {name: entry(name, info[name], raw[name], data) for name, data in ((CONTROLLER, controller), (FONT, font))}
        path = os.path.join(ICONS, code + '.bin')
        old = {e[:32].rstrip(b'\0').decode(): e for e in entries(open(path, 'rb').read())}
        blob = b''.join({**old, **new}.values())
        open(path, 'wb').write(blob)
        print(code, len(blob), 'bytes')
        previews.append(colours[out][TOP - 40:TOP + CELL])
    if a.preview:
        img = np.concatenate(previews, 0)
        alpha = img[..., 3:4] / 255.0
        png.write(a.preview, (img[..., :3] * alpha + 90 * (1 - alpha)).astype(np.uint8))


if __name__ == '__main__':
    main()
