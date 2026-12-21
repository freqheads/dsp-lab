"""Exact pixels, sparse runs, bounded allocations, and image ownership."""
from dataclasses import FrozenInstanceError
import os
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

import numpy as np
from PIL import Image

from dsp_lab.images import FrameLayers, factor_opaque_frames, reconstruct_frame


class FrameFactoringTests(unittest.TestCase):
    def image(self, size=(7, 3), color=(19, 37, 59, 255)):
        image = Image.new('RGBA', size, color)
        self.addCleanup(image.close)
        return image

    def copy(self, image):
        result = image.copy()
        self.addCleanup(result.close)
        return result

    def assert_frames(self, layers, frames):
        self.assertEqual(layers.frame_count, len(frames))
        for index, expected in enumerate(frames):
            with reconstruct_frame(layers, index) as actual:
                self.assertEqual(actual.mode, 'RGBA')
                self.assertEqual(actual.size, expected.size)
                self.assertEqual(actual.tobytes(), expected.tobytes(), f'frame {index}')
        for asset in layers.assets:
            pixels = np.asarray(asset)
            self.assertTrue(np.isin(pixels[:, :, 3], (0, 255)).all())
            self.assertTrue((pixels[pixels[:, :, 3] == 0] == 0).all())
            self.assertEqual(asset.getbbox(), (0, 0, asset.width, asset.height))

    def test_non_square_group_has_minimal_bounds_and_transparent_holes(self):
        base = self.image()
        first = self.copy(base)
        first.putpixel((1, 0), (101, 2, 203, 255))
        first.putpixel((5, 2), (7, 251, 31, 255))
        frames = [first, self.copy(first), self.copy(base)]
        with factor_opaque_frames(frames, base=base, max_output_pixels=36) as layers:
            self.assert_frames(layers, frames)
            self.assertEqual(len(layers.assets), 1)
            self.assertEqual(layers.assets[0].size, (5, 3))
            self.assertEqual(layers.assets[0].getpixel((2, 1)), (0, 0, 0, 0))
            placement, = layers.placements
            self.assertEqual((placement.x, placement.y, placement.first, placement.last),
                             (1, 0, 0, 1))
            self.assertEqual(layers.output_pixels, 36)

    def test_identical_bitmaps_deduplicate_across_disjoint_intervals_and_positions(self):
        base = self.image()
        frames = [self.copy(base) for _ in range(6)]
        for index, x in ((0, 0), (1, 0), (3, 0), (4, 6)):
            frames[index].putpixel((x, 1), (241, 0, 119, 255))
        # The budget allows exactly one 1x1 asset, despite three placements.
        with factor_opaque_frames(frames, base=base, max_output_pixels=22) as layers:
            self.assert_frames(layers, frames)
            self.assertEqual(len(layers.assets), 1)
            self.assertEqual([p.asset_id for p in layers.placements], [0, 0, 0])
            self.assertEqual([(p.first, p.last) for p in layers.placements],
                             [(0, 1), (3, 3), (4, 4)])
            self.assertEqual([p.x for p in layers.placements], [0, 0, 6])

    def test_default_base_single_identical_and_endpoint_frames(self):
        base = self.image()
        middle = self.copy(base)
        middle.putpixel((6, 2), (0, 255, 0, 255))
        for frames in ([base], [base, self.copy(base)], [base, middle, self.copy(base)]):
            with self.subTest(count=len(frames)):
                with factor_opaque_frames(iter(frames), max_output_pixels=22) as layers:
                    self.assert_frames(layers, frames)
                    self.assertIsNot(layers.base, base)
                    self.assertEqual(len(layers.assets), int(len(frames) == 3))

    def test_multiple_colors_runs_and_anti_alias_values_reconstruct_every_byte(self):
        rng = np.random.default_rng(19)
        base = self.image((11, 5))
        frames = []
        for _ in range(9):
            frame = self.copy(base)
            for y in range(5):
                for x in range(11):
                    if rng.integers(4):
                        frame.putpixel((x, y), tuple(int(v) for v in rng.integers(0, 256, 3)) + (255,))
            frames.append(frame)
        # Same pixel: red run, other-color run, base gap, red run again.
        for index, color in enumerate(((255, 0, 0, 255),) * 2
                                      + ((128, 17, 2, 255),) * 2
                                      + ((19, 37, 59, 255),)
                                      + ((255, 0, 0, 255),) * 4):
            frames[index].putpixel((0, 0), color)
        snapshots = [image.tobytes() for image in [base] + frames]
        with factor_opaque_frames(frames, base=base, max_output_pixels=10000) as layers:
            self.assert_frames(layers, frames)
            self.assertEqual([image.tobytes() for image in [base] + frames], snapshots)
            with self.assertRaises(FrozenInstanceError):
                layers.frame_count = 0
            with self.assertRaises(FrozenInstanceError):
                layers.placements[0].first = 0
            # No input storage is borrowed by the detached outputs.
            before = layers.base.tobytes()
            base.putpixel((0, 0), (0, 0, 0, 255))
            frames[0].putpixel((0, 0), (0, 0, 0, 255))
            self.assertEqual(layers.base.tobytes(), before)

    def test_budget_rejects_sparse_full_bbox_before_bitmap_allocation(self):
        base = self.image((100, 20))
        frame = self.copy(base)
        frame.putpixel((0, 0), (0, 0, 0, 255))
        frame.putpixel((99, 19), (0, 0, 0, 255))
        copied = []
        original_copy = Image.Image.copy

        def save_copy(image):
            result = original_copy(image)
            copied.append(result)
            return result

        with patch.object(Image.Image, 'copy', save_copy), \
                patch.object(Image, 'frombytes', side_effect=AssertionError('must reject before bitmap')):
            with self.assertRaisesRegex(ValueError, 'max_output_pixels'):
                factor_opaque_frames([frame], base=base, max_output_pixels=3999)
        self.assertEqual(len(copied), 1)
        with self.assertRaises(ValueError):
            copied[0].getpixel((0, 0))
        self.assertEqual(frame.getpixel((99, 19)), (0, 0, 0, 255))
        with self.assertRaisesRegex(ValueError, 'base exceeds'):
            factor_opaque_frames([base], max_output_pixels=1999)

    def test_new_output_images_are_closed_after_a_later_patch_exceeds_budget(self):
        base = self.image((3, 1))
        frames = [self.copy(base), self.copy(base)]
        frames[0].putpixel((0, 0), (255, 0, 0, 255))
        frames[1].putpixel((0, 0), (0, 255, 0, 255))
        created = []
        original = Image.frombytes

        def save_image(*args, **kwargs):
            image = original(*args, **kwargs)
            created.append(image)
            return image

        with patch.object(Image, 'frombytes', save_image):
            with self.assertRaisesRegex(ValueError, 'max_output_pixels'):
                factor_opaque_frames(frames, base=base, max_output_pixels=4)
        self.assertEqual(len(created), 1)
        with self.assertRaises(ValueError):
            created[0].tobytes()
        self.assertEqual(frames[0].getpixel((0, 0)), (255, 0, 0, 255))

    def test_hash_collisions_do_not_merge_different_patch_pixels(self):
        base = self.image((5, 3))
        frames = [self.copy(base) for _ in range(3)]
        frames[0].putpixel((0, 0), (255, 0, 0, 255))
        frames[1].putpixel((0, 0), (0, 255, 0, 255))
        frames[2].putpixel((0, 0), (255, 0, 0, 255))
        class CollidingHash:
            def __init__(self, *args):
                pass
            def update(self, value):
                pass
            def digest(self):
                return b'same digest'
        with patch('dsp_lab.images.hashlib.sha256', CollidingHash):
            with factor_opaque_frames(frames, base=base, max_output_pixels=17) as layers:
                self.assertEqual(len(layers.assets), 2)
                self.assert_frames(layers, frames)

    def test_rejects_invalid_types_shapes_alpha_and_frame_indices(self):
        base = self.image()
        transparent = self.copy(base)
        transparent.putpixel((3, 1), (0, 0, 0, 254))
        rgb = Image.new('RGB', base.size)
        self.addCleanup(rgb.close)
        for frames, kwargs, error in (
                ([], {}, ValueError),
                ([base], {'max_output_pixels': True}, TypeError),
                ([base], {'max_output_pixels': 3.5}, TypeError),
                ([base], {'max_output_pixels': 0}, ValueError),
                ([base], {'max_output_pixels': -1}, ValueError),
                ([object()], {}, TypeError),
                (base, {}, TypeError),
                ([base, self.image((3, 7))], {}, ValueError),
                ([self.image((0, 3))], {}, ValueError),
                ([rgb], {}, ValueError),
                ([transparent], {}, ValueError),
                ([base, transparent], {}, ValueError),
                ([base], {'base': transparent}, ValueError),
                ([base], {'base': object()}, TypeError),
                ([base], {'base': self.image((1, 1))}, ValueError)):
            with self.subTest(kwargs=kwargs, error=error):
                with self.assertRaises(error):
                    factor_opaque_frames(frames, **{'max_output_pixels': 1000, **kwargs})
        with factor_opaque_frames([base], max_output_pixels=21) as layers:
            for index in (-1, 1):
                with self.assertRaises(IndexError):
                    reconstruct_frame(layers, index)
            for index in (True, 0.0, '0', np.int64(0)):
                with self.assertRaises(TypeError):
                    reconstruct_frame(layers, index)
        with self.assertRaises(TypeError):
            reconstruct_frame(object(), 0)

    def test_result_cleanup_and_reconstruction_ownership_are_independent(self):
        base = self.image()
        frame = self.copy(base)
        frame.putpixel((2, 2), (1, 2, 3, 255))
        with factor_opaque_frames([frame], base=base, max_output_pixels=22) as layers:
            actual = reconstruct_frame(layers, 0)
            self.addCleanup(actual.close)
        layers.close()
        self.assertEqual(actual.tobytes(), frame.tobytes())
        self.assertEqual(base.getpixel((2, 2)), (19, 37, 59, 255))
        with self.assertRaises(ValueError):
            reconstruct_frame(layers, 0)

    def test_import_remains_standard_library_only(self):
        code = "import sys; import dsp_lab.images; assert 'numpy' not in sys.modules; assert 'PIL' not in sys.modules"
        subprocess.run([sys.executable, '-c', code], check=True, capture_output=True,
                       env=dict(os.environ, PYTHONPATH=str(Path(__file__).resolve().parents[1] / 'src')))


if __name__ == '__main__':
    unittest.main()
