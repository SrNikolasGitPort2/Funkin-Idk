import importlib.util
import struct
import unittest
from pathlib import Path

from PIL import Image

MODULE_PATH = Path(__file__).parents[1] / "tools" / "convert_texture.py"
SPEC = importlib.util.spec_from_file_location("convert_texture", MODULE_PATH)
converter = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(converter)


class TextureConverterTests(unittest.TestCase):
    def test_rgba5551_conversion_and_power_of_two_padding(self):
        image = Image.new("RGBA", (3, 2), (255, 0, 0, 255))
        payload = converter.convert_image(image)
        header = converter.HEADER.unpack_from(payload)

        self.assertEqual(header[0], converter.MAGIC)
        self.assertEqual(header[1], 1)
        self.assertEqual((header[2], header[3]), (8, 8))
        self.assertEqual((header[4], header[5]), (3, 2))
        self.assertEqual(header[8], converter.FORMAT_RGBA5551)
        self.assertEqual(header[9], 8 * 8 * 2)

        first_pixel = struct.unpack_from("<H", payload, converter.HEADER.size)[0]
        self.assertEqual(first_pixel, 0x801F)

    def test_transparent_padding(self):
        image = Image.new("RGBA", (2, 2), (0, 255, 0, 255))
        payload = converter.convert_image(image)
        pixels = payload[converter.HEADER.size:]
        padded_pixel = struct.unpack_from("<H", pixels, (7 * 8 + 7) * 2)[0]
        self.assertEqual(padded_pixel, 0)


if __name__ == "__main__":
    unittest.main()
