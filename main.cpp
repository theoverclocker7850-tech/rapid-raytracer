#include "image_writer.h"
#include "scenes/catalog.h"

#include <chrono>
#include <fstream>
#include <iomanip>
#include <limits>
#include <string>
#include <sys/resource.h>

namespace {
void report_times(std::ostream& log, std::chrono::steady_clock::time_point start) {
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    // RUSAGE_SELF includes user CPU time from all threads, even after they exit.
    rusage usage{};
    const bool have_usage = getrusage(RUSAGE_SELF, &usage) == 0;
    log << std::fixed << std::setprecision(6) << "real  " << elapsed.count() << " s\n";
    if (have_usage)
        log << "user  " << usage.ru_utime.tv_sec + usage.ru_utime.tv_usec * 1e-6 << " s\n";
    else
        log << "user  unavailable\n";
}

bool positive_int(const std::string& arg, int& value) {
    int n = 0;
    for (char c : arg) {
        if (c < '0' || c > '9')
            return false;
        int digit = c - '0';
        if (n > (std::numeric_limits<int>::max() - digit) / 10)
            return false;
        n = n * 10 + digit;
    }
    value = n;
    return n > 0;
}

bool has_extension(const std::string& name, const std::string& extension) {
    return name.size() >= extension.size() && name.substr(name.size() - extension.size()) == extension;
}
}

int main(int argc, char* argv[]) {
    const auto start = std::chrono::steady_clock::now();
    int width = 1200, height = 675, threads = 1, samples = 500;
    bool verbose = false;
    bool legacy = false;
    std::string scene = "default";
    std::string filename = "image.png";
    const char* usage = "Usage: raytracer [OPTIONS] [WIDTH HEIGHT THREADS [SAMPLES_PER_PIXEL]]\n"
                        "Defaults: 1200 675 1 500\n"
                        "  -s, --scene NAME  Select default (spheres), chips (Telum II and Spyre), or rack (z17).\n"
                        "  -name NAME        Save to NAME.png (default image.png), or specify a .ppm file.\n"
                        "  -l, --legacy      Stream a P3 PPM image to stdout instead of saving PNG.\n"
                        "  -v, --verbose     Report progress, GRays/s, and total real and user CPU time\n"
                        "                    on stdout (stderr in legacy mode).\n";
    int* values[] = {&width, &height, &threads, &samples};
    int count = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help") {
            std::cout << usage;
            return 0;
        }
        if (arg == "-v" || arg == "--verbose") {
            verbose = true;
            continue;
        }
        if (arg == "-l" || arg == "--legacy") {
            legacy = true;
            continue;
        }
        if (arg == "--scene" || arg == "-s") {
            if (++i == argc) {
                std::cerr << "Expected a scene name.\n" << usage;
                return 1;
            }
            scene = argv[i];
            continue;
        }
        if (arg.compare(0, 8, "--scene=") == 0) {
            scene = arg.substr(8);
            continue;
        }
        if (arg == "-name") {
            if (++i == argc || !argv[i][0] || argv[i][0] == '-') {
                std::cerr << "Expected a name after -name.\n" << usage;
                return 1;
            }
            filename = argv[i];
            if (!has_extension(filename, ".png") && !has_extension(filename, ".ppm"))
                filename += ".png";
            continue;
        }
        if (count == 4 || !positive_int(arg, *values[count])) {
            std::cerr << "Expected positive integers.\n" << usage;
            return 1;
        }
        ++count;
    }
    if (count != 0 && count != 3 && count != 4) {
        std::cerr << usage;
        return 1;
    }

    camera cam;
    cam.image_width = width;
    cam.image_height = height;
    cam.samples_per_pixel = samples;
    std::ostream& progress = legacy ? std::cerr : std::cout;

    try {
        auto world = make_scene(scene, cam);
        if (!world) {
            std::cerr << "Unknown scene '" << scene << "'.\n" << usage;
            return 1;
        }

        std::ofstream file;
        if (!legacy) {
            file.open(filename, std::ios::binary);
            if (!file) {
                std::cerr << "Cannot open " << filename << " for writing.\n";
                return 1;
            }
        }
        std::ostream& image = legacy ? std::cout : file;
        if (legacy || has_extension(filename, ".ppm")) {
            ppm_writer ppm(image, width, height);
            cam.render(*world, threads, ppm, verbose ? &progress : nullptr);
        } else {
            png_writer png(image, width, height);
            cam.render(*world, threads, png, verbose ? &progress : nullptr);
        }
        if (!legacy)
            file.close();
        if (!image) {
            std::cerr << "Failed to write " << (legacy ? "stdout" : filename) << ".\n";
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Render failed: " << e.what() << '\n';
        return 1;
    }
    if (verbose)
        report_times(progress, start);
}
