#ifndef STUDIO_MESH_H
#define STUDIO_MESH_H

#include "../material.h"
#include "../triangle.h"

#include <utility>
#include <vector>

namespace studio {

// Diffuse reflectance, specular reflectance at normal incidence and angular spread.
struct finish final : material {
    color diffuse, specular, emission;
    double roughness, grain;

    finish(color base, color spec, double rough, double texture, color emitted)
        : diffuse(base), specular(spec), emission(emitted), roughness(rough), grain(texture) {}
};

using paint = shared_ptr<finish>;

inline color gray(double v) { return {v,v,v}; }

inline paint coat(color base, color spec = {}, double rough = 0, double grain = 0) {
    return make_shared<finish>(base, spec, rough, grain, color());
}

inline paint luminous(color value) {
    return make_shared<finish>(color(), color(), 0, 0, value);
}

// Local axes can include scale or reflection, e.g. for mirrored cabinet doors.
struct frame {
    point3 origin;
    vec3 x, y, z;

    point3 operator()(double u, double v, double w = 0) const {
        return origin + u*x + v*y + w*z;
    }
};

class mesh {
  public:
    void tri(point3 a, point3 b, point3 c, const paint& m) {
        faces.emplace_back(a,b,c,m);
    }

    void quad(point3 a, point3 b, point3 c, point3 d, const paint& m) {
        tri(a,b,c,m);
        tri(a,c,d,m);
    }

    void rect(const frame& f, double x0, double y0, double x1, double y1, double z, const paint& m) {
        quad(f(x0,y0,z), f(x1,y0,z), f(x1,y1,z), f(x0,y1,z), m);
    }

    // Join the perimeters of two rectangular faces, allowing for a bevel.
    void rim(const frame& f, double x0, double y0, double x1, double y1,
             double back, double front, double inset, const paint& m) {
        point3 a[] = {f(x0,y0,back), f(x1,y0,back), f(x1,y1,back), f(x0,y1,back)};
        point3 b[] = {f(x0+inset,y0+inset,front), f(x1-inset,y0+inset,front),
                      f(x1-inset,y1-inset,front), f(x0+inset,y1-inset,front)};
        for (int i = 0; i < 4; ++i) {
            int j = (i+1) % 4;
            quad(a[i], a[j], b[j], b[i], m);
        }
    }

    void box(point3 a, point3 b, const paint& m) {
        const frame axes = {{}, {1,0,0}, {0,1,0}, {0,0,1}};
        rect(axes, a.x(),a.y(),b.x(),b.y(),a.z(),m);
        rect(axes, a.x(),a.y(),b.x(),b.y(),b.z(),m);
        rim(axes, a.x(),a.y(),b.x(),b.y(),a.z(),b.z(),0,m);
    }

    std::vector<triangle> take_faces() { return std::move(faces); }

  private:
    std::vector<triangle> faces;
};

}
#endif
