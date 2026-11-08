// SPÅN 2-tester: SpanTest
//   SAMMA   AUTO hackar exakt som SPÅN 1
//   KÄLLA   varje läge ger rimliga spån, inga NaN, inga toppar
//   ÄTA     mixInto byter lagom många spån
//   MIDI    tangenter låter även när transporten står still
//   SVAR    tyst sidokedja ändrar ingenting, ljud i sidokedjan ger plats
//   BUSSAR  sidokedjan påslagen (som Bitwig gör) ger fortfarande ljud
#include "PluginProcessor.h"
#include "Spans_old.h"
#include <cstdio>

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (! ok) ++failures;
}

static std::vector<float> testSignal (int kind, int n, double sr)
{
    std::vector<float> x ((size_t) n, 0.0f);
    mh::Rng r (77 + (uint32_t) kind);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double beat = std::fmod (t, 0.25);
        float v = 0;
        if (kind == 0) v = (float) (std::exp (-beat * 60.0) * (std::sin (6.28 * 120 * t) * 0.8 + r.bi() * 0.4));      // trummor
        if (kind == 1) { const int note = (int) (t / 0.5) % 4; const double f = 220.0 * std::pow (2.0, (note * 3) / 12.0);
                         v = (float) (std::sin (6.28 * f * t) * 0.5 * std::min (1.0, std::fmod (t, 0.5) * 50.0)); }     // synt
        if (kind == 2) v = (float) (std::sin (6.28 * 110 * t + 2.0 * std::sin (6.28 * 0.3 * t)) * 0.3 + r.bi() * 0.05); // pad
        if (kind == 3) v = (float) ((std::fmod (t, 0.6) < 0.35 ? std::sin (6.28 * 160 * t) * 0.4 : r.bi() * 0.1));       // röst-aktigt
        x[(size_t) i] = v;
    }
    return x;
}

static double energyAbove (const juce::AudioBuffer<float>& b, float hz, double sr)
{
    mh::Svf f; f.set (hz, 0.7f, (float) sr);
    double e = 0;
    for (int i = 0; i < b.getNumSamples(); ++i) { const float y = f.hp (b.getSample (0, i)); e += (double) y * y; }
    return e;
}

// renderar en processor i s sekunder; side = 0 tyst, 1 brus in i sidokedjan, -1 sidokedjan av
static juce::AudioBuffer<float> render (float svar, int side, float seconds)
{
    SpanProcessor p;
    if (side >= 0)
    {
        auto layout = p.getBusesLayout();
        layout.inputBuses.getReference (0) = juce::AudioChannelSet::stereo();
        p.setBusesLayout (layout);
    }
    p.setParam ("svar", svar);
    const double sr = 48000.0; const int bs = 512;
    p.setRateAndBufferSizeDetails (sr, bs);
    p.prepareToPlay (sr, bs);
    const int total = (int) (seconds * sr);
    juce::AudioBuffer<float> out (2, total), buf (2, bs);
    juce::MidiBuffer midi;
    mh::Rng r (9);
    for (int pos = 0; pos < total; pos += bs)
    {
        const int n = std::min (bs, total - pos);
        buf.setSize (2, n, false, false, true);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i) buf.setSample (c, i, side == 1 ? r.bi() * 0.5f : 0.0f);
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, n);
    }
    return out;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 44100.0;
    const int n = (int) (sr * 6.0);

    // ---- SAMMA
    {
        bool same = true; int count = 0;
        for (int kind = 0; kind < 4; ++kind)
        {
            const auto x = testSignal (kind, n, sr);
            auto a = sp_old::chop (x.data(), x.data(), n, sr, 160, 1234);
            auto b = sp::chop (x.data(), x.data(), n, sr, 160, 1234);
            if (a.size() != b.size()) { same = false; continue; }
            for (size_t i = 0; i < a.size(); ++i)
            {
                ++count;
                if (a[i]->l != b[i]->l || a[i]->r != b[i]->r || a[i]->box != b[i]->box || a[i]->midi != b[i]->midi || a[i]->bright != b[i]->bright) same = false;
            }
        }
        std::printf ("SAMMA    %d spån jämförda\n", count);
        check (same && count > 0, "AUTO hackar sampel för sampel som SPÅN 1");
    }

    // ---- KÄLLA
    {
        bool ok = true;
        for (int k = 0; k < sp::kNumKalla; ++k)
        {
            int total = 0, ton = 0; float pk = 0; bool finite = true; int minLen = 1 << 30;
            for (int kind = 0; kind < 4; ++kind)
            {
                const auto x = testSignal (kind, n, sr);
                auto v = sp::chop (x.data(), x.data(), n, sr, 160, 99, -1, k, 124.0);
                total += (int) v.size();
                for (auto& s : v)
                {
                    minLen = std::min (minLen, s->length());
                    if (kind == 1 && s->box == mh::kTon) ++ton;
                    for (int i = 0; i < s->length(); ++i)
                    {
                        if (! std::isfinite (s->l[(size_t) i])) finite = false;
                        pk = std::max (pk, std::fabs (s->l[(size_t) i]));
                    }
                }
            }
            std::printf ("KÄLLA    %-8s %4d spån, kortast %5.1f ms, topp %.2f, synt->TON %d\n", sp::kKallaNamn[k], total, minLen / 48.0, pk, ton);
            ok = ok && total > 8 && finite && pk <= 0.86f;
            if (k == sp::KPad) ok = ok && minLen >= (int) (0.079 * 48000);
            if (k == sp::KSynt) ok = ok && ton > 3;
        }
        check (ok, "alla KÄLLA-lägen ger rena spån inom nivå");
    }

    // ---- ÄTA
    {
        auto bank = sp::factory::build (0xfab);
        const auto before = *bank;
        const auto x = testSignal (0, n, sr);
        auto food = sp::chop (x.data(), x.data(), n, sr, 64, 5, -1, sp::KAuto, 124.0);
        const int changed = sp::mixInto (*bank, food, 0.1f, 3);
        int total = 0; for (int b = 0; b < mh::kNumBoxes; ++b) total += bank->count (b);
        std::printf ("ÄTA      %d av %d spån bytta\n", changed, total);
        bool counts = true; for (int b = 0; b < mh::kNumBoxes; ++b) counts = counts && bank->count (b) == before.count (b);
        check (changed > 0 && changed <= total / 5 && counts, "ÄTA byter en liten andel och lådorna behåller sin storlek");
    }

    // ---- MIDI (transporten stilla)
    {
        auto bank = sp::factory::build (0xfab);
        sp::Engine e; e.prepare (48000.0, 1);
        e.bank.store (bank.get());
        sp::EngineParams p;
        p.skiva = 0.0f;   // utan vinylsus, så att tystnad är tystnad
        std::vector<float> L (48000), R (48000);
        e.process (p, 124.0, 0.0, false, L.data(), R.data(), 24000);
        float quiet = 0; for (int i = 0; i < 24000; ++i) quiet = std::max (quiet, std::fabs (L[(size_t) i]));
        e.midiHit (sp::LKlick, -1, 1.0f, 100);
        e.midiHit (sp::LTon, 67, 0.9f, 4000);
        e.midiHit (sp::LKick, -1, 1.0f, 8000);
        std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
        e.process (p, 124.0, 0.0, false, L.data(), R.data(), 24000);
        float pk = 0, early = 0;
        for (int i = 0; i < 24000; ++i) { pk = std::max (pk, std::fabs (L[(size_t) i])); if (i < 90) early = std::max (early, std::fabs (L[(size_t) i])); }
        std::printf ("MIDI     tyst %.5f, med tangenter topp %.3f, före första slaget %.5f\n", quiet, pk, early);
        check (quiet < 1.0e-4f && pk > 0.02f && pk <= 1.0f && early < 1.0e-4f, "tangenterna låter på rätt sampel, även utan play");
    }

    // ---- SVAR och BUSSAR
    {
        const auto a = render (0.0f, -1, 6.0f);
        const auto b = render (1.0f, 0, 6.0f);
        const auto c = render (1.0f, 1, 6.0f);
        double diff = 0; for (int i = 0; i < a.getNumSamples(); ++i) diff = std::max (diff, (double) std::fabs (a.getSample (0, i) - b.getSample (0, i)));
        const double ea = energyAbove (a, 3000.0f, 48000.0), ec = energyAbove (c, 3000.0f, 48000.0);
        const double rmsB = b.getRMSLevel (0, 0, b.getNumSamples());
        std::printf ("SVAR     tyst sidokedja skillnad %.2e, diskant med brus in %.0f %%\n", diff, 100.0 * ec / std::max (1e-12, ea));
        check (diff < 1.0e-6, "tyst sidokedja ändrar ingenting");
        check (ec < ea * 0.6, "SVAR ger plats när sidokedjan spelar");
        std::printf ("BUSSAR   rms med sidokedjan på %.4f\n", rmsB);
        check (rmsB > 0.01, "sidokedjan påslagen: huvudutgången låter");
        float pk = 0; for (int i = 0; i < c.getNumSamples(); ++i) pk = std::max (pk, std::fabs (c.getSample (0, i)));
        check (pk <= 1.0f, "ingen topp över 0 dBFS");
    }

    std::printf ("\n%s\n", failures ? "FEL" : "ALL OK");
    return failures ? 1 : 0;
}
