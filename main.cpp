#include "rtweekend.h"

#include "camera.h"
#include "hittable.h"
#include "hittable_list.h"
#include "image_writer.h"
#include "material.h"
#include "sphere.h"

#include <array>
#include <fstream>
#include <limits>
#include <random>
#include <string>

namespace {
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

// Reproduce the original glibc rand() scene even when the target uses another libc.
class scene_rng {
  public:
    scene_rng() {
        std::minstd_rand0 seed(1);
        state[0] = 1;
        for (std::size_t i = 1; i < state.size(); ++i)
            state[i] = seed();
        // Discard ten passes through the state before placing spheres.
        for (std::size_t i = 0; i < 10 * state.size(); ++i)
            next();
    }

    double next() {
        // Add the values 31 and 3 draws back, wrapping at 32 bits.
        const auto previous = (index + state.size() - 3) % state.size();
        state[index] += state[previous];
        const auto value = state[index] >> 1;
        index = (index + 1) % state.size();
        return value * (1.0 / (1ULL << 31));
    }

    color albedo(double min = 0) {
        auto component = [&] { return min + (1 - min) * next(); };
        // Separate draws preserve the original blue, green, red sampling order.
        const double blue = component();
        const double green = component();
        return color(component(), green, blue);
    }

  private:
    std::array<std::uint32_t, 31> state;
    std::size_t index = 3;
};
}

int main(int argc, char* argv[]) {
    int width = 1200, height = 675, threads = 1, samples = 500;
    bool verbose = false;
    bool legacy = false;
    std::string filename = "image.png";
    const char* usage = "Usage: raytracer [OPTIONS] [WIDTH HEIGHT THREADS [SAMPLES_PER_PIXEL]]\n"
                        "Defaults: 1200 675 1 500\n"
                        "  -name NAME     Save to NAME.png (default image.png), or specify a .ppm file.\n"
                        "  -l, --legacy   Stream a P3 PPM image to stdout instead of saving PNG.\n"
                        "  -v, --verbose  Report progress and GRays/s on stdout (stderr in legacy mode).\n";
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

    hittable_list world;

    auto ground_material = make_shared<lambertian>(color(0.5, 0.5, 0.5));
    world.add(make_shared<sphere>(point3(0,-1000,0), 1000, ground_material));

    scene_rng scene;
    for (int a = -11; a < 11; a++) {
        for (int b = -11; b < 11; b++) {
            const auto choose_mat = scene.next();
            const double z = b + 0.9 * scene.next();
            const point3 center(a + 0.9 * scene.next(), 0.2, z);

            // Keep the small spheres clear of the large metal sphere.
            if ((center - point3(4, 0.2, 0)).length() > 0.9) {
                shared_ptr<material> sphere_material;

                if (choose_mat < 0.8) {
                    const auto tint = scene.albedo();
                    sphere_material = make_shared<lambertian>(tint * scene.albedo());
                } else if (choose_mat < 0.95) {
                    const auto albedo = scene.albedo(0.5);
                    sphere_material = make_shared<metal>(albedo, 0.5 * scene.next());
                } else {
                    sphere_material = make_shared<dielectric>(1.5);
                }
                world.add(make_shared<sphere>(center, 0.2, sphere_material));
            }
        }
    }

    auto material1 = make_shared<dielectric>(1.5);
    world.add(make_shared<sphere>(point3(0, 1, 0), 1.0, material1));

    auto material2 = make_shared<lambertian>(color(0.4, 0.2, 0.1));
    world.add(make_shared<sphere>(point3(-4, 1, 0), 1.0, material2));

    auto material3 = make_shared<metal>(color(0.7, 0.6, 0.5), 0.0);
    world.add(make_shared<sphere>(point3(4, 1, 0), 1.0, material3));

    camera cam;

    cam.image_width       = width;
    cam.image_height      = height;
    cam.samples_per_pixel = samples;
    cam.max_depth         = 50;

    cam.vfov     = 20;
    cam.lookfrom = point3(13,2,3);
    cam.lookat   = point3(0,0,0);
    cam.vup      = vec3(0,1,0);

    cam.defocus_angle = 0.6;
    cam.focus_dist    = 10.0;

    std::ofstream file;
    if (!legacy) {
        file.open(filename, std::ios::binary);
        if (!file) {
            std::cerr << "Cannot open " << filename << " for writing.\n";
            return 1;
        }
    }
    std::ostream& image = legacy ? std::cout : file;
    std::ostream& progress = legacy ? std::cerr : std::cout;
    try {
        if (legacy || has_extension(filename, ".ppm")) {
            ppm_writer ppm(image, width, height);
            cam.render(world, threads, ppm, verbose ? &progress : nullptr);
        } else {
            png_writer png(image, width, height);
            cam.render(world, threads, png, verbose ? &progress : nullptr);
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
}
