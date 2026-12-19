# Rapid Raytracer

Build with a C++17 compiler, Make, and the zlib development headers and library
(`zlib1g-dev` on Debian or Ubuntu). For a 1080p preview with 16 render threads
and 8 samples per pixel, run

```sh
make
./raytracer --verbose 1920 1080 16 8
```

The arguments are `WIDTH HEIGHT THREADS [SAMPLES_PER_PIXEL]`, all positive
integers. Omitting the sample count uses 500. With no arguments the renderer
uses the original 1200×675 resolution, one thread, and 500 samples per pixel.
The maximum ray depth remains 50.

By default the renderer writes an 8-bit RGB PNG named `image.png` in the current
working directory, overwriting any existing file of that name. Use `-name preview`
or `-name preview.png` to write `preview.png`. An explicit `.ppm` extension
selects P3 PPM file output.

Use `-l` or `--legacy` to stream P3 PPM to stdout. This mode ignores
`-name` and leaves file creation to the shell.

```sh
./raytracer -name preview 1920 1080 16 8
./raytracer -name preview.ppm 1920 1080 16 8
./raytracer --legacy 1920 1080 16 8 > redirected.ppm
```

Use `-v` or `--verbose` to report completed pixels and cumulative throughput.
Progress goes to stdout in file mode and stderr in legacy mode.
By default the renderer is quiet. At the end of each batch it
checks whether another 5% milestone has passed or a second has elapsed since
the last report. The final report shows 100% when rendering finishes.
GRays/s measures billions of rays per second across all workers, including
camera rays and scattered rays that test the scene. It excludes scene setup
and any output work remaining after the final batch finishes rendering.

The calling thread participates in rendering. Workers claim rows dynamically
and split short images into smaller batches. Each pixel seeds its own random
sequence, so changing the thread count leaves the image byte-identical for the
same executable and settings. Scene setup reproduces the original x86-64
scene with fixed-width arithmetic. Explicit sampling order keeps compiler
argument evaluation order from changing the scene or the ray paths.

Workers convert samples to the same RGB values for both formats. The calling
thread writes completed batches in pixel order while the other threads keep
rendering. The default build uses zlib's fastest PNG compression setting.
No intermediate PPM file or extra worker is needed.

## Bare-metal Linux build

Use this build for a minimal Linux installation or to move the executable
between machines with compatible CPUs. It runs as a Linux userspace program
and requires a running kernel with thread support.

```sh
make bare-metal
./raytracer-bare-metal -v 1920 1080 16 8
```

`make BARE_METAL=1` selects the same build. It leaves the native `raytracer`
executable untouched. Copy just `raytracer-bare-metal` to the target machine.

- Build with a Linux C++11 toolchain that provides static C and C++ runtimes
  and POSIX threads. The binary is statically linked by default. Neither
  building nor running it requires zlib, Python, or Pillow.
- The CLI, threading, and output formats are the same. PNG files use
  uncompressed DEFLATE blocks to avoid a zlib dependency. A 1080p PNG takes
  about 6.2 MB. The RGB values retain the same 8-bit precision.

If your toolchain only provides shared runtimes, use
`make -B bare-metal BARE_LDFLAGS=`. That executable requires the matching
shared libraries on the target.

## Verification

With Python 3 and Pillow installed, run `make test` for CLI validation, PNG
decoding, and pixel comparisons across formats and thread counts.
Run `make BARE_METAL=1 test` to exercise the portable executable on a
compatible host. The same switch works with `make BARE_METAL=1 benchmark`.

Run `make benchmark` for 1080p timings with
1, 2, 4, 8, and 16 threads. It measures three whole-process runs per count
at two samples per pixel, with legacy output redirected to the null device. This
includes scene setup, thread creation, ray tracing, and PPM formatting.
Speedup is the median one-thread time divided by the median time at each
thread count. Efficiency is speedup divided by thread count.

### Output format comparison

At 1920×1080 with 16 threads and verbose reporting, these median wall times
include writing the image to disk. The baseline was the previous PPM-only
executable. Run order rotated across trials to reduce the effect of host load.

| Samples per pixel | Runs per format | Previous PPM | PNG | Legacy PPM |
| ---: | ---: | ---: | ---: | ---: |
| 2 | 9 | 0.959 s | 0.858 s | 0.900 s |
| 8 | 3 | 3.907 s | 3.772 s | 4.163 s |

At eight samples per pixel the PNG was 3.65 MB and the PPM was 23.14 MB.
Decoded RGB values matched exactly. Timings varied between runs, so the
small differences in wall time may reflect machine load.

### Thread scaling

On the development machine (32 physical Intel cores, GCC 15.2, default
Makefile flags), `make benchmark` measured these medians before verbose
reporting was added. The renderer leaves thread placement to the OS.

| Threads | Time (s) | Speedup |
| ------: | -------: | ------: |
| 1 | 13.756 | 1.00× |
| 2 | 7.401 | 1.86× |
| 4 | 3.682 | 3.74× |
| 8 | 2.143 | 6.42× |
| 16 | 0.961 | 14.31× |

In a separate 1080p check with `--verbose`, eight samples per pixel, and
output saved to files, one thread took 58.899 s and 16 took 3.661 s
(0.012122 GRays/s). All five thread counts produced identical files.
These were single runs. Host load and CPU clock speeds vary enough to
explain the small difference from perfect 16× scaling.
