#ifndef SCENES_ROOM_H
#define SCENES_ROOM_H

#include "../studio/lighting.h"

namespace rack {
using namespace studio;

inline void gallery(stage& s) {
    auto& mesh = s.model;
    const auto grout = coat({0.165,0.18,0.195});
    const auto floor = coat({0.261,0.281,0.305}, gray(0.24),0.024,0.032);
    const auto wall = coat({0.635,0.643,0.645},gray(0.04),0.1,0.05);
    const auto trim = coat({0.28,0.32,0.37},gray(0.12),0.15);
    const auto reveal = coat({0.16,0.19,0.23});
    const auto window = luminous({0.93,0.966,1.0});

    // Satin raised floor with fine expansion joints and a continuous underlay.
    const frame ground = {{0,0,0},{1,0,0},{0,0,1},{0,1,0}};
    mesh.rect(ground,-25,-25,25,25,-0.001,grout);
    for (int x = -8; x < 12; ++x)
        for (int z = -5; z < 6; ++z)
            mesh.rect(ground,1.2*x,1.2*z,1.2*x+1.197,1.2*z+1.197,0,floor);

    // The far wall mixes translucent glazing, inset panels and aluminum mullions.
    // A dark flag outside the camera frustum controls glare on the side doors.
    mesh.box({-2.90,0,-5.19},{-2.88,2.84,-2.65},coat(gray(0.032)));
    mesh.box({-15,0,-5.3},{15,8,-5.2},reveal);
    for (int i = -9; i < 10; ++i) {
        const double x = i*1.35+0.35;
        if (i < 0) {
            mesh.box({x,0.15,-5.18},{x+1.34,6,-5.16},window);
            mesh.box({x,0,-5.16},{x+0.055,6,-5.08},trim);
            for (double y : {0.35,2.55,4.75})
                mesh.box({x,y,-5.15},{x+1.35,y+0.028,-5.09},trim);
        } else {
            for (int j = 0; j < 3; ++j)
                mesh.box({x,2.5*j,-5.18},{x+1.343,2.5*j+2.49,-5.1},wall);
            mesh.box({x,0,-5.09},{x+0.028,7.5,-5.04},trim);
            if (i%3 == 1) {
                mesh.box({x-0.15,0,-5.04},{x+0.15,7.5,-4.68},wall);
                mesh.box({x-0.17,0,-4.73},{x-0.15,7.5,-4.67},window);
            }
        }
    }
    mesh.box({-15,0,-5.09},{15,0.14,-4.99},trim);
    mesh.box({-15,0.14,-5.09},{15,0.162,-4.98},window);

    s.ambient = {0.31,0.322,0.347};
    s.background = {0.14,0.159,0.19};
    s.occlusion_range = 0.55;
    s.lights = {
        {{-1.1,4.15,2.1},{1.2,0,0},{0,0.48,-0.57},{13.5,13.4,13.2}},
        {{4,5.1,-0.8},{1.45,0,0},{0,0,1.3},{25,26,27}},
        {{0,5.9,-2.45},{1.8,0,0},{0,0,0.9},{18,19,21}}
    };
    s.panels = {
        {{0.35,0.387,0.8},{1,0,0},0.43,0.23,0.32,{1.52,1.52,1.52}},
        {{-0.9,0.25,0.3},{0,0,1},0.22,0.81,0.12,{0.48,0.53,0.6}},
        {{0.92,0.2,0.25},{0,0,1},0.19,0.81,0.09,{0.85,0.9,1.0}}
    };
}
}
#endif
