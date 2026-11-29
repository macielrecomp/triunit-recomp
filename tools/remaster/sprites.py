"""One sprite, alone, upscaled 8x under the two rules of faithful.py, with its cut-out redrawn.

The sprite never sees the scenery it will stand on. Each network draws it over black and over white: the difference is
its coverage and the picture over black is its colour times that coverage (no division). Coverage is free only within
2 pixels of the original cut-out: deeper inside it stays 1, farther outside it stays 0. Colours keep the range rule
against the sprite's own colours everywhere and the mean rule deeper than 2 pixels inside.
"""
import numpy as np
from scipy import ndimage
from .faithful import STEP, down, hold, near

MARGIN = 8   # original pixels of empty border kept around the sprite, in which its outline may move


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
