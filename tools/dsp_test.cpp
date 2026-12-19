// Offline test of the Postrec chain: g++ -O2 -std=c++17 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test
#include "Dsp.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace pr;
static const double SR = 48000.0;

// fake 8-string drop-E riff: 2 s of palm-muted chugs, then 2 s of an open low chord, repeated
static std::vector<float> makeRiff (int seconds)
{
    std::vector<float> s ((size_t) (SR * seconds));
    double ph1 = 0, ph2 = 0, lp = 0;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = i / SR;
        const double cyc = std::fmod (t, 4.0);
        const bool chugPart = cyc < 2.0;
        ph1 += 41.2 / SR; ph1 -= std::floor (ph1);
        ph2 += 61.7 / SR; ph2 -= std::floor (ph2);
        const double saw1 = 2 * ph1 - 1, saw2 = 2 * ph2 - 1;
        double v;
        if (chugPart)
        {
            const double tc = std::fmod (cyc, 0.25);            // a chug every 250 ms
            const double env = std::exp (-tc / 0.05);           // short palm-mute decay
            const double raw = std::tanh (10.0 * saw1);
            lp += 0.09 * (raw - lp);                             // palm muting darkens the string
            v = lp * 0.6 * env;                                  // low, boomy
        }
        else
            v = std::tanh (6.0 * (0.6 * saw1 + 0.6 * saw2)) * 0.22; // sustained open chord
        s[i] = (float) v;
    }
    return s;
}

struct Meter { Biquad bp; double sum = 0; long n = 0; };

static void bandStats (const std::vector<float>& x, double f, double& chugE, double& openE)
{
    Biquad bp; bp.bandpass (SR, f, 1.0);
    double a = 0, b = 0; long na = 0, nb = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const float y = bp.process (x[i], 0);
        const double t = i / SR;
        if (t < 4.0) continue; // skip warm-up
        if (std::fmod (t, 4.0) < 2.0) { a += y * y; ++na; } else { b += y * y; ++nb; }
    }
    chugE = 10 * std::log10 (a / na + 1e-20);
    openE = 10 * std::log10 (b / nb + 1e-20);
}

static double rmsDb (const std::vector<float>& x)
{
    double a = 0; long n = 0;
    for (size_t i = (size_t) (SR * 4); i < x.size(); ++i) { a += x[i] * x[i]; ++n; }
    return 10 * std::log10 (a / n + 1e-20);
}

static std::vector<float> run (const std::vector<float>& in, Settings s, Chain& ch)
{
    std::vector<float> l = in, r = in;
    ch.setSettings (s);
    ch.prepare (SR);
    const int block = 256;
    for (size_t pos = 0; pos < l.size(); pos += block)
    {
        const int n = (int) std::min<size_t> (block, l.size() - pos);
        float* d[2] = { l.data() + pos, r.data() + pos };
        ch.process (d, 2, n);
    }
    for (size_t i = 0; i < l.size(); ++i)
        if (! std::isfinite (l[i]) || std::abs (l[i] - r[i]) > 1e-6f) { std::printf ("FAIL: bad sample at %zu\n", i); std::exit (1); }
    return l;
}

int main()
{
    const auto in = makeRiff (12);
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; };

    for (int tuning = 0; tuning < 4; ++tuning)
    {
        Chain ch;
        Settings off; off.tuning = tuning; off.chug = 0.0f; off.autoGain = false; off.tightOn = off.mudOn = off.fizzOn = false;
        Settings on = off; on.chug = 1.0f;
        const auto a = run (in, off, ch);
        const auto b = run (in, on, ch);
        double ca, oa, cb, ob;
        const double f = Chain::chugHz (tuning);
        bandStats (a, f, ca, oa);
        bandStats (b, f, cb, ob);
        std::printf ("tuning %d, chug band %.0f Hz: chugs %.1f -> %.1f dB (%.1f), open chord %.1f -> %.1f dB (%.1f)\n",
                     tuning, f, ca, cb, cb - ca, oa, ob, ob - oa);
        if (tuning == 0)
        {
            check (cb - ca < -2.0, "Chug at max cuts the low band on palm mutes by more than 2 dB");
            check ((cb - ca) < (ob - oa) - 1.0, "Chug cuts palm mutes more than the open chord");
        }
    }

    {   // bypass everything = untouched signal
        Chain ch;
        Settings s; s.tightOn = s.chugOn = s.mudOn = s.fizzOn = false; s.autoGain = false; s.outDb = 0;
        const auto o = run (in, s, ch);
        double maxDiff = 0;
        for (size_t i = 0; i < in.size(); ++i) maxDiff = std::max (maxDiff, (double) std::abs (o[i] - in[i]));
        check (maxDiff < 1e-5, "everything bypassed = identical to the input");
    }

    {   // a typical preset with auto-gain keeps the level within 1.5 dB
        Chain ch;
        Settings s; s.tight = 0.55f; s.chug = 0.65f; s.mud = 0.4f; s.fizz = 0.45f; s.autoGain = true;
        const auto o = run (in, s, ch);
        Settings n = s; n.autoGain = false;
        const auto o2 = run (in, n, ch);
        std::printf ("level: input %.1f dB, processed without auto-gain %.1f dB, with auto-gain %.1f dB\n", rmsDb (in), rmsDb (o2), rmsDb (o));
        check (rmsDb (o) - rmsDb (o2) > 1.0 && rmsDb (o) - rmsDb (o2) < 6.5, "auto-gain makes up part of what the EQ removed, max +6 dB");
        double peak = 0; for (float v : o) peak = std::max (peak, (double) std::abs (v));
        check (peak < 2.0, "no runaway peaks");
    }

    {   // tight really removes sub
        Chain ch;
        Settings s; s.tight = 1.0f; s.chugOn = s.mudOn = s.fizzOn = false; s.autoGain = false;
        const auto o = run (in, s, ch);
        double c0, o0, c1, o1; bandStats (in, 41.2, c0, o0); bandStats (o, 41.2, c1, o1);
        std::printf ("tight at 140 Hz: 41 Hz band %.1f -> %.1f dB\n", c0, c1);
        check (c1 - c0 < -20.0, "Tight at max removes the 41 Hz fundamental by more than 20 dB");
    }

    {   // CPU: stereo, 60 s of audio
        const auto long60 = makeRiff (60);
        std::vector<float> l = long60, r = long60;
        Chain ch; Settings s; ch.setSettings (s); ch.prepare (SR);
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t pos = 0; pos < l.size(); pos += 256)
        {
            const int n = (int) std::min<size_t> (256, l.size() - pos);
            float* d[2] = { l.data() + pos, r.data() + pos };
            ch.process (d, 2, n);
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU: 60 s of stereo audio processed in %.3f s (%.2f%% of one core)\n", secs, secs / 60.0 * 100.0);
        check (secs / 60.0 < 0.02, "uses under 2% of one core");
    }

    std::printf (fails == 0 ? "\nALL PASSED\n" : "\n%d FAILED\n", fails);
    return fails == 0 ? 0 : 1;
}
