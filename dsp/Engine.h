#pragma once
#include "Motor.h"
#include "Normalling.h"
#include "Pickup.h"
#include <vector>

namespace crystal
{
struct PositionEffect { float depth = 0; int cycles = 1; float phase = 0; };

struct Params
{
    std::array<bool, numInputs> patched { true };
    std::array<float, numInputs> trim {};      // linear gain
    bool wrap = false;
    FadeLaw law = FadeLaw::physical;
    float vaneWidth = 1.0f, gap = 0.1f;
    float offset = 0;                          // rotor mounting angle, in inputs
    MotorParams motor;
    float beatsPerRev = 0;                     // 0 = not synced
    PositionEffect pan, tremolo, vibrato;      // vibrato depth = delay sweep in ms
    float maxCents = 100;
    float output = 1;

    Params() { trim.fill (1.0f); }
};

struct Transport { bool playing = false; double ppq = 0, bpm = 120; };

/** Evaluates sin or cos of rotor position; blends when the cycle count changes. */
class PositionLfo
{
public:
    void prepare (double sr) { step = (float) (1.0 / (0.01 * sr)); }
    void set (int c, bool immediately)
    {
        wanted = c;
        if (immediately) { from = to = c; fade = 1; }
    }
    float next (double angle, float phase, bool cosine)
    {
        if (fade < 1) fade = std::min (1.0f, fade + step);
        else if (to != wanted) { from = to; to = wanted; fade = 0; }
        const float b = eval (to, angle, phase, cosine);
        return fade >= 1 ? b : (1 - fade) * eval (from, angle, phase, cosine) + fade * b;
    }
private:
    static float eval (int c, double angle, float phase, bool cosine)
    {
        const double x = 2 * pi * (angle * c + phase);
        return (float) (cosine ? std::cos (x) : std::sin (x));
    }
    int from = 1, to = 1, wanted = 1;
    float fade = 1, step = 1;
};

class Engine
{
public:
    static constexpr float maxSweepMs = 10.0f;

    void prepare (double sr)
    {
        sampleRate = sr;
        motor.prepare (sr);
        inputs.prepare (sr);
        for (auto* l : { &panLfo, &tremLfo, &vibLfo }) l->prepare (sr);
        for (auto& t : trim) t.prepare (sr, 0.01);
        for (auto* s : { &width, &gap, &offset, &panDepth, &tremDepth, &sweep, &output,
                         &panPhase, &tremPhase, &vibPhase })
            s->prepare (sr, 0.02);

        size_t size = 1;
        while (size < (size_t) (sr * maxSweepMs * 0.001) + 8) size *= 2;
        delay.assign (size, 0.0f);
        started = false;
        wasPlaying = false;
    }

    /** Puts the rotor in a known state, already at speed. */
    void restart (const Params& p, const Transport& t)
    {
        MotorParams m = motorFor (p, t);
        motor.reset (p.beatsPerRev > 0 && t.playing ? lockAngle (p, t.ppq) : 0.0, m.run && ! m.brake ? m.speed : 0.0);
        std::fill (delay.begin(), delay.end(), 0.0f);
        write = 0;
        setTargets (p, true);
    }

    /** Mono inputs, any of which may be null. Outputs may alias any input. */
    void process (const float* const* in, float* outL, float* outR, int numSamples,
                  const Params& p, const Transport& t, bool resetOnPlay)
    {
        if (! started || (resetOnPlay && t.playing && ! wasPlaying)) restart (p, t);
        started = true;
        wasPlaying = t.playing;
        setTargets (p, false);

        const MotorParams m = motorFor (p, t);
        const bool locked = p.beatsPerRev > 0 && t.playing;
        const double ppqStep = t.bpm / (60.0 * sampleRate);
        const float maxRatio = std::pow (2.0f, p.maxCents / 1200.0f) - 1.0f;
        const size_t mask = delay.size() - 1;

        for (int i = 0; i < numSamples; ++i)
        {
            std::array<float, numInputs> frame;
            for (size_t n = 0; n < numInputs; ++n)
            {
                const float g = trim[n].next();
                frame[n] = in[n] != nullptr ? g * in[n][i] : 0.0f;
            }

            motor.advance (m, locked ? lockAngle (p, t.ppq + i * ppqStep) : -1.0);
            inputs.advance();
            const double angle = motor.angle + offset.next() / numInputs;

            const auto g = Pickup::gains (angle, width.next(), gap.next(), p.law);
            float s = 0;
            for (size_t k = 0; k < Pickup::span; ++k)
                if (g.gain[k] > 0)
                    s += g.gain[k] * inputs.read (g.channel[k], frame);

            // Vibrato: a moving pickup, capped so high speeds do not become extreme.
            const double hz = std::abs (motor.velocity) * p.vibrato.cycles;
            float wanted = p.vibrato.depth * 0.001f;
            if (hz > 0) wanted = std::min (wanted, (float) (maxRatio / (pi * hz)));
            sweep.target = std::min (wanted, maxSweepMs * 0.001f);
            const float d = sweep.next() * (float) sampleRate * 0.5f
                          * (1.0f - vibLfo.next (angle, vibPhase.next(), true));
            delay[write] = s;
            s = readDelay (delay, mask, d);
            write = (write + 1) & mask;

            const float trem = 1.0f - tremDepth.next() * 0.5f * (1.0f - tremLfo.next (angle, tremPhase.next(), true));
            const float x = panDepth.next() * panLfo.next (angle, panPhase.next(), false);
            const float a = x * (float) (pi / 4);
            const float level = trem * output.next();
            // Equal power, unity at centre: sqrt2*cos(a+pi/4) = cos a - sin a.
            outL[i] = s * level * (std::cos (a) - std::sin (a));
            outR[i] = s * level * (std::cos (a) + std::sin (a));
        }
    }

    Motor motor;
    double pickupAngle() const { return wrap01 (motor.angle + offset.value / numInputs); }

private:
    static double lockAngle (const Params& p, double ppq)
    {
        return wrap01 ((p.motor.speed < 0 ? -1.0 : 1.0) * ppq / p.beatsPerRev);
    }

    static MotorParams motorFor (const Params& p, const Transport& t)
    {
        MotorParams m = p.motor;
        if (p.beatsPerRev > 0)
            m.speed = (float) ((m.speed < 0 ? -1.0 : 1.0) * t.bpm / (60.0 * p.beatsPerRev));
        return m;
    }

    void setTargets (const Params& p, bool snap)
    {
        inputs.setSources (resolveNormalling (p.patched, p.wrap), snap);
        for (size_t n = 0; n < numInputs; ++n) trim[n].target = p.trim[n];
        width.target = p.vaneWidth;   gap.target = p.gap;           offset.target = p.offset;
        panDepth.target = p.pan.depth; tremDepth.target = p.tremolo.depth; output.target = p.output;
        panPhase.target = p.pan.phase; tremPhase.target = p.tremolo.phase; vibPhase.target = p.vibrato.phase;
        panLfo.set (p.pan.cycles, snap); tremLfo.set (p.tremolo.cycles, snap); vibLfo.set (p.vibrato.cycles, snap);
        if (snap)
        {
            sweep.target = 0;
            for (auto& t : trim) t.snap();
            for (auto* s : { &width, &gap, &offset, &panDepth, &tremDepth, &sweep, &output,
                             &panPhase, &tremPhase, &vibPhase })
                s->snap();
        }
    }

    /** Cubic Hermite; exact at zero delay, so no latency when vibrato is off. */
    float readDelay (const std::vector<float>& b, size_t mask, float d) const
    {
        const auto whole = (size_t) d;
        const float f = d - (float) whole;
        const float y0 = b[(write - whole) & mask];
        if (f == 0.0f) return y0;
        const float ym = whole == 0 ? y0 : b[(write - whole + 1) & mask];
        const float y1 = b[(write - whole - 1) & mask];
        const float y2 = b[(write - whole - 2) & mask];
        const float c1 = 0.5f * (y1 - ym);
        const float c2 = ym - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }

    double sampleRate = 48000;
    NormalledInputs inputs;
    PositionLfo panLfo, tremLfo, vibLfo;
    std::array<Smooth, numInputs> trim;
    Smooth width, gap, offset, panDepth, tremDepth, sweep, output, panPhase, tremPhase, vibPhase;
    std::vector<float> delay;
    size_t write = 0;
    bool started = false, wasPlaying = false;
};
}
