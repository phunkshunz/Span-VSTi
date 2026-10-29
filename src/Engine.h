#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>
#include "Params.h"

// MASUGNs motor.
//
// DEGELN: en stereobuffert på 8 sekunder som hela tiden fylls med det som ska smältas
// (ingången, eller ingången plus filen i läget BÅDA). FRYS slutar fylla den.
// KORN: små bitar ur degeln (eller ur filen) med fönster, tonhöjd, riktning och stereo.
// MOLNET: korn i jämn ström med lite slump. GJUTFORMARNA: euklidiska ringar som gjuter skurar i takt.
namespace mu
{
namespace midi
{
constexpr int Frys = 24;    // C0  FRYS så länge tangenten hålls
constexpr int Smalt = 25;   // C#0 SMÄLT: tätare, vildare moln
constexpr int Stelna = 26;  // D0  STELNA: inga nya korn, bara svansen
constexpr int Bakat = 27;   // D#0 BAKÅT: alla nya korn baklänges
}

struct MidiEv { int offset; int note; float vel; bool on; };

struct FormPatch
{
    bool on = false;
    int steps = 16, hits = 4, rot = 0, rate = 2, back = 2, korn = 1;
    float langd = 0.8f, ton = 0.0f, bakl = 0.0f, niva = 0.8f;
};

struct Patch
{
    int source = 0;
    bool frys = false, klav = false;
    float omsmalt = 0.0f, skanna = 0.0f;
    float tathet = 12.0f, storlekMs = 120.0f, position = 0.15f, jitter = 0.2f;
    float tonhojd = 0.0f, spridning = 0.0f, baklanges = 0.0f, stereo = 0.5f, moln = 0.7f;
    int skala = 0, form = 0;
    std::array<FormPatch, kForms> forms;
    int ettanBars = 4;
    float dejavu = 0.8f, kaos = 0.15f;
    float glod = 0.2f, filter = 0.0f, rymd = 0.25f, mix = 0.6f, outGain = 1.0f;
};

// Filen att smälta (läses in på en bakgrundstråd, byts sedan in)
struct FileData
{
    juce::AudioBuffer<float> buf;
    double sampleRate = 48000.0;
    juce::String name, path;
    std::vector<float> peaks; // för vågformen i fönstret
};

inline uint32_t hash32 (uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
inline float rnd (uint32_t a, uint32_t b, uint32_t c, uint32_t d = 0)
{
    const uint32_t h = hash32 (a * 0x9E3779B9U ^ hash32 (b * 0x85EBCA6BU ^ hash32 (c * 0xC2B2AE35U ^ hash32 (d + 0x27d4eb2fU))));
    return (float) (h & 0xffffff) / (float) 0x1000000;
}
inline int64_t floorDiv (int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
inline int64_t imod (int64_t a, int64_t b) { const int64_t m = a % b; return m < 0 ? m + b : m; }
inline bool euclid (int p, int steps, int hits, int rot)
{
    if (hits <= 0 || steps <= 0) return false;
    const int q = (int) imod ((int64_t) p - rot, steps);
    return ((int64_t) q * hits) % steps < hits;
}

// Tonhöjd i skalan för spridning: FRI, OKTAVER, KVINTER, MOLL, MOLL PENTA
inline float quantize (float semis, int scale)
{
    if (scale == 0) return semis;
    static const std::vector<int> sc[] = { {}, { 0 }, { 0, 7 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 3, 5, 7, 10 } };
    const auto& s = sc[std::clamp (scale, 0, 4)];
    const int r = (int) std::lround (semis);
    const int oct = (int) floorDiv (r, 12), in = (int) imod (r, 12);
    int best = s[0], bd = 99;
    for (int v : s) { const int d = std::abs (v - in); if (d < bd) { bd = d; best = v; } }
    if (12 - in < bd) best = 12; // närmare nästa oktav
    return (float) (oct * 12 + best);
}

class Engine
{
public:
    static constexpr int kGrains = 96;

    // GUI läser dessa
    struct GrainView { float pos; float age; float amp; bool fromFile; };
    std::array<std::atomic<float>, kGrains> gvPos {}, gvAge {}, gvAmp {};
    std::array<std::atomic<bool>, kGrains> gvFile {};
    std::array<std::atomic<int>, kForms> formHits {};
    std::atomic<double> ppqLive { 0.0 }, bpmLive { 120.0 };
    std::atomic<int> writePosLive { 0 };
    std::atomic<float> filePosLive { 0.0f };
    std::atomic<int> gestureLive { -1 };
    std::atomic<int> notesHeld { 0 };
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f };

    const juce::AudioBuffer<float>& crucible() const { return deg; }
    int crucibleLen() const { return degLen; }

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        sr = sampleRate;
        degLen = (int) (sr * 8.0);
        fbHpA = 1.0f - std::exp (-6.2831853f * 60.0f / (float) sr);
        deg.setSize (2, degLen); deg.clear();
        static const int fdnLen[] = { 1187, 1451, 1693, 2011 };
        for (int i = 0; i < 4; ++i) fdn[(size_t) i].assign ((size_t) (fdnLen[i] * sr / 48000.0) + 1, 0.0f);
        reset();
    }

    void reset()
    {
        deg.clear();
        writePos = 0;
        for (auto& g : grains) g.active = false;
        for (auto& d : fdn) std::fill (d.begin(), d.end(), 0.0f);
        fdnPos.fill (0); fdnLp.fill (0.0f);
        svf[0] = svf[1] = {};
        cloudWait = 0.0;
        lastStep.fill (INT64_MIN);
        held.fill (false); heldVel.fill (0.0f);
        gate = 0.0f; mixSm = 0.6f; outSm = 1.0f;
        fbL = fbR = 0.0f; fbEnv = fbHpL = fbHpR = 0.0f;
        filePos = 0.0;
        clock = 0;
    }

    void setFile (std::shared_ptr<const FileData> f) { std::atomic_store (&pendingFile, std::move (f)); }

    void process (const Patch& p, double bpm, double ppqStart, bool playing, float* L, float* R, int n,
                  const MidiEv* ev = nullptr, int nEv = 0)
    {
        if (n <= 0) return;
        // ny fil? byts in här, i ljudtråden, så att ingen läser en halv fil
        if (auto f = std::atomic_load (&pendingFile); f != file) { file = f; filePos = 0.0; for (auto& g : grains) if (g.fromFile) g.active = false; }

        const double beatsPerSample = bpm / 60.0 / sr;
        samplesPerBeat = sr * 60.0 / std::max (20.0, bpm);
        ppqLive.store (ppqStart); bpmLive.store (bpm);
        const bool haveFile = file != nullptr && file->buf.getNumSamples() > 64;
        const bool useFile = haveFile && p.source == SrcFil;
        const bool feedFile = haveFile && p.source == SrcBada;
        const bool frys = p.frys || held[(size_t) midi::Frys];
        const bool stelna = held[(size_t) midi::Stelna];
        const float smA = 1.0f - std::exp (-1.0f / (0.03f * (float) sr));
        const float gateA = 1.0f - std::exp (-1.0f / (0.01f * (float) sr)), gateR = 1.0f - std::exp (-1.0f / (0.35f * (float) sr));
        int ei = 0;
        float inPk = 0.0f, outPk = 0.0f;

        for (int i = 0; i < n; ++i, ++clock)
        {
            while (ei < nEv && ev[ei].offset <= i) handleMidi (ev[ei++]);
            const double ppq = ppqStart + i * beatsPerSample;
            const float dryL = L[i], dryR = R[i];
            inPk = std::max (inPk, std::max (std::abs (dryL), std::abs (dryR)));

            // ---- filen spelar (skannar) i sin egen takt
            float fileL = 0.0f, fileR = 0.0f;
            if (haveFile)
            {
                const auto& fb = file->buf;
                const int fl = fb.getNumSamples();
                const double ratio = file->sampleRate / sr;
                if (useFile)
                {
                    // FIL: läshuvudet står på Position och vandrar med SKANNA
                    if (std::abs (p.skanna) < 0.005f) filePos = p.position * (fl - 1);
                    else { filePos += p.skanna * ratio; filePos -= std::floor (filePos / fl) * fl; }
                }
                else if (feedFile)
                {
                    filePos += ratio; if (filePos >= fl) filePos -= fl;
                    const int i0 = (int) filePos; const int i1 = i0 + 1 >= fl ? 0 : i0 + 1; const float fr = (float) (filePos - i0);
                    fileL = fb.getSample (0, i0) + (fb.getSample (0, i1) - fb.getSample (0, i0)) * fr;
                    fileR = fb.getSample (std::min (1, fb.getNumChannels() - 1), i0) + (fb.getSample (std::min (1, fb.getNumChannels() - 1), i1) - fb.getSample (std::min (1, fb.getNumChannels() - 1), i0)) * fr;
                }
            }

            // ---- degeln fylls (om den inte är fryst). OMSMÄLTNING matar tillbaka kornen.
            if (! frys)
            {
                deg.setSample (0, writePos, dryL + fileL + fbL * p.omsmalt);
                deg.setSample (1, writePos, dryR + fileR + fbR * p.omsmalt);
            }

            // ---- klaviaturens grind
            const bool anyHeld = notesHeld.load() > 0;
            const float gateT = p.klav ? (anyHeld ? 1.0f : 0.0f) : 1.0f;
            gate += (gateT - gate) * (gateT > gate ? gateA : gateR);

            // ---- molnet
            const float dens = p.tathet * (held[(size_t) midi::Smalt] ? 3.0f : 1.0f);
            if (! stelna && dens > 0.01f && p.moln > 0.001f && (! p.klav || anyHeld))
            {
                cloudWait -= 1.0;
                if (cloudWait <= 0.0)
                {
                    cloudWait += sr / dens * (0.4 + 1.2 * cloudRng.uni());
                    spawnCloud (p, useFile);
                }
            }

            // ---- gjutformarna
            if (playing && ! stelna)
                for (int f = 0; f < kForms; ++f)
                {
                    const auto& fp = p.forms[(size_t) f];
                    if (! fp.on) continue;
                    const double sb = rateBeats (fp.rate);
                    const double len = p.ettanBars > 0 ? 4.0 * p.ettanBars : 16.0;
                    const int64_t period = (int64_t) std::floor (ppq / len + 1.0e-9);
                    const double anchor = p.ettanBars > 0 ? period * len : 0.0;
                    const int64_t step = (int64_t) std::floor ((ppq - anchor) / sb + 1.0e-6);
                    const int64_t key = period * 100000 + step;
                    if (key == lastStep[(size_t) f]) continue;
                    const double frac = (ppq - anchor) / sb - (double) step;
                    lastStep[(size_t) f] = key;
                    if (frac > 0.3) continue;
                    const int pos = (int) imod (step, std::max (1, fp.steps));
                    if (! euclid (pos, fp.steps, fp.hits, fp.rot)) continue;
                    if (p.klav && ! anyHeld) continue;
                    castForm (p, f, step, period, sb, useFile);
                }

            // ---- kornen
            float wl = 0.0f, wr = 0.0f;
            for (auto& g : grains) if (g.active) grainSample (g, wl, wr, useFile);
            wl *= gate; wr *= gate;
            // OMSMÄLTNING: kornen matas tillbaka in i degeln. En egen nivåkontroll gör att slingan
            // aldrig kan växa sig större än sig själv, och ett lågfilter hindrar mullret från att byggas upp.
            {
                fbEnv = fbEnv * 0.9995f + std::max (std::abs (wl), std::abs (wr)) * 0.0005f;
                const float fbG = fbEnv > 0.2f ? 0.2f / fbEnv : 1.0f;
                fbHpL += (wl - fbHpL) * fbHpA; fbHpR += (wr - fbHpR) * fbHpA;
                fbL = std::tanh ((wl - fbHpL) * fbG) * 0.85f;
                fbR = std::tanh ((wr - fbHpR) * fbG) * 0.85f;
            }

            // ---- ässjan: glöd, filter, rymd
            if (p.glod > 0.001f)
            {
                const float d = 1.0f + p.glod * 6.0f, nrm = 1.0f / std::tanh (d * 0.6f);
                wl = std::tanh (wl * d * 0.6f) * nrm * 0.8f + wl * 0.2f;
                wr = std::tanh (wr * d * 0.6f) * nrm * 0.8f + wr * 0.2f;
            }
            if (std::abs (p.filter) > 0.01f)
            {
                const bool hp = p.filter > 0.0f;
                const float fc = hp ? 20.0f * std::pow (150.0f, p.filter) : 20000.0f * std::pow (0.01f, -p.filter);
                const float g = std::tan (3.14159265f * std::min (fc, 0.45f * (float) sr) / (float) sr), k = 1.2f;
                float out[2] = { wl, wr };
                for (int c = 0; c < 2; ++c)
                {
                    auto& s = svf[c];
                    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                    const float v3 = out[c] - s.ic2, v1 = a1 * s.ic1 + a2 * v3, v2 = s.ic2 + a2 * s.ic1 + a3 * v3;
                    s.ic1 = 2 * v1 - s.ic1; s.ic2 = 2 * v2 - s.ic2;
                    out[c] = hp ? out[c] - k * v1 - v2 : v2;
                }
                wl = out[0]; wr = out[1];
            }
            if (p.rymd > 0.001f) rymd (wl, wr, p.rymd);

            mixSm += (p.mix - mixSm) * smA;
            outSm += (p.outGain - outSm) * smA;
            float yl = (dryL * (1.0f - mixSm) + wl * mixSm) * outSm;
            float yr = (dryR * (1.0f - mixSm) + wr * mixSm) * outSm;
            yl = safe (yl); yr = safe (yr);
            L[i] = yl; R[i] = yr;
            outPk = std::max (outPk, std::max (std::abs (yl), std::abs (yr)));

            if (! frys) { if (++writePos >= degLen) writePos = 0; }
        }

        // till GUI:t
        writePosLive.store (writePos);
        filePosLive.store (haveFile ? (float) (filePos / file->buf.getNumSamples()) : 0.0f);
        for (int k = 0; k < kGrains; ++k)
        {
            const auto& g = grains[(size_t) k];
            gvAmp[(size_t) k].store (g.active ? g.amp : 0.0f, std::memory_order_relaxed);
            gvPos[(size_t) k].store ((float) (g.fromFile && haveFile ? g.pos / file->buf.getNumSamples() : g.pos / std::max (1, degLen)), std::memory_order_relaxed);
            gvAge[(size_t) k].store (g.len > 0 ? (float) g.t / (float) g.len : 1.0f, std::memory_order_relaxed);
            gvFile[(size_t) k].store (g.fromFile, std::memory_order_relaxed);
        }
        int gst = -1; for (int nn : { midi::Frys, midi::Smalt, midi::Stelna, midi::Bakat }) if (held[(size_t) nn]) gst = nn;
        gestureLive.store (gst);
        inLevel.store (std::max (inPk, inLevel.load() * 0.85f));
        outLevel.store (std::max (outPk, outLevel.load() * 0.85f));
    }

    std::shared_ptr<const FileData> currentFile() const { return std::atomic_load (&pendingFile); }

private:
    struct Grain
    {
        bool active = false, fromFile = false;
        double pos = 0.0, inc = 1.0;
        int len = 1, t = 0, win = 0;
        float amp = 0.0f, pl = 0.7f, pr = 0.7f;
    };
    struct Svf { float ic1 = 0, ic2 = 0; };

    struct Rng
    {
        uint32_t s = 0x2545F491;
        inline float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s & 0xffffff) / (float) 0x1000000; }
        inline float bi() { return uni() * 2.0f - 1.0f; }
    };

    static inline float safe (float x)
    {
        const float a = std::abs (x);
        return a <= 0.8f ? x : std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), x);
    }

    void handleMidi (const MidiEv& e)
    {
        if (e.note < 0 || e.note > 127) return;
        if (e.note >= 36)
        {
            if (e.on && ! held[(size_t) e.note]) notesHeld.fetch_add (1);
            if (! e.on && held[(size_t) e.note]) notesHeld.fetch_sub (1);
        }
        held[(size_t) e.note] = e.on;
        heldVel[(size_t) e.note] = e.on ? e.vel : 0.0f;
    }

    // En hållen tangent (slumpad) som tonhöjd relativt C3, eller 0 om ingen hålls
    float keyOffset (float& vel)
    {
        int count = 0;
        for (int k = 36; k < 128; ++k) if (held[(size_t) k]) ++count;
        vel = 1.0f;
        if (count == 0) return 0.0f;
        int pick = (int) (cloudRng.uni() * (float) count);
        for (int k = 36; k < 128; ++k)
            if (held[(size_t) k] && pick-- == 0) { vel = 0.4f + 0.6f * heldVel[(size_t) k]; return (float) (k - 60); }
        return 0.0f;
    }

    Grain* freeGrain()
    {
        for (auto& g : grains) if (! g.active) return &g;
        // alla upptagna: ta det som har kommit längst
        Grain* best = &grains[0];
        for (auto& g : grains) if ((float) g.t / (float) g.len > (float) best->t / (float) best->len) best = &g;
        return best;
    }

    // Startar ett korn. back = hur många sampel bakom "nu" (degeln) eller läshuvudet (filen).
    Grain* startGrain (bool fromFile, double back, int lenSamples, float semis, bool reverse, float amp, float pan, int win)
    {
        auto* g = freeGrain();
        const double ratio = fromFile && file != nullptr ? file->sampleRate / sr : 1.0;
        const double rate = std::pow (2.0, semis / 12.0) * ratio;
        lenSamples = std::max (32, lenSamples);
        g->fromFile = fromFile;
        g->inc = reverse ? -rate : rate;
        g->len = lenSamples;
        g->t = 0;
        g->win = win;
        g->amp = amp;
        const float pn = std::clamp (pan, -1.0f, 1.0f);
        g->pl = std::sqrt (0.5f * (1.0f - pn)); g->pr = std::sqrt (0.5f * (1.0f + pn));
        if (fromFile && file != nullptr)
        {
            const double fl = file->buf.getNumSamples();
            double start = filePos - back;
            if (reverse) start += lenSamples * rate;   // baklänges: börja där kornet annars slutat
            g->pos = start - std::floor (start / fl) * fl;
        }
        else
        {
            // degeln: kornet får aldrig springa förbi skrivhuvudet (eller läsa det som snart skrivs över)
            const double need = std::max (0.0, lenSamples * (rate - 1.0)) + 64.0;
            back = std::clamp (std::max (back, need), 64.0, (double) degLen - lenSamples * rate - 64.0);
            double start = (double) writePos - back;
            if (reverse) start += lenSamples * rate;
            g->pos = start - std::floor (start / degLen) * degLen;
        }
        g->active = true;
        return g;
    }

    void spawnCloud (const Patch& p, bool useFile)
    {
        float vel = 1.0f;
        const float key = keyOffset (vel);
        float semis = p.tonhojd + key;
        if (p.spridning > 0.01f) semis += quantize (cloudRng.bi() * p.spridning, p.skala);
        const int len = (int) (p.storlekMs * 0.001 * sr * (0.8 + 0.4 * cloudRng.uni()));
        const bool rev = held[(size_t) midi::Bakat] || cloudRng.uni() < p.baklanges;
        double back;
        if (useFile) back = (cloudRng.bi() * 0.5) * p.jitter * sr;   // runt läshuvudet
        else back = (double) p.position * (degLen - sr * 0.5) + cloudRng.uni() * p.jitter * sr * 1.5;
        const float pan = cloudRng.bi() * p.stereo;
        // fler korn i luften = lite tystare vart och ett
        // hur många korn som ligger på varandra: fler = tystare vart och ett, så att molnet inte växer
        const float dens = std::max (1.0f, p.tathet * p.storlekMs * 0.001f);
        const float amp = p.moln * vel / std::pow (dens, 0.75f) * 0.9f;
        startGrain (useFile, back, len, semis, rev, amp, pan, p.form);
    }

    // En gjutform slår: en skur av korn ur degeln, i takt
    void castForm (const Patch& p, int f, int64_t step, int64_t period, double stepBeats, bool useFile)
    {
        const auto& fp = p.forms[(size_t) f];
        // DÉJÀ VU: slumpen hämtas ur en låst nyckel så att perioden upprepas
        const uint32_t base = (uint32_t) (f * 7919);
        const bool lock = rnd (base, (uint32_t) step, (uint32_t) period, 5) < p.dejavu;
        const uint32_t k = lock ? (uint32_t) step : (uint32_t) (step + period * 1000003);
        if (rnd (base, k, 1) < p.kaos * 0.25f && imod (step, std::max (1, fp.steps)) != fp.rot) return; // kaos: slaget faller bort
        float vel = 1.0f;
        const float key = keyOffset (vel);
        float semis = p.tonhojd + fp.ton + key;
        if (rnd (base, k, 2) < p.kaos * 0.2f) semis += rnd (base, k, 3) < 0.5f ? 12.0f : -12.0f;
        double backB = backBeats (fp.back);
        if (backB < 0.0) { static const double opts[] = { 0.25, 0.5, 1.0, 2.0, 4.0 }; backB = opts[(int) (rnd (base, k, 4) * 5.0f) % 5]; }
        const double stepSamples = stepBeats * samplesPerBeat;
        const int korn = std::max (1, fp.korn);
        const int len = (int) (stepSamples * fp.langd / korn);
        const bool rev = held[(size_t) midi::Bakat] || rnd (base, k, 6) < fp.bakl;
        for (int r = 0; r < korn; ++r)
        {
            // alla korn i skuren läser samma bit (som en beat-repeat) men startar efter varandra
            auto* g = startGrain (useFile, backB * samplesPerBeat, len, semis, rev, fp.niva * vel * (r == 0 ? 1.0f : 0.8f),
                                  (r % 2 ? 0.3f : -0.3f) * p.stereo, p.form == 0 ? (int) WHard : p.form);
            g->t = -(int) (r * stepSamples / korn);
        }
        formHits[(size_t) f].fetch_add (1, std::memory_order_relaxed);
    }

    inline float window (int type, float x) const
    {
        switch (type)
        {
            case WHard: { const float e = 0.08f; return x < e ? x / e : (x > 1.0f - e ? (1.0f - x) / e : 1.0f); }
            case WSlag: return x < 0.02f ? x / 0.02f : std::exp (-4.0f * (x - 0.02f)) * (1.0f - std::pow (x, 8.0f));
            case WBak:  return x > 0.97f ? (1.0f - x) / 0.03f : std::exp (-4.0f * (0.97f - x)) * (1.0f - std::pow (1.0f - x, 8.0f));
            default:    return 0.5f - 0.5f * std::cos (6.2831853f * x);
        }
    }

    inline void grainSample (Grain& g, float& l, float& r, bool /*useFile*/)
    {
        if (g.t < 0) { ++g.t; return; } // väntar på sin tur i skuren
        const juce::AudioBuffer<float>* src = &deg;
        int len = degLen;
        if (g.fromFile)
        {
            if (file == nullptr) { g.active = false; return; }
            src = &file->buf; len = file->buf.getNumSamples();
        }
        const float x = (float) g.t / (float) g.len;
        const float w = window (g.win, x) * g.amp;
        const int i0 = (int) g.pos; const int i1 = i0 + 1 >= len ? 0 : i0 + 1; const float fr = (float) (g.pos - i0);
        const int ch1 = std::min (1, src->getNumChannels() - 1);
        const float sl = src->getSample (0, i0) + (src->getSample (0, i1) - src->getSample (0, i0)) * fr;
        const float sR = src->getSample (ch1, i0) + (src->getSample (ch1, i1) - src->getSample (ch1, i0)) * fr;
        l += sl * w * g.pl * 1.41f; r += sR * w * g.pr * 1.41f;
        g.pos += g.inc;
        if (g.pos >= len) g.pos -= len; else if (g.pos < 0) g.pos += len;
        if (++g.t >= g.len) g.active = false;
    }

    void rymd (float& l, float& r, float amount)
    {
        const float in = (l + r) * 0.5f;
        std::array<float, 4> o {};
        for (int k = 0; k < 4; ++k) o[(size_t) k] = fdn[(size_t) k][(size_t) fdnPos[(size_t) k]];
        const float a = o[0] + o[1], b = o[0] - o[1], c = o[2] + o[3], d = o[2] - o[3];
        const std::array<float, 4> m { (a + c) * 0.5f, (b + d) * 0.5f, (a - c) * 0.5f, (b - d) * 0.5f };
        const float fb = 0.78f + 0.18f * amount;
        for (int k = 0; k < 4; ++k)
        {
            fdnLp[(size_t) k] += (m[(size_t) k] - fdnLp[(size_t) k]) * 0.4f;
            fdn[(size_t) k][(size_t) fdnPos[(size_t) k]] = in + fdnLp[(size_t) k] * fb;
            if (++fdnPos[(size_t) k] >= (int) fdn[(size_t) k].size()) fdnPos[(size_t) k] = 0;
        }
        const float wet = amount * 0.5f;
        l += (o[0] + o[2]) * wet; r += (o[1] + o[3]) * wet;
    }

    double sr = 48000.0, samplesPerBeat = 24000.0;
    juce::AudioBuffer<float> deg;
    int degLen = 1, writePos = 0;
    std::array<Grain, kGrains> grains {};
    std::shared_ptr<const FileData> file, pendingFile;
    double filePos = 0.0, cloudWait = 0.0;
    Rng cloudRng;
    std::array<int64_t, kForms> lastStep {};
    std::array<bool, 128> held {};
    std::array<float, 128> heldVel {};
    float gate = 0.0f, mixSm = 0.6f, outSm = 1.0f, fbL = 0.0f, fbR = 0.0f;
    float fbEnv = 0.0f, fbHpL = 0.0f, fbHpR = 0.0f, fbHpA = 0.005f;
    Svf svf[2];
    std::array<std::vector<float>, 4> fdn;
    std::array<int, 4> fdnPos {};
    std::array<float, 4> fdnLp {};
    int64_t clock = 0;
};
} // namespace mu
