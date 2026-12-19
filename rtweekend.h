#ifndef RTWEEKEND_H
#define RTWEEKEND_H

#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>

using std::make_shared;
using std::shared_ptr;

const double infinity = std::numeric_limits<double>::infinity();
const double pi = 3.1415926535897932385;

inline double degrees_to_radians(double degrees) {
    return degrees * pi / 180.0;
}

// Each worker reseeds SplitMix64 with the pixel index before tracing that pixel.
inline std::uint64_t& random_state() {
    static thread_local std::uint64_t state = 0;
    return state;
}

inline double random_double() {
    auto z = (random_state() += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    z ^= z >> 31;
    // The top 53 bits map exactly to binary64 values in [0, 1).
    return (z >> 11) * (1.0 / (1ULL << 53));
}

inline double random_double(double min, double max) {
    return min + (max-min)*random_double();
}

#endif
