# Rapid Raytracer

Build with a C++17 compiler and Make. For a 1080p preview with 16 render
threads and 8 samples per pixel, run

```sh
make
./raytracer --verbose 1920 1080 16 8 > preview.ppm
```

The arguments are `WIDTH HEIGHT THREADS [SAMPLES_PER_PIXEL]`, all positive
integers. Omitting the sample count uses 500. With no arguments the renderer
uses the original 1200×675 resolution, one thread, and 500 samples per pixel.
The maximum ray depth remains 50. The P3 PPM image goes to stdout.

Use `-v` or `--verbose` to report completed pixels and cumulative throughput
on stderr. By default the renderer is quiet. At the end of each batch it
checks whether another 5% milestone has passed or a second has elapsed since
the last report. The final report shows 100% when rendering finishes.
GRays/s measures billions of rays per second across all workers, including
camera rays and scattered rays that test the scene. It excludes scene setup
and the final write to stdout.

The calling thread participates in rendering. Workers dynamically claim rows,
or smaller batches for short images. Each pixel seeds its own random sequence,
so changing the thread count leaves the output byte-identical for the same
executable and settings. The scene uses the original random generator during
setup. The sampling noise differs from the original renderer.

Workers format PPM data in parallel. The program buffers the image until all
workers finish and then writes it in pixel order. Allow about 12 bytes per
pixel for the output buffer (roughly 24 MiB at 1080p).

## Verification

With Python 3 installed, run `make test` for CLI validation, PPM checks, and
comparisons across thread counts. Run `make benchmark` for 1080p timings with
1, 2, 4, 8, and 16 threads. It measures three whole-process runs per count
at two samples per pixel, with output redirected to the null device. This
includes scene setup, thread creation, ray tracing, and PPM formatting.
Speedup is the median one-thread time divided by the median time at each
thread count. Efficiency is speedup divided by thread count.

### Example results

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
