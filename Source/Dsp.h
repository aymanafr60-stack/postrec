// Postrec sound engine. Plain C++ (no JUCE) so it can be tested on its own.
//
// Chain, in this order (each stage can be bypassed with a click-free crossfade):
//   TIGHT  24 dB/oct high-pass, 40..140 Hz
//   CHUG   dynamic cut in the low end: only dips when palm mutes bloom above the riff's own average
//   MUD    wide static cut in the boxy low-mids
//   FIZZ   gentle low-pass + dynamic cut on harsh peaks around 4.5 kHz
//   OUTPUT gain, with optional auto-gain: makes up for what TIGHT, MUD and FIZZ take away,
//          worked out from the EQ curve (weighted like a distorted guitar, the way we hear it),
//          so turning knobs doesn't make it louder or quieter, and it never pumps
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>

namespace pr
{
constexpr double kPi = 3.14159265358979323846;

// ------------------------------------------------------------------ biquad (RBJ cookbook, transposed direct form II)
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] {}, z2[2] {};

    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }

    inline float process (float x, int ch) noexcept
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }

    void setRaw (double nb0, double nb1, double nb2, double a0, double na1, double na2)
    {
        b0 = (float) (nb0 / a0); b1 = (float) (nb1 / a0); b2 = (float) (nb2 / a0);
        a1 = (float) (na1 / a0); a2 = (float) (na2 / a0);
    }

    // power gain at frequency f
    double powerAt (double sr, double f) const
    {
        const std::complex<double> e1 = std::polar (1.0, -2.0 * kPi * f / sr), e2 = e1 * e1;
        const auto h = ((double) b0 + (double) b1 * e1 + (double) b2 * e2) / (1.0 + (double) a1 * e1 + (double) a2 * e2);
        return std::norm (h);
    }

    static double clampF (double sr, double f) { return std::clamp (f, 10.0, sr * 0.45); }

    void highpass (double sr, double f, double q)
    {
        const double w = 2.0 * kPi * clampF (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setRaw ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void lowpass (double sr, double f, double q)
    {
        const double w = 2.0 * kPi * clampF (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setRaw ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass (double sr, double f, double q) // 0 dB at the centre
    {
        const double w = 2.0 * kPi * clampF (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setRaw (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak (double sr, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * clampF (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setRaw (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
};

inline float coefFor (double rate, double ms) { return (float) std::exp (-1.0 / (rate * ms * 0.001)); }
inline float toDb (float lin) { return 20.0f * std::log10 (std::max (lin, 1.0e-6f)); }

// ------------------------------------------------------------------ dynamic band
// Listens to one band on a mono sidechain and compares it with a reference range
// (CHUG: the low band vs. the mids above it; FIZZ: the harsh band vs. the mids below it).
// When that band takes a bigger share than usual (a palm-mute bloom = low end swelling
// compared to the rest; a harsh pick attack = highs jumping out), it dips the same band
// with a peaking EQ. It follows the riff's own average balance, so it works at any input
// level and on any amp tone: set it once and it follows your playing.
struct DynamicBand
{
    double sr = 48000.0;
    float freq = 150.0f, q = 1.0f, maxCutDb = 12.0f;
    float amount = 0.0f;               // 0..1, set by the knob
    float atkMs = 3.0f, relMs = 90.0f; // detector timing
    bool refAbove = true;              // reference range above the band (CHUG) or below it (FIZZ)

    Biquad detect, eq, ref1, ref2;
    float env = 0.0f, full = 0.0f, envAtk = 0.0f, envRel = 0.0f;
    float avgDb = -100.0f, avgCoef = 0.0f;
    bool learned = false;
    float gainDb = 0.0f, grAtk = 0.0f, grRel = 0.0f;
    float lastFreq = -1.0f;

    void prepare (double sampleRate, int tickSize)
    {
        sr = sampleRate;
        envAtk = coefFor (sr, atkMs);
        envRel = coefFor (sr, relMs);
        const double tickRate = sr / tickSize;
        avgCoef = coefFor (tickRate, 4000.0);  // "recent average" ~4 s, roughly a riff
        grAtk = coefFor (tickRate, 2.0);
        grRel = coefFor (tickRate, 60.0);
        lastFreq = -1.0f;
        reset();
        updateFilters();
    }

    void reset()
    {
        detect.reset(); eq.reset(); ref1.reset(); ref2.reset();
        env = 0.0f; full = 0.0f; gainDb = 0.0f; avgDb = -100.0f; learned = false;
    }

    void updateFilters()
    {
        if (freq != lastFreq)
        {
            detect.bandpass (sr, freq, q);
            if (refAbove) { ref1.highpass (sr, freq * 2.5, 0.7071); ref2.lowpass (sr, 3000.0, 0.7071); }
            else          { ref1.highpass (sr, 700.0, 0.7071);       ref2.lowpass (sr, freq / 2.5, 0.7071); }
            lastFreq = freq;
        }
        eq.peak (sr, freq, q, gainDb);
    }

    // per sample: feed the sidechain
    inline void listen (float side) noexcept
    {
        const float x = std::abs (detect.process (side, 0));
        env = x + (x > env ? envAtk : envRel) * (env - x);
        const float a = std::abs (ref2.process (ref1.process (side, 0), 0));
        full = a + (a > full ? envAtk : envRel) * (full - a);
    }

    // every tick: decide how much to cut
    void tick()
    {
        const bool playing = toDb (full) > -66.0f && toDb (env) > -66.0f;
        const float lvl = toDb (env) - toDb (full); // the band compared with its reference range
        if (playing) // only learn while something is playing
        {
            if (! learned) { avgDb = lvl; learned = true; }
            avgDb = lvl + avgCoef * (avgDb - lvl);
        }

        float target = 0.0f;
        if (amount > 0.001f && learned && playing)
        {
            const float threshold = avgDb + 2.0f - 4.0f * amount;
            const float over = std::max (0.0f, lvl - threshold);
            const float ratio = 1.0f + 5.0f * amount;
            target = -std::min (over * (1.0f - 1.0f / ratio), maxCutDb * amount);
        }
        gainDb = target + (target < gainDb ? grAtk : grRel) * (gainDb - target);
        updateFilters();
    }

    inline float process (float x, int ch) noexcept { return eq.process (x, ch); }
};

// ------------------------------------------------------------------ settings coming from the plugin's knobs
struct Settings
{
    int tuning = 0; // 0 = 8-string drop E, 1 = 6 drop A, 2 = 6 drop B, 3 = 6 drop C, 4 = 6-string E standard
    float tight = 0.5f, chug = 0.5f, mud = 0.3f, fizz = 0.3f; // 0..1
    float outDb = 0.0f;
    bool tightOn = true, chugOn = true, mudOn = true, fizzOn = true, autoGain = true;
};

// ------------------------------------------------------------------ the full chain
class Chain
{
public:
    static constexpr int kTick = 16;

    // knob 0..1 -> 40..140 Hz
    static float tightHz (float t) { return 40.0f * std::pow (3.5f, t); }
    // how much higher the problem areas sit for each tuning: lowest note vs. 8-string drop E (E1, 41.2 Hz)
    // drop A = A1 55.0 Hz, drop B = B1 61.7 Hz, drop C = C2 65.4 Hz.
    // E standard (E2 82.4 Hz) would land the chug band at 280 Hz, which is above where a
    // standard-tuned palm mute actually blooms, so it is held back to ~240 Hz.
    static float tuningFactor (int t)
    {
        static const float f[] = { 1.0f, 55.00f / 41.20f, 61.74f / 41.20f, 65.41f / 41.20f, 1.7f };
        return f[t < 0 || t > 4 ? 0 : t];
    }
    static float chugHz (int tuning) { return 140.0f * tuningFactor (tuning); }
    static float mudHz (int tuning) { return 380.0f * std::sqrt (tuningFactor (tuning)); }
    static float fizzLpHz (float f) { return 20000.0f * std::pow (9000.0f / 20000.0f, f); }

    std::atomic<float> chugReductionDb { 0.0f }, fizzReductionDb { 0.0f }, outputRms { 0.0f };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        smooth = coefFor (sr / kTick, 30.0);
        vuCoef = coefFor (sr, 300.0);
        compCoef = coefFor (sr / kTick, 80.0);
        weightCurve();
        chug.atkMs = 3.0f; chug.relMs = 90.0f; chug.q = 1.0f; chug.maxCutDb = 12.0f;
        chug.refAbove = true; fizzDyn.refAbove = false;
        fizzDyn.atkMs = 1.0f; fizzDyn.relMs = 60.0f; fizzDyn.q = 1.4f; fizzDyn.maxCutDb = 6.0f; fizzDyn.freq = 4500.0f;
        chug.freq = chugHz (target.tuning);
        chug.prepare (sr, kTick);
        fizzDyn.prepare (sr, kTick);
        snapToTarget();
        reset();
    }

    void reset()
    {
        hp1.reset(); hp2.reset(); mudEq.reset(); lp.reset();
        chug.reset(); fizzDyn.reset();
        vuMs = 0.0f; comp = 1.0f; counter = 0;
        snapToTarget();
    }

    void setSettings (const Settings& s) { target = s; }

    void process (float* const* data, int numChannels, int numSamples) noexcept
    {
        const int nch = std::min (numChannels, 2);
        if (nch <= 0) return;
        const float inv = 1.0f / (float) nch;

        for (int i = 0; i < numSamples; ++i)
        {
            if (counter == 0) tick();
            counter = (counter + 1) % kTick;

            float x[2] = { data[0][i], nch > 1 ? data[1][i] : 0.0f };

            // TIGHT
            for (int c = 0; c < nch; ++c)
            {
                const float w = hp2.process (hp1.process (x[c], c), c);
                x[c] += mixTight * (w - x[c]);
            }
            // CHUG
            {
                float side = 0.0f;
                for (int c = 0; c < nch; ++c) side += x[c];
                chug.listen (side * inv);
                for (int c = 0; c < nch; ++c)
                {
                    const float w = chug.process (x[c], c);
                    x[c] += mixChug * (w - x[c]);
                }
            }
            // MUD
            for (int c = 0; c < nch; ++c)
            {
                const float w = mudEq.process (x[c], c);
                x[c] += mixMud * (w - x[c]);
            }
            // FIZZ
            {
                float side = 0.0f;
                for (int c = 0; c < nch; ++c) side += x[c];
                fizzDyn.listen (side * inv);
                for (int c = 0; c < nch; ++c)
                {
                    const float w = fizzDyn.process (lp.process (x[c], c), c);
                    x[c] += mixFizz * (w - x[c]);
                }
            }

            const float g = outGain * comp;
            float vuSq = 0.0f;
            for (int c = 0; c < nch; ++c)
            {
                data[c][i] = x[c] * g;
                vuSq += data[c][i] * data[c][i];
            }
            vuMs = vuSq * inv + vuCoef * (vuMs - vuSq * inv);
        }

        chugReductionDb.store (-chug.gainDb * mixChug);
        fizzReductionDb.store (-fizzDyn.gainDb * mixFizz);
        outputRms.store (std::sqrt (std::max (vuMs, 0.0f)));
    }

private:
    double sr = 48000.0;
    Settings target;
    Biquad hp1, hp2, mudEq, lp;
    DynamicBand chug, fizzDyn;

    // smoothed values
    float curTightHz = 80.0f, curMudDb = 0.0f, curMudHz = 380.0f, curLpHz = 20000.0f, curOutDb = 0.0f;
    float mixTight = 1, mixChug = 1, mixMud = 1, mixFizz = 1, outGain = 1.0f;
    float smooth = 0.0f, vuCoef = 0.0f, compCoef = 0.0f;
    float vuMs = 0.0f, comp = 1.0f, compTarget = 1.0f;
    int counter = 0, compCountdown = 0;
    float lastTight = -1, lastMud = -1, lastFizz = -1; int lastTuning = -1;
    bool lastOn[3] { false, false, false };

    static constexpr int kPoints = 48;
    double freqs[kPoints] {}, weights[kPoints] {};

    // how much each frequency counts for loudness on a distorted guitar:
    // little below ~100 Hz (we hear it less, and it's the bass's job), little above ~6 kHz
    void weightCurve()
    {
        Biquad h, l; h.highpass (sr, 100.0, 0.7071); l.lowpass (sr, 6000.0, 0.7071);
        double total = 0;
        for (int k = 0; k < kPoints; ++k)
        {
            freqs[k] = 30.0 * std::pow (16000.0 / 30.0, k / (double) (kPoints - 1));
            weights[k] = h.powerAt (sr, freqs[k]) * l.powerAt (sr, freqs[k]);
            total += weights[k];
        }
        for (auto& w : weights) w /= total;
    }

    // make-up gain for the static EQ as it is set right now
    float makeupFor (const Settings& s) const
    {
        Biquad a, b, m, p;
        a.highpass (sr, tightHz (s.tight), 0.5412); b.highpass (sr, tightHz (s.tight), 1.3066);
        m.peak (sr, mudHz (s.tuning), 0.8, -8.0 * s.mud);
        p.lowpass (sr, fizzLpHz (s.fizz), 0.7071);
        double sum = 0;
        for (int k = 0; k < kPoints; ++k)
        {
            double g = 1.0;
            if (s.tightOn) g *= a.powerAt (sr, freqs[k]) * b.powerAt (sr, freqs[k]);
            if (s.mudOn)   g *= m.powerAt (sr, freqs[k]);
            if (s.fizzOn)  g *= p.powerAt (sr, freqs[k]);
            sum += weights[k] * g;
        }
        return (float) std::clamp (1.0 / std::sqrt (std::max (sum, 1e-6)), 0.5, 2.0); // at most +/- 6 dB
    }

    static float lerpTo (float cur, float tgt, float c) { return tgt + c * (cur - tgt); }

    void snapToTarget()
    {
        curTightHz = tightHz (target.tight);
        curMudDb = -8.0f * target.mud;
        curMudHz = mudHz (target.tuning);
        curLpHz = fizzLpHz (target.fizz);
        curOutDb = target.outDb;
        mixTight = target.tightOn ? 1.0f : 0.0f;
        mixChug = target.chugOn ? 1.0f : 0.0f;
        mixMud = target.mudOn ? 1.0f : 0.0f;
        mixFizz = target.fizzOn ? 1.0f : 0.0f;
        if (freqs[kPoints - 1] > 0)
        {
            compTarget = makeupFor (target);
            comp = target.autoGain ? compTarget : 1.0f;
        }
        applyCoefficients();
    }

    void applyCoefficients()
    {
        // 4th-order Butterworth high-pass = two biquads
        hp1.highpass (sr, curTightHz, 0.5412);
        hp2.highpass (sr, curTightHz, 1.3066);
        mudEq.peak (sr, curMudHz, 0.8, curMudDb);
        lp.lowpass (sr, curLpHz, 0.7071);
        outGain = std::pow (10.0f, curOutDb / 20.0f);
    }

    void tick()
    {
        curTightHz = lerpTo (curTightHz, tightHz (target.tight), smooth);
        curMudDb   = lerpTo (curMudDb, -8.0f * target.mud, smooth);
        curMudHz   = lerpTo (curMudHz, mudHz (target.tuning), smooth);
        curLpHz    = lerpTo (curLpHz, fizzLpHz (target.fizz), smooth);
        curOutDb   = lerpTo (curOutDb, target.outDb, smooth);
        mixTight   = lerpTo (mixTight, target.tightOn ? 1.0f : 0.0f, smooth);
        mixChug    = lerpTo (mixChug, target.chugOn ? 1.0f : 0.0f, smooth);
        mixMud     = lerpTo (mixMud, target.mudOn ? 1.0f : 0.0f, smooth);
        mixFizz    = lerpTo (mixFizz, target.fizzOn ? 1.0f : 0.0f, smooth);
        applyCoefficients();

        chug.amount = target.chug;
        chug.freq = lerpTo (chug.freq, chugHz (target.tuning), smooth);
        chug.tick();
        fizzDyn.amount = target.fizz;
        fizzDyn.tick();

        // auto-gain: recompute the make-up only when a knob actually moved (it's not free)
        const bool changed = target.tight != lastTight || target.mud != lastMud || target.fizz != lastFizz
                          || target.tuning != lastTuning || target.tightOn != lastOn[0]
                          || target.mudOn != lastOn[1] || target.fizzOn != lastOn[2];
        if (changed && --compCountdown <= 0)
        {
            compTarget = makeupFor (target);
            lastTight = target.tight; lastMud = target.mud; lastFizz = target.fizz; lastTuning = target.tuning;
            lastOn[0] = target.tightOn; lastOn[1] = target.mudOn; lastOn[2] = target.fizzOn;
            compCountdown = 8;
        }
        comp = lerpTo (comp, target.autoGain ? compTarget : 1.0f, compCoef);
    }
};
} // namespace pr
