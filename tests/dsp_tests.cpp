#include "Engine.h"
#include <cstdio>
#include <functional>
using namespace crystal;

static int failures = 0;
static void check (bool ok, const char* what, double got = 0, double want = 0)
{
    std::printf ("%s  %s  (got %.6g, want %.6g)\n", ok ? "ok  " : "FAIL", what, got, want);
    if (! ok) ++failures;
}
static void near (double got, double want, double tol, const char* what) { check (std::abs (got - want) <= tol, what, got, want); }

struct Rig
{
    Engine e; Params p; Transport t; double sr; int64_t pos = 0;
    std::vector<float> L, R;
    explicit Rig (double rate) : sr (rate) { e.prepare (rate); }

    void run (int total, int block, std::function<float (int, int64_t)> src, bool resetOnPlay = false)
    {
        std::vector<std::vector<float>> buf (numInputs, std::vector<float> ((size_t) block));
        while (total > 0)
        {
            const int n = std::min (block, total);
            const float* in[numInputs];
            for (int c = 0; c < numInputs; ++c)
            {
                for (int i = 0; i < n; ++i) buf[(size_t) c][(size_t) i] = src (c, pos + i);
                in[c] = buf[(size_t) c].data();
            }
            std::vector<float> l ((size_t) n), r ((size_t) n);
            e.process (in, l.data(), r.data(), n, p, t, resetOnPlay);
            L.insert (L.end(), l.begin(), l.end()); R.insert (R.end(), r.begin(), r.end());
            pos += n; total -= n;
            if (t.playing) t.ppq += n * t.bpm / (60 * sr);
        }
    }
};

int main()
{
    std::printf ("-- normalling\n");
    std::array<bool, 16> patched {};
    patched[0] = patched[7] = true;
    auto s = resolveNormalling (patched, false);
    bool ok = true;
    for (int n = 0; n < 16; ++n) ok &= s[(size_t) n] == (n < 7 ? 0 : 7);
    check (ok, "White's example: jack 1 feeds 1-7, jack 8 feeds 8-16");
    patched = {}; patched[4] = true;
    s = resolveNormalling (patched, false);
    check (s[3] == -1 && s[4] == 4 && s[15] == 4, "silent before first patched jack");
    check (resolveNormalling (patched, true)[0] == 4, "wrap option feeds jack 1 from 16");
    check (resolveNormalling ({}, true)[9] == -1, "nothing patched is silent");

    std::printf ("-- pickup\n");
    for (auto law : { FadeLaw::physical, FadeLaw::equalPower, FadeLaw::linear })
        for (int n = 0; n < 16; ++n)
        {
            auto g = Pickup::gains (n / 16.0, 1.0f, 0.1f, law);
            float self = 0, others = 0;
            for (size_t k = 0; k < 4; ++k) (g.channel[k] == n ? self : others) += g.gain[k];
            if (std::abs (self - 1) > 1e-5 || others > 1e-5) check (false, "isolated and unity when aligned", self, 1);
        }
    double biggest = 0;
    for (float w : { 0.25f, 1.0f, 2.0f })
    {
        std::array<float, 16> prev {};
        for (int i = 0; i <= 160000; ++i)
        {
            std::array<float, 16> now {};
            auto g = Pickup::gains (i / 160000.0, w, 0.1f, FadeLaw::physical);
            for (size_t k = 0; k < 4; ++k) now[(size_t) g.channel[k]] += g.gain[k];
            if (i) for (size_t n = 0; n < 16; ++n) biggest = std::max (biggest, (double) std::abs (now[n] - prev[n]));
            prev = now;
        }
    }
    check (biggest < 0.003, "gains continuous right round the circle", biggest, 0);

    std::printf ("-- motor\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Motor m; m.prepare (sr);
        MotorParams p; p.speed = 2; p.inertia = 0.5f; p.torque = 1000;
        for (int i = 0; i < (int) (0.5 * sr); ++i) m.advance (p);
        near (m.velocity, 2 * (1 - std::exp (-1.0)), 0.002, "spin-up after one time constant");
        for (int i = 0; i < (int) (10 * sr); ++i) m.advance (p);
        near (m.velocity, 2, 1e-4, "reaches set speed");
        p.run = false;
        const double b = Motor::viscous (p), c = Motor::coulomb (p), T = 0.6;
        for (int i = 0; i < (int) (T * sr); ++i) m.advance (p);
        near (m.velocity, (2 + c / b) * std::exp (-b * T / 0.5) - c / b, 0.002, "coast-down curve");
        for (int i = 0; i < (int) (20 * sr); ++i) m.advance (p);
        near (m.velocity, 0, 0, "friction brings it to rest");
    }
    {
        Motor m; m.prepare (48000); MotorParams p; p.speed = 10; p.torque = 0.05f; p.friction = 0.5f;
        for (int i = 0; i < 48000; ++i) m.advance (p);
        near (m.velocity, 0, 0, "stalls when torque is below friction");
        p.torque = 100; for (int i = 0; i < 480000; ++i) m.advance (p);
        p.speed = -1; double least = 99; bool jumped = false; double v = m.velocity;
        for (int i = 0; i < 480000; ++i) { m.advance (p); jumped |= std::abs (m.velocity - v) > 0.01; v = m.velocity; least = std::min (least, std::abs (v)); }
        check (! jumped && least < 0.01, "reverses through zero");
        near (m.velocity, -1, 1e-3, "settles in reverse");
    }
    {
        // 120 bpm, 4 beats/rev: start half a turn out of phase.
        Motor m; m.prepare (48000); m.reset (0.4, 0); MotorParams p; p.speed = 0.5f; p.inertia = 0.5f;
        double phase = 0;
        for (int i = 0; i < 48000 * 20; ++i) { phase = wrap01 ((i + 1) * 0.5 / 48000); m.advance (p, phase); }
        double err = phase - m.angle; err -= std::round (err);
        near (err, 0, 0.002, "sync settles in phase");
    }

    std::printf ("-- engine\n");
    auto sine = [] (double hz, double sr) { return [=] (int c, int64_t i) { return c == 0 ? (float) std::sin (2 * pi * hz * (double) i / sr) : 0.0f; }; };
    {
        Rig r (48000); r.p.motor.speed = 3; r.p.vaneWidth = 1; r.p.gap = 0; r.p.law = FadeLaw::linear;
        auto src = sine (440, 48000); r.run (48000, 512, src);
        double worst = 0; for (int i = 0; i < 48000; ++i) worst = std::max (worst, (double) std::abs (r.L[(size_t) i] - src (0, i)));
        near (worst, 0, 1e-5, "one source, effects off: transparent, zero latency");
    }
    {
        // Every channel its own DC level; parked rotor must select exactly one.
        double worst = 0;
        for (int n = 0; n < 16; ++n)
        {
            Rig r (48000); r.p.patched.fill (true); r.p.motor.run = false; r.p.offset = (float) n;
            r.run (256, 64, [] (int c, int64_t) { return 0.05f * (float) (c + 1); });
            worst = std::max (worst, std::abs (r.L.back() - 0.05 * (n + 1)));
        }
        near (worst, 0, 1e-5, "parked rotor selects each of 16 inputs");
    }
    {
        Rig r (48000); r.p.motor.run = false; r.p.offset = 5;
        auto dc = [] (int c, int64_t) { return c == 0 ? 0.5f : c == 3 ? -0.5f : 0.0f; };
        r.run (4800, 64, dc); r.p.patched[3] = true; r.run (4800, 64, dc);
        double step = 0; for (size_t i = 1; i < r.L.size(); ++i) step = std::max (step, (double) std::abs (r.L[i] - r.L[i - 1]));
        check (step < 0.01, "re-patching is click-free (largest step)", step, 0);
        near (r.L.back(), -0.5, 1e-5, "re-patched source arrives");
    }
    {
        auto render = [&] (int block) {
            Rig r (48000); r.p.motor.speed = 4; r.p.motor.wobble = 1; r.p.pan.depth = 1; r.p.tremolo.depth = 0.5f;
            r.p.vibrato.depth = 2; r.t.playing = true; r.run (48000, block, sine (300, 48000)); return r; };
        auto a = render (512), b = render (512), c = render (37);
        check (a.L == b.L && a.R == b.R, "repeat renders identical");
        double d = 0; for (size_t i = 0; i < a.L.size(); ++i) d = std::max (d, (double) std::abs (a.L[i] - c.L[i]));
        near (d, 0, 1e-5, "independent of block size");
    }
    {
        Rig r (48000); r.p.motor.run = false; r.p.pan.depth = 1; r.p.offset = 4;
        r.run (4800, 512, [] (int, int64_t) { return 0.5f; });
        near (r.L.back(), 0, 1e-5, "input 5 is hard right (left silent)");
        near (r.R.back(), 0.5 * std::sqrt (2.0), 1e-4, "input 5 right level");
    }
    {
        // Peak deviation should be pi * f * D.
        const double sr = 48000, f = 5, D = 0.001, tone = 1000;
        Rig r (sr); r.p.motor.speed = (float) f; r.p.vibrato.depth = 1; r.p.maxCents = 1200;
        r.p.gap = 0; r.p.law = FadeLaw::linear;
        r.run (96000, 512, sine (tone, sr));
        double last = -1, hi = 0, lo = 1e9;
        for (size_t i = 48000; i < r.L.size(); ++i)
            if (r.L[i - 1] < 0 && r.L[i] >= 0)
            {
                const double x = (double) i - r.L[i] / (r.L[i] - r.L[i - 1]);
                if (last > 0) { const double hz = sr / (x - last); hi = std::max (hi, hz); lo = std::min (lo, hz); }
                last = x;
            }
        near ((hi - lo) / (2 * tone), pi * f * D, 0.0005, "vibrato depth matches pi*f*D");
    }
    {
        Rig r (48000); r.p.motor.speed = 30; r.p.vibrato.depth = 10; r.p.vibrato.cycles = 16; r.p.pan.depth = r.p.tremolo.depth = 1;
        r.p.patched.fill (true);
        double peak = 0; r.run (96000, 512, [] (int c, int64_t i) { return std::sin ((float) (i % 48000) * 0.01f * (float) (c + 1)); });
        bool finite = true; for (float x : r.L) { finite &= std::isfinite (x); peak = std::max (peak, (double) std::abs (x)); }
        check (finite && peak < 1.6, "stable at extreme settings (peak)", peak, 1.42);
    }
    {   // What the manual promises of its recipes. A steady 1 on one input shows how loud that input is.
        const auto dips = [] (const std::vector<float>& x, size_t from, double level) { int n = 0; for (size_t i = from + 1; i < x.size(); ++i) n += x[i] < level && x[i - 1] >= level; return n; };
        const auto one = [] (int, int64_t) { return 1.0f; };
        {
            Rig r (48000); r.p.motor.speed = 0.05f; for (size_t n : { 0, 4, 8, 12 }) r.p.patched[n] = true;
            r.run (48000 * 20, 512, [] (int c, int64_t) { return c == 4 ? 1.0f : 0.0f; }); double heard = 0; for (float x : r.L) heard += std::abs (x) / 48000.0; near (heard, 5, 0.1, "slow montage: each of four sounds has 5 s of a 20 s turn");
        }
        {
            Rig r (48000); r.p.beatsPerRev = 4; r.t.playing = true; r.t.bpm = 120; r.p.patched.fill (true);
            r.run (96000, 512, [] (int c, int64_t) { return c == 4 ? 1.0f : 0.0f; }); double sum = 0, at = 0; for (size_t i = 0; i < r.L.size(); ++i) { sum += r.L[i]; at += r.L[i] * (double) i / 48000; } near (at / sum, 0.5, 0.01, "in step: input 5 is on the second beat of the bar"); near (sum / 48000, 0.125, 0.01, "and lasts a sixteenth note");
            Rig q (48000); q.p.beatsPerRev = 4; q.t.playing = true; q.t.bpm = 120; q.p.patched.fill (true); q.p.offset = 15.5f; q.run (96000, 512, [] (int c, int64_t) { return c == 4 ? 1.0f : 0.0f; }); sum = at = 0; for (size_t i = 0; i < q.L.size(); ++i) { sum += q.L[i]; at += q.L[i] * (double) i / 48000; } near (at / sum, 0.5625, 0.01, "with Rotor offset at 15.5 it begins on the beat");
        }
        {
            Rig r (48000); r.p.beatsPerRev = 4; r.t.playing = true; r.t.bpm = 120; r.p.tremolo.depth = 1; r.p.tremolo.cycles = 8; r.run (96000, 512, one); near (dips (r.L, 0, 0.3), 8, 0, "chopped: eight pulses in a bar"); near (r.L[0], 1, 0.01, "the first is on the beat");
        }
        {
            Rig r (48000); r.p.vaneWidth = 0.5f; r.p.gap = 0.5f; r.p.motor.speed = 1; r.run (96000, 512, one); double lo = 9; for (size_t i = 48000; i < r.L.size(); ++i) lo = std::min (lo, (double) r.L[i]); near (dips (r.L, 47000, 0.5), 16, 1, "flutter: sixteen dips a turn"); check (lo < 0.02, "and each goes down to silence", lo, 0);
            Rig q (48000); q.p.vaneWidth = 0.5f; q.p.gap = 0.5f; q.p.motor.speed = 6; q.run (96000, 512, one); near (dips (q.L, 47990, 0.5), 96, 2, "at 6 turns a second it is a buzz of 96 c/s");
        }
        {
            Rig r (48000); r.p.motor.speed = 4; r.p.motor.inertia = 5; r.run (4800, 512, one); r.p.motor.run = false; int n = 0; while (r.e.motor.velocity > 0 && n < 600) { r.run (4800, 512, one); ++n; } std::printf ("      runs down from 4 rev/s in %.1f s with Inertia 5\n", n / 10.0); check (n > 100 && n < 599, "a heavy vane takes its time to run down");
            r.p.motor.run = true; n = 0; while (r.e.motor.velocity < 3.8 && n < 600) { r.run (4800, 512, one); ++n; } std::printf ("      and gets back there in %.1f s\n", n / 10.0);
        }
        {
            Rig r (48000); r.p.motor.run = false; r.p.patched.fill (true); r.p.offset = 3; r.run (9600, 512, [] (int c, int64_t) { return (float) (c + 1); }); near (r.L.back(), 4, 1e-3, "by hand: with Rotor offset at 3, input 4 is heard");
        }
    }
    std::printf ("\n%d failure(s)\n", failures);
    return failures != 0;
}
