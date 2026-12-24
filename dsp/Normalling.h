#pragma once
#include "Common.h"

namespace crystal
{
/** Jack normalling: an unpatched input carries whatever the previous one does.
    Returns -1 (silence) for inputs before the first patched jack, unless wrapped. */
inline std::array<int, numInputs> resolveNormalling (const std::array<bool, numInputs>& patched, bool wrap)
{
    std::array<int, numInputs> source {};
    int current = -1;
    if (wrap)
        for (int n = 0; n < numInputs; ++n)
            if (patched[(size_t) n]) current = n;

    for (int n = 0; n < numInputs; ++n)
    {
        if (patched[(size_t) n]) current = n;
        source[(size_t) n] = current;
    }
    return source;
}

/** Crossfades each channel from its old source to its new one. */
class NormalledInputs
{
public:
    void prepare (double sampleRate) { step = (float) (1.0 / (0.005 * sampleRate)); }

    void setSources (const std::array<int, numInputs>& s, bool immediately)
    {
        wanted = s;
        if (immediately) { from = to = s; fade.fill (1.0f); }
    }

    void advance()
    {
        for (size_t n = 0; n < numInputs; ++n)
        {
            if (fade[n] < 1.0f)
                fade[n] = std::min (1.0f, fade[n] + step);
            else if (to[n] != wanted[n])
            {
                from[n] = to[n];
                to[n] = wanted[n];
                fade[n] = 0.0f;
            }
        }
    }

    float read (int channel, const std::array<float, numInputs>& in) const
    {
        const auto n = (size_t) channel;
        const float b = to[n] < 0 ? 0.0f : in[(size_t) to[n]];
        if (fade[n] >= 1.0f) return b;
        const float a = from[n] < 0 ? 0.0f : in[(size_t) from[n]];
        return a + fade[n] * (b - a);
    }

private:
    std::array<int, numInputs> from {}, to {}, wanted {};
    std::array<float, numInputs> fade {};
    float step = 1;
};
}
