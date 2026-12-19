#ifndef SCENES_RACK_H
#define SCENES_RACK_H

#include "badges.h"
#include "room.h"

namespace rack {

class cabinet {
  public:
    explicit cabinet(mesh& model) : model(model) {}

    void build() {
        // Dimensions are in metres. Each door carries four separate sculpted panels.
        const double pitch = 0.62;
        for (int column = 0; column < 4; ++column) {
            double x = (column-1.5)*pitch;
            chassis(x);
            for (int row = 0; row < 4; ++row) {
                double y = 2.238 - row*pitch;
                const frame f = {{x,y,0}, {row%2 ? -0.568 : 0.568,0,0},{0,0.59,0},{0,0,0.59}};
                door(f, row%2 == 0);
                if (row == 0) {
                    wordmark(model,{f(0.263,0.048,0.001),0.00485*f.x,0.00485*f.y,f.z},slot);
                    wordmark(model,{f(0.26,0.055,0.004),0.00485*f.x,0.00485*f.y,f.z},chrome);
                    z_badge(model,f,chrome);
                }
            }
        }
        side();
    }

  private:
    mesh& model;
    paint slot = coat(gray(0.002), gray(0.004),0.14);
    paint casing = coat({0.012,0.014,0.016},gray(0.014),0.11,0.09);
    paint lacquer = coat({0.063,0.061,0.062},gray(0.057),0.07,0.1);
    paint edge = coat(gray(0.038),gray(0.31),0.044);
    paint blade = coat({0.027,0.028,0.036},gray(0.015),0.088);
    paint aluminum = coat({0.195,0.201,0.207},gray(0.098),0.142,0.07);
    paint nickel = coat(gray(0.162),gray(0.079),0.095);
    paint chrome = coat(gray(0.35),gray(0.55),0.025);
    paint blue = coat({0.001,0.155,1.0},{0.001,0.14,0.56},0.05);
    paint led = luminous({0.003,0.4,2.7});

    void chassis(double x) {
        model.box({x-0.309,0.074,-1.39},{x+0.309,2.55,-0.12},casing);
        model.box({x-0.308,0.085,-0.12},{x+0.308,2.542,-0.092},slot);
        model.box({x-0.295,0.034,-1.35},{x+0.295,0.077,-0.135},slot);
        for (int side : {-1,1}) {
            const double rail = x + side*0.302;
            model.box({rail-0.007,0.085,-0.095},{rail+0.007,2.537,-0.075},casing);
            const double foot = x + side*0.227;
            for (double z : {-1.26,-0.26})
                model.box({foot-0.043,0,z-0.043},{foot+0.043,0.038,z+0.043},casing);
        }
        // Latch, finger recess and key cylinder in the right-hand stile.
        model.box({x+0.28,1.02,-0.091},{x+0.309,1.23,-0.068},edge);
        model.box({x+0.282,1.025,-0.068},{x+0.307,1.224,-0.066},slot);
        model.box({x+0.286,1.073,-0.067},{x+0.305,1.20,-0.055},lacquer);
        model.box({x+0.29,1.093,-0.055},{x+0.30,1.106,-0.054},chrome);
    }

    void side() {
        // Four folded steel skins share a recessed plinth and narrow vertical seams.
        for (int i = 0; i < 4; ++i) {
            double z = -1.39 + i*0.317;
            model.box({-1.257,0.076,z},{-1.239,2.55,z+0.302},casing);
            model.box({-1.258,0.081,z},{-1.257,2.545,z+0.001},edge);
        }
        frame side_logo = {{-1.259,0.32,-0.40},{0,0.033,0},{0,0,-0.045},{-1,0,0}};
        wordmark(model,side_logo,nickel);
        model.box({-1.264,0.072,-0.135},{-1.24,2.566,-0.10},casing);
        model.box({-1.243,0.08,-0.11},{-1.23,2.55,-0.069},edge);
    }

    // Fan each rounded corner from the midpoint of the top or bottom edge.
    // Leave the central triangle open for the three non-coplanar inset faces.
    void quadrant(const frame& f, int sx, int sy) {
        const double h = 0.49, r = 0.062, bevel = 0.006;
        const point3 pole = f(0,sy*h);
        auto a = pole;
        auto b = f(0,sy*(h+bevel),-bevel);
        auto c = f(0,sy*(h+bevel),-0.102);
        for (int i = 0; i <= 9; ++i) {
            const double angle = std::min(i,8)*pi/16;
            const double x = (h-r)+r*std::sin(angle);
            const double y = i==9 ? 0 : (h-r)+r*std::cos(angle);
            const double u = x+bevel*std::sin(angle);
            const double v = y+bevel*std::cos(angle);
            const auto next_a = f(sx*x,sy*y);
            const auto next_b = f(sx*u,sy*v,-bevel);
            const auto next_c = f(sx*u,sy*v,-0.102);
            if (i>0)
                model.tri(pole,a,next_a,lacquer);
            model.quad(a,next_a,next_b,b,edge);
            model.quad(b,next_b,next_c,c,casing);
            a = next_a;
            b = next_b;
            c = next_c;
        }
    }

    void door(const frame& f, bool illuminated) {
        for (int x : {-1,1})
            for (int y : {-1,1})
                quadrant(f,x,y);

        const point3 top = f(0,0.49), bottom = f(0,-0.49), tip = f(-0.49,0);
        const point3 fold = f(-0.031,0,-0.107);
        model.tri(top,tip,fold,blade);
        // A hairline bevel catches the key light along the lip of each fold.
        model.quad(top,tip, f(-0.487,0,-0.0015), f(0,0.487,-0.0015),edge);
        model.quad(bottom,tip, f(-0.487,0,-0.0015), f(0,-0.487,-0.0015),edge);
        model.tri(tip,bottom,fold,illuminated ? aluminum : nickel);
        model.tri(top,bottom,fold,illuminated ? blue : slot);
        if (illuminated)
            model.quad(f(0,-0.485,0.001),f(0,0.485,0.001),
                       f(-0.005,0.485,0.001),f(-0.005,-0.485,0.001),led);
        model.tri(top,bottom,f(0.49,0),lacquer);
        model.rect(f,0,-0.003,0.49,0.003,0.0005,slot);
        model.rect(f,0,-0.004,0.49,-0.003,0.0005,edge);
    }
};

inline stage setup(camera& cam) {
    cam.stratified = true;
    cam.lookfrom = {-3.34,1.25,4.68};
    cam.lookat = {-0.045,1.3,-0.57};
    cam.vfov = 2*std::atan(std::max(0.287,0.318*cam.image_height/cam.image_width))*180/pi;
    stage s;
    cabinet(s.model).build();
    gallery(s);
    return s;
}
}
#endif
