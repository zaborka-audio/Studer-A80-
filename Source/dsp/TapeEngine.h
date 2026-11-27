#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>
#include "Filters.h"
#include "Hysteresis.h"

namespace a80
{
/** Reference: a sine peaking at -18 dBFS equals 0 VU, i.e. the operating
    fluxivity selected with `cal`. */
constexpr double kZeroVuPeak = 0.12589254117941673; // 10^(-18/20)

struct Settings
{
    float inputDb = 0.0f, outputDb = 0.0f;
    int speed = 1;        // 0: 7.5 ips, 1: 15 ips, 2: 30 ips
    int eq = 0;           // 0: CCIR/IEC, 1: NAB
    int tape = 0;         // index into kTapes
    int cal = 2;          // index into kCalFlux
    float bias = 0.75f;   // 0..1, 0.75 = nominal
    float wow = 1.0f;     // multiple of nominal
    float flutter = 1.0f; // multiple of nominal
    float hissDb = -60.0f;      // re 0 VU, <= kOffDb disables
    float crosstalkDb = -55.0f; // <= kOffDb disables
    int oversampling = 1; // 0: 2x, 1: 4x, 2: 8x
};

constexpr float kOffDb = -90.0f;

/** PLACEHOLDER values, to be replaced by measurements on the real machine
    (see docs/PLAN.md). MOL = 1 kHz level for 3 % third harmonic. */
struct TapeType { const char* name; double molFlux; double coercivity; };
inline constexpr std::array<TapeType, 4> kTapes { {
    { "456",     1040.0, 2.7e4 },
    { "911",     1100.0, 2.7e4 },
    { "499",     1500.0, 2.9e4 },
    { "900/GP9", 1650.0, 2.9e4 } } };

inline constexpr std::array<double, 5> kCalFlux { 185.0, 250.0, 320.0, 370.0, 510.0 }; // nWb/m
inline constexpr std::array<double, 3> kSpeedIps { 7.5, 15.0, 30.0 };

class TapeEngine
{
public:
    std::array<std::atomic<float>, 2> vuDb { -60.0f, -60.0f };

    void prepare (double sampleRate, int maxBlock, int channels)
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, channels);
        for (size_t i = 0; i < os.size(); ++i)
        {
            os[i] = std::make_unique<juce::dsp::Oversampling<float>> (
                (size_t) numCh, i + 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
            os[i]->initProcessing ((size_t) maxBlock);
        }
        baseDelay = std::round (0.0015 * fs);
        for (auto& c : ch)
        {
            c.delay.prepare ((int) (0.006 * fs) + 8);
            c.rng.setSeedRandomly();
        }
        inGain.reset (fs, 0.03);
        outGain.reset (fs, 0.03);
        inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (s.inputDb));
        outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (s.outputDb));
        reset();
        update();
    }

    void reset()
    {
        for (auto& o : os) if (o) o->reset();
        for (auto& c : ch)
        {
            c.preHF.reset(); c.preLF.reset(); c.postHF.reset(); c.postLF.reset();
            c.hyst.reset(); c.bump.reset(); c.hpf.reset(); c.gap.reset(); c.biasShelf.reset();
            std::fill (c.delay.buf.begin(), c.delay.buf.end(), 0.0f);
            c.hissLp = 0.0; c.vu = 0.0;
        }
    }

    void setSettings (const Settings& n)
    {
        const bool osChanged = n.oversampling != s.oversampling;
        s = n;
        s.oversampling = juce::jlimit (0, 2, s.oversampling);
        if (osChanged) reset();
        update();
    }

    int getLatencySamples() const
    {
        const auto& o = os[(size_t) s.oversampling];
        return (int) baseDelay + (o ? (int) std::round (o->getLatencyInSamples()) : 0);
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        const int nc = juce::jmin (numCh, buffer.getNumChannels());
        if (n == 0 || nc == 0) return;

        // ---- input gain + VU (level sent to tape)
        inGain.setTargetValue (juce::Decibels::decibelsToGain (s.inputDb));
        outGain.setTargetValue (juce::Decibels::decibelsToGain (s.outputDb));
        {
            auto g = inGain;
            for (int c = 0; c < nc; ++c)
            {
                g = inGain;
                auto* d = buffer.getWritePointer (c);
                double sum = 0.0;
                for (int i = 0; i < n; ++i) { d[i] *= g.getNextValue(); sum += (double) d[i] * d[i]; }
                auto& st = ch[(size_t) c];
                st.vu += (sum / n - st.vu) * (1.0 - std::exp (-(double) n / (0.3 * fs)));
                const double rmsRef = kZeroVuPeak / std::sqrt (2.0);
                vuDb[(size_t) c].store ((float) (10.0 * std::log10 (st.vu / (rmsRef * rmsRef) + 1.0e-12)));
            }
            inGain = g;
        }

        // ---- record EQ -> tape magnetisation -> inverse EQ, oversampled
        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) nc, (size_t) n);
        auto& o = *os[(size_t) s.oversampling];
        auto up = o.processSamplesUp (block);
        const int un = (int) up.getNumSamples();
        for (int c = 0; c < nc; ++c)
        {
            auto& st = ch[(size_t) c];
            auto* d = up.getChannelPointer ((size_t) c);
            for (int i = 0; i < un; ++i)
            {
                double x = st.preLF.process (st.preHF.process ((double) d[i]));
                x = st.hyst.process (x * fieldScale) * magScale;
                d[i] = (float) st.postHF.process (st.postLF.process (x));
            }
        }
        o.processSamplesDown (block);

        // ---- replay losses, transport, noise
        const bool hissOn = s.hissDb > kOffDb, xtOn = s.crosstalkDb > kOffDb && nc == 2;
        const float hissAmp = (float) (kZeroVuPeak / std::sqrt (2.0) * std::pow (10.0, s.hissDb / 20.0) * 1.9);
        const float xt = juce::Decibels::decibelsToGain (s.crosstalkDb);
        auto og = outGain;

        for (int i = 0; i < n; ++i)
        {
            const double dly = baseDelay + nextTransportMod() * fs;
            float y[2] = { 0.0f, 0.0f };
            for (int c = 0; c < nc; ++c)
            {
                auto& st = ch[(size_t) c];
                double x = st.biasShelf.process (st.gap.process (st.hpf.process (st.bump.process ((double) buffer.getSample (c, i)))));
                st.delay.push ((float) x);
                float v = st.delay.read (dly);
                if (hissOn)
                {
                    const double w = st.rng.nextFloat() * 2.0 - 1.0;
                    st.hissLp += 0.06 * (w - st.hissLp);
                    v += hissAmp * (float) (0.6 * w + 2.0 * st.hissLp);
                }
                y[c] = v;
            }
            const float g = og.getNextValue();
            if (xtOn) { const float l = y[0], r = y[1]; y[0] = l + xt * r; y[1] = r + xt * l; }
            for (int c = 0; c < nc; ++c) buffer.setSample (c, i, y[c] * g);
        }
        outGain = og;
    }

private:
    struct Channel
    {
        FirstOrder preHF, preLF, postHF, postLF;
        Hysteresis hyst;
        Biquad bump, hpf, gap, biasShelf;
        FracDelay delay;
        juce::Random rng;
        double hissLp = 0.0, vu = 0.0;
    };

    void update()
    {
        const auto& tape = kTapes[(size_t) juce::jlimit (0, (int) kTapes.size() - 1, s.tape)];
        const double cal = kCalFlux[(size_t) juce::jlimit (0, (int) kCalFlux.size() - 1, s.cal)];
        const int sp = juce::jlimit (0, 2, s.speed);
        const double ips = kSpeedIps[(size_t) sp];
        const double rel = ips / 15.0;
        const bool nab = s.eq == 1;
        const double osFs = fs * (double) (2 << s.oversampling);

        // Standard HF time constants (µs) as on the EQ cards 1.080.920-929.
        static constexpr double tauCcir[3] = { 70.0, 35.0, 17.5 };
        static constexpr double tauNab[3]  = { 50.0, 50.0, 17.5 };
        const double tau = (nab ? tauNab[sp] : tauCcir[sp]) * 1.0e-6;
        const double fz = 1.0 / (2.0 * kPi * tau);
        const double fp = juce::jmin (fz * 4.0, osFs * 0.4);
        const bool nabLf = nab && sp < 2; // 3180 µs

        // bias -> reversibility: nominal 0.75 gives c = 0.95
        const double b = juce::jlimit (0.0, 1.0, (double) s.bias);
        const double c = 1.0 - 0.8 * (1.0 - b) * (1.0 - b);
        const double Ms = 3.5e5, a = 2.2e4, alpha = 1.6e-3;

        for (auto& st : ch)
        {
            st.preHF.set (1.0, fz, fp, osFs, false);
            st.postHF.set (1.0, fz, fp, osFs, true);
            if (nabLf) { st.preLF.set (4.0, 50.05, 50.05 / 4.0, osFs, false); st.postLF.set (4.0, 50.05, 50.05 / 4.0, osFs, true); }
            else       { st.preLF.setBypass(); st.postLF.setBypass(); }

            st.hyst.setParams (Ms, a, alpha, tape.coercivity, c);

            // PLACEHOLDER replay-side response, to be fitted to sweeps of the machine.
            const double fb = 60.0 * rel;
            st.bump.setPeak (fb, 1.0, 1.2, fs);
            st.hpf.setHighPass (fb / 3.5, 0.707, fs);
            st.gap.setLowPass (juce::jmin (sp == 0 ? 18000.0 : (sp == 1 ? 24000.0 : 30000.0), fs * 0.45), 0.707, fs);
            const double shelfDb = b < 0.75 ? (0.75 - b) / 0.75 * 3.0 : -(b - 0.75) / 0.25 * 8.0;
            st.biasShelf.setHighShelf (juce::jmin (8000.0 * std::sqrt (rel), fs * 0.4), shelfDb, fs);
        }

        // Field reached at MOL, in units of `a`. Tuned with tools/tape_probe so
        // that a 1 kHz tone at the tape's MOL gives 3 % third harmonic.
        const double xMol = kZeroVuPeak * tape.molFlux / cal;
        fieldScale = kMolField * a / xMol;
        magScale = 1.0 / (ch[0].hyst.anhystereticGain() * fieldScale * kNominalReversibility);

        // Transport: PLACEHOLDER rates and depths (A80 spec is ~0.04 % at 15 ips).
        wowInc = 0.55 * std::sqrt (rel) / fs;
        fl1Inc = 9.5 * rel / fs;
        fl2Inc = 37.0 * rel / fs;
        wowAmp = s.wow * 0.0003 / (2.0 * kPi * 0.55 * std::sqrt (rel));
        fl1Amp = s.flutter * 0.0002 / (2.0 * kPi * 9.5 * rel);
        fl2Amp = s.flutter * 0.0001 / (2.0 * kPi * 37.0 * rel);
    }

    inline double nextTransportMod()
    {
        wowPh += wowInc; if (wowPh >= 1.0) wowPh -= 1.0;
        fl1Ph += fl1Inc; if (fl1Ph >= 1.0) fl1Ph -= 1.0;
        fl2Ph += fl2Inc; if (fl2Ph >= 1.0) fl2Ph -= 1.0;
        drift += 2.0e-4 * ((modRng.nextDouble() * 2.0 - 1.0) - drift);
        return wowAmp * (std::sin (2.0 * kPi * wowPh) + 6.0 * drift)
             + fl1Amp * std::sin (2.0 * kPi * fl1Ph)
             + fl2Amp * std::sin (2.0 * kPi * fl2Ph);
    }

    static constexpr double kMolField = 1.50;
    static constexpr double kNominalReversibility = 0.95; // c at nominal bias: unity gain there

    Settings s;
    double fs = 48000.0, baseDelay = 72.0;
    int numCh = 2;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> os;
    std::array<Channel, 2> ch;
    juce::SmoothedValue<float> inGain { 1.0f }, outGain { 1.0f };
    double fieldScale = 1.0, magScale = 1.0;
    double wowPh = 0.0, fl1Ph = 0.0, fl2Ph = 0.0, wowInc = 0.0, fl1Inc = 0.0, fl2Inc = 0.0;
    double wowAmp = 0.0, fl1Amp = 0.0, fl2Amp = 0.0, drift = 0.0;
    juce::Random modRng;
};
} // namespace a80
