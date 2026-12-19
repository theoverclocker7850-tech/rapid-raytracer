"""Check the CLI, PPM layout, and rendering across worker counts."""

import subprocess
import unittest


def run_renderer(*args):
    return subprocess.run(["./raytracer", *map(str, args)], capture_output=True)


class RendererTests(unittest.TestCase):
    def test_output(self):
        for width, height in [(1, 1), (2053, 1), (73, 47), (9, 517)]:
            reference = None
            for threads in (1, 3, 16):
                with self.subTest(width=width, height=height, threads=threads):
                    result = run_renderer(width, height, threads, 2)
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

    def test_verbose(self):
        quiet = run_renderer(73, 47, 4, 2)
        for args in [("-v", 73, 47, 4, 2), (73, 47, 4, 2, "--verbose")]:
            with self.subTest(args=args):
                result = run_renderer(*args)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stdout, quiet.stdout)
                percentages = []
                for line in result.stderr.splitlines():
                    self.assertRegex(line, rb"^ *[0-9]+% complete +[0-9]+\.[0-9]+ GRays/s$")
                    percent, _, rate, _ = line.split()
                    percentages.append(int(percent[:-1]))
                    self.assertGreater(float(rate), 0)
                self.assertEqual(percentages, sorted(percentages))
                self.assertGreater(len(percentages), 1)
                self.assertEqual(percentages[-1], 100)

    def test_default_samples(self):
        result = run_renderer(5, 3, 2)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, run_renderer(5, 3, 1, 500).stdout)

    def test_invalid_arguments(self):
        for args in [(1,), (1, 1), (0, 1, 1), (1, -1, 1), (1, 1, 0),
                     (1, 1, "2x"), (1, 1, 1, 0), (1, 1, 1, 1, 1), (2**32, 1, 1)]:
            with self.subTest(args=args):
                result = run_renderer(*args)
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse(result.stdout)
                self.assertIn(b"Usage", result.stderr)


if __name__ == "__main__":
    unittest.main()
