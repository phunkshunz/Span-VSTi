#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// MASUGN: smältugnen. Granulär effekt och instrument.
//
// Allt som går in (eller en fil du drar in) smälts i DEGELN, en buffert på 8 sekunder.
// Ur degeln gjuts ljudet om i korn: ett moln (SMÄLTA) och tre euklidiska GJUTFORMAR som
// gjuter rytmiska skurar i takt. Klaviaturen spelar molnet i de toner du håller.
namespace mu
{
inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

constexpr int kForms = 3;

// ---------- källan
enum Source { SrcIngang = 0, SrcFil, SrcBada };
inline const juce::StringArray& sourceNames() { static const juce::StringArray n { u8 ("INGÅNG"), "FIL", u8 ("BÅDA") }; return n; }

// ---------- kornens form (fönster)
enum Window { WMjuk = 0, WHard, WSlag, WBak };
inline const juce::StringArray& windowNames() { static const juce::StringArray n { "MJUK", u8 ("HÅRD"), "SLAG", u8 ("BAKÅT") }; return n; }
inline const juce::StringArray& windowHelp()
{
    static const juce::StringArray n { u8 ("Rund kurva: mjuka moln"), u8 ("Rak med korta kanter: tydliga bitar"),
                                       u8 ("Snabb attack, lång svans: slag"), u8 ("Lång attack, tvärt slut: sugande, som baklänges") };
    return n;
}

// ---------- tonhöjdens skala för spridning
inline const juce::StringArray& pitchScaleNames()
{
    static const juce::StringArray n { "FRI", "OKTAVER", "KVINTER", "MOLL", "MOLL PENTA" };
    return n;
}

// ---------- gjutformarnas takt
inline const juce::StringArray& rateNames() { static const juce::StringArray n { "1/4", "1/8", "1/16", "1/16T", "1/32" }; return n; }
inline double rateBeats (int i) { static const double b[] = { 1.0, 0.5, 0.25, 1.0 / 6.0, 0.125 }; return b[juce::jlimit (0, 4, i)]; }

// ---------- varifrån gjutformen hämtar: hur långt bak i degeln
inline const juce::StringArray& backNames() { static const juce::StringArray n { "NU", "1/16 sedan", "1/8 sedan", "1/4 sedan", "1/2 sedan", "1 takt sedan", "slump" }; return n; }
inline double backBeats (int i) { static const double b[] = { 0.0, 0.25, 0.5, 1.0, 2.0, 4.0, -1.0 }; return b[juce::jlimit (0, 6, i)]; }

inline const juce::StringArray& ettanNames() { static const juce::StringArray n { "ETTAN AV", "varje takt", "var 2:a takt", "var 4:e takt", "var 8:e takt" }; return n; }
inline int ettanBars (int i) { static const int v[] = { 0, 1, 2, 4, 8 }; return v[juce::jlimit (0, 4, i)]; }

inline juce::String fid (int form, const char* name) { return "g" + juce::String (form + 1) + "_" + name; }

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; });
    auto st = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { const int x = roundToInt (v); return (x > 0 ? "+" : "") + String (x) + " st"; });
    auto ms = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; });
    auto add = [&] (const char* id, const char* name, float lo, float hi, float def, AudioParameterFloatAttributes a, float skew = 1.0f)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, String::fromUTF8 (name), NormalisableRange<float> (lo, hi, 0.0f, skew), def, a));
    };

    // källa och degel
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "kalla", 1 }, String::fromUTF8 ("Källa"), sourceNames(), 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "frys", 1 }, "Frys", false));
    add ("omsmalt", "Omsmältning", 0.0f, 0.95f, 0.0f, pct);
    add ("skanna", "Skanna", -1.0f, 1.0f, 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return std::abs (v) < 0.005f ? String ("stilla") : (v > 0 ? "+" : "") + String (v, 2) + "x"; }));

    // smälta: molnet
    add ("tathet", "Täthet", 0.0f, 80.0f, 12.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + "/s"; }), 0.45f);
    add ("storlek", "Storlek", 8.0f, 1500.0f, 120.0f, ms, 0.4f);
    add ("position", "Position", 0.0f, 1.0f, 0.15f, pct);
    add ("jitter", "Jitter", 0.0f, 1.0f, 0.2f, pct);
    add ("tonhojd", "Tonhöjd", -24.0f, 24.0f, 0.0f, st);
    add ("spridning", "Spridning", 0.0f, 24.0f, 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String::fromUTF8 ("±") + String (v, 1) + " st"; }));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "skala", 1 }, "Skala", pitchScaleNames(), 0));
    add ("baklanges", "Baklänges", 0.0f, 1.0f, 0.0f, pct);
    add ("stereo", "Stereo", 0.0f, 1.0f, 0.5f, pct);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "form", 1 }, "Form", windowNames(), 0));
    add ("moln", "Moln", 0.0f, 1.0f, 0.7f, pct);   // molnets nivå
    // KLAVIATUR: molnet och formerna spelar bara när du håller tangenter, i deras tonhöjd
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "klav", 1 }, "Klaviatur", false));

    // gjutformarna
    static const int defSteps[] = { 16, 12, 7 };
    static const int defHits[]  = { 4, 3, 2 };
    static const int defRate[]  = { 2, 2, 1 };
    static const int defBack[]  = { 2, 3, 5 };
    static const bool defOn[]   = { true, false, false };
    for (int f = 0; f < kForms; ++f)
    {
        const String n = "Form " + String (f + 1) + " ";
        l.add (std::make_unique<AudioParameterBool> (ParameterID { fid (f, "on"), 1 }, n + "Pa", defOn[f]));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { fid (f, "steg"), 1 }, n + "Steg", 1, 16, defSteps[f]));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { fid (f, "slag"), 1 }, n + "Slag", 0, 16, defHits[f]));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { fid (f, "vrid"), 1 }, n + "Vrid", 0, 15, 0));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { fid (f, "takt"), 1 }, n + "Takt", rateNames(), defRate[f]));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { fid (f, "bak"), 1 }, n + "Bakat", backNames(), defBack[f]));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { fid (f, "langd"), 1 }, n + "Langd", NormalisableRange<float> (0.05f, 1.0f), 0.8f, pct));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { fid (f, "ton"), 1 }, n + "Ton", NormalisableRange<float> (-24.0f, 24.0f), 0.0f, st));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { fid (f, "korn"), 1 }, n + "Korn", 1, 8, 1));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { fid (f, "bakl"), 1 }, n + "Baklanges", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { fid (f, "niva"), 1 }, n + "Niva", NormalisableRange<float> (0.0f, 1.0f), 0.8f, pct));
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "ettan", 1 }, "Ettan", ettanNames(), 3));
    add ("dejavu", "Déjà vu", 0.0f, 1.0f, 0.8f, pct);
    add ("kaos", "Kaos", 0.0f, 1.0f, 0.15f, pct);

    // ässjan
    add ("glod", "Glöd", 0.0f, 1.0f, 0.2f, pct);
    add ("filter", "Filter", -1.0f, 1.0f, 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
    {
        const int x = roundToInt (v * 100.0f);
        return x == 0 ? String ("av") : (x < 0 ? String::fromUTF8 ("mörkt ") + String (-x) : "tunt " + String (x));
    }));
    add ("rymd", "Rymd", 0.0f, 1.0f, 0.25f, pct);
    add ("mix", "Mix", 0.0f, 1.0f, 0.6f, pct);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "ut", 1 }, "Ut", NormalisableRange<float> (-24.0f, 12.0f), 0.0f,
               AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    return l;
}
} // namespace mu
