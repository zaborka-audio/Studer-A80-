// Offline probe: drives the tape engine with test tones and prints the same
// quantities we will measure on the real machine (level, THD, frequency response).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "dsp/TapeEngine.h"

namespace
{
constexpr double kFs = 48000.0;
constexpr int kBlock = 512;

struct Result { double gainDb, thd, h2, h3; };

double harmonic (const std::vector<float>& x, double f)
{
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double ph = 2.0 * a80::kPi * f * (double) i / kFs;
        re += x[i] * std::cos (ph);
        im += x[i] * std::sin (ph);
    }
    return 2.0 * std::hypot (re, im) / (double) x.size();
}

Result measure (a80::Settings s, double freq, double vu)
{
    s.wow = s.flutter = 0.0f;
    s.hissDb = s.crosstalkDb = a80::kOffDb;
    a80::TapeEngine e;
    e.setSettings (s);
    e.prepare (kFs, kBlock, 1);

    const double amp = a80::kZeroVuPeak * std::pow (10.0, vu / 20.0);
    const int total = (int) (kFs * 1.5), skip = (int) (kFs * 0.5);
    std::vector<float> out;
    juce::AudioBuffer<float> buf (1, kBlock);
    for (int pos = 0; pos < total; pos += kBlock)
    {
        for (int i = 0; i < kBlock; ++i)
            buf.setSample (0, i, (float) (amp * std::sin (2.0 * a80::kPi * freq * (double) (pos + i) / kFs)));
        e.process (buf);
        for (int i = 0; i < kBlock; ++i)
            if (pos + i >= skip && (int) out.size() < (int) kFs) out.push_back (buf.getSample (0, i));
    }

    const double h1 = harmonic (out, freq);
    double sum = 0.0, h2 = 0.0, h3 = 0.0;
    for (int k = 2; k <= 7 && freq * k < kFs * 0.45; ++k)
    {
        const double h = harmonic (out, freq * k);
        sum += h * h;
        if (k == 2) h2 = h;
        if (k == 3) h3 = h;
    }
    return { 20.0 * std::log10 (h1 / amp), 100.0 * std::sqrt (sum) / h1, 100.0 * h2 / h1, 100.0 * h3 / h1 };
}
} // namespace

int main (int argc, char** argv)
{
    a80::Settings s;
    for (int i = 1; i + 1 < argc; i += 2)
    {
        const double v = std::atof (argv[i + 1]);
        if (! std::strcmp (argv[i], "--speed")) s.speed = (int) v;
        else if (! std::strcmp (argv[i], "--eq")) s.eq = (int) v;
        else if (! std::strcmp (argv[i], "--tape")) s.tape = (int) v;
        else if (! std::strcmp (argv[i], "--cal")) s.cal = (int) v;
        else if (! std::strcmp (argv[i], "--bias")) s.bias = (float) v;
    }

    const auto& tape = a80::kTapes[(size_t) s.tape];
    const double molVu = 20.0 * std::log10 (tape.molFlux / a80::kCalFlux[(size_t) s.cal]);
    std::printf ("tape %s, %g ips, %s, 0 VU = %g nWb/m, bias %.2f, MOL = %+.1f VU\n\n", tape.name,
                 a80::kSpeedIps[(size_t) s.speed], s.eq ? "NAB" : "CCIR", a80::kCalFlux[(size_t) s.cal], s.bias, molVu);

    std::printf ("1 kHz level sweep\n   VU    gain dB    THD %%     H2 %%     H3 %%\n");
    for (double vu : { -20.0, -10.0, 0.0, 3.0, 6.0, 9.0, molVu, 12.0, 15.0, 18.0 })
    {
        const auto r = measure (s, 1000.0, vu);
        std::printf ("%+6.1f  %+8.2f  %7.3f  %7.3f  %7.3f%s\n", vu, r.gainDb, r.thd, r.h2, r.h3, vu == molVu ? "   <- MOL" : "");
    }

    for (double vu : { -20.0, 0.0, 6.0 })
    {
        std::printf ("\nfrequency response at %+.0f VU (dB re 1 kHz)\n", vu);
        const double ref = measure (s, 1000.0, vu).gainDb;
        for (double f : { 20.0, 30.0, 40.0, 60.0, 100.0, 250.0, 1000.0, 4000.0, 8000.0, 10000.0, 12500.0, 16000.0, 20000.0 })
            std::printf ("%7.0f Hz  %+6.2f\n", f, measure (s, f, vu).gainDb - ref);
    }
    return 0;
}
