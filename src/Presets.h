#pragma once

#include "Params.h"
#include <map>

namespace sp
{
struct Preset
{
    juce::String group, name;
    uint32_t seed = 1;
    std::vector<std::pair<juce::String, float>> values;
};

// 64 fabriksljud: 8 grupper x 8. Varje grupp har en mall, varje ljud en variation av den.
inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> all = []
    {
        struct Tmpl
        {
            const char* group;
            int dna; float svang; int key; int scale; int age; float skiva, band;
            float tick, klick, rost, ton, luft, spoke;   // nivåer
            float dTick, dKlick, dRost;                   // tätheter
            float drift; float kTon, kLangd, kKlick;
            const char* names[8];
        };
        static const Tmpl t[] = {
            { "PERLON", 3, 0.95f, 9, 0, 1, 0.25f, 0.3f, 0.55f, 0.6f, 0.55f, 0.35f, 0.4f, 0.35f, 0.45f, 0.5f, 0.45f, 0.42f, 49, 0.3f, 0.3f,
              { "Fuktig Källare", "Gungande Plåt", "Sju Timmar", "Frankfurtbryggan", "Berusad Hi-hat", "Kvart I Sex", "Mjuk Nit", "Efterfest" } },
            { "PLAYHOUSE", 4, 0.75f, 5, 1, 2, 0.15f, 0.25f, 0.55f, 0.55f, 0.45f, 0.45f, 0.35f, 0.3f, 0.5f, 0.45f, 0.35f, 0.35f, 52, 0.28f, 0.4f,
              { "Lekstuga", "Glitter I Golvbrunnen", "Spegelkula", "Rak Rygg", "Halv Sju", "Mjukstart", "Luomos Trappa", "Kvällsdopp" } },
            { "KOMPAKT", 1, 0.7f, 0, 3, 3, 0.1f, 0.35f, 0.5f, 0.5f, 0.3f, 0.55f, 0.4f, 0.2f, 0.45f, 0.4f, 0.3f, 0.3f, 50, 0.35f, 0.3f,
              { "Kölnervals", "Popteknik", "Grå Puls", "Sockerbit", "Gummiband", "Trevåning", "Sen Buss", "Fyrkant" } },
            { "TRAPEZ", 4, 0.85f, 2, 0, 1, 0.1f, 0.2f, 0.5f, 0.55f, 0.7f, 0.3f, 0.25f, 0.35f, 0.5f, 0.45f, 0.6f, 0.5f, 53, 0.25f, 0.45f,
              { "Radiosökaren", "Fonem", "Hackad Kanal", "Tusen Stavelser", "Transistor", "Skvaller", "Mitt Sätt", "Stationsbyte" } },
            { "MINUS", 0, 0.45f, 7, 4, 0, 0.0f, 0.2f, 0.6f, 0.6f, 0.2f, 0.25f, 0.3f, 0.25f, 0.4f, 0.35f, 0.25f, 0.28f, 47, 0.42f, 0.25f,
              { "Plastisk", "Minuspol", "Torr Is", "Kall Kontakt", "Tunn Tråd", "Skelett", "Klinisk", "Nolla" } },
            { "ROMINIMAL", 5, 0.8f, 10, 2, 2, 0.3f, 0.35f, 0.5f, 0.5f, 0.45f, 0.4f, 0.45f, 0.4f, 0.55f, 0.45f, 0.4f, 0.48f, 48, 0.36f, 0.3f,
              { "Bukarest Sex", "Lång Korridor", "Evighetsloop", "Morgonsol", "Raresh Väg", "Djup Golv", "Tredje Timmen", "Svart Vax" } },
            { "DUB", 6, 0.6f, 4, 0, 3, 0.35f, 0.45f, 0.4f, 0.4f, 0.25f, 0.6f, 0.55f, 0.45f, 0.35f, 0.3f, 0.25f, 0.25f, 46, 0.45f, 0.2f,
              { "Basen I Väggen", "Ånga", "Kanal Ett", "Rimfrost", "Djupt Vatten", "Ekot Av Ett Ekot", "Kokpunkt", "Grå Dimma" } },
            { "MASKINHALLEN", 2, 0.85f, 9, 0, 1, 0.2f, 0.4f, 0.55f, 0.6f, 0.5f, 0.45f, 0.4f, 0.4f, 0.55f, 0.5f, 0.45f, 0.45f, 50, 0.32f, 0.35f,
              { "Fuktigt Betonggolv", "Docklands", "Svarvspån", "Kopparrör", "Nattskift", "Bärande Vägg", "Smält Bly", "Varvsporten" } },
        };
        std::vector<Preset> out;
        for (int gi = 0; gi < 8; ++gi)
        {
            const auto& T = t[gi];
            for (int k = 0; k < 8; ++k)
            {
                Preset p;
                p.group = T.group;
                p.name = juce::String::fromUTF8 (T.names[k]);
                p.seed = mh::hashMix (0xb0a7, (uint32_t) gi, (uint32_t) k);
                mh::Rng r (p.seed);
                auto vary = [&] (float v, float amt) { return mh::clampf (v + r.bi() * amt, 0.0f, 1.0f); };
                auto& v = p.values;
                v.push_back ({ "dna", (float) T.dna });
                v.push_back ({ "svang", mh::clampf (T.svang + r.bi() * 0.1f, 0.0f, 1.2f) });
                v.push_back ({ "tonart", (float) ((T.key + (k % 3 == 2 ? 5 : 0)) % 12) });
                v.push_back ({ "skala", (float) T.scale });
                v.push_back ({ "alder", (float) T.age });
                v.push_back ({ "skiva", T.skiva });
                v.push_back ({ "band", T.band });
                v.push_back ({ "glid", vary (0.35f, 0.2f) });
                v.push_back ({ "bage", k >= 6 ? 0.7f : 0.0f });          // två per grupp kör Bågen
                v.push_back ({ "bagelangd", (float) (k == 7 ? 3 : 1) });  // sista: 45 min Villalobos-läge
                v.push_back ({ "k_ton", T.kTon + r.bi() * 2.0f });
                v.push_back ({ "k_langd", vary (T.kLangd, 0.06f) });
                v.push_back ({ "k_klick", vary (T.kKlick, 0.08f) });
                const float lv[kLanes] = { 0.82f, 0.7f, T.klick, T.tick, T.rost, T.ton, T.luft, T.spoke };
                const float dn[kLanes] = { 0.5f, 0.45f, T.dKlick, T.dTick, T.dRost, 0.35f, 0.35f, 0.4f };
                for (int i = 0; i < kLanes; ++i)
                {
                    v.push_back ({ lid (i, "niva"), i < 2 ? lv[i] : vary (lv[i], 0.08f) });
                    v.push_back ({ lid (i, "tathet"), vary (dn[i], 0.1f) });
                    v.push_back ({ lid (i, "drift"), i == 0 ? 0.0f : vary (T.drift * (i == LBas ? 0.5f : 1.0f), 0.08f) });
                    v.push_back ({ lid (i, "farg"), mh::clampf (laneDefaults (i).farg + r.bi() * 0.25f, -1.0f, 1.0f) });
                }
                out.push_back (std::move (p));
            }
        }
        return out;
    }();
    return all;
}
} // namespace sp
