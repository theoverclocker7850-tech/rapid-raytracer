"""Measure end-to-end rendering time including PPM formatting."""

import os
import shlex
from statistics import median
import subprocess
from time import perf_counter

executable = os.environ.get("RAYTRACER", "./raytracer")
runner = shlex.split(os.environ.get("RUNNER", ""))
scene = os.environ.get("SCENE", "default")
threads = [1, 2, 4, 8, 16]
times = {n: [] for n in threads}
print(f"{scene}, 1920x1080, 2 samples per pixel, 3 runs per thread count", flush=True)
for trial in range(3):
    for n in threads if trial % 2 == 0 else reversed(threads):
        start = perf_counter()
        subprocess.run(
            [*runner, executable, "--scene", scene, "--legacy", "1920", "1080", str(n), "2"],
            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, check=True,
        )
        times[n].append(perf_counter() - start)
        print(f"{n:2} threads  {times[n][-1]:7.3f} s", flush=True)

print("Threads   Median   Speedup   Efficiency")
baseline = median(times[1])
for n in threads:
    seconds = median(times[n])
    speedup = baseline / seconds
    print(f"{n:7} {seconds:7.3f}s {speedup:8.2f}x {speedup / n:11.1%}")
