import unittest

import numpy as np

import slideio
from testlib import get_test_image_path


def _svs_path():
    return get_test_image_path("svs", "CMU-1-Small-Region.svs")


class TestStainSeparation(unittest.TestCase):
    def test_defaults(self):
        sep = slideio.StainSeparation()
        self.assertEqual(sep.type, slideio.TransformationType.StainSeparation)
        self.assertEqual(sep.preset, slideio.StainPreset.HE)
        self.assertFalse(sep.residual)
        self.assertEqual(sep.background, 0)
        self.assertEqual(sep.stain_names, ["Hematoxylin", "Eosin"])
        self.assertEqual(len(sep.stain_vectors), 2)

    def test_preset_names(self):
        sep = slideio.StainSeparation()
        sep.preset = slideio.StainPreset.HDAB
        self.assertEqual(sep.stain_names, ["Hematoxylin", "DAB"])
        sep.preset = slideio.StainPreset.HED
        self.assertEqual(sep.stain_names, ["Hematoxylin", "Eosin", "DAB"])

    def test_transform_returns_named_float32_channels(self):
        with slideio.open_slide(_svs_path(), "AUTO") as slide:
            scene = slide.get_scene(0)
            sep = slideio.StainSeparation()
            out = slideio.transform_scene(scene, [sep])
            self.assertEqual(out.num_channels, 2)
            self.assertEqual(out.get_channel_name(0), "Hematoxylin")
            self.assertEqual(out.get_channel_name(1), "Eosin")
            tile = out.read_block((0, 0, 64, 64))
            self.assertEqual(tile.dtype, np.float32)
            self.assertEqual(tile.shape, (64, 64, 2))
            self.assertTrue(np.isfinite(tile).all())

    def test_residual_adds_a_channel(self):
        with slideio.open_slide(_svs_path(), "AUTO") as slide:
            sep = slideio.StainSeparation()
            sep.residual = True
            self.assertTrue(sep.residual)
            out = slideio.transform_scene(slide.get_scene(0), [sep])
            self.assertEqual(out.num_channels, 3)
            self.assertEqual(out.get_channel_name(2), "Residual")

    def test_custom_stains(self):
        sep = slideio.StainSeparation()
        sep.set_custom_stains(["H", "D"], [[0.65, 0.70, 0.29], [0.27, 0.57, 0.78]])
        self.assertEqual(sep.preset, slideio.StainPreset.CUSTOM)
        self.assertEqual(sep.stain_names, ["H", "D"])
        # Reported as configured, before the library normalises the rows.
        np.testing.assert_allclose(
            sep.stain_vectors, [[0.65, 0.70, 0.29], [0.27, 0.57, 0.78]])

    def test_custom_stains_end_to_end(self):
        sep = slideio.StainSeparation()
        sep.set_custom_stains(["H", "D"], [[0.65, 0.70, 0.29], [0.27, 0.57, 0.78]])
        with slideio.open_slide(_svs_path(), "AUTO") as slide:
            out = slideio.transform_scene(slide.get_scene(0), [sep])
            self.assertEqual(out.num_channels, 2)
            self.assertEqual(out.get_channel_name(0), "H")
            self.assertEqual(out.get_channel_name(1), "D")
            tile = out.read_block((0, 0, 64, 64))
            self.assertEqual(tile.dtype, np.float32)
            self.assertTrue(np.isfinite(tile).all())

    def test_wrong_length_vector_raises(self):
        sep = slideio.StainSeparation()
        with self.assertRaises(TypeError):
            sep.set_custom_stains(["H", "D"], [[1, 0], [0, 1, 0]])

    def test_background_validation(self):
        sep = slideio.StainSeparation()
        sep.background = 240
        self.assertEqual(sep.background, 240)
        with self.assertRaises(RuntimeError):
            sep.background = -1
        with self.assertRaises(RuntimeError):
            sep.background = 0.5

    def test_bad_input_raises(self):
        sep = slideio.StainSeparation()
        with self.assertRaises(RuntimeError):
            sep.set_custom_stains(["H"], [[1, 0, 0]])
        hed = slideio.StainSeparation()
        hed.preset = slideio.StainPreset.HED
        hed.residual = True
        with slideio.open_slide(_svs_path(), "AUTO") as slide:
            with self.assertRaises(RuntimeError):
                slideio.transform_scene(slide.get_scene(0), [hed])


if __name__ == "__main__":
    unittest.main()
