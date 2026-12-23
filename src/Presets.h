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
            { "SNETT", 3, 0.95f, 9, 0, 1, 0.25f, 0.3f, 0.55f, 0.6f, 0.55f, 0.35f, 0.4f, 0.35f, 0.45f, 0.5f, 0.45f, 0.42f, 49, 0.3f, 0.3f,
              { "Fuktig Källare", "Gungande Plåt", "Sju Timmar", "Frankfurtbryggan", "Berusad Hi-hat", "Kvart I Sex", "Mjuk Nit", "Efterfest" } },
            { "LEKSTUGA", 4, 0.75f, 5, 1, 2, 0.15f, 0.25f, 0.55f, 0.55f, 0.45f, 0.45f, 0.35f, 0.3f, 0.5f, 0.45f, 0.35f, 0.35f, 52, 0.28f, 0.4f,
              { "Lekstuga", "Glitter I Golvbrunnen", "Spegelkula", "Rak Rygg", "Halv Sju", "Mjukstart", "Luomos Trappa", "Kvällsdopp" } },
            { "PACKAT", 1, 0.7f, 0, 3, 3, 0.1f, 0.35f, 0.5f, 0.5f, 0.3f, 0.55f, 0.4f, 0.2f, 0.45f, 0.4f, 0.3f, 0.3f, 50, 0.35f, 0.3f,
              { "Kölnervals", "Popteknik", "Grå Puls", "Sockerbit", "Gummiband", "Trevåning", "Sen Buss", "Fyrkant" } },
            { "LINDANS", 4, 0.85f, 2, 0, 1, 0.1f, 0.2f, 0.5f, 0.55f, 0.7f, 0.3f, 0.25f, 0.35f, 0.5f, 0.45f, 0.6f, 0.5f, 53, 0.25f, 0.45f,
              { "Radiosökaren", "Fonem", "Hackad Kanal", "Tusen Stavelser", "Transistor", "Skvaller", "Mitt Sätt", "Stationsbyte" } },
            { "MINSTA", 0, 0.45f, 7, 4, 0, 0.0f, 0.2f, 0.6f, 0.6f, 0.2f, 0.25f, 0.3f, 0.25f, 0.4f, 0.35f, 0.25f, 0.28f, 47, 0.42f, 0.25f,
              { "Plastisk", "Minuspol", "Torr Is", "Kall Kontakt", "Tunn Tråd", "Skelett", "Klinisk", "Nolla" } },
            { "ROMINIMAL", 5, 0.8f, 10, 2, 2, 0.3f, 0.35f, 0.5f, 0.5f, 0.45f, 0.4f, 0.45f, 0.4f, 0.55f, 0.45f, 0.4f, 0.48f, 48, 0.36f, 0.3f,
              { "Bukarest Sex", "Lång Korridor", "Evighetsloop", "Morgonsol", "Rumänsk Väg", "Djup Golv", "Tredje Timmen", "Svart Vax" } },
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
                v.push_back ({ "bagelangd", (float) (k == 7 ? 3 : 1) });  // sista: 45 min långt läge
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
        // Original role-based recipes. Keep the 64 legacy indices intact.
        struct Circuit {const char* group;const char* name;int dna;float swing;float drift;int age;float levels[6];int cycles[6];float arc;};
        static const Circuit circuits[]={
         {"CLASSIC CIRCUITS","Reduced Circuit",0,.44f,.13f,0,{.58f,.52f,.08f,.18f,.12f,.09f},{7,16,5,11,13,9},0},
         {"CLASSIC CIRCUITS","Overhang",3,.91f,.24f,1,{.45f,.68f,.18f,.22f,.24f,.17f},{5,7,9,13,11,15},.1f},
         {"CLASSIC CIRCUITS","Magnetic Tape",2,.75f,.36f,3,{.47f,.31f,.45f,.4f,.42f,.31f},{11,16,13,7,15,19},.4f},
         {"CLASSIC CIRCUITS","Negative Space",0,.40f,.09f,0,{.41f,.36f,0,.26f,.08f,.0f},{13,16,16,5,17,7},0},
         {"CLASSIC CIRCUITS","Rotating Valve",5,.83f,.38f,2,{.55f,.52f,.33f,.23f,.27f,.43f},{7,11,5,9,13,17},.25f},
         {"CLASSIC CIRCUITS","Dub Relay",6,.61f,.22f,3,{.25f,.40f,.22f,.51f,.37f,.32f},{16,7,11,5,13,19},.2f},
         {"CLASSIC CIRCUITS","Skewed Concrete",1,.69f,.47f,2,{.59f,.42f,.34f,.13f,.26f,.31f},{9,13,7,5,11,15},.3f},
         {"CLASSIC CIRCUITS","Glass Motor",4,.82f,.20f,1,{.36f,.56f,.48f,.33f,.15f,.23f},{15,7,9,11,5,13},0},
         {"DUB MACHINES","Submerged Walls",6,.56f,.28f,3,{.27f,.34f,.11f,.63f,.44f,.52f},{11,16,13,7,19,17},.38f},
         {"DUB MACHINES","Echoing Shaft",3,.79f,.25f,1,{.33f,.42f,.18f,.55f,.33f,.43f},{7,9,11,5,19,13},.15f},
         {"MICRO POLY","Fragment Shift",5,.95f,.48f,1,{.47f,.58f,.31f,.28f,.21f,.36f},{5,7,11,13,15,17},.12f},
         {"MICRO POLY","Wider Teeth",4,.66f,.32f,2,{.50f,.47f,.24f,.44f,.29f,.30f},{9,13,17,7,15,11},.3f},
         {"FOUND SOUNDS","Short Fibre",2,.81f,.44f,2,{.51f,.42f,.59f,.19f,.42f,.36f},{7,11,13,17,5,19},.3f},
         {"FOUND SOUNDS","Vocal Shavings",4,.87f,.30f,1,{.33f,.39f,.66f,.29f,.21f,.39f},{5,9,7,11,19,13},.15f},
         {"LONG ARC","Dawn Shift",3,.64f,.20f,0,{.42f,.53f,.17f,.28f,.41f,.25f},{16,7,11,13,17,5},.8f},
         {"LONG ARC","Night Conveyor",5,.89f,.42f,3,{.53f,.49f,.31f,.34f,.31f,.42f},{7,11,17,13,19,9},.95f}
        };
        static const char* forms[]={"Floor","Counterpulse","Broken Air","Afterhours","Long Form","Ghost Mix"};
        for(int i=0;i<16;++i)for(int f=0;f<6;++f){
            const auto& c=circuits[i];Preset p;
            p.group=c.group;p.name=juce::String(c.name)+" / "+forms[f];p.seed=mh::hashMix(0x5a12,i,f);
            auto add=[&](juce::String id,float v){p.values.emplace_back(id,v);};
            add("dna",c.dna);add("svang",c.swing);add("alder",c.age);add("tonart",(i*5)%12);add("skala",i%3);
            add("bage",f==4?std::max(.75f,c.arc):c.arc);add("bagelangd",f==4?3:1);
            add("band",i%4*.11f+.12f);add("skiva",c.age==3?.25f:.06f);add("glid",f==1?.5f:.18f);
            add("k_ton",46+(i%6)*1.5f);add("k_langd",f==0?.42f:.27f);add("k_klick",f==3?.16f:.34f);
            add(lid(0,"niva"),.82f);add(lid(1,"niva"),f==2?.40f:.67f);add(lid(1,"tathet"),f==1?.65f:.32f);
            for(int l=2;l<kLanes;++l){int j=l-2;float level=c.levels[j];
                if(f==2 && (l==LTon||l==LRost))level*=.35f;
                if(f==5 && l==LSpoke)level=std::max(.48f,level);
                add(lid(l,"niva"),level);add(lid(l,"drift"),f==0?c.drift*.5f:c.drift);
                add(lid(l,"steg"),float(f==0?16:c.cycles[(j+(f==1?1:0))%6]));
                add(lid(l,"tathet"),f==1?.68f:(f==2?.24f:.40f));
                add(lid(l,"farg"),f==3?-.40f:(f==1?.20f:0));
                add(lid(l,"bakl"),f==5?.65f:(f==3?.20f:.04f));
                add(lid(l,"pan"),f==2?.75f:.30f);add(lid(l,"langd"),f==2?.28f:(f==3?.9f:.62f));
            }
            out.push_back(std::move(p));
        }

        // New floor-oriented bank; append so existing program indexes remain valid.
        {
            static const char* names[] = { "Concrete Shuffle", "Salt Circuit", "Dry Basement", "Shifting Dust", "Subway Dub", "Mute Machinery", "Afterdark Fibre", "Low Pressure" };
            for (int i = 0; i < 8; ++i) for (int f = 0; f < 2; ++f)
            {
                Preset p; p.group = "UNDERGROUND"; p.name = juce::String (names[i]) + (f ? " / Reduced" : " / Floor");
                p.seed = mh::hashMix (0x4c0d, i, f);
                auto add = [&] (juce::String id, float v) { p.values.emplace_back (id,v); };
                add("dna", 1 + i % 5); add("svang", 0.52f + 0.045f*i); add("alder", i % 4);
                add("tonart", (i*5)%12); add("skala", i%3); add("band", 0.25f + 0.035f*i); add("skiva", 0.08f);
                add("k_ton", 46.f + i%4*2.f); add("k_langd", 0.37f); add("k_klick", 0.22f);
                const int cycles[] = { 16, 16, 7, 11, 13, 5, 15, 9 };
                for (int l = 0; l < kLanes; ++l)
                {
                    add(lid(l,"niva"), l==0 ? .82f : l==1 ? .63f : (f && (l==LRost || l==LTon)) ? .18f : .36f + .035f*((l+i)%4));
                    add(lid(l,"steg"), l<2 ? 16.f : (float) cycles[l]);
                    add(lid(l,"drift"), l<2 ? .12f : .28f+.04f*(i%4));
                    add(lid(l,"tathet"), l<2 ? .35f : .3f+.08f*((l+i)%4));
                    add(lid(l,"farg"), l<2 ? 0.f : -.16f-.07f*(i%3));
                }
                out.push_back (std::move (p));
            }
        }
        return out;
    }();
    return all;
}
} // namespace sp
