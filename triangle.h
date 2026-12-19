#ifndef TRIANGLE_H
#define TRIANGLE_H

#include "bounds.h"
#include "hittable.h"

// Two-sided Möller–Trumbore intersection. The winding sets the front face.
class triangle final : public hittable {
  public:
    triangle(point3 a, point3 b, point3 c, shared_ptr<material> mat)
        : a(a), ab(b-a), ac(c-a), mat(mat) {
        auto n = cross(ab, ac);
        if (n.length_squared() > 0)
            normal = unit_vector(n);
    }

    bounds bounding_box() const {
        bounds box(a,a);
        box.include(a+ab);
        box.include(a+ac);
        return box;
    }

    point3 centroid() const { return a + (ab+ac)/3; }

    bool hit(const ray& r, interval t, hit_record& rec) const override {
        const auto p = cross(r.direction(), ac);
        const auto det = dot(ab, p);
        if (det == 0 || normal.length_squared() == 0)
            return false;

        const auto offset = r.origin() - a;
        const auto inv = 1 / det;
        const auto u = dot(offset, p) * inv;
        if (u < 0 || u > 1)
            return false;
        const auto q = cross(offset, ab);
        const auto v = dot(r.direction(), q) * inv;
        if (v < 0 || u + v > 1)
            return false;
        const auto distance = dot(ac, q) * inv;
        if (!t.surrounds(distance))
            return false;

        rec.t = distance;
        rec.p = r.at(distance);
        rec.mat = mat.get();
        rec.set_face_normal(r, normal);
        return true;
    }

  private:
    point3 a;
    vec3 ab, ac, normal;
    shared_ptr<material> mat;
};

#endif
