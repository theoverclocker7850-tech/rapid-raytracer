#ifndef SCENES_CHIPS_H
#define SCENES_CHIPS_H

#include "../studio/lighting.h"

namespace chips {
using namespace studio;

// Lay out each die in a 1000 x 1000 design grid, starting at its upper left.
class die {
  public:
    die(mesh& model, point3 center, vec3 right, vec3 down, double width, double height, double depth)
        : model(model) {
        const vec3 a = width*unit_vector(right), b = height*unit_vector(down);
        f = {center - 0.5*(a+b), a/1000, b/1000, unit_vector(cross(b,a))};
        const auto edge = coat(gray(0.019), {}, 0, 0.1);
        model.rim(f,0,0,1000,1000,-depth,-0.65,0,edge);
        model.rim(f,0,0,1000,1000,-0.65,0,0.85,steel);
        model.rect(f,0.85,0.85,999.15,999.15,0,silicon);
        model.rect(f,0,0,1000,1000,-depth,edge);
    }

    void telum() {
        // Five paired fields with staggered fingers opening toward the periphery.
        for (int row = 0; row < 5; ++row) {
            for (int side : {-1,1}) {
                const double top = 170 + 151*row;
                for (int j = 0; j < 20; ++j) {
                    const int gap = (row==1 || row==2) ? 1 : 2;
                    const int notch = (j>=4 && j<4+gap) || (j>=14 && j<14+gap) ? 20 : 40;
                    const double y = top + j*7.1;
                    for (int i = 0; i < notch; ++i) {
                        if (i==39 && (j%10 == 0 || j%10 == 9)) continue;
                        const double x = 497 + side*(11.3 + i*6.63);
                        contact(x, y+3.55, 5.93,6.48);
                    }
                    if (notch == 20) {
                        for (int i = 0; i < 3; ++i)
                            tile(497+side*(204+i*18),y+1,13,4.8,graphite);
                    } else if ((j+row)%3 != 0) {
                        grid(side<0 ? 212 : 772,y,3,2,3.6,3.2,gold);
                    }
                }
                if (row != 4)
                    grid(side<0 ? 306 : 590,top+144,26,1,3,4,graphite);
            }
            if (row != 1 && row != 2)
                periphery(85,170+151*row);
            periphery(792,170+151*row);
            grid(493,175+151*row,2,14,3.6,9,graphite);
        }

        // I/O lanes and small pad banks around the central arrays.
        for (int i = 0; i < 7; ++i) {
            const double x = 18+142*i;
            for (int j = 0; j < 3; ++j) {
                grid(x,17+17*j,5,2,6,6,gold,0.45);
                grid(x+44,12+20*j,3,3,9,5,gold,0.48);
                grid(x+81,16+18*j,3,2,11,6,gold,0.42);
                tile(x+34,17+15*j,8,10,graphite);
            }
            grid(x,69,13,2,4.2,3,gold);
            grid(x+62,10,1,3,12,16,graphite);
            grid(x+71,34,2,2,4,9,steel);
        }
        for (int group = 0; group < 6; ++group) {
            const double x = 220+86*group;
            for (int j = 0; j < 8; ++j) {
                grid(x+10*j,78+(j%3)*3,1,3+j%4,9,11,j%3==0 ? steel : graphite);
                grid(x+10*j,145-(j%2)*7,3,3,2.9,4.5,j%3==1 ? gold : steel);
            }
        }
        for (int j = 0; j < 8; ++j) {
            for (int i : {8,950}) {
                grid(i,177+90*j,2,5,7,8,gold);
                grid(i+25,177+90*j,2,5,7,8,gold);
                grid(i,223+90*j,3,3,10,9,graphite);
                grid(i+2,251+90*j,4,1,9,6,j%3==0 ? silver : gold);
            }
        }
        for (int y : {336,363,413,429,535,583}) {
            for (int i = 0; i < 9; ++i)
                grid(62+i*16, y, 3, 1+i%2, 3.4, 7, y==429 ? silver : gold);
        }
        for (int y : {85,112,138}) {
            grid(12,y,4,1,9,5,graphite);
            grid(12,y+9,3,1,11,4,gold);
        }
        grid(118,83,2,3,11,12,graphite);
        grid(30,266,2,6,9,7,graphite);
        grid(940,356,3,2,16,20,silver,0.35);
        grid(941,851,3,2,13,12,gold);
        grid(934,97,6,11,9,10,steel);
        grid(859,78,6,3,10,8,gold);
        grid(76,938,17,2,14,22,graphite);
        for (int x : {90,237}) {
            tile(x,957,14,5,gold);
            tile(x+26,957,14,5,gold);
        }
        grid(164,937,2,2,15,22,gold,0.45);
        for (int i : {330,550}) {
            grid(i,930,11,1,13,4,steel);
            grid(i,981,10,1,17,4,steel);
        }
        for (int i = 0; i < 6; ++i)
            grid(691+29*i,924+8*(i%3),4,6,6,9,i%2 ? steel : graphite);
    }

    void spyre() {
        // The top row stops short of the control circuitry on the right.
        for (int row = 0; row < 9; ++row) {
            for (int col = 0; col < (row==0 ? 2 : 4); ++col) {
                const double x = 105+197*col, y = 128+94*row+(row>=4 ? 18 : 0);
                for (int j = 0; j < 8; ++j) {
                    for (int i = 0; i < 28; ++i) {
                        int d = std::abs(2*i-27);
                        if (((j==3 || j==4) && d<13) || ((j==2 || j==5) && d==9))
                            continue;
                        const bool cut = d==3 || d==9;
                        contact(x+3.45+i*6.92+(cut ? (i<14 ? 1.25 : -1.25) : 0),y+5.54+j*11.1,
                                cut ? 3.25 : 6.32,10.35);
                    }
                }
                if (row==4)
                    grid(x+12,y-13,6,2,6,5,silver);
            }
        }
        for (int i : {10,975,62,929}) {
            for (int j = (i==62 || i==929 ? 4 : 0); j < 6; ++j) {
                double y = 36 + j*161;
                grid(i,y,1,25,13,5.6,steel);
                tile(i<500 ? i+15 : i-14,y+3,9,11,gold);
            }
        }
        grid(52,11,68,1,4.7,6,silver);
        grid(481,78,47,1,9.5,6,gold);
        grid(530,88,6,2,15,10,graphite);
        for (int i = 0; i < 5; ++i) {
            tile(566+34*i,130+19*(i%2),27,18,graphite);
            grid(558+40*i,96,6,2,6,6,gold);
            grid(101+102*i,96+12*(i%2),1,1,7,8,gold);
        }
        tile(724,119,61,53,graphite);
        grid(800,110,3,1,35,5,gold);
        grid(483,63,4,2,10,6,silver);
        grid(717,179,4,2,6,7,gold);
        grid(33,966,1,1,56,6,steel);
        grid(565,176,9,1,10,7,gold);
        grid(58,237,1,5,11,88,silver,0.1);
        grid(903,282,1,6,7,92,gold,0.085);
    }

  private:
    mesh& model;
    frame f;
    paint silicon = coat({0.033,0.031,0.034},{0.110,0.11,0.108},0.023,0.10);
    paint gold = coat({}, {0.834,0.671,0.373},0.009,0.035);
    paint bevel = coat({}, {0.50,0.36,0.156},0.06);
    paint silver = coat(gray(0.255), {0.43,0.45,0.50},0.022);
    paint steel = coat({}, {0.211,0.213,0.221},0.045);
    paint graphite = coat(gray(0.022),gray(0.072),0.046);

    void contact(double x, double y, double w, double h) {
        const double l = x-w/2, r = x+w/2, t = y-h/2, b = y+h/2;
        const double z = 0.42*f.x.length();
        model.rim(f,l,t,r,b,0,z,0.13,bevel);
        model.rect(f,l+0.13,t+0.13,r-0.13,b-0.13,z,gold);
    }

    void tile(double x, double y, double w, double h, const paint& m) {
        // Offset each metal layer so intersecting traces never share a plane.
        const double layer = m==graphite ? 0.16 : m==steel ? 0.24 : m==silver ? 0.32 : 0.48;
        const double z = layer*f.x.length();
        model.rect(f,x,y,x+w,y+h,z,m);
    }

    void grid(double x, double y, int cols, int rows, double dx, double dy,
              const paint& metal, double fill = 0.72) {
        for (int i = 0; i < cols; ++i)
            for (int j = 0; j < rows; ++j)
                tile(x+dx*i, y+dy*j, dx*0.76, dy*fill, metal);
    }

    void periphery(double x, double y) {
        for (int i = 0; i < 5; ++i) {
            grid(x+8*i,y+5+i*2,1,7,8,11,graphite);
            grid(x+31+8*i,y+17+i*2,2,2,4,6,gold);
            grid(x+28+9*i,y+87,3,2,2.5,5,steel);
            grid(x+43+14*i,y+5+(i%3)*18,2,3,6,7,i==1 ? gold : silver);
        }
        grid(x,y+98,6,7,4,6,silver);
        grid(x+83,y+98,7,7,4,6,silver);
        grid(x+30,y+100,5,3,9,11,graphite);
        grid(x+40,y+123,6,2,5,6,silver);
        grid(x+25,y+96,1,5,7,6,silver);
        grid(x+69,y+98,1,5,7,6,silver);
        tile(x+45,y+110,7,10,gold);
        for (int i = 0; i < 4; ++i)
            grid(x+32+20*i,y+67+8*(i%3),4,3,3,5,i==2 ? gold : steel);
    }
};

inline stage setup(camera& cam) {
    cam.stratified = true;
    cam.lookfrom = point3(0,0,5000);
    cam.lookat = point3(0,0,0);
    cam.vfov = 2 * std::atan(std::max(576.0, 1024.0*cam.image_height/cam.image_width)/5000) * 180/pi;
    stage s;
    s.grain_scale = 1.7;
    s.epsilon = 1e-5;
    s.occlusion_range = 32;
    die(s.model, {260,-4,0}, {0.91775,-0.04546,0.39455}, {-0.18894,-0.92379,0.33303},
        1158,1140,28).telum();
    die(s.model, {-444.5,-75,1160}, {0.98795,0.01343,-0.15419}, {0.04104,-0.98329,0.17733},
        460.7,399.3,20).spyre();

    s.background = {0.286,0.25,0.186};
    s.ambient = gray(0.18);
    s.lights.emplace_back(point3(560,1040,1110),vec3(640,0,0),vec3(0,420,-370),gray(2730000));
    s.panels = {
        {{-0.54,0.662,0.51},{0.76,0.26,0.6},0.11,0.072,0.035,{0.91,0.90,1.04}},
        {{0.18,0.346,0.92},{1,0,0},0.080,0.053,0.022,{0.86,0.855,1.035}}
    };
    const frame backdrop = {{0,0,-2400},{1,0,0},{0,1,0},{0,0,1}};
    s.model.rect(backdrop,-50000,-50000,50000,50000,0,luminous(gray(0.60)));
    return s;
}
}
#endif
