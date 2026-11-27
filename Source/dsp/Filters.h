#pragma once
#include <cmath>
#include <utility>
#include <vector>

namespace a80
{
constexpr double kPi = 3.14159265358979323846;

/** First-order section H(s) = k (1 + s/wz) / (1 + s/wp), bilinear transform.
    With `inverse` the exact reciprocal is realised, so a record/replay pair
    built from the same numbers cancels to unity for small signals. */
struct FirstOrder
{
    double b0 = 1.0, b1 = 0.0, a1 = 0.0, z = 0.0;

    void set (double k, double fz, double fp, double fs, bool inverse)
    {
        const double K = 2.0 * fs;
        double n0 = k * (1.0 + K / (2.0 * kPi * fz));
        double n1 = k * (1.0 - K / (2.0 * kPi * fz));
        double d0 = 1.0 + K / (2.0 * kPi * fp);
        double d1 = 1.0 - K / (2.0 * kPi * fp);
        if (inverse) { std::swap (n0, d0); std::swap (n1, d1); }
        b0 = n0 / d0; b1 = n1 / d0; a1 = d1 / d0;
    }

    void setBypass() { b0 = 1.0; b1 = 0.0; a1 = 0.0; }
    void reset()     { z = 0.0; }

    inline double process (double x)
    {
        const double y = b0 * x + z;
        z = b1 * x - a1 * y;
        return y;
    }
};

/** RBJ biquad, transposed direct form II. */
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0, z1 = 0.0, z2 = 0.0;

    void reset() { z1 = z2 = 0.0; }

    inline double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setPeak (double f, double q, double gainDb, double fs)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * f / fs;
        const double al = std::sin (w) / (2.0 * q), c = std::cos (w);
        norm (1.0 + al * A, -2.0 * c, 1.0 - al * A, 1.0 + al / A, -2.0 * c, 1.0 - al / A);
    }

    void setHighPass (double f, double q, double fs)
    {
        const double w = 2.0 * kPi * f / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        norm ((1.0 + c) / 2.0, -(1.0 + c), (1.0 + c) / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
    }

    void setLowPass (double f, double q, double fs)
    {
        const double w = 2.0 * kPi * f / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        norm ((1.0 - c) / 2.0, 1.0 - c, (1.0 - c) / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
    }

    void setHighShelf (double f, double gainDb, double fs)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * f / fs;
        const double c = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), s = 2.0 * std::sqrt (A) * al;
        norm (A * ((A + 1.0) + (A - 1.0) * c + s), -2.0 * A * ((A - 1.0) + (A + 1.0) * c),
              A * ((A + 1.0) + (A - 1.0) * c - s),
              (A + 1.0) - (A - 1.0) * c + s, 2.0 * ((A - 1.0) - (A + 1.0) * c),
              (A + 1.0) - (A - 1.0) * c - s);
    }

private:
    void norm (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
};

/** Fractional delay line with cubic Hermite interpolation (wow & flutter). */
struct FracDelay
{
    std::vector<float> buf;
    int w = 0, mask = 0;

    void prepare (int minSize)
    {
        int n = 16;
        while (n < minSize) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }

    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }

    /** d: delay in samples, must be >= 2. */
    inline float read (double d) const
    {
        const double rp = (double) w - 1.0 - d;
        const double fl = std::floor (rp);
        const int i = (int) fl;
        const float f = (float) (rp - fl);
        const float y0 = buf[(size_t) ((i - 1) & mask)], y1 = buf[(size_t) (i & mask)];
        const float y2 = buf[(size_t) ((i + 1) & mask)], y3 = buf[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
};
} // namespace a80
