#pragma once

// SPÅN – spånen och lådorna.
// Radiosökaren hackar ljud till småbitar (spån), analyserar dem och sorterar
// dem i fem lådor. Fabriksmaterialet räknas fram vid start (inget inbäddat ljud).

#include "Dsp.h"
#include "Classify.h"
#include <memory>
#include <atomic>
#include <string>

namespace sp
{
using namespace mh;

constexpr int kSpokeBox = kNumBoxes;          // sjätte "lådan": spöket
constexpr int kAllBoxes = kNumBoxes + 1;
constexpr int kMaxPerBox = 400;
constexpr float kInternalRate = 48000.0f;     // allt lagras i 48 kHz

struct Span
{
    std::vector<float> l, r;
    float rate = kInternalRate;
    float midi = 0.0f;         // uppmätt tonhöjd (0 = okänd)
    float bright = 0.5f;       // 0 mörk .. 1 ljus (för syskonsortering)
    int box = kBrus;
    int length() const { return (int) l.size(); }
};
using SpanPtr = std::shared_ptr<const Span>;

struct Bank
{
    std::array<std::vector<SpanPtr>, kAllBoxes> boxes;
    std::array<bool, kAllBoxes> factory {};   // lådan innehåller fabriksmaterial
    uint32_t generation = 0;
    float preview[kAllBoxes][32]{};
    void updatePreviews(){
        for(int b=0;b<kAllBoxes;++b){
            std::fill(std::begin(preview[b]),std::end(preview[b]),0.f);
            const auto* sample=get(b,0);if(!sample||sample->length()<1)continue;
            const int n=sample->length();for(int k=0;k<32;++k){
               const int a=n*k/32,z=std::max(a+1,n*(k+1)/32);float peak=0;
               for(int i=a;i<std::min(z,n);++i)peak=std::max({peak,std::abs(sample->l[i]),std::abs(sample->r[i])});
               preview[b][k]=peak;
            }
        }
    }
    int count (int b) const { return (b >= 0 && b < kAllBoxes) ? (int) boxes[(size_t) b].size() : 0; }
    const Span* get (int b, uint32_t idx) const
    {
        if (b < 0 || b >= kAllBoxes) return nullptr;
        const auto& v = boxes[(size_t) b];
        if (v.empty()) return nullptr;
        return v[(size_t) (idx % (uint32_t) v.size())].get();
    }
};

// Sortera en låda från mörk till ljus, så att "syskon" (grannar) låter likt.
inline void sortBox (std::vector<SpanPtr>& v)
{
    std::stable_sort (v.begin(), v.end(), [] (const SpanPtr& a, const SpanPtr& b) { return a->bright < b->bright; });
}

// ---------------------------------------------------------------- hackning
// mono/stereo-ljud i godtycklig samplingsfrekvens -> spån i 48 kHz.
// KÄLLA: hur ljudet hackas. AUTO = som SPÅN 1 (exakt samma spån).
enum Kalla { KAuto = 0, KTrummor, KSynt, KRost, KPad, KLoop, kNumKalla };
inline const char* const kKallaNamn[] = { "AUTO", "TRUMMOR", "SYNT", "RÖST", "PAD", "LOOP" };

inline std::vector<SpanPtr> chop (const float* inL, const float* inR, int n, double srIn, int maxSpans, uint32_t seed, int forceBox = -1,
                                  int kalla = KAuto, double bpm = 124.0)
{
    std::vector<SpanPtr> out;
    if (n < 64) return out;
    // 1. omsampla till 48 kHz (linjärt räcker för spån)
    const double ratio = srIn / kInternalRate;
    const int m = (int) ((double) n / ratio);
    std::vector<float> L ((size_t) m), R ((size_t) m), M ((size_t) m);
    for (int i = 0; i < m; ++i)
    {
        const double p = i * ratio;
        const int a = (int) p; const float f = (float) (p - a);
        const int b = std::min (a + 1, n - 1);
        L[(size_t) i] = inL[a] + (inL[b] - inL[a]) * f;
        R[(size_t) i] = inR[a] + (inR[b] - inR[a]) * f;
        M[(size_t) i] = 0.5f * (L[(size_t) i] + R[(size_t) i]);
    }
    // 2. var det klipps: transienter (eller ett rutnät för PAD och LOOP)
    float sens = 0.75f, minMs = 5.0f, maxS = 0.4f, cutA = 0.12f, cutB = 0.23f;
    switch (kalla)
    {
        case KTrummor: sens = 0.85f; maxS = 0.25f; cutA = 0.08f; cutB = 0.14f; break;
        case KSynt:    sens = 0.55f; minMs = 30.0f; maxS = 0.8f; cutA = 0.3f; cutB = 0.45f; break;
        case KRost:    sens = 0.6f;  minMs = 20.0f; maxS = 0.6f; cutA = 0.18f; cutB = 0.35f; break;
        case KPad:     minMs = 80.0f; maxS = 0.6f; cutA = 0.2f; cutB = 0.4f; break;
        case KLoop:    minMs = 40.0f; maxS = 2.0f; break;
        default: break;
    }
    std::vector<int> cuts { 0 };
    if (kalla == KLoop)
    {
        // åttondelar i värdens tempo, räknat från första slaget
        OnsetDetector od; od.prepare (kInternalRate, 30.0f); od.setSensitivity (0.75f);
        int first = 0;
        for (int i = 0; i < m; ++i) if (od.tick (M[(size_t) i]) > 0.0f) { first = std::max (0, i - 48); break; }
        const double step = kInternalRate * 60.0 / std::clamp (bpm, 40.0, 300.0) / 2.0;
        if (first > 0) cuts.push_back (first);
        for (double c = first + step; c < m; c += step) cuts.push_back ((int) c);
    }
    else if (kalla != KPad)
    {
        OnsetDetector od; od.prepare (kInternalRate, 30.0f); od.setSensitivity (sens);
        for (int i = 0; i < m; ++i) if (od.tick (M[(size_t) i]) > 0.0f) cuts.push_back (std::max (0, i - 48));
    }
    cuts.push_back (m);
    // 3. dela upp långa bitar, minsta längd per KÄLLA
    const int minLen = (int) (minMs * 0.001f * kInternalRate), maxLen = (int) (maxS * kInternalRate);
    Rng rng (seed);
    std::vector<std::pair<int, int>> segs;
    for (size_t c = 0; c + 1 < cuts.size(); ++c)
    {
        int a = cuts[c];
        const int e = cuts[c + 1];
        while (e - a > maxLen)
        {
            const int len = (int) (kInternalRate * (cutA + cutB * rng.uni()));
            int cut = std::min (e, a + len);
            // nollgenomgång i närheten
            for (int k = 0; k < 400 && cut + k < e - 1; ++k)
                if ((M[(size_t) (cut + k)] >= 0) != (M[(size_t) (cut + k + 1)] >= 0)) { cut += k; break; }
            segs.push_back ({ a, cut });
            a = cut;
        }
        if (e - a >= minLen) segs.push_back ({ a, e });
    }
    // 4. välj ut, gör spån med mjuka kanter, analysera, sortera
    if ((int) segs.size() > maxSpans)
    {
        // jämnt utspritt urval
        std::vector<std::pair<int, int>> pick;
        for (int k = 0; k < maxSpans; ++k) pick.push_back (segs[(size_t) ((int64_t) k * (int64_t) segs.size() / maxSpans)]);
        segs.swap (pick);
    }
    for (auto [a, e] : segs)
    {
        const int len = e - a;
        float pk = 0;
        for (int i = a; i < e; ++i) pk = std::max (pk, std::max (std::fabs (L[(size_t) i]), std::fabs (R[(size_t) i])));
        if (pk < 0.003f) continue;   // tystnad
        auto s = std::make_shared<Span>();
        s->l.assign (L.begin() + a, L.begin() + e);
        s->r.assign (R.begin() + a, R.begin() + e);
        const bool soft = kalla == KPad;   // PAD: långa, mjuka kanter så kornen flyter ihop
        const int fadeIn = soft ? len / 4 : std::min (len / 4, kalla == KSynt || kalla == KRost ? 96 : 48);
        const int fadeOut = soft ? len / 3 : std::min (len / 3, kalla == KAuto || kalla == KTrummor ? 144 : 480);
        for (int i = 0; i < fadeIn; ++i) { const float g = (float) i / fadeIn; s->l[(size_t) i] *= g; s->r[(size_t) i] *= g; }
        for (int i = 0; i < fadeOut; ++i) { const float g = (float) i / fadeOut; s->l[(size_t) (len - 1 - i)] *= g; s->r[(size_t) (len - 1 - i)] *= g; }
        // jämn nivå
        double e2 = 0; for (int i = 0; i < len; ++i) e2 += 0.5 * ((double) s->l[(size_t) i] * s->l[(size_t) i] + (double) s->r[(size_t) i] * s->r[(size_t) i]);
        const float rms = (float) std::sqrt (e2 / len);
        const float g = std::min (0.85f / pk, 0.22f / std::max (rms, 1.0e-4f));
        for (int i = 0; i < len; ++i) { s->l[(size_t) i] *= g; s->r[(size_t) i] *= g; }
        const auto f = analyse (M.data() + a, len, kInternalRate);
        int bx = classify (f);
        const bool tonal = f.f0 > 0 && f.periodicity > 0.6f;
        if (kalla == KSynt && tonal) bx = kTon;
        else if (kalla == KRost && f.f0 > 0 && f.periodicity > 0.45f) bx = kRost;
        else if (kalla == KPad) bx = tonal ? kTon : kBrus;
        s->box = forceBox >= 0 ? forceBox : bx;
        s->bright = clampf (f.hfRatio * 1.6f + f.flatness * 0.6f, 0.0f, 1.0f);
        if (f.f0 > 0 && f.periodicity > 0.6f) s->midi = 69.0f + 12.0f * std::log2 (f.f0 / 440.0f);
        out.push_back (s);
    }
    return out;
}

// ÄTA: blanda in nya spån i de fem lådorna. Byter ut en andel slumpade spån i varje låda
// som fick minst tre nya, så att lådan sakta blir något nytt utan att tappa sin karaktär.
inline int mixInto (Bank& bank, const std::vector<SpanPtr>& spans, float fraction, uint32_t seed)
{
    int changed = 0;
    Rng rng (seed);
    for (int b = 0; b < kNumBoxes; ++b)
    {
        std::vector<SpanPtr> fresh;
        for (auto& s : spans) if (s->box == b) fresh.push_back (s);
        auto& v = bank.boxes[(size_t) b];
        if (fresh.size() < 3 || v.empty()) continue;
        const int want = std::min ((int) fresh.size(), std::max (1, (int) std::lround (fraction * (float) v.size())));
        for (int k = 0; k < want; ++k) { v[(size_t) rng.below ((int) v.size())] = fresh[(size_t) k]; ++changed; }
        sortBox (v);
    }
    return changed;
}

// ---------------------------------------------------------------- fabriken
// Egenproducerat råmaterial, framräknat: röster, klick, tick, toner och brus.
namespace factory
{
inline SpanPtr make (std::vector<float> mono, int box, float midi, float bright, float width = 0.0f, uint32_t seed = 1)
{
    auto s = std::make_shared<Span>();
    const int n = (int) mono.size();
    s->l = mono; s->r = mono;
    if (width > 0.0f)
    {
        // liten stereobredd: kort fördröjning på höger kanal
        const int d = 6 + (int) (hash32 (seed) % 18);
        for (int i = n - 1; i >= 0; --i) s->r[(size_t) i] = lerpf (mono[(size_t) i], i >= d ? mono[(size_t) (i - d)] : 0.0f, width);
    }
    float pk = 1e-6f; for (auto v : mono) pk = std::max (pk, std::fabs (v));
    const float g = 0.8f / pk;
    for (int i = 0; i < n; ++i) { s->l[(size_t) i] *= g; s->r[(size_t) i] *= g; }
    const int fo = std::min (n / 3, 96);
    for (int i = 0; i < fo; ++i) { const float k = (float) i / fo; s->l[(size_t) (n - 1 - i)] *= k; s->r[(size_t) (n - 1 - i)] *= k; }
    s->box = box; s->midi = midi; s->bright = bright;
    return s;
}

inline std::vector<float> buffer (float ms) { return std::vector<float> ((size_t) (kInternalRate * ms * 0.001f), 0.0f); }

// KLICK: rimshots, trä, korta brusknäppar, fingerknäpp
inline SpanPtr klick (uint32_t seed)
{
    Rng r (seed);
    const int kind = r.below (4);
    auto b = buffer (40.0f + 120.0f * r.uni());
    const float sr = kInternalRate;
    Svf f1, f2; Rng nz (seed * 7 + 1);
    const float fA = 400.0f + 2600.0f * r.uni(), fB = fA * (1.4f + r.uni());
    f1.set (fA, 8.0f + 20.0f * r.uni(), sr); f2.set (fB, 6.0f + 14.0f * r.uni(), sr);
    const float dec = 0.004f + 0.03f * r.uni();
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / sr;
        const float env = std::exp (-t / dec);
        const float ex = (i < 3 ? 1.0f : 0.0f) + nz.bi() * (kind == 2 ? 0.8f : 0.15f) * std::exp (-t / 0.002f);
        float v = 0;
        if (kind == 0) v = (f1.bp (ex) * 3.0f + f2.bp (ex) * 2.0f) * env + std::sin (kTwoPi * fA * 0.5f * t) * std::exp (-t / 0.01f) * 0.5f; // rim
        else if (kind == 1) v = (f1.bp (ex) * 4.0f) * std::exp (-t / (dec * 1.6f));                                                        // trä
        else if (kind == 2) v = f1.bp (nz.bi()) * env * 2.0f;                                                                               // knäpp
        else v = (f2.bp (ex) * 3.0f + nz.bi() * 0.3f * std::exp (-t / 0.003f)) * env;                                                       // klick
        b[i] = v;
    }
    return make (b, kKlick, 0.0f, clampf (fA / 3000.0f, 0, 1), 0.2f, seed);
}

// TICK: metalliska hats (808-förhållanden), stängda och öppna, shakers
inline SpanPtr tick (uint32_t seed)
{
    Rng r (seed);
    static const float ratios[] = { 1.0f, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f };
    const float base = 300.0f + 260.0f * r.uni();
    const bool open = r.chance (0.25f);
    const bool shaker = r.chance (0.25f);
    auto b = buffer (open ? 180.0f + 200.0f * r.uni() : 30.0f + 60.0f * r.uni());
    const float sr = kInternalRate;
    Svf hp; hp.set (6000.0f + 4000.0f * r.uni(), 0.9f, sr);
    Svf bp; bp.set (9000.0f + 3000.0f * r.uni(), 1.2f, sr);
    float ph[6] {};
    Rng nz (seed ^ 0x55);
    const float dec = open ? 0.06f + 0.08f * r.uni() : 0.008f + 0.02f * r.uni();
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / sr;
        float sq = 0;
        for (int k = 0; k < 6; ++k) { ph[k] += base * ratios[k] / sr; if (ph[k] >= 1) ph[k] -= 1; sq += ph[k] < 0.5f ? 1.0f : -1.0f; }
        float src = shaker ? nz.bi() : sq * 0.3f + nz.bi() * 0.15f;
        const float att = shaker ? clampf (t / 0.006f, 0, 1) : 1.0f;
        b[i] = hp.hp (bp.bp (src) * 2.0f + src * 0.3f) * std::exp (-t / dec) * att;
    }
    return make (b, kTick, 0.0f, 0.8f + 0.2f * r.uni(), 0.35f, seed);
}

// RÖST: glottispulser genom formantfilter (vokaler) + konsonantbrus.
// Ger Akufen-aktiga fonemfragment.
inline SpanPtr rost (uint32_t seed)
{
    Rng r (seed);
    // formanter (Hz) för a e i o u ä ö y
    static const float F[8][3] = { { 800, 1200, 2500 }, { 450, 1900, 2600 }, { 300, 2250, 3000 }, { 450, 800, 2600 },
                                   { 320, 750, 2400 }, { 650, 1700, 2500 }, { 400, 1500, 2400 }, { 300, 1800, 2200 } };
    const int v1 = r.below (8), v2 = r.chance (0.5f) ? r.below (8) : v1;
    const float ms = 70.0f + 260.0f * r.uni();
    auto b = buffer (ms);
    const float sr = kInternalRate;
    const float f0a = 95.0f + 160.0f * r.uni(), f0b = f0a * semiToRatio ((float) (r.below (7) - 3));
    Svf fo[3];
    float ph = 0;
    Rng nz (seed ^ 0x99);
    const bool consonant = r.chance (0.6f);
    const int consLen = (int) (sr * (0.008f + 0.02f * r.uni()));
    Svf cons; cons.set (2500.0f + 4000.0f * r.uni(), 2.0f, sr);
    const int n = (int) b.size();
    for (int i = 0; i < n; ++i)
    {
        const float x = (float) i / n;
        const float f0 = lerpf (f0a, f0b, x * x) * (1.0f + 0.006f * std::sin (kTwoPi * 5.5f * i / sr));
        ph += f0 / sr;
        float pulse = 0.0f;
        if (ph >= 1.0f) { ph -= 1.0f; pulse = 1.0f; }
        // glottis: puls + lite andning
        const float src = pulse * 6.0f + nz.bi() * 0.06f;
        if ((i & 31) == 0)
            for (int k = 0; k < 3; ++k)
                fo[k].set (lerpf (F[v1][k], F[v2][k], x), 9.0f + 3.0f * k, sr);
        float v = fo[0].bp (src) * 1.0f + fo[1].bp (src) * 0.6f + fo[2].bp (src) * 0.3f;
        const float env = clampf (x / 0.08f, 0, 1) * clampf ((1.0f - x) / 0.25f, 0, 1);
        v *= env;
        if (consonant && i < consLen) v += cons.bp (nz.bi()) * 0.6f * (1.0f - (float) i / consLen);
        b[(size_t) i] = v;
    }
    const float midi = 69.0f + 12.0f * std::log2 (f0a / 440.0f);
    return make (b, kRost, midi, 0.35f + 0.2f * r.uni(), 0.15f, seed);
}

// TON: FM-klockor, plock, mollackord-stabs, dub-stabs
inline SpanPtr ton (uint32_t seed)
{
    Rng r (seed);
    const int kind = r.below (4);
    const float root = 48.0f + (float) r.below (24);   // C3..B4
    auto b = buffer (kind == 3 ? 260.0f + 200.0f * r.uni() : 110.0f + 260.0f * r.uni());
    const float sr = kInternalRate;
    const int n = (int) b.size();
    static const int chord[] = { 0, 3, 7, 10 };
    Svf lp; lp.set (900.0f + 2500.0f * r.uni(), 1.2f + 3.0f * r.uni(), sr);
    float ph[4] {}, mph = 0;
    const float ratio = (float) (1 + r.below (3)) + (r.chance (0.3f) ? 0.5f : 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / sr;
        float v = 0;
        if (kind == 0) // FM-klocka
        {
            const float f = midiToHz (root + 12);
            mph += f * ratio / sr; ph[0] += f / sr;
            v = std::sin (kTwoPi * ph[0] + 2.5f * std::exp (-t / 0.08f) * std::sin (kTwoPi * mph)) * std::exp (-t / 0.25f);
        }
        else if (kind == 1) // plock
        {
            const float f = midiToHz (root);
            ph[0] += f / sr; if (ph[0] >= 1) ph[0] -= 1;
            v = lp.lp ((ph[0] * 2.0f - 1.0f)) * std::exp (-t / 0.09f);
        }
        else // ackord-stab (2) / dub-stab (3)
        {
            for (int k = 0; k < 4; ++k)
            {
                ph[k] += midiToHz (root + (float) chord[k]) / sr; if (ph[k] >= 1) ph[k] -= 1;
                v += (ph[k] * 2.0f - 1.0f) * 0.3f;
            }
            const float dec = kind == 3 ? 0.18f : 0.07f;
            if ((i & 31) == 0) lp.set (300.0f + 3000.0f * std::exp (-t / (dec * 0.6f)), kind == 3 ? 4.0f : 1.5f, sr);
            v = lp.lp (v) * std::exp (-t / dec);
        }
        b[(size_t) i] = v * clampf (t / 0.002f, 0, 1);
    }
    return make (b, kTon, kind == 0 ? root + 12 : root, 0.3f + 0.4f * r.uni(), 0.3f, seed);
}

// BRUS: luft, svansar, vinyl, svep
inline SpanPtr brus (uint32_t seed)
{
    Rng r (seed);
    const int kind = r.below (4);
    auto b = buffer (180.0f + 220.0f * r.uni());
    const float sr = kInternalRate;
    const int n = (int) b.size();
    Svf f; Rng nz (seed ^ 0x77);
    const float fc = 600.0f + 6000.0f * r.uni();
    DelayLine ap; ap.prepare (4000);
    for (int i = 0; i < n; ++i)
    {
        const float x = (float) i / n;
        float v = 0;
        if (kind == 0) { if ((i & 31) == 0) f.set (fc * (0.5f + x), 0.8f, sr); v = f.bp (nz.bi()) * std::sin (kPi * x); }        // svep
        else if (kind == 1) { if (i == 0) f.set (fc, 0.6f, sr); v = f.lp (nz.bi()) * std::exp (-x * 4.0f); }                // svans
        else if (kind == 2) { v = (nz.uni() < 0.003f ? nz.bi() : 0.0f) + nz.bi() * 0.02f; }                     // vinyl
        else { if (i == 0) f.set (fc, 3.0f, sr); v = f.bp (nz.bi()) * (0.6f + 0.4f * std::sin (kTwoPi * 3.0f * x)) * std::sin (kPi * x); } // luft
        // diffusion: liten allpass för rumskänsla
        const float d = ap.readInt (1777);
        const float y = v + d * 0.5f;
        ap.push (y);
        b[(size_t) i] = d - 0.5f * y;
    }
    return make (b, kBrus, 0.0f, clampf (fc / 6600.0f, 0, 1), 0.6f, seed);
}

inline std::shared_ptr<Bank> build (uint32_t seed)
{
    auto bank = std::make_shared<Bank>();
    for (int i = 0; i < 48; ++i) bank->boxes[kKlick].push_back (klick (hashMix (seed, 1, (uint32_t) i)));
    for (int i = 0; i < 48; ++i) bank->boxes[kTick].push_back (tick (hashMix (seed, 2, (uint32_t) i)));
    for (int i = 0; i < 64; ++i) bank->boxes[kRost].push_back (rost (hashMix (seed, 3, (uint32_t) i)));
    for (int i = 0; i < 40; ++i) bank->boxes[kTon].push_back (ton (hashMix (seed, 4, (uint32_t) i)));
    for (int i = 0; i < 32; ++i) bank->boxes[kBrus].push_back (brus (hashMix (seed, 5, (uint32_t) i)));
    for (int b = 0; b < kNumBoxes; ++b) { sortBox (bank->boxes[(size_t) b]); bank->factory[(size_t) b] = true; }
    return bank;
}
} // namespace factory
} // namespace sp
