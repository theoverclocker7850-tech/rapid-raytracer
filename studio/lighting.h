#ifndef STUDIO_LIGHTING_H
#define STUDIO_LIGHTING_H

#include "mesh.h"
#include "../bvh.h"
#include "../camera.h"

namespace studio {

struct area_light {
    point3 center;
    vec3 u, v;
    color power;
    vec3 normal;

    area_light(point3 center, vec3 u, vec3 v, color power)
        : center(center), u(u), v(v), power(power), normal(unit_vector(cross(u,v))) {}

    point3 sample(const sample_stream& stream) const {
        auto p = 2*stream.square() - vec3(1,1,0);
        return center + p.x()*u + p.y()*v;
    }
};

// A distant rectangular diffuser as seen in a glossy reflection.
struct softbox {
    vec3 axis, right, up;
    double width, height, feather;
    color light;

    softbox(vec3 direction, vec3 horizontal, double w, double h, double edge, color value)
        : axis(unit_vector(direction)), width(w), height(h), feather(edge), light(value) {
        up = unit_vector(cross(axis, horizontal));
        right = cross(up, axis);
    }

    color radiance(const vec3& d, double blur) const {
        const auto z = dot(axis, d);
        if (z <= 0) return {};
        const double edge = feather + blur;
        auto falloff = [edge](double x) {
            const double t = interval(0,1).clamp(0.5 + x / (2*edge));
            return t*t*(3-2*t);
        };
        return light * falloff(width - std::fabs(dot(right,d)/z))
                     * falloff(height - std::fabs(dot(up,d)/z));
    }
};

struct stage {
    mesh model;
    std::vector<area_light> lights;
    std::vector<softbox> panels;
    color background, ambient;
    double occlusion_range = 0.3;
    double epsilon = 1e-6;
    double grain_scale = 800;
};

class scene final : public integrator {
  public:
    explicit scene(stage&& s) : geometry(s.model.take_faces()), set(std::move(s)) {}

    color radiance(const ray& r, const sample_stream& stream, std::uint64_t& rays) const override {
        return trace(ray(r.origin(), unit_vector(r.direction())), 0, 0, stream, rays);
    }

  private:
    bvh<triangle> geometry;
    stage set;

    // Anchor the fine surface texture in world space so it stays fixed across samples.
    double grain(const point3& p) const {
        // Center cells on the grid planes. Fused multiply-add can put a hit on
        // either side of z=0 by a few ulps, which must not change the texture.
        const vec3 v = p * set.grain_scale + vec3(0.5,0.5,0.5);
        auto h = std::uint32_t(std::int64_t(std::floor(v.x()))) * 73856093u
               ^ std::uint32_t(std::int64_t(std::floor(v.y()))) * 19349663u
               ^ std::uint32_t(std::int64_t(std::floor(v.z()))) * 83492791u;
        h = (h ^ (h >> 16)) * 0x7feb352du;
        h = (h ^ (h >> 15)) * 0x846ca68bu;
        return h * (2.0 / 4294967296.0) - 1;
    }

    bool visible(const point3& p, vec3 direction, double distance, std::uint64_t& rays) const {
        ++rays;
        return !geometry.occluded(ray(p, direction), interval(set.epsilon, distance));
    }

    color illumination(const point3& p, const vec3& n, const sample_stream& stream,
                       std::uint64_t& rays) const {
        // A cosine-weighted visibility sample accounts for nearby occluders in the sky fill.
        vec3 sky = n + stream.sphere_direction();
        sky = sky.near_zero() ? n : unit_vector(sky);
        color light = set.ambient * (visible(p, sky, set.occlusion_range, rays) ? 1 : 0.16);
        for (const auto& lamp : set.lights) {
            auto offset = lamp.sample(stream) - p;
            const double d2 = offset.length_squared();
            const double distance = std::sqrt(d2);
            vec3 direction = offset / distance;
            const auto cosine = dot(n, direction);
            if (cosine > 0 && visible(p, direction, distance, rays))
                light += lamp.power * (cosine * std::fabs(dot(lamp.normal, direction)) / d2);
        }
        return light;
    }

    color trace(const ray& r, int bounce, double blur, const sample_stream& stream,
                std::uint64_t& rays) const {
        ++rays;
        hit_record hit;
        if (!geometry.hit(r, {set.epsilon, infinity}, hit)) {
            color value = set.background;
            for (const auto& panel : set.panels)
                value += panel.radiance(r.direction(), blur);
            return value;
        }

        // Mesh construction accepts only studio finishes.
        const auto& m = static_cast<const finish&>(*hit.mat);
        const vec3& n = hit.normal;
        const point3 p = hit.p + set.epsilon*n;
        color result = m.emission;
        if (!m.diffuse.near_zero())
            result += m.diffuse * illumination(p, n, stream, rays);
        if (bounce < 2 && !m.specular.near_zero()) {
            const double x = 1 + dot(r.direction(), n);
            const color fresnel = m.specular + (gray(1)-m.specular)*(x*x*x*x*x);
            vec3 dir = reflect(r.direction(), n);
            if (m.roughness > 0)
                dir = unit_vector(dir + m.roughness * stream.sphere_direction());
            if (dot(dir, n) > 0)
                result += fresnel * trace(ray(p,dir), bounce+1, m.roughness, stream, rays);
        }
        if (m.grain)
            result *= 1 + m.grain * grain(hit.p);
        return result;
    }
};

}
#endif
