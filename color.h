#ifndef COLOR_H
#define COLOR_H

#include "interval.h"
#include "vec3.h"

#include <array>
#include <cstdint>

using color = vec3;

inline double linear_to_gamma(double linear_component) {
    if (linear_component > 0)
        return std::sqrt(linear_component);

    return 0;
}

using rgb8 = std::array<std::uint8_t, 3>;

inline rgb8 to_rgb8(const color& pixel_color) {
    // Apply gamma 2 before quantization and keep 1.0 from rounding up to 256.
    static const interval intensity(0.000, 0.999);
    rgb8 pixel;
    for (int channel = 0; channel < 3; ++channel) {
        double gamma = linear_to_gamma(pixel_color[channel]);
        pixel[channel] = static_cast<std::uint8_t>(256 * intensity.clamp(gamma));
    }
    return pixel;
}

#endif
