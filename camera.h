#ifndef CAMERA_H
#define CAMERA_H

#include "hittable.h"
#include "material.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <future>
#include <iomanip>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

class camera {
  public:
    int    image_width  = 100;  // Rendered image width in pixel count
    int    image_height = 100;  // Rendered image height in pixel count
    int    samples_per_pixel = 10;   // Count of random samples for each pixel
    int    max_depth         = 10;

    double vfov = 90;  // Vertical view angle (field of view)
    point3 lookfrom = point3(0,0,0);   // Point camera is looking from
    point3 lookat   = point3(0,0,-1);  // Point camera is looking at
    vec3   vup      = vec3(0,1,0);     // Camera-relative "up" direction

    double defocus_angle = 0;  // Variation angle of rays through each pixel
    double focus_dist = 10;    // Distance from camera lookfrom point to plane of perfect focus

    template<class Writer>
    void render(const hittable& world, int threads, Writer& image, std::ostream* log) {
        initialize();

        // Claim whole rows dynamically. Split short images into smaller batches
        // so that even a one-row image can keep multiple workers busy.
        const std::size_t pixels = std::size_t(image_width) * image_height;
        const auto batch_size = std::clamp<std::size_t>(pixels / threads / 32, 1, image_width);
        struct batch {
            std::string data;
            std::atomic<bool> ready{false};
        };
        std::vector<batch> batches((pixels + batch_size - 1) / batch_size);
        std::atomic<std::size_t> next_batch{0};
        render_progress progress;

        // Only the caller writes. Drain completed batches in pixel order while
        // the other workers continue tracing, without adding a writer thread.
        std::size_t next_write = 0;
        auto write_ready = [&] {
            while (next_write < batches.size() && batches[next_write].ready.load(std::memory_order_acquire)) {
                image.write(std::move(batches[next_write].data));
                ++next_write;
            }
        };
        auto worker = [&](bool writer) {
            while (true) {
                auto index = next_batch.fetch_add(1, std::memory_order_relaxed);
                if (index >= batches.size())
                    return;

                auto begin = index * batch_size;
                auto end = std::min(begin + batch_size, pixels);
                std::uint64_t rays = 0;
                batches[index].data = render_batch<Writer>(world, begin, end, rays);
                batches[index].ready.store(true, std::memory_order_release);
                if (log)
                    progress.update(*log, end - begin, pixels, rays);
                if (writer)
                    write_ready();
            }
        };

        // The calling thread is one of the requested workers.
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
    double pixel_samples_scale; // Color scale factor for a sum of pixel samples
    point3 center;         // Camera center
    point3 pixel00_loc;    // Location of pixel 0, 0
    vec3   pixel_delta_u;  // Offset to pixel to the right
    vec3   pixel_delta_v;  // Offset to pixel below
    vec3   u, v, w;              // Camera frame basis vectors
    vec3   defocus_disk_u;       // Defocus disk horizontal radius
    vec3   defocus_disk_v;       // Defocus disk vertical radius

    // Workers only share counters after finishing a batch, never per ray.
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
            random_state = pixel;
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


        // Determine viewport dimensions.
        
        auto theta = degrees_to_radians(vfov);
        auto h = std::tan(theta/2);
        auto viewport_height = 2 * h * focus_dist;
        auto viewport_width = viewport_height * (double(image_width)/image_height);

        // Calculate the u,v,w unit basis vectors for the camera coordinate frame.
        w = unit_vector(lookfrom - lookat);
        u = unit_vector(cross(vup, w));
        v = cross(w, u);

        // Calculate the vectors across the horizontal and down the vertical viewport edges.
        vec3 viewport_u = viewport_width * u;    // Vector across viewport horizontal edge
        vec3 viewport_v = viewport_height * -v;  // Vector down viewport vertical edge

        // Calculate the horizontal and vertical delta vectors from pixel to pixel.
        pixel_delta_u = viewport_u / image_width;
        pixel_delta_v = viewport_v / image_height;

        // Calculate the location of the upper left pixel.
        auto viewport_upper_left = center - (focus_dist * w) - viewport_u/2 - viewport_v/2;
        pixel00_loc = viewport_upper_left + 0.5 * (pixel_delta_u + pixel_delta_v);

        // Calculate the camera defocus disk basis vectors.
        auto defocus_radius = focus_dist * std::tan(degrees_to_radians(defocus_angle / 2));
        defocus_disk_u = u * defocus_radius;
        defocus_disk_v = v * defocus_radius;
    }

    ray get_ray(int i, int j) const {
        // Construct a camera ray originating from the defocus disk and directed at a randomly
        // sampled point around the pixel location i, j.


        auto offset = sample_square();
        auto pixel_sample = pixel00_loc
                          + ((i + offset.x()) * pixel_delta_u)
                          + ((j + offset.y()) * pixel_delta_v);

        auto ray_origin = (defocus_angle <= 0) ? center : defocus_disk_sample();
        auto ray_direction = pixel_sample - ray_origin;

        return ray(ray_origin, ray_direction);
    }

    vec3 sample_square() const {
        // Returns the vector to a random point in the [-.5,-.5]-[+.5,+.5] unit square.
        return vec3(random_double() - 0.5, random_double() - 0.5, 0);
    }

    point3 defocus_disk_sample() const {
        // Returns a random point in the camera defocus disk.
        auto p = random_in_unit_disk();
        return center + (p[0] * defocus_disk_u) + (p[1] * defocus_disk_v);
    }

    color ray_color(const ray& r, int depth, const hittable& world, std::uint64_t& rays) const {
        // If we've exceeded the ray bounce limit, no more light is gathered.
        if (depth <= 0)
            return color(0,0,0);
        ++rays;  // Count camera and scattered rays that actually test the scene.
        hit_record rec;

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
