#ifndef BOUNDS_H
#define BOUNDS_H

#include "interval.h"
#include "ray.h"

#include <algorithm>

// Compute the reciprocals once per ray, including for shadow queries.
struct slab_ray {
    vec3 inverse;
    explicit slab_ray(const ray& r) {
        for (int i = 0; i < 3; ++i)
            inverse[i] = r.direction()[i] == 0 ? 0 : 1 / r.direction()[i];
    }
};

struct bounds {
    point3 low, high;

    bounds() : low(infinity,infinity,infinity), high(-infinity,-infinity,-infinity) {}
    bounds(point3 low, point3 high) : low(low), high(high) {}

    void include(const point3& p) {
        for (int i = 0; i < 3; ++i) {
            low[i] = std::min(low[i], p[i]);
            high[i] = std::max(high[i], p[i]);
        }
    }

    // Keep grazing hits, including triangles contained in a single plane.
    bool hit(const ray& r, const slab_ray& slab, interval t) const {
        for (int i = 0; i < 3; ++i) {
            double origin = r.origin()[i], inv = slab.inverse[i];
            if (inv == 0) {
                if (origin < low[i] || origin > high[i])
                    return false;
                continue;
            }
            double a = (low[i] - origin) * inv;
            double b = (high[i] - origin) * inv;
            t.min = std::max(t.min, std::min(a,b));
            t.max = std::min(t.max, std::max(a,b));
            if (t.min > t.max)
                return false;
        }
        return true;
    }
};

#endif
