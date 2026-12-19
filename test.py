"""Exercise the same renderer through a native process or an emulator."""

from hashlib import sha256
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

from PIL import Image

EXECUTABLE = Path(os.environ.get("RAYTRACER", Path(__file__).with_name("raytracer"))).resolve()
RUNNER = shlex.split(os.environ.get("RUNNER", ""))


class RendererTests(unittest.TestCase):
    def setUp(self):
        workspace = tempfile.TemporaryDirectory()
        self.addCleanup(workspace.cleanup)
        self.cwd = Path(workspace.name)

    def render(self, *args):
        return subprocess.run([*RUNNER, EXECUTABLE, *map(str, args)], cwd=self.cwd, capture_output=True)

    def test_reference_render(self):
        # The original x86-64 render fixes the scene and random sample order.
        result = self.render("--legacy", 96, 54, 4, 2)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(sha256(result.stdout).hexdigest(),
                         "6a502c1eb7ad5b0dfe58e3d5225e40d1724dc00bb7cdad2d2c0c062d5602522d")

        selected = self.render("--scene=default", "--legacy", 96, 54, 4, 2)
        self.assertEqual(selected.returncode, 0, selected.stderr)
        self.assertEqual(selected.stdout, result.stdout)

    def test_studio_scenes(self):
        for scene in ("chips", "rack"):
            with self.subTest(scene=scene):
                reference = self.render("--scene", scene, "-l", 128, 72, 1, 4)
                self.assertEqual(reference.returncode, 0, reference.stderr)
                result = self.render(128, 72, 16, 4, "-s", scene, "-name", scene, "-v")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertFalse(result.stderr)
                self.assertIn(b"100% complete", result.stdout)
                self.assert_png_matches(scene + ".png", reference.stdout)
                # Check the gold contact fields and blue door insets independently of the encoder.
                with Image.open(self.cwd / (scene + ".png")) as image:
                    rgb = zip(*(band.tobytes() for band in image.split()))
                if scene == "chips":
                    self.assertGreater(sum(r > 145 and r > b+25 for r, _, b in rgb), 1000)
                else:
                    self.assertGreater(sum(b > 100 and b > r+45 for r, _, b in rgb), 12)

    def assert_png_matches(self, filename, ppm):
        header, width, height, limit, *components = ppm.split()
        self.assertEqual((header, limit), (b"P3", b"255"))
        with Image.open(self.cwd / filename) as image:
            self.assertEqual(image.format, "PNG")
            image.verify()
        with Image.open(self.cwd / filename) as image:
            self.assertEqual(image.size, (int(width), int(height)))
            self.assertEqual(image.mode, "RGB")
            self.assertEqual(image.tobytes(), bytes(map(int, components)))

    def test_output(self):
        for width, height in [(1, 1), (2053, 1), (73, 47), (9, 517)]:
            reference = None
            for threads in (1, 3, 16):
                with self.subTest(width=width, height=height, threads=threads):
                    result = self.render(width, height, threads, 2, "--legacy")
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertFalse(result.stderr)
                    if reference is None:
                        reference = result.stdout
                        header, w, h, limit, *values = reference.split()
                        self.assertEqual((header, int(w), int(h), limit), (b"P3", width, height, b"255"))
                        self.assertEqual(len(values), 3 * width * height)
                        self.assertTrue(all(0 <= int(v) <= 255 for v in values))
                    else:
                        self.assertEqual(result.stdout, reference)

    def test_file_output(self):
        args = (73, 47, 4, 2)
        reference = self.render("-l", *args)
        self.assertEqual(reference.returncode, 0, reference.stderr)
        self.assertFalse(list(self.cwd.iterdir()))
        for flags, filename in [((), "image.png"), (("-name", "my scene"), "my scene.png"),
                                (("-name", "sky.png"), "sky.png"), (("-name", "sky.ppm"), "sky.ppm")]:
            with self.subTest(flags=flags):
                result = self.render(*args, *flags)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertFalse(result.stderr)
                self.assertFalse(result.stdout)
                if filename.endswith(".png"):
                    self.assert_png_matches(filename, reference.stdout)
                else:
                    self.assertEqual((self.cwd / filename).read_bytes(), reference.stdout)

    def test_png_across_batches(self):
        # The filtered scanlines include exact 65,535-byte blocks and one-byte spills.
        for width, height in [(1, 1), (2053, 1), (1, 513), (28, 771), (21845, 1), (400, 300)]:
            with self.subTest(width=width, height=height):
                reference = self.render(width, height, 8, 1, "-l")
                self.assertEqual(reference.returncode, 0, reference.stderr)
                result = self.render(width, height, 16, 1)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assert_png_matches("image.png", reference.stdout)
                self.assertFalse((self.cwd / "image.ppm").exists())

    def test_verbose(self):
        args = (73, 47, 4, 2)
        quiet = self.render(*args, "-l")
        for flags in [("-v", "-l"), ("--legacy", "--verbose"), ("-v",), ("--verbose",),
                      ("-v", "-name", "sky.ppm")]:
            with self.subTest(flags=flags):
                result = self.render(*flags, *args)
                self.assertEqual(result.returncode, 0, result.stderr)
                if "-l" in flags or "--legacy" in flags:
                    self.assertEqual(result.stdout, quiet.stdout)
                    self.assertFalse(list(self.cwd.iterdir()))
                    log = result.stderr
                else:
                    if "sky.ppm" in flags:
                        self.assertEqual((self.cwd / "sky.ppm").read_bytes(), quiet.stdout)
                    else:
                        self.assert_png_matches("image.png", quiet.stdout)
                    self.assertFalse(result.stderr)
                    log = result.stdout
                *progress, real, user = log.splitlines()
                self.assertRegex(real, rb"^real +[0-9]+\.[0-9]{6} s$")
                self.assertRegex(user, rb"^user +[0-9]+\.[0-9]{6} s$")
                self.assertGreater(float(real.split()[1]), 0)
                percentages = []
                for line in progress:
                    self.assertRegex(line, rb"^ *[0-9]+% complete +[0-9]+\.[0-9]+ GRays/s$")
                    percent, _, rate, _ = line.split()
                    percentages.append(int(percent[:-1]))
                    self.assertGreater(float(rate), 0)
                self.assertEqual(percentages, sorted(percentages))
                self.assertGreater(len(percentages), 1)
                self.assertEqual(percentages[-1], 100)

    def test_default_samples(self):
        result = self.render(5, 3, 2)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assert_png_matches("image.png", self.render("-l", 5, 3, 1, 500).stdout)

    def test_output_error(self):
        (self.cwd / "image.png").mkdir()
        result = self.render(1, 1, 1, 1)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"image.png", result.stderr)

    def test_invalid_arguments(self):
        for args in [("--scene",), ("-s", "unknown"), ("--scene=",), ("-name",), ("-name", ""), ("-name", "-v"),
                     (1,), (1, 1), (0, 1, 1), (1, -1, 1), (1, 1, 0),
                     (1, 1, "2x"), (1, 1, 1, 0), (1, 1, 1, 1, 1), (2**32, 1, 1)]:
            with self.subTest(args=args):
                result = self.render(*args)
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse(result.stdout)
                self.assertIn(b"Usage", result.stderr)


if __name__ == "__main__":
    unittest.main()
