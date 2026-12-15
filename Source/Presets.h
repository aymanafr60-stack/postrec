// Factory presets. Category 0 = STYLE, 1 = SONG.
// tuning -1 = keep whatever tuning is selected (style presets work on any guitar).
#pragma once

struct Preset
{
    const char* name;
    int category;
    int tuning;
    float tight, chug, mud, fizz;
    bool chugOn;
    const char* hint;
};

static const Preset kPresets[] = {
    { "DJENT TIGHT",     0, -1, 0.55f, 0.65f, 0.40f, 0.45f, true,  "Fast palm-mute riffs. Rhythm guitars, quad-tracked." },
    { "DJENT HEAVY",     0, -1, 0.30f, 0.45f, 0.35f, 0.40f, true,  "Slower, bigger riffs. Keeps more of the low end." },
    { "LEAD",            0, -1, 0.70f, 0.20f, 0.30f, 0.55f, true,  "Solos and melodies: mids forward, less low end." },
    { "CLEAN",           0, -1, 0.45f, 0.00f, 0.25f, 0.10f, false, "Clean parts. Chug off, a light touch." },
    { "AMBIENT CLEAN",   0, -1, 0.60f, 0.00f, 0.30f, 0.60f, false, "For Neural presets with reverb on. Darker top so the tail sits back." },

    { "MESHUGGAH-ISH",   1,  0, 0.60f, 0.70f, 0.15f, 0.40f, true,  "Neural: tight high-gain amp + boost (Fortin-style if you have it). Mids forward, less gain than you think." },
    { "MONUMENTS-ISH",   1, -1, 0.65f, 0.75f, 0.40f, 0.35f, true,  "Neural: modern Rectifier-style amp, boost on. Bright and percussive." },
    { "SLIPKNOT 99-ISH", 1,  2, 0.25f, 0.10f, 0.00f, 0.20f, true,  "6-string in drop A. Neural: thick high-gain, little boost, keep the dirt." },
};

static constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));
