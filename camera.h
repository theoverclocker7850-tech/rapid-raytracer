#ifndef CAMERA_H
#define CAMERA_H

#include "hittable.h"
#include "material.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <future>
#include <iomanip>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class camera {
  public:
    int    image_width       = 100;
    int    image_height      = 100;
    int    samples_per_pixel = 10;
    int    max_depth         = 10;

    double vfov = 90;  // Vertical field of view in degrees.
    point3 lookfrom = point3(0,0,0);
    point3 lookat   = point3(0,0,-1);
    vec3   vup      = vec3(0,1,0);

    double defocus_angle = 0;  // Aperture angle in degrees. Zero selects a pinhole.
    double focus_dist = 10;    // Distance to the focal plane.

    template<class Writer>
    void render(const hittable& world, int threads, Writer& image, std::ostream* log) {
        initialize();

        if (std::size_t(image_width) > std::numeric_limits<std::size_t>::max() / image_height)
            throw std::length_error("Image too large for this platform");
        const std::size_t pixels = std::size_t(image_width) * image_height;
        // Aim for at least 32 batches per worker, each at most one row long.
        const auto batch_size = std::min<std::size_t>(image_width,
            std::max<std::size_t>(1, pixels / threads / 32));
        struct batch {
            std::string data;
            std::atomic<bool> ready{false};
        };
        std::vector<batch> batches(1 + (pixels - 1) / batch_size);
        std::atomic<std::size_t> next_batch{0};
        render_progress progress;

        // The caller drains the contiguous prefix of ready batches in pixel order.
        std::size_t next_write = 0;
        auto write_ready = [&] {
            while (next_write < batches.size() && batches[next_write].ready.load(std::memory_order_acquire)) {
                image.write(std::move(batches[next_write].data));
                ++next_write;
            }
        };
        auto worker = [&](bool writer) {
            while (true) {
                // The counter assigns ownership. Release/acquire publishes the pixel data.
                auto index = next_batch.fetch_add(1, std::memory_order_relaxed);
                if (index >= batches.size())
                    return;

                auto begin = index * batch_size;
                auto end = begin + std::min(batch_size, pixels - begin);
                std::uint64_t rays = 0;
                batches[index].data = render_batch<Writer>(world, begin, end, rays);
                batches[index].ready.store(true, std::memory_order_release);
                if (log)
                    progress.update(*log, end - begin, pixels, rays);
                if (writer)
                    write_ready();
            }
        };

        // Reserve one worker slot for the caller.
        std::vector<std::future<void>> workers;
        auto worker_count = std::min<std::size_t>(threads, batches.size());
        for (std::size_t i = 1; i < worker_count; ++i)
            workers.push_back(std::async(std::launch::async, worker, false));
        worker(true);
        for (auto& task : workers)
            task.get();

        write_ready();
        image.finish();
    }

  private:
    double pixel_samples_scale;
    point3 center;
    point3 pixel00_loc;  // Center of the upper-left pixel on the focal plane.
    vec3   pixel_delta_u, pixel_delta_v;
    vec3   defocus_disk_u, defocus_disk_v;

    // Aggregate completed batches so each ray only updates a local counter.
    struct render_progress {
        using clock = std::chrono::steady_clock;
        std::mutex mutex;
        clock::time_point start = clock::now();
        clock::time_point last_report = start;
        std::size_t completed = 0;
        std::uint64_t rays = 0;
        int next_percent = 5;

        void update(std::ostream& log, std::size_t count, std::size_t total, std::uint64_t batch_rays) {
            std::lock_guard<std::mutex> lock(mutex);
            completed += count;
            rays += batch_rays;
            const auto now = clock::now();
            const int percent = int(100.0 * completed / total);
            if (percent < next_percent && now - last_report < std::chrono::seconds(1))
                return;

            const double seconds = std::chrono::duration<double>(now - start).count();
            const double rate = seconds > 0 ? rays / seconds / 1e9 : 0;
            log << std::setw(3) << percent << "% complete  " << std::fixed
                << std::setprecision(6) << rate << " GRays/s\n" << std::flush;
            last_report = now;
            next_percent = (percent / 5 + 1) * 5;
        }
    };

    template<class Writer>
    std::string render_batch(const hittable& world, std::size_t begin, std::size_t end,
                             std::uint64_t& rays) const {
        std::string output;
        output.reserve((end - begin) * Writer::bytes_per_pixel + 1);
        for (auto pixel = begin; pixel < end; ++pixel) {
            int i = pixel % image_width;
            int j = pixel / image_width;
            random_state() = pixel;
            color pixel_color(0,0,0);
            for (int sample = 0; sample < samples_per_pixel; ++sample) {
                ray r = get_ray(i, j);
                pixel_color += ray_color(r, max_depth, world, rays);
            }
            Writer::append(output, i, to_rgb8(pixel_samples_scale * pixel_color));
        }
        return output;
    }

    void initialize() {
        pixel_samples_scale = 1.0 / samples_per_pixel;

        center = lookfrom;
        auto theta = degrees_to_radians(vfov);
        auto h = std::tan(theta/2);
        auto viewport_height = 2 * h * focus_dist;
        auto viewport_width = viewport_height * (double(image_width)/image_height);

        // The camera's v axis points up, while image rows increase downward.
        const vec3 w = unit_vector(lookfrom - lookat);
        const vec3 u = unit_vector(cross(vup, w));
        const vec3 v = cross(w, u);
        vec3 viewport_u = viewport_width * u;
        vec3 viewport_v = viewport_height * -v;

        pixel_delta_u = viewport_u / image_width;
        pixel_delta_v = viewport_v / image_height;

        auto viewport_upper_left = center - (focus_dist * w) - viewport_u/2 - viewport_v/2;
        pixel00_loc = viewport_upper_left + 0.5 * (pixel_delta_u + pixel_delta_v);

        auto defocus_radius = focus_dist * std::tan(degrees_to_radians(defocus_angle / 2));
        defocus_disk_u = u * defocus_radius;
        defocus_disk_v = v * defocus_radius;
    }

    ray get_ray(int i, int j) const {
        // Jitter the focal point within the pixel and the origin within the aperture.
        auto offset = vec3::random_xy(-0.5, 0.5);
        auto pixel_sample = pixel00_loc
                          + ((i + offset.x()) * pixel_delta_u)
                          + ((j + offset.y()) * pixel_delta_v);

        auto ray_origin = (defocus_angle <= 0) ? center : defocus_disk_sample();
        auto ray_direction = pixel_sample - ray_origin;

        return ray(ray_origin, ray_direction);
    }

    point3 defocus_disk_sample() const {
        auto p = random_in_unit_disk();
        return center + (p[0] * defocus_disk_u) + (p[1] * defocus_disk_v);
    }

    color ray_color(const ray& r, int depth, const hittable& world, std::uint64_t& rays) const {
        if (depth <= 0)
            return color(0,0,0);
        ++rays;  // Count only rays that test the scene.
        hit_record rec;

        // Skip intersections at the surface that launched the ray.
        if (world.hit(r, interval(0.001, infinity), rec)) {
            ray scattered;
            color attenuation;
            if (rec.mat->scatter(r, rec, attenuation, scattered))
                return attenuation * ray_color(scattered, depth-1, world, rays);
            return color(0,0,0);
        }

        vec3 unit_direction = unit_vector(r.direction());
        auto a = 0.5*(unit_direction.y() + 1.0);
        return (1.0-a)*color(1.0, 1.0, 1.0) + a*color(0.5, 0.7, 1.0);
    }

};

#endif
