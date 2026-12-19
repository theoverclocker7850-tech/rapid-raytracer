#ifndef SCENES_BADGES_H
#define SCENES_BADGES_H

#include "../studio/mesh.h"

namespace rack {
using namespace studio;

// Eight independent strips keep the brushed metal lettering legible at grazing angles.
inline void wordmark(mesh& model, const frame& logo, const paint& chrome) {
    for (int row = 0; row < 8; ++row) {
        const double y = (7-row)*2;
        auto bar = [&](double left, double right) {
            model.rect(logo,left,y,right,y+1,0,chrome);
        };
        if (row==0 || row==1 || row==6 || row==7)
            bar(0,7);
        else
            bar(1.5,5.5);

        if (row==0 || row==7)
            bar(8,18);
        else if (row==1 || row==6)
            bar(8,19.5);
        else if (row==2 || row==5) {
            bar(9.5,13.5);
            bar(16,20);
        } else
            bar(9.5,18.6);

        const double inner = std::min(8.25, 5.5+row*0.8);
        if (row<4) {
            const double outer = row<2 ? 0 : 1.5;
            bar(21+outer,21+inner);
            bar(37.5-inner,37.5-outer);
        } else {
            const double edge = row<6 ? 1.5 : 0;
            bar(21+edge,26.5);
            bar(32,37.5-edge);
            const double width = (8-row)*0.65;
            bar(29.25-width,29.25+width);
        }
    }
}

inline void z_badge(mesh& model, const frame& f, const paint& chrome) {
    const double x = -0.39, y = -0.423, s = 0.087;
    auto stroke = [&](double ax, double ay, double bx, double by) {
        const auto a = f(x+ax*s,y+ay*s,0.003), b = f(x+bx*s,y+by*s,0.003);
        const auto side = 0.0026 * unit_vector(cross(f.z,b-a));
        model.quad(a-side,b-side,b+side,a+side,chrome);
    };
    stroke(0,1,1,1);
    stroke(1,1,0.21,0.21);
    stroke(0.21,0.21,1,0.21);
    stroke(1,0,0,0);
    stroke(0,0,0.79,0.79);
    stroke(0.79,0.79,0,0.79);
}
}
#endif
