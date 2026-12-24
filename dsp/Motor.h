#pragma once
#include "Common.h"

namespace crystal
{
struct MotorParams
{
    float speed = 0.5f;      // rev/s, negative = reverse
    float inertia = 1.0f;    // spin-up time constant, seconds
    float torque = 20.0f;    // drive limit, rev/s^2 at inertia 1
    float friction = 0.2f;   // 0..1
    float wobble = 0.0f;     // 0..1
    bool run = true, brake = false;
};

/** inertia * dw/dt = drive - viscous * w - coulomb, with drive limited by torque. */
class Motor
{
public:
    void prepare (double sr)
    {
        dt = 1.0 / sr;
        driftInterval = std::max (1, (int) (sr / 200.0));
        driftCoeff = 1.0 - std::exp (-1.0 / (0.3 * sr));
        reset (0, 0);
    }

    void reset (double newAngle, double newSpeed)
    {
        angle = wrap01 (newAngle);
        velocity = newSpeed;
        seed = 0x1968u;     // fixed, so renders repeat
        counter = 0;
        driftTarget = drift = 0;
    }

    static double viscous (const MotorParams& p) { return 0.05 + p.friction + (p.brake ? 10.0 : 0.0); }
    static double coulomb (const MotorParams& p) { return 0.02 + 0.5 * p.friction + (p.brake ? 2.0 : 0.0); }

    /** phaseTarget: angle to lock to, or negative for free running. */
    void advance (const MotorParams& p, double phaseTarget = -1.0)
    {
        const double inertia = std::max (0.01, (double) p.inertia);
        const double b = viscous (p), c = coulomb (p), k = dt / inertia;
        double drive = 0;

        if (p.run && ! p.brake)
        {
            double target = p.speed;
            if (p.wobble > 0) target *= 1.0 + p.wobble * (0.06 * std::sin (2 * pi * angle) + nextDrift());
            if (phaseTarget >= 0)
            {
                double error = phaseTarget - angle;
                error -= std::round (error);
                const double limit = 0.5 * std::abs ((double) p.speed);   // never stops or reverses to catch up
                target += std::clamp (error / (4.0 * inertia), -limit, limit);  // critically damped
            }
            const double direction = velocity != 0 ? sign (velocity) : sign (target);
            drive = std::clamp ((target - velocity) + b * velocity + c * direction,
                                -(double) p.torque, (double) p.torque);
        }

        velocity = (velocity + k * drive) / (1.0 + k * b);
        const double drag = k * c;
        velocity = std::abs (velocity) <= drag ? 0.0 : velocity - drag * sign (velocity);
        angle = wrap01 (angle + velocity * dt);
    }

    double angle = 0, velocity = 0;

private:
    static double sign (double x) { return x > 0 ? 1.0 : x < 0 ? -1.0 : 0.0; }

    double nextDrift()
    {
        if (counter-- <= 0)
        {
            counter = driftInterval;
            seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
            driftTarget = 0.5 * ((double) seed / 2147483648.0 - 1.0);
        }
        drift += driftCoeff * (driftTarget - drift);
        return drift;
    }

    double dt = 1.0 / 48000, drift = 0, driftTarget = 0, driftCoeff = 0;
    int driftInterval = 240, counter = 0;
    uint32_t seed = 0x1968u;
};
}
