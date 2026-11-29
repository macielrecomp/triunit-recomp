"""One sprite, alone, upscaled 8x under the two rules of faithful.py, with its cut-out redrawn.

The sprite never sees the scenery it will stand on. Each network draws it over black and over white: the difference is
its coverage and the picture over black is its colour times that coverage (no division). Coverage is free only within
2 pixels of the original cut-out: deeper inside it stays 1, farther outside it stays 0. Colours keep the range rule
against the sprite's own colours everywhere and the mean rule deeper than 2 pixels inside.

The game's side (native/include/mk5_fighter_8x.hpp): with MK1_FIGHTERS_8X=<folder> a Remastered game leaves each fighter
layer it has no 8x version of in <folder>/pending and draws it from <folder>/<key>.png once that exists.

    python -m tools.remaster.sprites <folder> <folder with the two weight files>     (also needs networks.py's packages)
"""
from pathlib import Path
import numpy as np
from scipy import ndimage
from .faithful import STEP, down, hold, near

MARGIN = 8   # original pixels of empty border kept around the sprite, in which its outline may move
KEEP = 2     # of them, the ones the game reads (mk5presentation::fighter_margin): coverage is 0 beyond 2 pixels
MAGIC = int.from_bytes(b'L8X1', 'little')


def matte(rgb, alpha, large, light):
    """rgb: h x w x 3 float32; alpha: h x w bool; large, light: 4x networks (networks.Net).
    Returns (colour times coverage, coverage) at 8x, of a picture MARGIN pixels larger on every side."""
    rgb = np.pad(rgb, ((MARGIN, MARGIN), (MARGIN, MARGIN), (0, 0))); alpha = np.pad(alpha, MARGIN)
    index = ndimage.distance_transform_edt(~alpha, return_indices=True)[1]
    body = rgb[index[0], index[1]]   # the sprite's colours carried outward: nothing but the sprite is in its picture
    deep, far = ndimage.binary_erosion(alpha, iterations=2), ~ndimage.binary_dilation(alpha, iterations=2)
    tolerance = np.where(deep, STEP, 1.0)[:, :, None].astype(np.float32)

    def stage(s, part, cover, run):
        black, white = run(part), run(part + 1 - cover)
        a = np.clip(1 - (white - black).mean(2), 0, 1)
        a = np.where(near(deep[:, :, None], s)[:, :, 0], 1, np.where(near(far[:, :, None], s)[:, :, 0], 0, a))[:, :, None].astype(np.float32)
        carried = near(body, s)   # laid under the sprite so the rules apply to a whole picture, then taken back out
        whole = hold(np.clip(black, 0, a) + (1 - a) * carried, body, s, tolerance)
        return np.clip(whole - (1 - a) * carried, 0, a), a

    part, cover = stage(4, body * alpha[:, :, None], alpha[:, :, None].astype(np.float32), large)
    part, cover = stage(8, part, cover, lambda x: down(light(x), 2))
    return part, cover[:, :, 0]


def convert(folder, large, light):
    """Each layer in <folder>/pending (little-endian 32-bit words: MAGIC, width, height, then ARGB pixels) becomes
    <folder>/<same name>.png, colour times coverage and coverage at 8x with KEEP pixels of border, and leaves pending.
    PNG: the game's window already reads it (WIC), and a sprite's empty border and flat areas pack to a fraction of raw."""
    from PIL import Image
    done = 0
    for path in sorted((Path(folder) / 'pending').glob('*.layer')):
        raw = path.read_bytes(); data = np.frombuffer(raw[:len(raw) & ~3], '<u4')
        if len(data) < 4 or data[0] != MAGIC or len(raw) != 4 * (3 + int(data[1]) * int(data[2])): continue   # not a whole layer
        argb = data[3:].reshape(int(data[2]), int(data[1]))
        rgb = np.stack([(argb >> shift) & 255 for shift in (16, 8, 0)], 2).astype(np.float32) / 255
        part, cover = matte(rgb, argb >> 24 != 0, large, light)
        cut = (MARGIN - KEEP) * 8
        rgba = np.rint(np.dstack([part, cover])[cut:-cut, cut:-cut] * 255).astype(np.uint8)
        target = Path(folder) / (path.stem + '.png'); partial = target.with_suffix('.tmp')   # whole or absent for the game
        Image.fromarray(rgba).save(partial, 'PNG'); partial.replace(target); path.unlink(); done += 1
    return done


if __name__ == '__main__':
    import sys
    from .networks import nets
    print(convert(sys.argv[1], *nets(sys.argv[2])), 'layers')
