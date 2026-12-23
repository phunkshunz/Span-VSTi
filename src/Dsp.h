#pragma once

// MASKINHALLEN – gemensamma DSP-byggstenar (delas mellan SPÅN och VENTIL).
// Inga allokeringar i ljudtråden. Allt är rena structs.

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>
#include <vector>

namespace mh
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf (float a, float b, float t) { return a + (b - a) * t; }
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float midiToHz (float m) { return 440.0f * std::pow (2.0f, (m - 69.0f) / 12.0f); }
inline float semiToRatio (float s) { return std::pow (2.0f, s / 12.0f); }

// ---------------------------------------------------------------- slump
// Frödstyrd hash: samma frö ger alltid samma tal. All "slump" i musiken går
// genom den här, så att samma ställe i låten låter likadant varje gång.
inline uint32_t hash32 (uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
inline uint32_t hashMix (uint32_t a, uint32_t b) { return hash32 (a * 0x9e3779b9U ^ hash32 (b + 0x632be59bU)); }
inline uint32_t hashMix (uint32_t a, uint32_t b, uint32_t c) { return hashMix (hashMix (a, b), c); }
inline uint32_t hashMix (uint32_t a, uint32_t b, uint32_t c, uint32_t d) { return hashMix (hashMix (a, b, c), d); }
inline float hashFloat (uint32_t h) { return (float) (h >> 8) * (1.0f / 16777216.0f); }

struct Rng
{
    uint32_t s = 0x12345678U;
    Rng() = default;
    explicit Rng (uint32_t seed) : s (hash32 (seed ^ 0xa511e9b3U) | 1U) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    float bi() { return uni() * 2.0f - 1.0f; }
    int below (int n) { return n <= 1 ? 0 : (int) (next() % (uint32_t) n); }
    bool chance (float p) { return uni() < p; }
};

// Mjuk slumpkurva (för andning/drift): ny punkt med jämna mellanrum, cosinus emellan.
struct SmoothRandom
{
    Rng rng { 777 };
    float a = 0, b = 0, phase = 1.0f, inc = 0.0f;
    void setRate (float hz, float sr) { inc = hz / sr; }
    void seed (uint32_t s) { rng = Rng (s); a = rng.bi(); b = rng.bi(); phase = 0; }
    float next()
    {
        phase += inc;
        if (phase >= 1.0f) { phase -= 1.0f; a = b; b = rng.bi(); }
        const float t = 0.5f - 0.5f * std::cos (phase * kPi);
        return a + (b - a) * t;
    }
};

// ---------------------------------------------------------------- filter
struct OnePole
{
    float z = 0, a = 0;
    void setCutoff (float hz, float sr) { a = 1.0f - std::exp (-kTwoPi * clampf (hz, 1.0f, sr * 0.49f) / sr); }
    float lp (float x) { z += a * (x - z); return z; }
    float hp (float x) { return x - lp (x); }
    void reset() { z = 0; }
};

// TPT state variable filter (Zavalishin). Stabil även när den moduleras snabbt.
struct Svf
{
    float ic1 = 0, ic2 = 0, g = 0, k = 1.4f, a1 = 0, a2 = 0, a3 = 0;
    void set (float hz, float q, float sr)
    {
        g = std::tan (kPi * clampf (hz, 10.0f, sr * 0.45f) / sr);
        k = 1.0f / clampf (q, 0.3f, 30.0f);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    struct Out { float lp, bp, hp; };
    Out tick (float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        return { v2, v1, x - k * v1 - v2 };
    }
    float lp (float x) { return tick (x).lp; }
    float hp (float x) { return tick (x).hp; }
    float bp (float x) { return tick (x).bp; }
    void reset() { ic1 = ic2 = 0; }
};

// Linkwitz-Riley 4 (två Butterworth i rad) – delar upp i låg och hög som summerar platt.
struct Crossover
{
    Svf lp1, lp2, hp1, hp2;
    void set (float hz, float sr)
    {
        const float q = 0.70710678f;
        lp1.set (hz, q, sr); lp2.set (hz, q, sr); hp1.set (hz, q, sr); hp2.set (hz, q, sr);
    }
    void split (float x, float& lo, float& hi) { lo = lp2.lp (lp1.lp (x)); hi = hp2.hp (hp1.hp (x)); }
    void reset() { lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset(); }
};

// Envelopefölja (peak) med separat attack/release.
struct Follower
{
    float env = 0, a = 0, r = 0;
    void set (float attackMs, float releaseMs, float sr)
    {
        a = 1.0f - std::exp (-1.0f / (0.001f * attackMs * sr));
        r = 1.0f - std::exp (-1.0f / (0.001f * releaseMs * sr));
    }
    float tick (float x) { x = std::fabs (x); env += (x > env ? a : r) * (x - env); return env; }
};

// ---------------------------------------------------------------- mättnad
inline float softClip (float x) { return x / (1.0f + std::fabs (x)); }
inline float tanhFast (float x)
{
    x = clampf (x, -3.0f, 3.0f); // rational tanh reaches its monotonic plateau at +/-3
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Bandmättnad: pre-emphasis, mjuk kurva, de-emphasis + lite högfrekvensdämpning.
struct Tape
{
    OnePole pre, de, hf;
    float previous = 0.f, previousResidual = 0.f;
    void prepare (float sr) { pre.setCutoff (3000.0f, sr); de.setCutoff (3000.0f, sr); hf.setCutoff (15000.0f, sr); previous = previousResidual = 0.f; pre.reset(); de.reset(); hf.reset(); }
    float tick (float x, float drive)
    {
        const float hi = pre.hp (x);
        if (drive <= 0.0001f) { previous = x; previousResidual = 0.f; de.lp (x); hf.lp (x); return x; }
        const float in = x + hi * 0.5f * drive;
        const float d = 1.0f + 2.5f * drive, norm = 1.0f / (1.0f + 1.2f * drive);
        const float mid = 0.5f * (in + previous);
        const float r = tanhFast (in * d) * norm - in;
        const float rm = tanhFast (mid * d) * norm - mid;
        float y = in + (r + 2.f * rm + previousResidual) * 0.25f;
        previous = in; previousResidual = r;
        const float hi2 = de.hp (y);
        y -= hi2 * 0.33f * drive;
        return lerpf (y, hf.lp (y), 0.5f * drive);
    }
};

// ---------------------------------------------------------------- golvgaranti
// Limiter med kort framförhållning. Taket i dB (-0.3 enligt specen).
struct Limiter
{
    static constexpr int kLook = 64;
    std::array<float, kLook> dl {}, dr {};
    int w = 0, holdCount = 0;
    float gain = 1.0f, rel = 0.0f, att = 0.0f, ceiling = 0.966f, held = 0.0f, holdDecay = 0.999f;
    void prepare (float sr, float ceilingDb = -0.3f)
    {
        rel = 1.0f - std::exp (-1.0f / (0.08f * sr));
        att = 1.0f - std::exp (-1.0f / (0.0004f * sr));
        holdDecay = std::exp (-1.0f / (0.004f * sr));
        ceiling = dbToGain (ceilingDb);
        dl.fill (0); dr.fill (0); w = 0; gain = 1.0f; held = 0; holdCount = 0;
    }
    static constexpr int latency() { return kLook; }
    void tick (float& l, float& r)
    {
        // toppvärde som hålls lika länge som framförhållningen (O(1) per sampel)
        const float a = std::max (std::fabs (l), std::fabs (r));
        if (a >= held) { held = a; holdCount = kLook; }
        else if (--holdCount <= 0) held *= holdDecay;
        const float target = held > ceiling ? ceiling / held : 1.0f;
        gain += (target < gain ? att : rel) * (target - gain);
        const float ol = dl[(size_t) w], orr = dr[(size_t) w];
        dl[(size_t) w] = l; dr[(size_t) w] = r;
        w = (w + 1) % kLook;
        // Stereo-linked final gain cap rather than independently flattening transient peaks.
        const float delayedPeak = std::max (std::fabs (ol), std::fabs (orr));
        const float safeGain = delayedPeak * gain > ceiling ? ceiling / delayedPeak : gain;
        l = ol * safeGain; r = orr * safeGain;
    }
};

// Allt under 120 Hz blir mono.
struct MonoBass
{
    Crossover xl, xr;
    void prepare (float sr, float hz = 120.0f) { xl.set (hz, sr); xr.set (hz, sr); xl.reset(); xr.reset(); }
    void tick (float& l, float& r)
    {
        float ll, lh, rl, rh;
        xl.split (l, ll, lh); xr.split (r, rl, rh);
        const float m = 0.5f * (ll + rl);
        l = m + lh; r = m + rh;
    }
};

// ---------------------------------------------------------------- fördröjning
struct DelayLine
{
    std::vector<float> buf;
    int w = 0, mask = 0;
    void prepare (int maxSamples)
    {
        int n = 1; while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0;
    }
    void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // läs d sampel bakåt (d >= 1), linjär interpolation
    float read (float d) const
    {
        const float rp = (float) w - d;
        const int i0 = (int) std::floor (rp);
        const float f = rp - (float) i0;
        const float a = buf[(size_t) (i0 & mask)], b = buf[(size_t) ((i0 + 1) & mask)];
        return a + (b - a) * f;
    }
    float readInt (int d) const { return buf[(size_t) ((w - d) & mask)]; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
};

// ---------------------------------------------------------------- samplerålder
// 90/00-talets samplare: bitdjup, samplingsfrekvens och färg.
enum class Age { Ny = 0, S950, Sp1200, Mpc60 };

struct AgeProc
{
    float hold = 0, phase = 0, srRatio = 1.0f;
    OnePole post, pre, pre2;
    float sr = 48000.0f;
    int mode = -1;
    void prepare (float sampleRate) { sr = sampleRate; mode = -1; hold = phase = 0.f; pre.reset(); pre2.reset(); post.reset(); }
    void setMode (int m)
    {
        if (m == mode) return;
        mode = m;
        float target = sr;
        if (m == (int) Age::S950) target = 31250.0f;
        else if (m == (int) Age::Sp1200) target = 26040.0f;
        else if (m == (int) Age::Mpc60) target = 40000.0f;
        srRatio = std::min (1.0f, target / sr);
        post.setCutoff (m == (int) Age::Mpc60 ? 11000.0f : (m == (int) Age::S950 ? 13000.0f : 20000.0f), sr);
        // Two gentle prefilters before the virtual converter: less uncontrolled foldback.
        const float preHz = std::min (target * 0.43f, sr * 0.45f);
        pre.setCutoff (preHz, sr); pre2.setCutoff (preHz, sr);
    }
    float tick (float x)
    {
        if (mode <= 0) return x;
        x = pre2.lp (pre.lp (x));
        phase += srRatio;
        if (phase >= 1.0f) { phase -= 1.0f; hold = x; }
        float y = hold;
        const float levels = mode == (int) Age::Mpc60 ? 4096.0f : 2048.0f; // 12/13 bitar
        y = (float) (int) (y * levels + (y >= 0 ? 0.5f : -0.5f)) / levels;
        if (mode == (int) Age::Mpc60) y = tanhFast (y * 1.25f) * 0.85f;
        if (mode == (int) Age::Sp1200) y = tanhFast (y * 1.1f);
        return post.lp (y);
    }
};

// Vinylsus: glesa knaster + mycket svagt brus.
struct Vinyl
{
    Rng rng { 4242 };
    OnePole crackleLp, hissLp;
    float sr = 48000;
    void prepare (float s) { sr = s; crackleLp.setCutoff (3500.0f, s); hissLp.setCutoff (6000.0f, s); }
    float tick (float amount)
    {
        if (amount <= 0.0001f) return 0.0f;
        float c = 0.0f;
        if (rng.uni() < 0.00035f * amount * 48000.0f / sr * 3.0f) c = rng.bi() * (0.3f + 0.7f * rng.uni());
        const float hiss = hissLp.lp (rng.bi()) * 0.015f;
        return (crackleLp.lp (c) * 0.25f + hiss) * amount;
    }
};
} // namespace mh
