"""The two rules that keep an upscaled picture faithful to the original, and their measurement.

An upscaled picture is `s` times the original in each direction. It is faithful when, per channel:
  mean rule:  the mean of each s x s block is the original pixel, within `tolerance`;
  range rule: no value leaves the range of that pixel's 3x3 neighbourhood in the original.
A network may then only choose where, inside each original pixel, an edge passes: it cannot add a shape or a colour.

`tolerance` is one step of a 5-bit channel by default (the original's own quantisation); it may be a map (h x w x 1)
that releases the mean rule where it is 1, as on the pixels that touch a cut-out's outline. The range rule always holds.

    python -B -m unittest tools.remaster.test_faithful        (numpy, scipy, Pillow)
"""
import numpy as np
from PIL import Image
from scipy import ndimage

STEP = 8 / 255


def down(v, s): h, w, c = v.shape; return v.reshape(h // s, s, w // s, s, c).mean((1, 3))
def near(p, s): return p.repeat(s, 0).repeat(s, 1)
def _excess(r, tolerance): return r - np.clip(r, -tolerance, tolerance)
def _range(original, s): return (near(f(original, (3, 3, 1)), s) for f in (ndimage.minimum_filter, ndimage.maximum_filter))


def _spread(r, w, h):
    """A per-pixel correction in [-1, 1] as a smooth field at the upscaled size."""
    planes = [np.asarray(Image.fromarray(np.ascontiguousarray(r[:, :, c] * .5 + .5)).resize((w, h), Image.BICUBIC)) for c in range(r.shape[2])]
    return np.clip(np.stack(planes, 2), 0, 1) * 2 - 1


def hold(picture, original, s, tolerance=STEP, rounds=16):
    """`picture` (s times `original`, float32 0..1, h x w x c) brought under the two rules."""
    lo, hi = _range(original, s)
    v = np.clip(picture, lo, hi); h, w = v.shape[:2]
    for _ in range(rounds):   # the correction spread smoothly, then the range rule; none left: the rounds after change nothing
        r = _excess(original - down(v, s), tolerance)
        if not r.any(): break
        v = np.clip(v + _spread(r, w, h), lo, hi)
    r = near(_excess(original - down(v, s), tolerance), s)   # what is left goes to the values that still have room
    room = np.where(r > 0, hi - v, v - lo); share = near(down(room, s), s)
    return np.clip(v + r * np.where(share > 1e-6, room / np.maximum(share, 1e-6), 0), lo, hi)


def measure(picture, original, s, tolerance=STEP):
    """Both rules on the picture as 8-bit values: blocks more than 1/255 beyond the tolerance, the worst of them (in
    255ths beyond the tolerance) and the share of pixels with a value outside the neighbourhood's range."""
    v = np.round(picture * 255) / 255
    lo, hi = _range(original, s)
    miss = np.abs(_excess(original - down(v, s), tolerance)) * 255
    return dict(blocks_off=int((miss.max(2) > 1).sum()), worst=round(float(miss.max()), 2),
                outside_pct=round(float(((v < lo - .5 / 255) | (v > hi + .5 / 255)).any(2).mean() * 100), 4))
