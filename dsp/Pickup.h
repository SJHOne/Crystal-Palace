#pragma once
#include "Common.h"

namespace crystal
{
enum class FadeLaw { physical, equalPower, linear };

/** Coupling of the rotating vane to the fixed input vanes.
    Distances and widths are in input pitches (1/16 of a revolution). */
struct Pickup
{
    static constexpr int span = 4;          // vanes that can be in range at once
    static constexpr float stray = 0.15f;   // stray capacitance, relative to full overlap (a guess)

    /** Overlap of two sectors, 0..1. */
    static float overlap (float distance, float vaneWidth, float gap)
    {
        const float fixedWidth = 1.0f - gap;
        const float outer = 0.5f * (vaneWidth + fixedWidth);
        const float inner = 0.5f * std::abs (vaneWidth - fixedWidth);
        const float ramp = std::max (1.0e-4f, outer - inner);
        return std::clamp ((outer - std::abs (distance)) / ramp, 0.0f, 1.0f);
    }

    struct Gains { std::array<int, span> channel {}; std::array<float, span> gain {}; };

    static Gains gains (double angle, float vaneWidth, float gap, FadeLaw law)
    {
        const double pos = wrap01 (angle) * numInputs;
        const int base = (int) std::floor (pos) - 1;
        Gains g;
        float sum = 0;

        for (int i = 0; i < span; ++i)
        {
            const auto k = (size_t) i;
            const int n = base + i;
            const float t = overlap ((float) (pos - n), vaneWidth, gap);
            g.channel[k] = (n + numInputs) % numInputs;
            // Physical: fringing fields round off the corners of the overlap.
            g.gain[k] = law == FadeLaw::physical   ? t * t * (3.0f - 2.0f * t)
                      : law == FadeLaw::equalPower ? std::sin (t * (float) (pi / 2))
                                                   : t;
            sum += g.gain[k];
        }

        if (law == FadeLaw::physical)   // capacitive divider into the FET gate
        {
            const float scale = (1.0f + stray) / (sum + stray);
            for (auto& x : g.gain) x *= scale;
        }
        return g;
    }
};
}
