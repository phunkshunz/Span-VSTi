#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

namespace sp
{
inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
inline juce::String lid (int lane, const char* name) { return "l" + juce::String (lane) + "_" + name; }

inline juce::StringArray keyNames() { return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; }
inline juce::StringArray scaleNames() { return { "MOLL", "DORISK", "FRYGISK", "MOLLPENTA", "KVINT" }; }
inline juce::StringArray dnaNames() { juce::StringArray a; for (int i = 0; i < kNumDna; ++i) a.add (dnaTable (i).name); return a; }
inline juce::StringArray bageLenNames() { return { "6 MIN", "10 MIN", "20 MIN", "45 MIN" }; }
inline int bageMinutes (int i) { static const int m[] = { 6, 10, 20, 45 }; return m[juce::jlimit (0, 3, i)]; }
inline juce::StringArray ettanNames() { return { "4 TAKTER", "8 TAKTER", "16 TAKTER", "AV" }; }
inline int ettanBars (int i) { static const int m[] = { 4, 8, 16, 0 }; return m[juce::jlimit (0, 3, i)]; }
inline juce::StringArray ageNames() { return { "NY", "MJUK 12", "GRUS 12", "VARM" }; }
inline juce::StringArray laneAgeNames() { return { "GLOBAL", "NY", "MJUK 12", "GRUS 12", "VARM" }; }
inline juce::StringArray boxNames() { return { "AUTO", "KLICK", "TICK", u8 ("RÖST"), "TON", "BRUS", u8 ("SPÖKE") }; }
inline juce::StringArray radioNames() { return { "4 TAKTER", "8 TAKTER", "16 TAKTER", "32 TAKTER" }; }
inline int radioBars (int i) { static const int m[] = { 4, 8, 16, 32 }; return m[juce::jlimit (0, 3, i)]; }
inline juce::StringArray spokeSourceNames() { return { "EGET", "VENTIL", u8 ("BÅDA"), "SIDOKEDJA" }; }
inline juce::StringArray kallaNames() { juce::StringArray a; for (auto* n : kKallaNamn) a.add (juce::String::fromUTF8 (n)); return a; }
inline juce::StringArray guldNames() { return { "5 MIN", "10 MIN", "20 MIN" }; }
inline int guldMinutes (int i) { static const int m[] = { 5, 10, 20 }; return m[juce::jlimit (0, 2, i)]; }

struct LaneDefaults { float niva, drift, tathet, farg, pan, langd; };
inline LaneDefaults laneDefaults (int lane)
{
    static const LaneDefaults d[kLanes] = {
        { 0.82f, 0.00f, 0.50f, 0.0f, 0.0f, 1.0f },   // KICK
        { 0.72f, 0.18f, 0.45f, -0.2f, 0.0f, 0.4f },  // BAS
        { 0.62f, 0.30f, 0.45f, 0.0f, 0.3f, 1.0f },   // KLICK
        { 0.55f, 0.35f, 0.50f, 0.2f, 0.5f, 0.7f },   // TICK
        { 0.50f, 0.40f, 0.35f, 0.0f, 0.6f, 1.0f },   // RÖST
        { 0.45f, 0.30f, 0.35f, -0.1f, 0.5f, 0.9f },  // TON
        { 0.38f, 0.15f, 0.40f, 0.0f, 0.8f, 1.0f },   // LUFT
        { 0.32f, 0.45f, 0.40f, -0.2f, 0.7f, 1.0f },  // SPÖKE
    };
    return d[lane];
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; };
    auto bip = [] (float v, int) { return (v > 0 ? "+" : "") + String (juce::roundToInt (v * 100.0f)); };
    int ver = 1;
    auto addF = [&] (const String& id, const String& name, NormalisableRange<float> r, float def, std::function<String (float, int)> fmt = nullptr)
    {
        auto attrs = AudioParameterFloatAttributes();
        if (fmt) attrs = attrs.withStringFromValueFunction (fmt);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, ver }, name, r, def, attrs));
    };
    auto addC = [&] (const String& id, const String& name, const StringArray& c, int def) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, ver }, name, c, def)); };
    auto addB = [&] (const String& id, const String& name, bool def) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, ver }, name, def)); };

    addC ("tonart", "Tonart", keyNames(), 9);
    addC ("skala", "Skala", scaleNames(), 0);
    addC ("dna", "Groove-DNA", dnaNames(), 3);
    addF ("svang", u8 ("Sväng"), { 0.0f, 1.2f }, 0.7f, pct);
    addF ("bage", u8 ("Båge"), { 0.0f, 1.0f }, 0.0f, pct);
    addC ("bagelangd", u8 ("Bågens längd"), bageLenNames(), 1);
    addC ("ettan", "Ettan", ettanNames(), 1);
    addC ("alder", u8 ("Ålder"), ageNames(), 1);
    addF ("skiva", "Skiva", { 0.0f, 1.0f }, 0.15f, pct);
    addF ("band", "Band", { 0.0f, 1.0f }, 0.25f, pct);
    addF ("glid", "Glid", { 0.0f, 1.0f }, 0.35f, pct);
    addF ("ut", "Ut", { -24.0f, 6.0f, 0.1f }, 0.0f, [] (float v, int) { return String (v, 1) + " dB"; });
    addB ("radio", "Radio", false);
    addC ("radiotakt", "Radio-takt", radioNames(), 2);
    addC ("spokekalla", u8 ("Spökets källa"), spokeSourceNames(), 0);
    addF ("slingakanal", "Slinga-kanal", { 1.0f, 4.0f, 1.0f }, 1.0f, [] (float v, int) { return String (juce::roundToInt (v)); });
    addB ("foljmidi", u8 ("Följ MIDI"), true);
    addC ("guldmin", "GULD-minuter", guldNames(), 1);
    // SPÅN 2
    addC ("kalla", u8 ("Källa"), kallaNames(), 0);
    addF ("svar", "Svar", { 0.0f, 1.0f }, 0.0f, pct);
    addF ("ata", u8 ("Äta"), { 0.0f, 1.0f }, 0.0f, pct);
    addB ("midispel", "Spela MIDI", false);

    addF ("k_ton", "Kick ton", { 38.0f, 72.0f, 0.1f }, 50.0f, [] (float v, int) { return String (juce::roundToInt (v)) + " Hz"; });
    addF ("k_langd", u8 ("Kick längd"), { 0.0f, 1.0f }, 0.32f, pct);
    addF ("k_klick", "Kick klick", { 0.0f, 1.0f }, 0.35f, pct);
    addF ("k_driv", "Kick driv", { 0.0f, 1.0f }, 0.3f, pct);

    for (int i = 0; i < kLanes; ++i)
    {
        const auto d = laneDefaults (i);
        const String n = String::fromUTF8 (laneName (i)) + " ";
        addF (lid (i, "niva"), n + u8 ("nivå"), { 0.0f, 1.0f }, d.niva, pct);
        addF (lid (i, "drift"), n + "drift", { 0.0f, 1.0f }, d.drift, pct);
        addF (lid (i, "tathet"), n + u8 ("täthet"), { 0.0f, 1.0f }, d.tathet, pct);
        addF (lid (i, "farg"), n + u8 ("färg"), { -1.0f, 1.0f }, d.farg, bip);
        addB (lid (i, "frys"), n + "frys", false);
        addB (lid (i, "tyst"), n + "tyst", false);
        addF (lid (i, "steg"), n + "steg", { 0.0f, 32.0f, 1.0f }, 0.0f, [] (float v, int) { return v < 0.5f ? String ("AUTO") : String (juce::roundToInt (v)); });
        addF (lid (i, "ton"), n + "ton", { -24.0f, 24.0f, 1.0f }, 0.0f, [] (float v, int) { return (v > 0 ? "+" : "") + String (juce::roundToInt (v)); });
        addF (lid (i, "langd"), n + u8 ("längd"), { 0.0f, 1.0f }, d.langd, pct);
        addF (lid (i, "bakl"), n + u8 ("baklänges"), { 0.0f, 1.0f }, i == LSpoke ? 0.5f : 0.0f, pct);
        addF (lid (i, "pan"), n + "spridning", { 0.0f, 1.0f }, d.pan, pct);
        addC (lid (i, "alder"), n + u8 ("ålder"), laneAgeNames(), 0);
        addC (lid (i, "lada"), n + u8 ("låda"), boxNames(), 0);
    }
    return l;
}

inline float pv (const juce::AudioProcessorValueTreeState& s, const juce::String& id) { return s.getRawParameterValue (id)->load(); }

// Pekare till de råa parametervärdena, så att ljudtråden slipper strängsökningar.
struct ParamCache
{
    std::atomic<float>* g[32] {};
    std::atomic<float>* lane[kLanes][13] {};
    void init (juce::AudioProcessorValueTreeState& s)
    {
        static const char* globals[] = { "tonart", "skala", "dna", "svang", "bage", "bagelangd", "ettan", "alder", "skiva", "band", "glid", "ut",
                                         "foljmidi", "k_ton", "k_langd", "k_klick", "k_driv", "svar" };
        for (int i = 0; i < 18; ++i) g[i] = s.getRawParameterValue (globals[i]);
        static const char* ln[] = { "niva", "drift", "tathet", "farg", "frys", "tyst", "steg", "ton", "langd", "bakl", "pan", "alder", "lada" };
        for (int i = 0; i < kLanes; ++i) for (int k = 0; k < 13; ++k) lane[i][k] = s.getRawParameterValue (lid (i, ln[k]));
    }
    void read (EngineParams& p) const
    {
        p.key = (int) g[0]->load(); p.scale = (int) g[1]->load(); p.dna = (int) g[2]->load();
        p.svang = g[3]->load(); p.bage = g[4]->load(); p.bageMinutes = bageMinutes ((int) g[5]->load());
        p.ettanBars = ettanBars ((int) g[6]->load()); p.age = (int) g[7]->load();
        p.skiva = g[8]->load(); p.band = g[9]->load(); p.glid = g[10]->load();
        p.out = juce::Decibels::decibelsToGain (g[11]->load());
        p.followMidi = g[12]->load() > 0.5f;
        p.kTon = g[13]->load(); p.kLangd = g[14]->load(); p.kKlick = g[15]->load(); p.kDriv = g[16]->load();
        p.svar = g[17]->load();
        for (int i = 0; i < kLanes; ++i)
        {
            auto& L = p.lane[i];
            L.niva = lane[i][0]->load(); L.drift = lane[i][1]->load(); L.tathet = lane[i][2]->load(); L.farg = lane[i][3]->load();
            L.frys = lane[i][4]->load() > 0.5f; L.tyst = lane[i][5]->load() > 0.5f;
            L.steg = (int) std::lround (lane[i][6]->load()); L.ton = lane[i][7]->load(); L.langd = lane[i][8]->load();
            L.bakl = lane[i][9]->load(); L.pan = lane[i][10]->load();
            L.age = (int) lane[i][11]->load() - 1; L.lada = (int) lane[i][12]->load() - 1;
        }
    }
};
} // namespace sp
