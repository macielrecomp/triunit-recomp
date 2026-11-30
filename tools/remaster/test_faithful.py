"""No ROM, no weights: the two rules (faithful.py), the sprite matte's constraints (sprites.py) with stand-in networks,
and the network graphs and weight reader (networks.py) on made-up weights.

    python -B -m unittest tools.remaster.test_faithful
"""
import io, pickle, tempfile, unittest, zipfile
from pathlib import Path
import numpy as np
from scipy import ndimage
from tools.remaster import faithful, networks, sprites

try: import onnx, onnxruntime
except ImportError: onnx = None


def picture(rng, h=24, w=32):
    """Flat areas, hard edges and 5-bit noise: what a digitised sprite frame is made of."""
    p = np.zeros((h, w, 3), np.float32); p[:, w // 3:] = (.8, .5, .3); p[h // 2:, :w // 2] = (.1, .2, .6)
    return np.round(np.clip(p + rng.normal(0, .03, p.shape), 0, 1) * 31).astype(np.float32) / 31


class Rules(unittest.TestCase):
    def test_hold_brings_any_picture_under_both_rules(self):
        rng = np.random.default_rng(1); original = picture(rng)
        for s in (4, 8):
            wild = np.clip(faithful.near(original, s) * 1.3 - .1 + rng.normal(0, .2, (original.shape[0] * s, original.shape[1] * s, 3)), 0, 1).astype(np.float32)
            before = faithful.measure(wild, original, s)
            self.assertGreater(before['blocks_off'], 100); self.assertGreater(before['outside_pct'], 10)   # the measurement can fail
            after = faithful.measure(faithful.hold(wild, original, s), original, s)
            self.assertEqual((after['blocks_off'], after['outside_pct']), (0, 0), after)

    def test_exact_tolerance_and_released_band(self):
        rng = np.random.default_rng(2); original = picture(rng); s = 4
        wild = rng.random((original.shape[0] * s, original.shape[1] * s, 3), np.float32)
        exact = faithful.hold(wild, original, s, 0.0)
        self.assertLess(np.abs(faithful.down(exact, s) - original).max(), 1e-4)
        band = np.zeros(original.shape[:2], bool); band[:, 10:12] = True
        tolerance = np.where(band, 1.0, faithful.STEP)[:, :, None].astype(np.float32)
        held = faithful.hold(wild, original, s, tolerance)
        miss = np.abs(faithful.down(held, s) - original).max(2)
        self.assertLessEqual(miss[~band].max(), faithful.STEP + 1e-4)          # the mean rule outside the band
        self.assertGreater(miss[band].max(), faithful.STEP)                    # and only there
        self.assertEqual(faithful.measure(held, original, s, tolerance)['outside_pct'], 0)   # the range rule everywhere


class Matte(unittest.TestCase):
    def test_cut_out_moves_only_near_its_outline(self):
        rng = np.random.default_rng(3); rgb = picture(rng, 20, 20)
        alpha = np.zeros((20, 20), bool); alpha[3:17, 4:15] = True; alpha[8:10, 15:19] = True
        blur = lambda *xs: [ndimage.gaussian_filter(x.repeat(4, 0).repeat(4, 1), (3, 3, 0)) for x in xs]   # a 4x "network" that softens edges
        part, cover = sprites.matte(rgb, alpha, blur, blur)
        m = sprites.MARGIN; whole = np.pad(alpha, m); big = lambda mask: mask.repeat(8, 0).repeat(8, 1)
        self.assertEqual(cover.shape, ((20 + 2 * m) * 8, (20 + 2 * m) * 8)); self.assertEqual(part.shape, cover.shape + (3,))
        self.assertTrue((cover[big(ndimage.binary_erosion(whole, iterations=2))] == 1).all())
        self.assertTrue((cover[~big(ndimage.binary_dilation(whole, iterations=2))] == 0).all())
        self.assertTrue(((cover > .01) & (cover < .99)).any())                  # the outline itself is soft
        self.assertTrue((part <= cover[:, :, None] + 1e-6).all())               # colour times coverage


def conv(x, w, b):
    padded = np.pad(x, ((1, 1), (1, 1), (0, 0)))
    windows = np.lib.stride_tricks.sliding_window_view(padded, (3, 3), axis=(0, 1))          # h x w x c x 3 x 3
    return np.einsum('hwcyx,ocyx->hwo', windows, w) + b


@unittest.skipUnless(onnx, 'onnx and onnxruntime are not installed')
class Networks(unittest.TestCase):
    def weights(self, rng, shapes): return {k: rng.normal(0, .1, v).astype(np.float32) for k, v in shapes.items()}

    def test_compact_graph(self):
        rng = np.random.default_rng(4)
        p = self.weights(rng, {'body.0.weight': (6, 3, 3, 3), 'body.0.bias': (6,), 'body.1.weight': (6,), 'body.2.weight': (48, 6, 3, 3), 'body.2.bias': (48,)})
        x = np.pad(rng.random((9, 11, 3), np.float32), ((8, 8), (8, 8), (0, 0)), mode='edge')
        y = conv(x, p['body.0.weight'], p['body.0.bias']); y = np.where(y >= 0, y, p['body.1.weight'] * y)
        y = conv(y, p['body.2.weight'], p['body.2.bias'])
        h, w = y.shape[:2]; y = y.reshape(h, w, 3, 4, 4).transpose(0, 3, 1, 4, 2).reshape(h * 4, w * 4, 3) + x.repeat(4, 0).repeat(4, 1)
        net = networks.Net(p); got = net(x[8:-8, 8:-8])
        self.assertLess(np.abs(got - np.clip(y[32:-32, 32:-32], 0, 1)).max(), 1e-4)
        pair = net(x[8:-8, 8:-8], 1 - x[8:-8, 8:-8])   # two pictures of one size in one run: each as if alone
        self.assertLess(max(np.abs(pair[0] - got).max(), np.abs(pair[1] - net(1 - x[8:-8, 8:-8])).max()), 1e-5)

    def test_residual_dense_graph(self):
        rng = np.random.default_rng(5); c, g = 4, 2
        shapes = {'conv_first': (c, 3), 'conv_body': (c, c), 'conv_up1': (c, c), 'conv_up2': (c, c), 'conv_hr': (c, c), 'conv_last': (3, c)}
        for r in ('rdb1', 'rdb2', 'rdb3'):
            for k in range(1, 6): shapes[f'body.0.{r}.conv{k}'] = (g if k < 5 else c, c + (k - 1) * g)
        p = self.weights(rng, {f'{n}.{part}': ((o, i, 3, 3) if part == 'weight' else (o,)) for n, (o, i) in shapes.items() for part in ('weight', 'bias')})
        cv = lambda name, v: conv(v, p[name + '.weight'], p[name + '.bias']); lrelu = lambda v: np.where(v >= 0, v, .2 * v)
        x = np.pad(rng.random((7, 6, 3), np.float32), ((8, 8), (8, 8), (0, 0)), mode='edge')
        feat = body = cv('conv_first', x)
        for r in ('rdb1', 'rdb2', 'rdb3'):
            cat = body
            for k in range(1, 6):
                y = cv(f'body.0.{r}.conv{k}', cat)
                if k < 5: cat = np.concatenate([cat, lrelu(y)], 2)
            body = y * .2 + body
        feat = feat + cv('conv_body', body * .2 + feat)
        for name in ('conv_up1', 'conv_up2'): feat = lrelu(cv(name, feat.repeat(2, 0).repeat(2, 1)))
        want = cv('conv_last', lrelu(cv('conv_hr', feat)))
        self.assertLess(np.abs(networks.Net(p)(x[8:-8, 8:-8]) - np.clip(want[32:-32, 32:-32], 0, 1)).max(), 1e-4)

    def test_weight_file_runs_no_code(self):
        class Evil:
            def __reduce__(self): return (print, ('ran',))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'w.pth'
            with zipfile.ZipFile(path, 'w') as z: z.writestr('archive/data.pkl', pickle.dumps({'params': Evil()}))
            with self.assertRaises(pickle.UnpicklingError): networks.load(path)
            with self.assertRaises(ValueError): networks.load(path, '00')


if __name__ == '__main__': unittest.main()
