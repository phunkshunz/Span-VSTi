#pragma once

// SPÅN – rullen. Motorn som aldrig stänger loopen.
// Varje spår har ett mönster som muteras lite i taget (DRIFT), kommer ihåg sina
// gamla varianter och ibland återvänder till dem. All slump är frödstyrd per
// takt, så att uppspelning från samma ställe alltid låter likadant.

#include "Groove.h"
#include "Spans.h"
#include <cstring>

namespace sp
{
using namespace mh;

constexpr int kLanes = 8;
constexpr int kMaxSteps = 32;
constexpr int kMem = 16;

enum Lane { LKick = 0, LBas, LKlick, LTick, LRost, LTon, LLuft, LSpoke };

inline Role roleOf (int lane) { return (Role) lane; }
inline int defaultBox (int lane)
{
    switch (lane)
    {
        case LKlick: return kKlick;
        case LTick: return kTick;
        case LRost: return kRost;
        case LTon: return kTon;
        case LLuft: return kBrus;
        case LSpoke: return kSpokeBox;
        default: return -1;
    }
}
inline const char* laneName (int lane)
{
    static const char* n[] = { "KICK", "BAS", "KLICK", "TICK", "R\xc3\x96ST", "TON", "LUFT", "SP\xc3\x96KE" };
    return n[lane];
}

struct Step
{
    uint8_t on = 0, ghost = 0, accent = 0, rev = 0;
    int8_t pitch = 0;      // halvtoner (BAS/TON: skalsteg i halvtoner från grundtonen)
    int8_t micro = 0;      // egen förskjutning i 1/100 16-del
    uint16_t span = 0;     // vilket spån (modulo lådans storlek)
};

struct Pattern
{
    int len = 16;
    float tone = 0.0f;     // filterförskjutning från mutationer (-0.4..0.4)
    Step steps[kMaxSteps];
    int hits() const { int c = 0; for (int i = 0; i < len; ++i) c += steps[i].on; return c; }
    void toBools (bool* h, bool* g) const { for (int i = 0; i < len; ++i) { h[i] = steps[i].on; g[i] = steps[i].ghost; } }
};

struct LaneGen   // det generatorn behöver veta om ett spår
{
    float density = 0.5f;   // TÄTHET 0..1
    int cycle = 0;          // 0 = auto
    float drift = 0.3f;     // DRIFT 0..1
    float reverse = 0.0f;   // BAKLÄNGES-chans 0..1
    bool frozen = false;
};

// TÄTHET 0..1 -> andel slag per steg för rollen
inline float targetDensity (Role r, float d)
{
    switch (r)
    {
        case Role::Tick:  return lerpf (0.12f, 0.75f, d);
        case Role::Klick: return lerpf (0.06f, 0.35f, d);
        case Role::Bas:   return lerpf (0.08f, 0.45f, d);
        case Role::Rost:  return lerpf (0.05f, 0.4f, d);
        case Role::Ton:   return lerpf (0.05f, 0.35f, d);
        case Role::Luft:  return lerpf (0.02f, 0.2f, d);
        case Role::Spoke: return lerpf (0.06f, 0.4f, d);
        case Role::Kick: default: return 0.25f;
    }
}

// Skalsteg för BAS och TON (halvtoner över grundtonen) – musikaliska val i moll.
inline int8_t pickPitch (Role r, Rng& rng)
{
    if (r == Role::Bas)
    {
        const float u = rng.uni();
        if (u < 0.62f) return 0;
        if (u < 0.74f) return 12;
        if (u < 0.84f) return 7;
        if (u < 0.92f) return 10;
        return 3;
    }
    if (r == Role::Ton)
    {
        static const int8_t c[] = { 0, 0, 3, 7, 7, 10, 12, 15 };
        return c[rng.below (8)];
    }
    if (r == Role::Spoke) return rng.chance (0.3f) ? -12 : 0;
    if (r == Role::Rost) return rng.chance (0.12f) ? (int8_t) (rng.chance (0.5f) ? 2 : -2) : 0;
    return 0;
}

// ------------------------------------------------------------ generatorn
inline Pattern generate (int lane, const LaneGen& g, uint32_t seed)
{
    const Role role = roleOf (lane);
    Pattern p;
    Rng rng (seed);
    if (lane == LKick)
    {
        p.len = 16;
        for (int i = 0; i < 16; i += 4) { p.steps[i].on = 1; p.steps[i].accent = 1; }
        return p;
    }
    const float target = targetDensity (role, g.density);
    // motivpalett: minimal = få ljud. 1–3 spån per spår.
    uint16_t palette[3] = { (uint16_t) rng.next(), (uint16_t) rng.next(), (uint16_t) rng.next() };
    const int paletteSize = 1 + rng.below (3);

    for (int attempt = 0; attempt < 12; ++attempt)
    {
        p = Pattern {};
        const auto& lib = libraryFor (role);
        const bool useLib = g.cycle == 0 && ! lib.empty() && rng.chance (0.72f);
        if (useLib)
        {
            // välj bland mönstren närmast önskad täthet (lite slump)
            int best = 0; float bestScore = 1e9f;
            for (size_t i = 0; i < lib.size(); ++i)
            {
                const float s = std::fabs (lib[i].density - target) + rng.uni() * 0.12f;
                if (s < bestScore) { bestScore = s; best = (int) i; }
            }
            const char* s = lib[(size_t) best].steps;
            p.len = std::min ((int) std::strlen (s), kMaxSteps);
            for (int i = 0; i < p.len; ++i)
            {
                const char c = s[i];
                if (c == '.') continue;
                p.steps[i].on = 1;
                p.steps[i].ghost = c == 'g';
                p.steps[i].accent = c == 'X';
            }
            // ibland förskjuten (rotation inom 16-del-par behåller känslan)
            if (rng.chance (0.2f) && p.len >= 8)
            {
                Pattern q = p;
                const int rot = (rng.chance (0.5f) ? 2 : p.len - 2);
                for (int i = 0; i < p.len; ++i) q.steps[(i + rot) % p.len] = p.steps[i];
                p = q;
            }
        }
        else
        {
            p.len = g.cycle > 0 ? std::clamp (g.cycle, 3, kMaxSteps) : goodCycle (role, rng);
            const int hits = std::clamp ((int) std::lround (target * p.len + rng.bi() * 0.6f), 1, std::max (1, p.len - 1));
            bool h[kMaxSteps] {};
            // rotation som undviker ettan för hats/bas (offbeat-känsla)
            int rot = rng.below (p.len);
            euclid (hits, p.len, rot, h);
            if ((role == Role::Tick || role == Role::Bas) && h[0] && rng.chance (0.75f))
            {
                bool h2[kMaxSteps] {};
                for (int i = 0; i < p.len; ++i) h2[(i + 2) % p.len] = h[i];
                std::memcpy (h, h2, sizeof (h));
            }
            for (int i = 0; i < p.len; ++i) p.steps[i].on = h[i];
            // spökslag på några
            for (int i = 0; i < p.len; ++i) if (p.steps[i].on && rng.chance (0.18f)) p.steps[i].ghost = 1;
        }
        bool hb[kMaxSteps] {}, gb[kMaxSteps] {};
        p.toBools (hb, gb);
        if (rhythmIsMusical (role, hb, gb, p.len)) break;
    }
    // ljud, tonhöjd, riktning
    for (int i = 0; i < p.len; ++i)
    {
        auto& s = p.steps[i];
        s.span = palette[rng.below (paletteSize)];
        s.pitch = pickPitch (role, rng);
        s.rev = (role == Role::Spoke ? rng.chance (0.6f) : rng.chance (g.reverse * 0.8f)) ? 1 : 0;
    }
    if (role == Role::Bas)
        for (int i = 0; i < p.len; ++i) if (i % 4 == 0 && p.steps[i].on && ! p.steps[i].ghost) p.steps[i].ghost = 1; // bas på kicken blir spökslag
    return p;
}

// ------------------------------------------------------------ mutationer
struct LaneMemory
{
    Pattern mem[kMem];
    int count = 0, head = 0;
    void push (const Pattern& p) { mem[head] = p; head = (head + 1) % kMem; count = std::min (count + 1, kMem); }
    const Pattern* pick (Rng& rng) const { if (count < 2) return nullptr; return &mem[(head - 2 - rng.below (count - 1) + kMem * 2) % kMem]; }
    void clear() { count = 0; head = 0; }
};

// En liten, musikalisk förändring. Returnerar true om något ändrades.
inline bool mutate (int lane, Pattern& p, LaneMemory& memory, const LaneGen& g, Rng& rng)
{
    if (lane == LKick) return false;
    const Role role = roleOf (lane);
    const Pattern before = p;
    const float target = targetDensity (role, g.density) * (float) p.len;
    const int hits = p.hits();

    for (int attempt = 0; attempt < 4; ++attempt)
    {
        p = before;
        // viktade val
        float w[8] = { 20, 20, 15, 12, 12, 8, 8, 5 };
        if (hits > target + 1.5f) { w[3] = 2; w[4] = 28; }
        if (hits < target - 1.5f) { w[3] = 28; w[4] = 2; }
        if (role != Role::Bas && role != Role::Ton && role != Role::Rost && role != Role::Spoke) w[6] = 0;
        if (memory.count < 3) w[7] = 0;
        float tot = 0; for (float v : w) tot += v;
        float u = rng.uni() * tot; int op = 0;
        while (op < 7 && u > w[op]) { u -= w[op]; ++op; }

        auto randomHit = [&] () -> int { int c = 0, idx[kMaxSteps]; for (int i = 0; i < p.len; ++i) if (p.steps[i].on) idx[c++] = i; return c ? idx[rng.below (c)] : -1; };
        auto randomEmpty = [&] () -> int { int c = 0, idx[kMaxSteps]; for (int i = 0; i < p.len; ++i) if (! p.steps[i].on) idx[c++] = i; return c ? idx[rng.below (c)] : -1; };

        switch (op)
        {
            case 0: // flytta ett slag en 16-del
            {
                const int i = randomHit(); if (i < 0) break;
                const int j = (i + (rng.chance (0.5f) ? 1 : p.len - 1)) % p.len;
                if (p.steps[j].on) break;
                std::swap (p.steps[i], p.steps[j]);
                break;
            }
            case 1: // byt spån mot ett syskon
            {
                const int i = randomHit(); if (i < 0) break;
                const int d = 1 + rng.below (3);
                p.steps[i].span = (uint16_t) (p.steps[i].span + (rng.chance (0.5f) ? d : -d));
                // ibland hela motivet (alla slag med samma spån)
                if (rng.chance (0.35f))
                {
                    const uint16_t old = before.steps[i].span;
                    for (int k = 0; k < p.len; ++k) if (p.steps[k].span == old) p.steps[k].span = p.steps[i].span;
                }
                break;
            }
            case 2: // spökslag av/på
            {
                const int i = randomHit(); if (i < 0) break;
                p.steps[i].ghost ^= 1;
                break;
            }
            case 3: // lägg till ett slag (ofta som spökslag)
            {
                const int i = randomEmpty(); if (i < 0) break;
                const int src = randomHit();
                p.steps[i] = src >= 0 ? p.steps[src] : Step {};
                p.steps[i].on = 1; p.steps[i].ghost = rng.chance (0.55f) ? 1 : 0; p.steps[i].accent = 0;
                break;
            }
            case 4: // ta bort ett slag
            {
                if (hits <= 1) break;
                const int i = randomHit(); if (i < 0) break;
                p.steps[i].on = 0;
                break;
            }
            case 5: // filtret öppnas/stängs lite
                p.tone = clampf (p.tone + (rng.chance (0.5f) ? 0.12f : -0.12f), -0.4f, 0.4f);
                break;
            case 6: // tonhöjd
            {
                const int i = randomHit(); if (i < 0) break;
                p.steps[i].pitch = pickPitch (role, rng);
                break;
            }
            case 7: // återvänd till en gammal variant
                if (auto* old = memory.pick (rng)) p = *old;
                break;
            default: break;
        }
        // mikroförskjutning ibland (bara lite, och aldrig på ettan)
        if (rng.chance (0.12f))
        {
            const int i = randomHit();
            if (i > 0) p.steps[i].micro = (int8_t) clampf ((float) p.steps[i].micro + rng.bi() * 6.0f, -12.0f, 18.0f);
        }
        bool hb[kMaxSteps] {}, gb[kMaxSteps] {};
        p.toBools (hb, gb);
        if (rhythmIsMusical (role, hb, gb, p.len)) { memory.push (before); return true; }
    }
    p = before;
    return false;
}

// ------------------------------------------------------------ rullen
struct LaneRoll
{
    Pattern base, cur;
    LaneMemory memory;
    uint32_t seed = 1;
    int64_t baseBar = 0;
};

struct RollSnapshot
{
    Pattern cur[kLanes];
    uint32_t seed[kLanes] {};
};

class Roll
{
public:
    LaneRoll lanes[kLanes];
    int64_t appliedBar = -1;     // senaste takt vars mutationer är gjorda

    void init (const LaneGen* g, uint32_t seed)
    {
        for (int i = 0; i < kLanes; ++i) regen (i, g[i], hashMix (seed, (uint32_t) i), 0);
        appliedBar = -1;
    }

    void regen (int lane, const LaneGen& g, uint32_t seed, int64_t atBar)
    {
        auto& L = lanes[lane];
        L.seed = seed;
        L.base = generate (lane, g, seed);
        L.cur = L.base;
        L.baseBar = atBar;
        L.memory.clear();
    }

    // ARV: nytt mönster som ärver det gamla (flera mutationer i rad)
    void inherit (int lane, const LaneGen& g, uint32_t seed, int64_t atBar)
    {
        auto& L = lanes[lane];
        Rng rng (seed);
        Pattern p = L.cur;
        LaneMemory m;
        for (int k = 0; k < 4; ++k) mutate (lane, p, m, g, rng);
        L.seed = seed; L.base = p; L.cur = p; L.baseBar = atBar; L.memory.clear();
    }

    static float mutationChance (float drift, float energyMul) { return clampf (drift * drift * energyMul, 0.0f, 1.0f); }

    // Gör mutationerna för takterna (appliedBar, bar].
    void advanceTo (int64_t bar, const LaneGen* g, float energyMul)
    {
        if (bar <= appliedBar) return;
        int64_t from = appliedBar + 1;
        if (bar - from > 4096) from = bar - 4096;
        for (int64_t b = from; b <= bar; ++b) applyBar (b, g, energyMul);
        appliedBar = bar;
    }

    // Efter ett hopp i tiden: bygg om från grunden så att samma ställe låter likadant.
    void rebuild (int64_t bar, const LaneGen* g, float energyMul)
    {
        for (int i = 0; i < kLanes; ++i)
        {
            if (g[i].frozen) continue;
            auto& L = lanes[i];
            L.cur = L.base; L.memory.clear();
        }
        int64_t minBase = bar;
        for (auto& L : lanes) minBase = std::min (minBase, L.baseBar);
        appliedBar = std::max<int64_t> (minBase, bar - 4096) - 1;
        advanceTo (bar, g, energyMul);
    }

    RollSnapshot snapshot() const
    {
        RollSnapshot s;
        for (int i = 0; i < kLanes; ++i) { s.cur[i] = lanes[i].cur; s.seed[i] = lanes[i].seed; }
        return s;
    }
    void restore (const RollSnapshot& s, int64_t atBar, const LaneGen* g)
    {
        for (int i = 0; i < kLanes; ++i)
        {
            if (g[i].frozen) continue;
            auto& L = lanes[i];
            L.base = s.cur[i]; L.cur = s.cur[i]; L.seed = s.seed[i]; L.baseBar = atBar; L.memory.clear();
        }
    }

private:
    void applyBar (int64_t b, const LaneGen* g, float energyMul)
    {
        for (int i = 1; i < kLanes; ++i)
        {
            auto& L = lanes[i];
            if (g[i].frozen || b <= L.baseBar) continue;
            Rng rng (hashMix (L.seed, (uint32_t) (b & 0xffffffff), (uint32_t) i, 0xd1f7));
            if (rng.uni() < mutationChance (g[i].drift, energyMul))
                mutate (i, L.cur, L.memory, g[i], rng);
        }
    }
};
} // namespace sp
