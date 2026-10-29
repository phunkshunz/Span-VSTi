#pragma once

// MASKINHALLEN – klangsortering. Avgör om en liten ljudbit är KLICK, TICK,
// RÖST, TON eller BRUS. Allt räknas lokalt, inga tjänster, inga nycklar.

#include "Dsp.h"

namespace mh
{
enum Box { kKlick = 0, kTick, kRost, kTon, kBrus, kNumBoxes };

inline const char* boxName (int b)
{
    static const char* n[] = { "KLICK", "TICK", "R\xc3\x96ST", "TON", "BRUS" };
    return (b >= 0 && b < kNumBoxes) ? n[b] : "?";
}

struct Features
{
    float lengthMs = 0, attackMs = 0, rms = 0, peak = 0;
    float zcr = 0;          // nollgenomgångar per sekund
    float hfRatio = 0;      // andel energi över ~4 kHz
    float lowRatio = 0;     // andel energi under ~150 Hz
    float periodicity = 0;  // 0..1 hur tonal
    float f0 = 0;           // grundton i Hz (0 = okänd)
    float flatness = 0;     // brusighet 0..1 (grov)
};

// Grov YIN: returnerar f0 och tydlighet (1 - minsta normaliserade differens).
inline void estimatePitch (const float* x, int n, float sr, float& f0, float& clarity, float minHz = 60.0f, float maxHz = 1200.0f)
{
    f0 = 0; clarity = 0;
    const int maxLag = std::min (n / 2, (int) (sr / minHz));
    const int minLag = std::max (2, (int) (sr / maxHz));
    if (maxLag <= minLag + 2) return;
    const int w = std::min (n - maxLag, (int) (sr * 0.03f));
    if (w < 32) return;
    // kumulativ medelnormaliserad differens
    float running = 0.0f, best = 1.0f; int bestLag = 0;
    float prev = 1.0f;
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        float d = 0.0f;
        for (int i = 0; i < w; i += 2) { const float df = x[i] - x[i + lag]; d += df * df; }
        running += d;
        const float cm = running > 0 ? d * (float) lag / running : 1.0f;
        if (lag >= minLag)
        {
            if (cm < 0.15f && cm < prev) { best = cm; bestLag = lag; }
            else if (bestLag > 0 && best < 0.15f) break;
            if (cm < best) { best = cm; bestLag = lag; }
        }
        prev = cm;
    }
    if (bestLag > 0)
    {
        f0 = sr / (float) bestLag;
        clarity = clampf (1.0f - best, 0.0f, 1.0f);
    }
}

inline Features analyse (const float* x, int n, float sr)
{
    Features f;
    if (n <= 8) return f;
    f.lengthMs = 1000.0f * (float) n / sr;
    OnePole hp, lp;
    hp.setCutoff (4000.0f, sr); lp.setCutoff (150.0f, sr);
    double e = 0, eh = 0, el = 0;
    int zc = 0, peakAt = 0;
    float diffE = 0;
    for (int i = 0; i < n; ++i)
    {
        const float v = x[i];
        e += (double) v * v;
        const float h = hp.hp (v); eh += (double) h * h;
        const float l = lp.lp (v); el += (double) l * l;
        if (i > 0 && ((v >= 0) != (x[i - 1] >= 0))) ++zc;
        if (std::fabs (v) > f.peak) { f.peak = std::fabs (v); peakAt = i; }
        if (i > 0) { const float d = v - x[i - 1]; diffE += d * d; }
    }
    f.rms = (float) std::sqrt (e / n);
    f.attackMs = 1000.0f * (float) peakAt / sr;
    f.zcr = (float) zc * sr / (float) n;
    f.hfRatio = e > 0 ? (float) (eh / e) : 0.0f;
    f.lowRatio = e > 0 ? (float) (el / e) : 0.0f;
    // differensenergi/energi växer med ljushet och brusighet (vitt brus ~ 2)
    f.flatness = e > 0 ? clampf ((float) (diffE / e) / 2.0f, 0.0f, 1.0f) : 0.0f;
    if (n > (int) (sr * 0.025f))
        estimatePitch (x, std::min (n, (int) (sr * 0.12f)), sr, f.f0, f.periodicity);
    return f;
}

inline int classify (const Features& f)
{
    const bool shortHit = f.lengthMs < 160.0f;
    // tydlig ton
    if (f.periodicity > 0.82f && f.lengthMs > 50.0f)
    {
        // röst: grundton i talregistret och en del formantbrus
        if (f.f0 > 75.0f && f.f0 < 420.0f && f.flatness > 0.05f && f.hfRatio > 0.01f && f.hfRatio < 0.3f) return kRost;
        return kTon;
    }
    if (f.periodicity > 0.55f && f.f0 > 75.0f && f.f0 < 420.0f && f.lengthMs > 60.0f && f.hfRatio < 0.35f) return kRost;
    if (shortHit && (f.hfRatio > 0.38f || f.zcr > 5500.0f)) return kTick;
    if (shortHit && f.attackMs < 20.0f) return kKlick;
    if (f.hfRatio > 0.45f && f.lengthMs < 260.0f) return kTick;
    return kBrus;
}

// ------------------------------------------------------------ transienter
// Enkel transientdetektor: snabb/långsam envelope + spärrtid.
struct OnsetDetector
{
    Follower fast, slow;
    OnePole hp;
    float threshold = 1.6f, floor = 0.0015f;
    int holdoff = 0, holdoffSamples = 0;
    void prepare (float sr, float minGapMs = 45.0f)
    {
        fast.set (0.5f, 12.0f, sr); slow.set (25.0f, 180.0f, sr);
        hp.setCutoff (90.0f, sr);
        holdoffSamples = (int) (sr * minGapMs * 0.001f);
        holdoff = 0;
    }
    // sensitivity 0..1 (högre = fler slag)
    void setSensitivity (float s) { threshold = lerpf (2.6f, 1.25f, clampf (s, 0, 1)); }
    // returnerar styrka (>0) vid ny transient
    float tick (float x)
    {
        const float h = hp.hp (x);
        const float f = fast.tick (h), s = slow.tick (h);
        if (holdoff > 0) { --holdoff; return 0.0f; }
        if (f > floor && f > s * threshold)
        {
            holdoff = holdoffSamples;
            return f;
        }
        return 0.0f;
    }
};
} // namespace mh
