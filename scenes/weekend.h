#ifndef SCENES_WEEKEND_H
#define SCENES_WEEKEND_H

#include "../bvh.h"
#include "../camera.h"
#include "../material.h"
#include "../sphere.h"

#include <array>
#include <random>

namespace weekend {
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

inline std::vector<sphere> spheres() {
    std::vector<sphere> world;

    auto ground_material = make_shared<lambertian>(color(0.5, 0.5, 0.5));
    world.emplace_back(point3(0,-1000,0), 1000, ground_material);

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
                world.emplace_back(center, 0.2, sphere_material);
            }
        }
    }

    auto material1 = make_shared<dielectric>(1.5);
    world.emplace_back(point3(0, 1, 0), 1.0, material1);

    auto material2 = make_shared<lambertian>(color(0.4, 0.2, 0.1));
    world.emplace_back(point3(-4, 1, 0), 1.0, material2);

    auto material3 = make_shared<metal>(color(0.7, 0.6, 0.5), 0.0);
    world.emplace_back(point3(4, 1, 0), 1.0, material3);

    return world;
}

class scene final : public integrator {
  public:
    explicit scene(camera& cam) : world(spheres()) {
        cam.vfov     = 20;
        cam.lookfrom = point3(13,2,3);
        cam.lookat   = point3(0,0,0);
        cam.vup      = vec3(0,1,0);

        cam.defocus_angle = 0.6;
        cam.focus_dist    = 10.0;
    }

    color radiance(const ray& r, const sample_stream&, std::uint64_t& rays) const override {
        return ray_color(r, 50, rays);
    }

  private:
    bvh<sphere> world;

    color ray_color(const ray& r, int depth, std::uint64_t& rays) const {
        if (depth <= 0)
            return color(0,0,0);
        ++rays;  // Count only rays that test the scene.
        hit_record rec;

        // Skip intersections at the surface that launched the ray.
        if (world.hit(r, interval(0.001, infinity), rec)) {
            ray scattered;
            color attenuation;
            if (rec.mat->scatter(r, rec, attenuation, scattered))
                return attenuation * ray_color(scattered, depth-1, rays);
            return color(0,0,0);
        }

        vec3 unit_direction = unit_vector(r.direction());
        auto a = 0.5*(unit_direction.y() + 1.0);
        return (1.0-a)*color(1.0, 1.0, 1.0) + a*color(0.5, 0.7, 1.0);
    }
};
}

#endif
