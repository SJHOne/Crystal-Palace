#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace crystal
{
constexpr int numInputs = 16;
constexpr double pi = 3.14159265358979323846;

inline double wrap01 (double x) { x -= std::floor (x); return x >= 1.0 ? 0.0 : x; }

/** One-pole parameter smoother. */
struct Smooth
{
    float value = 0, target = 0, coeff = 1;
    void prepare (double sampleRate, double seconds)
    {
        coeff = (float) (1.0 - std::exp (-1.0 / (sampleRate * seconds)));
    }
    void snap() { value = target; }
    float next()
    {
        value += coeff * (target - value);
        if (std::abs (target - value) < 1.0e-6f) value = target;
        return value;
    }
};
}
