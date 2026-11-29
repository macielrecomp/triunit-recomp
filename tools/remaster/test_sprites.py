"""No ROM, no weights: the exchange with the game (sprites.convert) on a made-up layer, with stand-in networks.

    python -B -m unittest tools.remaster.test_sprites
"""
import tempfile, unittest
from pathlib import Path
import numpy as np
from PIL import Image
from tools.remaster import faithful, sprites


class Exchange(unittest.TestCase):
    def test_a_pending_layer_becomes_its_8x_picture(self):
        w, h = 12, 9
        argb = np.zeros((h, w), '<u4'); argb[1:8, 2:11] = 0xff204060; argb[3:6, 5:8] = 0xffe0a010
        enlarge = lambda picture: faithful.near(picture, 4)
        with tempfile.TemporaryDirectory() as folder:
            pending = Path(folder) / 'pending'; pending.mkdir()
            (pending / '00000000000000ab.layer').write_bytes(np.array([sprites.MAGIC, w, h], '<u4').tobytes() + argb.tobytes())
            (pending / 'cut.layer').write_bytes(np.array([sprites.MAGIC, w, h], '<u4').tobytes() + argb.tobytes()[:-3])
            self.assertEqual(sprites.convert(folder, enlarge, enlarge), 1)
            self.assertEqual(sorted(p.name for p in pending.iterdir()), ['cut.layer'])   # a layer not whole is left alone
            rgba = np.asarray(Image.open(Path(folder) / '00000000000000ab.png'))
        k = sprites.KEEP
        self.assertEqual(rgba.shape, ((h + 2 * k) * 8, (w + 2 * k) * 8, 4))
        self.assertTrue((rgba[:, :, :3] <= rgba[:, :, 3:]).all())                    # colour times coverage
        inside = np.pad(argb >> 24 != 0, k)
        cover = rgba[:, :, 3].reshape(h + 2 * k, 8, w + 2 * k, 8).transpose(0, 2, 1, 3)
        self.assertTrue((cover[inside] == 255).all() and (cover[~inside] == 0).all())   # the stand-in keeps the cut-out
        deep = rgba[(4 + k) * 8:(5 + k) * 8, (6 + k) * 8:(7 + k) * 8, :3].reshape(-1, 3).mean(0)
        self.assertTrue(np.abs(deep - (0xe0, 0xa0, 0x10)).max() <= 8, deep)          # red first: the game's ARGB word order


if __name__ == '__main__':
    unittest.main()
