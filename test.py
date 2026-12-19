"""Check the CLI, PPM layout, and rendering across worker counts."""

from pathlib import Path
import subprocess
import tempfile
import unittest


class RendererTests(unittest.TestCase):
    def setUp(self):
        workspace = tempfile.TemporaryDirectory()
        self.addCleanup(workspace.cleanup)
        self.cwd = Path(workspace.name)

    def render(self, *args):
        executable = Path(__file__).resolve().with_name("raytracer")
        return subprocess.run([executable, *map(str, args)], cwd=self.cwd, capture_output=True)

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
        for flags, filename in [((), "image.ppm"), (("-name", "my scene"), "my scene.ppm"),
                                (("-name", "sky.ppm"), "sky.ppm")]:
            with self.subTest(flags=flags):
                result = self.render(*args, *flags)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertFalse(result.stderr)
                self.assertFalse(result.stdout)
                self.assertEqual((self.cwd / filename).read_bytes(), reference.stdout)

    def test_verbose(self):
        args = (73, 47, 4, 2)
        quiet = self.render(*args, "-l")
        for flags in [("-v", "-l"), ("--legacy", "--verbose"), ("-v",), ("--verbose",)]:
            with self.subTest(flags=flags):
                result = self.render(*flags, *args)
                self.assertEqual(result.returncode, 0, result.stderr)
                if "-l" in flags or "--legacy" in flags:
                    self.assertEqual(result.stdout, quiet.stdout)
                    self.assertFalse(list(self.cwd.iterdir()))
                    log = result.stderr
                else:
                    self.assertEqual((self.cwd / "image.ppm").read_bytes(), quiet.stdout)
                    self.assertFalse(result.stderr)
                    log = result.stdout
                percentages = []
                for line in log.splitlines():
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
        self.assertEqual((self.cwd / "image.ppm").read_bytes(), self.render("-l", 5, 3, 1, 500).stdout)

    def test_output_error(self):
        (self.cwd / "image.ppm").mkdir()
        result = self.render(1, 1, 1, 1)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"image.ppm", result.stderr)

    def test_invalid_arguments(self):
        for args in [("-name",), ("-name", ""), ("-name", "-v"),
                     (1,), (1, 1), (0, 1, 1), (1, -1, 1), (1, 1, 0),
                     (1, 1, "2x"), (1, 1, 1, 0), (1, 1, 1, 1, 1), (2**32, 1, 1)]:
            with self.subTest(args=args):
                result = self.render(*args)
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse(result.stdout)
                self.assertIn(b"Usage", result.stderr)


if __name__ == "__main__":
    unittest.main()
