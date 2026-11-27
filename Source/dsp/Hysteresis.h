#pragma once
#include <cmath>

namespace a80
{
/** Jiles-Atherton magnetisation model, integrated in the H domain with RK4
    (rate independent: only the field path matters, not the sample rate).

    The 150 kHz bias is not simulated as a signal. Its effect is represented by
    the reversibility `c`: with ideal bias the tape follows the anhysteretic
    (Langevin) curve, c -> 1; under-biased tape shows the hysteresis dead zone. */
class Hysteresis
{
public:
    void setParams (double Ms_, double a_, double alpha_, double k_, double c_)
    {
        Ms = Ms_; a = a_; alpha = alpha_; k = k_; c = c_;
    }

    void reset() { M = 0.0; Hprev = 0.0; }

    /** Small-signal slope of the anhysteretic curve. */
    double anhystereticGain() const
    {
        const double g = Ms / (3.0 * a);
        return g / (1.0 - alpha * g);
    }

    inline double process (double H)
    {
        const double dH = H - Hprev;
        if (dH != 0.0)
        {
            const double d = dH > 0.0 ? 1.0 : -1.0;
            const double k1 = slope (Hprev, M, d);
            const double k2 = slope (Hprev + 0.5 * dH, M + 0.5 * dH * k1, d);
            const double k3 = slope (Hprev + 0.5 * dH, M + 0.5 * dH * k2, d);
            const double k4 = slope (H, M + dH * k3, d);
            M += dH * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0;

            if (! (M == M)) M = 0.0;            // NaN guard
            if (M > Ms) M = Ms; else if (M < -Ms) M = -Ms;
            Hprev = H;
        }
        return M;
    }

private:
    inline double slope (double H, double m, double d) const
    {
        const double q = (H + alpha * m) / a;
        double L, Lp;
        if (std::abs (q) < 1.0e-3)
        {
            L = q / 3.0;
            Lp = 1.0 / 3.0;
        }
        else
        {
            const double coth = 1.0 / std::tanh (q);
            L = coth - 1.0 / q;
            Lp = 1.0 / (q * q) - coth * coth + 1.0;
        }

        const double Man = Ms * L;
        const double dMan = Ms / a * Lp;
        const double diff = Man - m;
        const bool moving = (d > 0.0) ? (diff > 0.0) : (diff < 0.0);

        double irreversible = 0.0;
        if (moving)
        {
            const double den = (1.0 - c) * d * k - alpha * diff;
            if (std::abs (den) > 1.0e-12)
                irreversible = (1.0 - c) * diff / den;
        }

        const double den2 = 1.0 - c * alpha * dMan;
        return (irreversible + c * dMan) / (std::abs (den2) > 1.0e-9 ? den2 : 1.0e-9);
    }

    double Ms = 3.5e5, a = 2.2e4, alpha = 1.6e-3, k = 2.7e4, c = 0.95;
    double M = 0.0, Hprev = 0.0;
};
} // namespace a80
