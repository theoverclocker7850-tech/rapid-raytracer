#ifndef SAMPLING_H
#define SAMPLING_H

#include "vec3.h"

// Independently rotate each 2D sample domain per pixel. A golden-ratio lattice
// stratifies one coordinate exactly, even for non-square sample counts.
class sample_stream {
  public:
    sample_stream() = default;

    sample_stream(std::size_t pixel, int index, int count)
        : x((index+0.5)/count), y(fraction(index*0.6180339887498949)) {
        // Replay the same rotations for every point on the pixel's lattice.
        random_state() = pixel;
    }

    vec3 square() const {
        const auto offset = vec3::random_xy(0,1);
        return {fraction(x+offset.x()), fraction(y+offset.y()), 0};
    }

    vec3 sphere_direction() const {
        const auto p = square();
        const double z = 2*p.x()-1;
        const double radius = std::sqrt(1-z*z);
        const double phi = 2*pi*p.y();
        return {radius*std::cos(phi), radius*std::sin(phi), z};
    }

  private:
    static double fraction(double value) { return value - std::floor(value); }
    double x = 0, y = 0;
};

#endif
