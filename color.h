#ifndef COLOR_H
#define COLOR_H

#include "interval.h"
#include "vec3.h"

#include <charconv>
#include <string>

using color = vec3;

inline double linear_to_gamma(double linear_component)
{
    if (linear_component > 0)
        return std::sqrt(linear_component);

    return 0;
}

inline void write_color(std::string& out, const color& pixel_color) {
    static const interval intensity(0.000, 0.999);
    char buffer[12]; // Three 3-digit components and three separators.
    char* pos = buffer;
    for (int channel = 0; channel < 3; ++channel) {
        double gamma = linear_to_gamma(pixel_color[channel]);
        int value = int(256 * intensity.clamp(gamma));
        pos = std::to_chars(pos, pos + 3, value).ptr;
        *pos++ = channel == 2 ? '\n' : ' ';
    }
    out.append(buffer, pos);
}

#endif
