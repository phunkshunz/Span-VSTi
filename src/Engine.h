#pragma once

// SPÅN – ljudmotorn: schemaläggning i takt, KICK, BAS, spånspåren,
// golvgaranti, Bågen, Lyssnaren och GULD. Allt i ljudtråden: inga lås,
// inga allokeringar efter prepare().

#include <juce_core/juce_core.h>
#include "Roll.h"
#include "Guld.h"

namespace sp
{
using namespace mh;

// ------------------------------------------------------------ parametrar
struct LaneParams
{
    float niva = 0.7f, drift = 0.3f, tathet = 0.5f, farg = 0.0f;
    bool frys = false, tyst = false;
    int steg = 0;            // 0 = auto
    float ton = 0.0f, langd = 1.0f, bakl = 0.0f, pan = 0.3f;
    int age = -1;            // -1 = global
    int lada = -1;           // -1 = auto
};

struct EngineParams
{
    int key = 9, scale = 0, dna = 3;
    float svang = 0.7f, bage = 0.0f;
    int bageMinutes = 10, ettanBars = 8, age = 1;
    float skiva = 0.15f, band = 0.25f, glid = 0.35f, out = 1.0f;
    bool followMidi = true;
    float svar = 0.0f;       // SVAR: spånspåren viker undan för sidokedjan
    float kTon = 50.0f, kLangd = 0.32f, kKlick = 0.35f, kDriv = 0.3f;
    LaneParams lane[kLanes];
};

inline int snapToScale (int semis, int scale)
{
    static constexpr int counts[] = {7,7,7,5,2};
    static constexpr int scales[5][7] = {
        { 0, 2, 3, 5, 7, 8, 10 },   // MOLL
        { 0, 2, 3, 5, 7, 9, 10 },   // DORISK
        { 0, 1, 3, 5, 7, 8, 10 },   // FRYGISK
        { 0, 3, 5, 7, 10 },         // MOLLPENTA
        { 0, 7 },                   // KVINT
    };
    const auto& s = scales[(size_t) std::clamp (scale, 0, 4)];
    const int oct = (int) std::floor (semis / 12.0);
    const int r = semis - oct * 12;
    int best = s[0], bd = 99;
    for (int i=0; i<counts[std::clamp(scale,0,4)]; ++i) { const int d=s[i]; const int dd = std::abs (d - r); if (dd < bd) { bd = dd; best = d; } }
    if (12 - r < bd) best = 12;   // närmare nästa oktav
    return oct * 12 + best;
}

// Bågen: energi 0..1 över tid (intro, topp, break, tillbaka, outro).
inline float arcCurve (float x)
{
    x = x - std::floor (x);
    struct P { float x, y; };
    static const P pts[] = { { 0.0f, 0.22f }, { 0.12f, 0.5f }, { 0.28f, 0.82f }, { 0.4f, 0.68f }, { 0.55f, 0.95f },
                             { 0.7f, 1.0f }, { 0.76f, 0.35f }, { 0.84f, 0.55f }, { 0.9f, 0.98f }, { 0.97f, 0.5f }, { 1.0f, 0.22f } };
    for (int i = 0; i < 10; ++i)
        if (x <= pts[i + 1].x)
        {
            const float t = (x - pts[i].x) / (pts[i + 1].x - pts[i].x);
            const float s = 0.5f - 0.5f * std::cos (t * kPi);
            return lerpf (pts[i].y, pts[i + 1].y, s);
        }
    return 0.22f;
}

// I vilken ordning spåren kommer in när energin stiger (KICK alltid först).
inline int lanePriority (int lane)
{
    static const int prio[kLanes] = { 0, 2, 3, 1, 5, 6, 4, 7 };   // KICK, TICK, BAS, KLICK, LUFT, RÖST, TON, SPÖKE
    return prio[lane];
}
inline int laneBand (int lane)
{
    static const int band[kLanes] = { 0, 0, 1, 2, 1, 1, 2, 1 };
    return band[lane];
}

// ------------------------------------------------------------ KICK
struct Kick
{
    float sr = 48000, t = 1e9f, vel = 0, ph = 0;
    Rng nz { 909 };
    OnePole clickHp;
    float env = 0, pA = 0, pB = 0, cl = 0, amp = 0;
    float kA = 0, kB = 0, kC = 0, kAtt = 0;
    void prepare (float s)
    {
        sr = s; clickHp.setCutoff (1800.0f, s);
        kA = std::exp (-1.0f / (0.011f * s)); kB = std::exp (-1.0f / (0.045f * s)); kC = std::exp (-1.0f / (0.0025f * s));
        kAtt = 1.0f / (0.0006f * s);
    }
    void trigger (float v) { t = 0; vel = v; ph = 0; pA = 1; pB = 1; cl = 1; amp = 1; env = 0; }
    float tick (float freq, float len, float click, float drive)
    {
        if (t > 3.0f) { env = 0; return 0.0f; }
        const float f = freq * (1.0f + 3.2f * pA + 0.6f * pB);
        pA *= kA; pB *= kB; cl *= kC;
        ph += f / sr; if (ph >= 1.0f) ph -= 1.0f;
        if ((((int) (t * sr)) & 31) == 0) decay = std::exp (-1.0f / ((0.06f + len * 0.5f) * sr));
        amp *= decay;
        env = amp * std::min (1.0f, t * sr * kAtt);
        float v = fastSin (ph) * env;
        v += clickHp.hp (nz.bi()) * click * 0.6f * cl;
        v = tanhFast (v * (1.0f + 2.5f * drive)) / (1.0f + 0.9f * drive);
        t += 1.0f / sr;
        return v * vel;
    }
    float decay = 0.9999f;
    // sinus för fas 0..1 (parabelapproximation, tillräcklig för en kick)
    static float fastSin (float p)
    {
        float x = p < 0.5f ? p : p - 1.0f;      // -0.5..0.5
        x *= kTwoPi;
        const float y = 1.27323954f * x - 0.405284735f * x * std::fabs (x);
        return 0.225f * (y * std::fabs (y) - y) + y;
    }
};

// ------------------------------------------------------------ BAS
struct Bass
{
    float sr = 48000;
    float freq = 55, targetFreq = 55, glideCoef = 0;
    float ph = 0, env = 0, vel = 0;
    int gate = 0;
    bool on = false;
    float bend = 0, bendTarget = 0;
    unsigned ctr = 0;
    float bendRatio = 1.0f;
    Svf filt;
    void prepare (float s) { sr = s; glideCoef = 1.0f - std::exp (-1.0f / (0.03f * s)); filt.set (400.0f, 0.9f, s); }
    void noteOn (float midi, float v, int gateSamples)
    {
        targetFreq = midiToHz (midi);
        if (! on || env < 0.02f) freq = targetFreq;
        vel = v; gate = gateSamples; on = true;
    }
    float tick (float farg, float drive)
    {
        if (! on && env < 1.0e-5f) return 0.0f;
        freq += glideCoef * (targetFreq - freq);
        bend += (bendTarget - bend) * (std::fabs (bendTarget) > 0.01f ? 1.0f / (0.6f * sr) : 1.0f / (0.04f * sr));
        if ((ctr & 15) == 0) bendRatio = semiToRatio (bend);
        const float f = freq * bendRatio;
        ph += f / sr; if (ph >= 1.0f) ph -= 1.0f;
        if (gate > 0) { --gate; env += (1.0f - env) * 0.02f; }
        else { on = false; env *= 0.9992f; }
        const float sine = std::sin (kTwoPi * ph);
        const float tri = 4.0f * std::fabs (ph - 0.5f) - 1.0f;
        const float bright = clampf (0.5f + 0.5f * farg, 0, 1);
        float v = lerpf (sine, tri, bright * 0.6f);
        if ((++ctr & 15) == 0) filt.set (120.0f + 1600.0f * bright * bright + 600.0f * env * bright, 0.9f, sr);
        v = filt.lp (v + tanhFast (v * 3.0f) * 0.25f * bright);
        v = tanhFast (v * (1.0f + drive)) / (1.0f + 0.3f * drive);
        return v * env * vel;
    }
};

// ------------------------------------------------------------ spånröst
struct Voice
{
    const Span* s = nullptr;
    const Bank* owner = nullptr;
    float previousL=0, previousR=0, stolenL=0, stolenR=0; int stealFade=0;
    double pos = 0, inc = 1;
    float gain = 0, pl = 0.7f, pr = 0.7f;
    int gate = 0, fade = 0, age = 0;
    bool rev = false, active = false, dying = false;
    void start (const Span* sp, double rate, float g, float pan, int gateSamples, bool reverse)
    {
        if (active) { stolenL=previousL; stolenR=previousR; stealFade=96; }
        s = sp; inc = rate; gain = g; rev = reverse;
        pos = reverse ? (double) sp->length() - 1.0 : 0.0;
        gate = gateSamples; fade = 0; age = 0; active = true; dying = false;
        pl = std::cos (pan * kPi * 0.5f); pr = std::sin (pan * kPi * 0.5f);
    }
    void kill() { if (active) { dying = true; fade = 96; } }
    void render (float* L, float* R, int n)
    {
        if (! active) return;
        const int len = s->length();
        const float* sl = s->l.data(); const float* sr = s->r.data();
        for (int i = 0; i < n; ++i)
        {
            if (pos < 0 || pos > len-1 || len<2) { active=false; return; }
            const int i0=(int)std::floor(pos);
            const float f=(float)(pos-i0);
            auto interp=[&](const float* x) {
                const float y0=x[std::max(0,i0-1)],y1=x[i0],y2=x[std::min(len-1,i0+1)],y3=x[std::min(len-1,i0+2)];
                return y1+0.5f*f*(y2-y0+f*(2*y0-5*y1+4*y2-y3+f*(3*(y1-y2)+y3-y0)));
            };
            float a=interp(sl), b=interp(sr);
            float g = gain;
            if (dying) { g *= (float) fade / 96.0f; if (--fade <= 0) { active = false; return; } }
            else if (gate > 0) { if (--gate == 0) { dying = true; fade = 96; } }
            if (age < 32) g *= (float) age / 32.0f;
            ++age;
            const float edge=(float)std::min(pos, len-1-pos)/std::max(1.0,inc*32.0);
            g *= std::clamp(edge,0.0f,1.0f);
            previousL=a*g*pl; previousR=b*g*pr;
            const float fadeOld=stealFade>0 ? (float)stealFade--/96.0f : 0;
            L[i]+=previousL+stolenL*fadeOld; R[i]+=previousR+stolenR*fadeOld;
            pos += rev ? -inc : inc;
        }
    }
};

// ------------------------------------------------------------ vy för GUI
struct View
{
    Pattern cur[kLanes];
    float stepPos[kLanes] {};    // var spelhuvudet står i mönstret (steg, med decimaler)
    float level[kLanes] {};      // nivåmätare
    float laneGain[kLanes] {};   // Bågen/LUCKA-gain 0..1
    float hitFlash[kLanes] {};
    float energy = 1, sixteenth = 0;
    int64_t bar = 0;
    int history = 0;
    int bankCount[kAllBoxes] {};
    float bankWave[kAllBoxes][32]{};
    bool playing = false;
};

struct SavedLane { Pattern base; uint32_t seed = 1; int64_t baseBar = 0; };
struct SavedRoll { SavedLane lane[kLanes]; uint32_t masterSeed = 1; };

// ------------------------------------------------------------ kommandon
enum class Cmd { NextAll, NextLane, Back, Bookmark, Recall, Load };
struct Command { Cmd type; int lane = 0; uint32_t seed = 0; int index = 0; };

class Engine
{
public:
    static constexpr int kChunk = 256;
    static constexpr int kVoices = 6;
    static constexpr int kMaxBookmarks = 32;

    Engine() { fifo.setTotalSize (256); }

    void prepare (double sampleRate, int guldMinutes)
    {
        sr=(float)sampleRate;
        kick=Kick{};bass=Bass{};wasPlaying=false;wrapPending=false;
        for(int l=0;l<kLanes;++l)for(int i=0;i<kVoices;++i){voices[l][i]=Voice{};voiceBanks[l][i].store(nullptr);}
        kick.prepare (sr); bass.prepare (sr);
        for (int i = 0; i < kLanes; ++i)
        {
            laneL[i].assign (kChunk, 0.0f); laneR[i].assign (kChunk, 0.0f);
            fx[i].hpL.set (110.0f, 0.7f, sr); fx[i].hpR.set (110.0f, 0.7f, sr);
            fx[i].ageL.prepare (sr); fx[i].ageR.prepare (sr);
            fx[i].hpL.reset(); fx[i].hpR.reset(); fx[i].lpL.reset(); fx[i].lpR.reset();
            meter[i].set (1.0f, 120.0f, sr);
        }
        tapeL.prepare (sr); tapeR.prepare (sr);
        vinyl.prepare (sr);
        mono.prepare (sr);
        limiter.prepare (sr);
        wowDelay[0].prepare ((int) (sr * 0.02f)); wowDelay[1].prepare ((int) (sr * 0.02f));
        wow.setRate (0.55f, sr); wow.seed (31);
        duckEnv.set (0.5f, 140.0f, sr);
        svarEnv.set (3.0f, 160.0f, sr);
        sideRec.prepare (sampleRate, 1);
        midiCount = 0;
        guld.prepare (sampleRate, guldMinutes);
        pendingCount = 0;
        needRebuild = true;
        if (! initialised)
        {
            EngineParams p;
            LaneGen g[kLanes]; makeGen (p, g);
            roll.init (g, masterSeed);
            initialised = true;
        }
        {const juce::SpinLock::ScopedLockType guard(saveLock);saved.masterSeed=masterSeed;
            for(int i=0;i<kLanes;++i){saved.lane[i].base=roll.lanes[i].base;saved.lane[i].seed=roll.lanes[i].seed;saved.lane[i].baseBar=roll.lanes[i].baseBar;}}
    }

    static constexpr int latency() { return Limiter::latency(); }

    // ---- delat med GUI/bakgrund
    std::atomic<const Bank*> bank { nullptr };
    std::atomic<const Bank*> readingBank { nullptr };
    std::atomic<const Bank*> voiceBanks[kLanes][kVoices] {};
    bool usesBank(const Bank* b) const noexcept {
        if(readingBank.load()==b) return true;
        for(auto& lane:voiceBanks) for(auto& slot:lane) if(slot.load()==b)return true;
        return false;
    }
    void transportWrap() noexcept { wrapPending=true; }
    GuldRecorder guld;
    std::atomic<int> heldNote { -1 };
    GuldRecorder sideRec;                       // SIDOKEDJA: senaste minuten av det som kommer in
    std::atomic<float> sideLevel { 0.0f };      // för panelen

    // MIDI-slag från processBlock (samma tråd som process): lane, ton (-1 = spårets eget), styrka, offset i blocket
    void midiHit (int lane, int note, float vel, int offset)
    {
        if (midiCount >= (int) midiHits.size()) return;
        midiHits[(size_t) midiCount++] = { lane, note, vel, offset };
    }

    bool push (const Command& c)
    {
        const juce::SpinLock::ScopedLockType sl (pushLock);   // flera GUI-anrop: lås bara på skrivarsidan
        int s1, n1, s2, n2;
        fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 + n2 < 1) return false;
        commands[(size_t) (n1 > 0 ? s1 : s2)] = c;
        fifo.finishedWrite (1);
        return true;
    }

    // EGEN groove (skrivs från bakgrund/GUI)
    void setCustomDna (const Dna& d)
    {
        const juce::SpinLock::ScopedLockType guard(dnaLock);
        const int next = 1 - customActive.load();
        customDna[next] = d;
        customActive.store (next);
    }
    Dna getCustomDna() const { const juce::SpinLock::ScopedLockType guard(dnaLock); return customDna[customActive.load()]; }

    // sparat läge
    void setLoadState(const SavedRoll& state) {
        const juce::SpinLock::ScopedLockType guard(pushLock);
        int s1,n1,s2,n2;fifo.prepareToWrite(1,s1,n1,s2,n2);
        if(n1+n2<1)return;const int slot=n1?s1:s2;
        loadSlots[(size_t)slot]=state;commands[(size_t)slot]={Cmd::Load};fifo.finishedWrite(1);
    }
    SavedRoll saveState() const
    {
        const juce::SpinLock::ScopedLockType sl (saveLock);
        return saved;
    }

    bool readView (const std::function<void (const View&)>& fn) const
    {
        View copy;
        {const juce::SpinLock::ScopedLockType guard(viewLock);copy=view;}
        fn(copy);return true;
    }

    // bokmärken
    struct BookmarkInfo { uint64_t pos = 0; bool used = false; };
    BookmarkInfo bookmarkInfo (int i) const { return { bmPos[i].load(), bmUsed[i].load() }; }

    std::atomic<int64_t> currentBar { 0 };
    std::atomic<bool> isPlaying { false };

    // ---- ljudtråden
    void process (const EngineParams& p, double bpm, double ppq, bool playing, float* outL, float* outR, int n,
                  const float* inL = nullptr, const float* inR = nullptr, int blockOffset=0)
    {
        // MIDI-slag blir vanliga händelser, på exakt rätt sampel
        for (int i = 0; i < midiCount; ++i)
        {
            const auto& h = midiHits[(size_t) i];
            if(h.offset<blockOffset || h.offset>=blockOffset+n)continue;
            if (pendingCount >= (int) pending.size()) break;
            auto& e = pending[(size_t) pendingCount++];
            e = Pending();
            e.when = sampleClock + juce::jlimit (0, std::max (0, n - 1), h.offset-blockOffset);
            e.live=true; e.lane = h.lane; e.vel = h.vel; e.liveNote = h.note;
            e.step.span = lastSpan[h.lane] != 0xffff ? lastSpan[h.lane] : 0;
            e.k16 = (int) (sampleClock & 0x7fffffff);
            e.gateMul = (float) (sr * 60.0 / bpm / 4.0);
        }
        int remaining=0; for(int i=0;i<midiCount;++i)if(midiHits[i].offset>=blockOffset+n)midiHits[remaining++]=midiHits[i]; midiCount=remaining;
        int done = 0;
        while (done < n)
        {
            const int m = std::min (kChunk, n - done);
            const double ppqChunk = ppq + (double) done * bpm / 60.0 / sr;
            scL = inL != nullptr ? inL + done : nullptr;
            scR = inR != nullptr ? inR + done : (inL != nullptr ? inL + done : nullptr);
            processChunk (p, bpm, ppqChunk, playing, outL + done, outR + done, m);
            done += m;
        }
        scL = scR = nullptr;
    }

private:
    struct LaneFx
    {
        Svf hpL, hpR, lpL, lpR;
        AgeProc ageL, ageR;
    };

    struct Pending
    {
        int64_t when = 0;
        int lane = 0;
        Step step;
        float vel = 1, semis = 0, gateMul = 1;
        bool rev = false, live = false;
        int k16 = 0;
        int liveNote = -1;    // MIDI: spela exakt den här tonen (-1 = mönstrets ton)
    };

    void makeGen (const EngineParams& p, LaneGen* g) const
    {
        for (int i = 0; i < kLanes; ++i)
        {
            const auto& L = p.lane[i];
            g[i].density = L.tathet; g[i].cycle = L.steg; g[i].drift = L.drift; g[i].reverse = L.bakl; g[i].frozen = L.frys;
        }
    }

    float energyFor (const EngineParams& p, int64_t bar, double bpm) const
    {
        if (p.bage <= 0.001f) return 1.0f;
        const double secs = (double) bar * 4.0 * 60.0 / bpm;
        const float x = (float) (secs / (p.bageMinutes * 60.0));
        return lerpf (1.0f, arcCurve (x), p.bage);
    }

    // LUCKA: ett spår tystas en stund. Tillståndslös, så att den blir likadan vid omspelning.
    bool luckaMuted (const EngineParams& p, int lane, int64_t bar) const
    {
        if (lane == LKick || p.bage <= 0.001f) return false;
        const int64_t blk = bar / 8;
        for (int64_t b = std::max<int64_t> (0, blk - 2); b <= blk; ++b)
        {
            const uint32_t h = hashMix (masterSeed, (uint32_t) b, 0x1ac4a);
            if (hashFloat (h) < 0.32f * p.bage)
            {
                const int chosen = 1 + (int) (hash32 (h) % (kLanes - 1));
                static const int lens[] = { 4, 8, 8, 16 };
                const int len = lens[hash32 (h ^ 0x55) % 4];
                const int64_t start = b * 8;
                if (chosen == lane && bar >= start && bar < start + len) return true;
            }
        }
        return false;
    }

    void onBar (const EngineParams& p, int64_t bar, double bpm, const LaneGen* g)
    {
        energy = energyFor (p, bar, bpm);
        const float driftMul = lerpf (0.35f, 1.4f, energy);
        const bool changedBefore = bar % 8 == 0;
        if (changedBefore) pushHistory();   // var 8:e takt sparas läget så TILLBAKA kan nå det
        roll.advanceTo (bar, g, driftMul);
        for (int i = 0; i < kLanes; ++i)
        {
            const float thresh = (float) lanePriority (i) * 0.115f;
            const bool on = i == LKick || energy >= thresh + 0.05f;
            laneTarget[i] = (on && ! luckaMuted (p, i, bar)) ? 1.0f : 0.0f;
        }
        currentBar.store (bar);
    }

    void handleJump (const EngineParams& p, double ppq, double bpm, const LaneGen* g)
    {
        // A live hit was queued with this block's original sample offset; retain it.
        int kept=0;
        for(int i=0;i<pendingCount;++i) if(pending[i].live) pending[kept++]=pending[i];
        pendingCount=kept;
        const double k16 = ppq * 4.0;
        nextK = (int64_t) std::ceil (k16 - 1.0e-5);
        const int64_t bar = (int64_t) std::floor ((double) (nextK) / 16.0);
        roll.rebuild (std::max<int64_t> (0, bar), g, lerpf (0.35f, 1.4f, energyFor (p, bar, bpm)));
        onBar (p, std::max<int64_t> (0, bar), bpm, g);
        if (!wasPlaying) for (int i = 0; i < kLanes; ++i) laneGain[i] = laneTarget[i];
    }

    void pushHistory()
    {
        if (histCount > 0)
        {
            const auto& last = history[(size_t) ((histHead - 1 + kMem) % kMem)];
            bool same = true;
            for (int i = 0; i < kLanes && same; ++i) same = std::memcmp (&last.cur[i], &roll.lanes[i].cur, sizeof (Pattern)) == 0;
            if (same) return;
        }
        history[(size_t) histHead] = roll.snapshot();
        histHead = (histHead + 1) % kMem;
        histCount = std::min (histCount + 1, kMem);
    }

    void runCommands (const EngineParams& p, const LaneGen* g)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [&] (const Command& c,int slot)
        {
            const int64_t bar = std::max<int64_t> (0, currentBar.load());
            bool anyFrozen = false;
            for (int i = 1; i < kLanes; ++i) anyFrozen |= p.lane[i].frys;
            switch (c.type)
            {
                case Cmd::NextAll:
                    pushHistory();
                    masterSeed = c.seed;
                    for (int i = 1; i < kLanes; ++i)
                    {
                        if (p.lane[i].frys) continue;
                        const uint32_t s = hashMix (c.seed, (uint32_t) i);
                        if (anyFrozen) roll.inherit (i, g[i], s, bar);   // ARV: frysta spår ger känslan
                        else roll.regen (i, g[i], s, bar);
                    }
                    roll.appliedBar = bar;
                    break;
                case Cmd::NextLane:
                    if (c.lane <= 0 || c.lane >= kLanes) break;
                    pushHistory();
                    if (p.lane[c.lane].frys) roll.inherit (c.lane, g[c.lane], c.seed, bar);   // håll FRYS + NÄSTA = ARV
                    else roll.regen (c.lane, g[c.lane], c.seed, bar);
                    break;
                case Cmd::Back:
                    if (histCount > 0)
                    {
                        histHead = (histHead - 1 + kMem) % kMem; --histCount;
                        roll.restore (history[(size_t) histHead], bar, g);
                        roll.appliedBar = bar;
                    }
                    break;
                case Cmd::Bookmark:
                {
                    const int i = c.index % kMaxBookmarks;
                    bookmarks[(size_t) i] = roll.snapshot();
                    bmPos[i].store (guld.totalWritten()); bmUsed[i].store (true);
                    break;
                }
                case Cmd::Recall:
                {
                    const int i = c.index % kMaxBookmarks;
                    if (! bmUsed[i].load()) break;
                    pushHistory();
                    roll.restore (bookmarks[(size_t) i], bar, g);
                    roll.appliedBar = bar;
                    break;
                }
                case Cmd::Load:
                    const auto& loadSlot=loadSlots[(size_t)slot];
                    masterSeed = loadSlot.masterSeed;
                    for (int i = 0; i < kLanes; ++i)
                    {
                        auto& L = roll.lanes[i];
                        L.base = loadSlot.lane[i].base; L.cur = L.base; L.seed = loadSlot.lane[i].seed;
                        L.baseBar = loadSlot.lane[i].baseBar; L.memory.clear();
                    }
                    roll.appliedBar = -1;
                    needRebuild = true;
                    break;
            }
        };
        for (int i = 0; i < n1; ++i) run(commands[(size_t)(s1+i)],s1+i);
        for (int i = 0; i < n2; ++i) run(commands[(size_t)(s2+i)],s2+i);
        fifo.finishedRead(n1+n2);
    }

    // schemalägg alla slag för 16-delen k
    void scheduleSixteenth (const EngineParams& p, int64_t k, double ppqChunk, double samplesPer16, int64_t chunkStartSample, const Dna& dna)
    {
        const int pos16 = (int) (((k % 16) + 16) % 16);
        const int64_t bar = (int64_t) std::floor ((double) k / 16.0);
        const int64_t phaseStart = p.ettanBars > 0 ? (int64_t) std::floor ((double) k / (16.0 * p.ettanBars)) * 16 * p.ettanBars : 0;
        const double sampleAt16 = (double) chunkStartSample + ((double) k - ppqChunk * 4.0) * samplesPer16;

        struct Hit { int lane; float vel; Step step; float semis; bool rev; };
        Hit hits[kLanes]; int nh = 0;

        for (int lane = 0; lane < kLanes; ++lane)
        {
            const auto& lp = p.lane[lane];
            if (lp.tyst || lp.niva <= 0.0001f) continue;
            const auto& pat = roll.lanes[lane].cur;
            const int idx = (int) (((k - phaseStart) % pat.len + pat.len) % pat.len);
            Step st = pat.steps[idx];
            Rng rng (hashMix (masterSeed, (uint32_t) (k & 0xffffffff), (uint32_t) lane, 0x5eed));
            if (! st.on)
            {
                // DNA-spökslag på hats och klick
                if ((lane == LTick || lane == LKlick) && rng.uni() < dna.ghost[pos16] * p.svang * 0.8f && lastSpan[lane] != 0xffff)
                { st.on = 1; st.ghost = 1; st.span = lastSpan[lane]; }
                else continue;
            }
            lastSpan[lane] = st.span;
            float vel = st.accent ? 1.0f : (st.ghost ? 0.38f : 0.78f);
            if (lane != LKick) vel *= lerpf (1.0f, 0.55f + 0.5f * dna.vel[pos16], clampf (p.svang, 0, 1));
            const bool rev = st.rev || (lp.bakl > 0 && rng.uni() < lp.bakl * 0.6f);
            hits[nh++] = { lane, vel, st, 0.0f, rev };
        }

        // Lyssnaren: fler än två spår i samma band samtidigt -> det minst viktiga sänks
        int bandCount[3] {};
        for (int i = 0; i < nh; ++i) ++bandCount[laneBand (hits[i].lane)];
        for (int b = 1; b < 3; ++b)
            if (bandCount[b] > 2)
            {
                int left = bandCount[b] - 2;
                for (int pr = kLanes - 1; pr >= 0 && left > 0; --pr)
                    for (int i = 0; i < nh; ++i)
                        if (lanePriority (hits[i].lane) == pr && laneBand (hits[i].lane) == b) { hits[i].vel *= 0.7f; --left; }
            }

        for (int i = 0; i < nh; ++i)
        {
            const auto& h = hits[i];
            float off = 0.0f;
            if (h.lane != LKick)
            {
                off = dna.offset[pos16] * p.svang * (h.lane == LBas ? 0.5f : 1.0f) + (float) h.step.micro * 0.01f;
                off = clampf (off, -0.45f, 0.45f);
            }
            if (pendingCount >= (int) pending.size()) break;
            auto& e = pending[(size_t) pendingCount++];
            e = Pending{}; e.when = (int64_t) std::llround (sampleAt16 + off * samplesPer16);
            e.lane = h.lane; e.step = h.step; e.vel = h.vel; e.rev = h.rev; e.k16 = (int) (k & 0x7fffffff);
            e.gateMul = (float) samplesPer16;
        }

        // halvstegs-glid för basen inför frasslut
        if (pos16 == 0)
        {
            const uint32_t hp = hashMix (masterSeed, (uint32_t) (bar / 32), 0x9a1d);
            const int phrase = (hp % 3 == 0) ? 16 : ((hp % 3 == 1) ? 8 : 32);
            const bool lastBar = (bar % phrase) == phrase - 1;
            if (lastBar && hashFloat (hashMix (masterSeed, (uint32_t) bar, 0x6114)) < p.glid)
                bass.bendTarget = (hashMix (masterSeed, (uint32_t) bar, 0x51) & 1) ? 1.0f : -1.0f;
            else bass.bendTarget = 0.0f;
        }
    }

    void fire (const EngineParams& p, const Pending& e, const Bank* bk, int sampleOffset)
    {
        const auto& lp = p.lane[e.lane];
        if(lp.tyst || lp.niva<=0.0001f) return;
        const int key = (p.followMidi && heldNote.load() >= 0) ? heldNote.load() % 12 : p.key;
        flash[e.lane] = 1.0f;
        if (e.lane == LKick)
        {
            kick.trigger (e.vel);
            guld.logEvent(LKick,36,e.vel,1,sampleOffset+latency());
            return;
        }
        if (e.lane == LBas)
        {
            const int deg = snapToScale (e.step.pitch, p.scale);
            const float midi = 33.0f + (float) key + (float) deg + lp.ton;   // A1-registret
            const int gate = (int) (e.gateMul * lerpf (0.25f, 3.5f, lp.langd));
            bass.noteOn (midi, e.vel, gate);
            guld.logEvent (LBas, (int) std::lround (midi), e.vel, std::max (1, (int) std::lround (lerpf (0.25f, 3.5f, lp.langd))),sampleOffset+latency());
            return;
        }
        if (bk == nullptr) return;
        int box = lp.lada >= 0 ? lp.lada : defaultBox (e.lane);
        if (bk->count (box) == 0) box = (box == kSpokeBox) ? kBrus : box;
        const Span* s = bk->get (box, e.step.span);
        if (s == nullptr) return;
        float semis = lp.ton;
        int note = 60;
        if (e.liveNote >= 0)
        {
            // MIDI-tangent: exakt den tonen, närmast spånets egen tonhöjd
            const float target = (float) e.liveNote + lp.ton;
            float d = s->midi > 0.0f ? target - s->midi : target - 60.0f;
            while (d > 24.0f) d -= 12.0f;
            while (d < -24.0f) d += 12.0f;
            semis = d;
            note = e.liveNote;
        }
        else if (e.lane == LTon)
        {
            const int deg = snapToScale (e.step.pitch, p.scale);
            const float target = 60.0f + (float) key + (float) deg;
            if (s->midi > 0.0f)
            {
                float d = target - s->midi;
                d -= 12.0f * std::round (d / 12.0f);
                semis += d;
            }
            else semis += (float) deg;
            note = (int) std::lround (target + lp.ton);
        }
        else
        {
            semis += (float) e.step.pitch;
            static const int laneNote[kLanes] = { 36, 33, 37, 42, 60, 60, 46, 50 };
            note = laneNote[e.lane] + (int) std::lround (semis);
        }
        const double rate = (double) s->rate / sr * semiToRatio (clampf (semis, -36.0f, 36.0f));
        const int spanOut = (int) ((double) s->length() / rate);
        const int gate = std::max (64, (int) ((float) spanOut * lerpf (0.08f, 1.0f, lp.langd)));
        const float pan = 0.5f + (hashFloat (hashMix ((uint32_t) e.k16, (uint32_t) e.lane, 0xa7)) - 0.5f) * lp.pan;
        // röstval: ledig, annars äldsta (tonas ut)
        Voice* v = nullptr; Voice* oldest = nullptr;
        for (auto& cand : voices[e.lane])
        {
            if (! cand.active) { v = &cand; break; }
            if (oldest == nullptr || cand.age > oldest->age) oldest = &cand;
        }
        if (v == nullptr) { oldest->kill(); v = nullptr; for (auto& cand : voices[e.lane]) if (! cand.active) { v = &cand; break; } }
        if (v == nullptr) v = oldest;
        // äldre röster i samma spår tonas ner lite, så minimalt förblir minimalt
        v->start (s, rate, e.vel * 0.85f, pan, gate, e.rev);
        v->owner=bk; voiceBanks[e.lane][v-voices[e.lane]].store(bk);
        guld.logEvent(e.lane,note,e.vel,1,sampleOffset+latency());
    }

    void processChunk (const EngineParams& p, double bpm, double ppq, bool playing, float* outL, float* outR, int n)
    {
        LaneGen g[kLanes]; makeGen (p, g);
        runCommands (p, g);
        const Bank* bk;
        do { bk=bank.load(); readingBank.store(bk); } while(bank.load()!=bk);
        const double samplesPer16 = sr * 60.0 / bpm / 4.0;
        const Dna dna = currentDna (p);
        guld.bpm.store (bpm);guld.logTempo(bpm);

        if (playing)
        {
            const bool jumped = ! wasPlaying || std::fabs (ppq - expectedPpq) > 0.05 || needRebuild;
            if (jumped || wrapPending) {
                if(wrapPending && !needRebuild) { // Keep voices/tails and evolving patterns; only restart pending schedule.
                    int kept=0; for(int i=0;i<pendingCount;++i)if(pending[i].live)pending[kept++]=pending[i];
                    pendingCount=kept;
                    nextK=(int64_t)std::ceil(ppq*4.0-1.0e-5);
                    roll.appliedBar=std::max<int64_t>(-1,(int64_t)std::floor(ppq/4.0)-1);
                } else handleJump(p,ppq,bpm,g);
                wrapPending=false; needRebuild=false;
            }
            // schemalägg alla 16-delar vars schemaläggningspunkt (k - 0.5) ligger i chunken
            const double end16 = (ppq + (double) n * bpm / 60.0 / sr) * 4.0;
            while ((double) nextK - 0.5 < end16)
            {
                if (nextK % 16 == 0 && nextK >= 0) onBar (p, nextK / 16, bpm, g);
                scheduleSixteenth (p, nextK, ppq, samplesPer16, sampleClock, dna);
                ++nextK;
            }
        }
        else if (wasPlaying)
        {
            int kept=0; for(int i=0;i<pendingCount;++i)if(pending[i].live)pending[kept++]=pending[i]; pendingCount=kept;
            bass.gate = 0;
        }
        wasPlaying = playing;
        isPlaying.store (playing);
        expectedPpq = ppq + (double) n * bpm / 60.0 / sr;

        for (int i = 0; i < kLanes; ++i) { std::fill (laneL[i].begin(), laneL[i].begin() + n, 0.0f); std::fill (laneR[i].begin(), laneR[i].begin() + n, 0.0f); }

        // dela upp chunken vid varje händelse och rendera spånrösterna i bitar
        int pos = 0;
        while (pos < n)
        {
            // första väntande händelse
            int64_t nextWhen = sampleClock + n;
            for (int i = 0; i < pendingCount; ++i) nextWhen = std::min (nextWhen, pending[(size_t) i].when);
            int segEnd = (int) juce::jlimit<int64_t> (pos, n, nextWhen - sampleClock);
            if (segEnd <= pos)
            {
                // avfyra allt som är dags nu
                for (int i = 0; i < pendingCount;)
                {
                    if (pending[(size_t) i].when <= sampleClock + pos)
                    {
                        fire(p,pending[(size_t)i],bk,pos);
                        pending[(size_t) i] = pending[(size_t) (pendingCount - 1)];
                        --pendingCount;
                    }
                    else ++i;
                }
                continue;
            }
            for (int lane = 2; lane < kLanes; ++lane)
                for (auto& v : voices[lane]) v.render (laneL[lane].data() + pos, laneR[lane].data() + pos, segEnd - pos);
            // kick och bas renderas per sampel nedan, men behöver känna till triggtiden: rendera dem här i segmentet
            for (int i = pos; i < segEnd; ++i)
            {
                const float k = kick.tick (p.kTon, p.kLangd, p.kKlick, p.kDriv);
                laneL[LKick][(size_t) i] += k; laneR[LKick][(size_t) i] += k;
                const float b = bass.tick (p.lane[LBas].farg, 0.4f);
                laneL[LBas][(size_t) i] += b; laneR[LBas][(size_t) i] += b;
            }
            pos = segEnd;
        }

        // spårbussar -> summa
        const float gainCoef = 1.0f - std::exp (-1.0f / (float) (samplesPer16 * 8.0));
        const float muteCoef = 1.0f - std::exp (-1.0f / (0.005f * sr));
        float lvl[kLanes] {};
        for (int lane = 0; lane < kLanes; ++lane)
        {
            const auto& lp = p.lane[lane];
            auto& f = fx[lane];
            const int ageMode = lp.age >= 0 ? lp.age : p.age;
            f.ageL.setMode (lane == LKick || lane == LBas ? 0 : ageMode);
            f.ageR.setMode (lane == LKick || lane == LBas ? 0 : ageMode);
            // FÄRG + mutationernas filter + Bågens öppning
            const float colour = clampf (lp.farg + roll.lanes[lane].cur.tone, -1.0f, 1.0f);
            const float open = lerpf (0.12f, 1.0f, energy);
            const float lpHz = colour < 0 ? 20000.0f * std::pow (0.04f, -colour) : 20000.0f;
            const float hpHz = colour > 0 ? 110.0f * std::pow (18.0f, colour) : 110.0f;
            const bool spanLane = lane >= LKlick;
            if (spanLane)
            {
                f.lpL.set (std::max (300.0f, lpHz * open * open), 0.75f, sr); f.lpR.set (std::max (300.0f, lpHz * open * open), 0.75f, sr);
                f.hpL.set (hpHz, 0.7f, sr); f.hpR.set (hpHz, 0.7f, sr);
            }
            float* L = laneL[lane].data(); float* R = laneR[lane].data();
            const float level = lp.niva * lp.niva * 0.9f;
            if (spanLane)
            {
                bool any = false;
                for (auto& v : voices[lane]) any |= v.active;
                if (any) tail[lane] = (int) (sr * 0.3f); else tail[lane] -= n;
                if (tail[lane] <= 0 && ! any)
                {
                    laneGain[lane] += (1.0f - std::pow (1.0f - gainCoef, (float) n)) * (laneTarget[lane] - laneGain[lane]);
                    lvl[lane] = meter[lane].tick (0.0f);
                    continue;   // tyst spår: buffertarna är redan nollade
                }
            }
            for (int i = 0; i < n; ++i)
            {
                laneGain[lane] += gainCoef * (laneTarget[lane] - laneGain[lane]);
                float l = L[i], r = R[i];
                if (spanLane)
                {
                    l = f.hpL.hp (f.lpL.lp (l)); r = f.hpR.hp (f.lpR.lp (r));
                    l = f.ageL.tick (l); r = f.ageR.tick (r);
                }
                muteGain[lane] += muteCoef*((lp.tyst?0.0f:1.0f)-muteGain[lane]);
                const float lg = level * laneGain[lane]*muteGain[lane];
                L[i] = l * lg; R[i] = r * lg;
                lvl[lane] = std::max (lvl[lane], meter[lane].tick (std::max (std::fabs (L[i]), std::fabs (R[i]))));
            }
        }

        for (int i = 0; i < n; ++i)
        {
            // golvgaranti: basen duckas för kicken, resten pumpar lite
            const float kenv = duckEnv.tick (laneL[LKick][(size_t) i]);
            const float duck = clampf (kenv * 2.2f, 0.0f, 1.0f);
            float l = laneL[LKick][(size_t) i] + laneL[LBas][(size_t) i] * (1.0f - 0.8f * duck);
            float r = laneR[LKick][(size_t) i] + laneR[LBas][(size_t) i] * (1.0f - 0.8f * duck);
            float sl = 0, sr2 = 0;
            for (int lane = LKlick; lane < kLanes; ++lane) { sl += laneL[lane][(size_t) i]; sr2 += laneR[lane][(size_t) i]; }
            if (scL != nullptr)
            {
                // SIDOKEDJA: spela in, och låt spånen svara i luckorna
                const float a = scL[i], b = scR[i];
                const float e2 = svarEnv.tick (std::max (std::fabs (a), std::fabs (b)));
                scPeak = std::max (scPeak, e2);
                if (e2 > 1.0e-5f || playing) sideRec.write (a, b);
                if (p.svar > 0.001f)
                {
                    const float give = 1.0f - 0.92f * p.svar * clampf (e2 * 4.0f, 0.0f, 1.0f);
                    sl *= give; sr2 *= give;
                }
            }
            const float pump = 1.0f - 0.22f * duck;
            l += sl * pump; r += sr2 * pump;

            // SKIVA: wow + sus
            if (p.skiva > 0.001f)
            {
                const float d = sr * (0.004f + 0.0006f * p.skiva * wow.next());
                wowDelay[0].push (l); wowDelay[1].push (r);
                l = wowDelay[0].read (d); r = wowDelay[1].read (d);
                const float v = vinyl.tick (p.skiva);
                l += v; r += v;
            }
            // BAND
            l = tapeL.tick (l, p.band); r = tapeR.tick (r, p.band);
            mono.tick (l, r);
            l *= p.out; r *= p.out;
            limiter.tick (l, r);
            outL[i] = l; outR[i] = r;
            guld.write (l,r);
        }

        for(int lane=0;lane<kLanes;++lane) for(int i=0;i<kVoices;++i) if(!voices[lane][i].active)voiceBanks[lane][i].store(nullptr);
        sampleClock += n;
        sideLevel.store (scPeak); scPeak *= 0.9f;

        // vy för GUI (seqlock)
        if(viewLock.tryEnter()){
        for (int lane = 0; lane < kLanes; ++lane)
        {
            view.cur[lane] = roll.lanes[lane].cur;
            const int len = roll.lanes[lane].cur.len;
            const double k16 = ppq * 4.0;
            const int64_t phaseStart = p.ettanBars > 0 ? (int64_t) std::floor (k16 / (16.0 * p.ettanBars)) * 16 * p.ettanBars : 0;
            const double rel = k16 - (double) phaseStart;
            view.stepPos[lane] = (float) std::fmod (std::fmod (rel, (double) len) + len, (double) len);
            view.level[lane] = lvl[lane];
            view.laneGain[lane] = laneGain[lane];
            flash[lane] *= 0.85f;
            view.hitFlash[lane] = flash[lane];
        }
        view.energy = energy;
        view.sixteenth = (float) (ppq * 4.0);
        view.bar = currentBar.load();
        view.history = histCount;
        view.playing = playing;
        for(int b=0;b<kAllBoxes;++b){view.bankCount[b]=bk?bk->count(b):0;for(int k=0;k<32;++k)view.bankWave[b][k]=bk?bk->preview[b][k]:0.f;}
        viewLock.exit();}
        readingBank.store(nullptr);

        // sparläge (låses kort, läses sällan från GUI)
        if (saveLock.tryEnter())
        {
            saved.masterSeed = masterSeed;
            for (int i = 0; i < kLanes; ++i) { saved.lane[i].base = roll.lanes[i].base; saved.lane[i].seed = roll.lanes[i].seed; saved.lane[i].baseBar = roll.lanes[i].baseBar; }
            saveLock.exit();
        }
    }

    Dna currentDna (const EngineParams& p)
    {
        Dna d;
        if(p.dna==kNumDna-1){if(dnaLock.tryEnter()){audioDna=customDna[customActive.load()];dnaLock.exit();}return audioDna;}
        d.load (dnaTable (p.dna));
        return d;
    }

    float sr = 48000;
    Kick kick;
    Bass bass;
    Voice voices[kLanes][kVoices];
    LaneFx fx[kLanes];
    Follower meter[kLanes];
    std::vector<float> laneL[kLanes], laneR[kLanes];
    Tape tapeL, tapeR;
    Vinyl vinyl;
    MonoBass mono;
    Limiter limiter;
    DelayLine wowDelay[2];
    SmoothRandom wow;
    Follower duckEnv, svarEnv;
    const float* scL = nullptr; const float* scR = nullptr;
    float scPeak = 0.0f;
    struct MidiHit { int lane, note; float vel; int offset; };
    std::array<MidiHit, 128> midiHits;
    int midiCount = 0;

    Roll roll;
    uint32_t masterSeed = 0x5ba11;
    bool initialised = false, wasPlaying = false, needRebuild = true, wrapPending=false;
    float muteGain[kLanes]{1,1,1,1,1,1,1,1};
    double expectedPpq = 0;
    int64_t nextK = 0, sampleClock = 0;
    std::array<Pending, 512> pending;
    int pendingCount = 0;
    uint16_t lastSpan[kLanes] { 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff };
    float laneTarget[kLanes] { 1, 1, 1, 1, 1, 1, 1, 1 }, laneGain[kLanes] { 1, 1, 1, 1, 1, 1, 1, 1 }, flash[kLanes] {};
    float energy = 1.0f;
    int tail[kLanes] {};

    std::array<RollSnapshot, kMem> history;
    int histHead = 0, histCount = 0;
    std::array<RollSnapshot, kMaxBookmarks> bookmarks;
    std::atomic<uint64_t> bmPos[kMaxBookmarks] {};
    std::atomic<bool> bmUsed[kMaxBookmarks] {};

    juce::AbstractFifo fifo { 256 };
    std::array<Command, 256> commands;
    juce::SpinLock pushLock;
    std::array<SavedRoll,256> loadSlots;

    Dna customDna[2],audioDna;mutable juce::SpinLock dnaLock;
    std::atomic<int> customActive { 0 };

    View view;
    mutable juce::SpinLock viewLock;
    mutable juce::SpinLock saveLock;
    SavedRoll saved;
};
} // namespace sp
