#include "rtweekend.h"

#include "camera.h"
#include "hittable.h"
#include "hittable_list.h"
#include "image_writer.h"
#include "material.h"
#include "sphere.h"

#include <charconv>
#include <fstream>
#include <string>
#include <string_view>

namespace {
bool positive_int(std::string_view arg, int& value) {
    const auto end = arg.data() + arg.size();
    const auto result = std::from_chars(arg.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end && value > 0;
}

bool has_extension(std::string_view name, std::string_view extension) {
    return name.size() >= extension.size() && name.substr(name.size() - extension.size()) == extension;
}

// Keep the original scene's random sequence separate from path sampling.
double scene_random() {
    return std::rand() / (RAND_MAX + 1.0);
}

color scene_color(double min = 0) {
    auto component = [min] { return min + (1 - min) * scene_random(); };
    return color(component(), component(), component());
}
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
        std::string_view arg = argv[i];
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

    for (int a = -11; a < 11; a++) {
        for (int b = -11; b < 11; b++) {
            auto choose_mat = scene_random();
            point3 center(a + 0.9*scene_random(), 0.2, b + 0.9*scene_random());

            if ((center - point3(4, 0.2, 0)).length() > 0.9) {
                shared_ptr<material> sphere_material;

                if (choose_mat < 0.8) {
                    // diffuse
                    auto albedo = scene_color() * scene_color();
                    sphere_material = make_shared<lambertian>(albedo);
                    world.add(make_shared<sphere>(center, 0.2, sphere_material));
                } else if (choose_mat < 0.95) {
                    // metal
                    auto albedo = scene_color(0.5);
                    auto fuzz = 0.5 * scene_random();
                    sphere_material = make_shared<metal>(albedo, fuzz);
                    world.add(make_shared<sphere>(center, 0.2, sphere_material));
                } else {
                    // glass
                    sphere_material = make_shared<dielectric>(1.5);
                    world.add(make_shared<sphere>(center, 0.2, sphere_material));
                }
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
