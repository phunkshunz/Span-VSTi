#include "PluginEditor.h"

using namespace ArmColours;
using namespace mu;
using juce::String;
using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

namespace
{
juce::Colour formColour (int f) { static const juce::Colour c[] = { sodium, cold, steel }; return c[juce::jlimit (0, 2, f)]; }

//==============================================================================
class DiceButton : public juce::Button
{
public:
    explicit DiceButton (const String& tip = {}, const String& text = {}) : juce::Button ("dice"), label (text) { setTooltip (tip); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        if (label.isNotEmpty())
        {
            g.setColour (down ? raised.brighter (0.15f) : (over ? raised.brighter (0.06f) : raised)); g.fillRoundedRectangle (r, 4.0f);
            g.setColour (over ? sodium : line2); g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setColour (ArmColours::text); g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
            g.drawText (label, r.withTrimmedLeft (r.getHeight()), juce::Justification::centred);
            r = r.removeFromLeft (r.getHeight()).reduced (4.0f);
        }
        const float s = juce::jmin (r.getWidth(), r.getHeight());
        auto d = juce::Rectangle<float> (s, s).withCentre (r.getCentre());
        g.setColour (down ? sodium.brighter (0.2f) : (over ? sodium : sodiumDk)); g.fillRoundedRectangle (d, s * 0.22f);
        g.setColour (ground); const float pr = s * 0.09f;
        auto pip = [&] (float fx, float fy) { g.fillEllipse (d.getX() + d.getWidth() * fx - pr, d.getY() + d.getHeight() * fy - pr, pr * 2, pr * 2); };
        if (face % 2 == 1) pip (0.5f, 0.5f);
        if (face >= 2) { pip (0.27f, 0.27f); pip (0.73f, 0.73f); }
        if (face >= 4) { pip (0.73f, 0.27f); pip (0.27f, 0.73f); }
        if (face == 6) { pip (0.27f, 0.5f); pip (0.73f, 0.5f); }
    }
    void roll() { face = juce::Random::getSystemRandom().nextInt (6) + 1; repaint(); }
    int face = 5; String label;
};

//==============================================================================
// UGNEN: degeln som en glödande ring, kornen som gnistor där de läser, gjutformarna runt om.
class Furnace : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Furnace (MasugnProcessor& p) : proc (p)
    {
        setTooltip (String::fromUTF8 ("Degeln: ljudet som smälts, varvet runt. Gnistorna är kornen, där de läser just nu. Ytterst: gjutformarna."));
    }

    void tick()
    {
        for (int f = 0; f < kForms; ++f)
        {
            const int c = proc.engine.formHits[(size_t) f].load();
            if (c != lastHits[(size_t) f]) { lastHits[(size_t) f] = c; flash[(size_t) f] = 1.0f; }
            flash[(size_t) f] *= 0.82f;
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto p = proc.readPatch();
        auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 12.0f;
        const float rDeg = R * 0.62f;
        const auto file = proc.getFile();
        const bool showFile = p.source == SrcFil && file != nullptr;

        // glöd i botten
        const float heatAmt = 0.35f + 0.4f * p.glod + 0.25f * juce::jmin (1.0f, proc.engine.outLevel.load() * 2.0f);
        g.setGradientFill (juce::ColourGradient (heat (heatAmt).withAlpha (0.22f), c, ground.withAlpha (0.0f), c.translated (R, 0), true));
        g.fillEllipse (juce::Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c));

        // degeln (eller filen): vågform runt ringen
        {
            const int nb = 256;
            juce::Path wave;
            for (int k = 0; k <= nb; ++k)
            {
                float v = 0.0f;
                if (showFile) v = file->peaks[(size_t) ((k % nb) * (int) file->peaks.size() / nb)];
                else
                {
                    const auto& d = proc.engine.crucible();
                    const int len = proc.engine.crucibleLen(), wp = proc.engine.writePosLive.load();
                    // ringen visar de senaste 8 sekunderna, nu = högst upp
                    const int idx = (int) ((wp + (juce::int64) len * k / nb) % len);
                    const int span = juce::jmax (1, len / nb / 8);
                    for (int s = 0; s < span; s += 4) v = juce::jmax (v, std::abs (d.getSample (0, (idx + s) % len)));
                }
                const float rr = rDeg + juce::jmin (1.0f, v * 1.4f) * R * 0.2f;
                const auto pt = polar (c, rr, (double) k / nb);
                if (k == 0) wave.startNewSubPath (pt); else wave.lineTo (pt);
            }
            g.setColour (sodiumDk.withAlpha (0.2f));
            g.fillEllipse (juce::Rectangle<float> (rDeg * 2, rDeg * 2).withCentre (c));
            g.setColour (heat (0.55f).withAlpha (0.85f));
            g.strokePath (wave, juce::PathStrokeType (1.5f));
            g.setColour (line2); g.drawEllipse (juce::Rectangle<float> (rDeg * 2, rDeg * 2).withCentre (c), 1.0f);
        }
        // nu-markören (skrivhuvudet), eller filens läshuvud
        {
            const double a = showFile ? proc.engine.filePosLive.load() : 0.0;
            g.setColour (concrete);
            g.drawLine (juce::Line<float> (polar (c, rDeg * 0.86f, a), polar (c, rDeg * 1.32f, a)), 2.0f);
        }

        // kornen: gnistor där de läser. Nya korn ligger ute vid vågen, gamla sjunker in mot mitten.
        for (int k = 0; k < Engine::kGrains; ++k)
        {
            const float amp = proc.engine.gvAmp[(size_t) k].load();
            if (amp <= 0.0001f) continue;
            const bool fromFile = proc.engine.gvFile[(size_t) k].load();
            if (fromFile != showFile) continue;
            float pos = proc.engine.gvPos[(size_t) k].load();
            const float age = juce::jlimit (0.0f, 1.0f, proc.engine.gvAge[(size_t) k].load());
            if (! showFile)
            {
                // degeln ritas med nu högst upp
                const float wp = (float) proc.engine.writePosLive.load() / (float) juce::jmax (1, proc.engine.crucibleLen());
                pos -= wp; pos -= std::floor (pos);
            }
            const auto pt = polar (c, rDeg * (1.08f - 0.5f * age), pos);
            const float s = 3.0f + 10.0f * juce::jmin (1.0f, amp * 2.0f) * (1.0f - age);
            g.setColour (heat (1.0f - age * 0.8f).withAlpha (0.25f * (1.0f - age)));
            g.fillEllipse (juce::Rectangle<float> (s * 2.4f, s * 2.4f).withCentre (pt));
            g.setColour (heat (1.0f - age * 0.7f).withAlpha (0.9f * (1.0f - 0.6f * age)));
            g.fillEllipse (juce::Rectangle<float> (s, s).withCentre (pt));
        }

        // gjutformarna ytterst
        const double ppq = proc.engine.ppqLive.load();
        for (int f = 0; f < kForms; ++f)
        {
            const auto& fp = p.forms[(size_t) f];
            const float rr = R * (0.84f + 0.075f * (float) f);
            const auto col = formColour (f);
            g.setColour (line2.withAlpha (fp.on ? 1.0f : 0.4f));
            g.drawEllipse (juce::Rectangle<float> (rr * 2, rr * 2).withCentre (c), 1.0f);
            if (! fp.on) continue;
            const double sb = rateBeats (fp.rate);
            const double len = p.ettanBars > 0 ? 4.0 * p.ettanBars : 16.0;
            const double anchor = p.ettanBars > 0 ? std::floor (ppq / len + 1.0e-9) * len : 0.0;
            const int cur = (int) imod ((int64_t) std::floor ((ppq - anchor) / sb + 1.0e-6), std::max (1, fp.steps));
            for (int k = 0; k < fp.steps; ++k)
            {
                const auto pt = polar (c, rr, (double) k / fp.steps);
                const bool hit = euclid (k, fp.steps, fp.hits, fp.rot), now = k == cur;
                if (hit)
                {
                    const float s = 8.0f + (now ? 6.0f * flash[(size_t) f] : 0.0f);
                    g.setColour (now ? heat (0.8f + 0.2f * flash[(size_t) f]) : col);
                    g.fillEllipse (juce::Rectangle<float> (s, s).withCentre (pt));
                }
                else
                {
                    g.setColour (now ? ArmColours::text : line2.brighter (0.2f));
                    const float s = now ? 5.0f : 3.0f;
                    g.fillEllipse (juce::Rectangle<float> (s, s).withCentre (pt));
                }
            }
        }

        // mitten
        auto mid = juce::Rectangle<float> (170, 70).withCentre (c);
        g.setColour (ground.withAlpha (0.8f)); g.fillRoundedRectangle (mid, 8.0f);
        g.setColour (ArmColours::text); g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
        String top = showFile ? file->name : (p.source == SrcBada ? String::fromUTF8 ("INGÅNG + FIL") : String::fromUTF8 ("INGÅNG"));
        if (p.frys) top = "FRYST";
        g.drawFittedText (top, mid.withTrimmedBottom (26).toNearestInt().reduced (8, 0), juce::Justification::centredBottom, 1);
        g.setColour (muted); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        String sub = String (juce::roundToInt (proc.engine.bpmLive.load())) + " BPM";
        if (p.klav) sub << String::fromUTF8 ("  ·  KLAVIATUR");
        const int gst = proc.engine.gestureLive.load();
        if (gst == midi::Frys) sub = "FRYS";
        else if (gst == midi::Smalt) sub = String::fromUTF8 ("SMÄLT");
        else if (gst == midi::Stelna) sub = "STELNA";
        else if (gst == midi::Bakat) sub = String::fromUTF8 ("BAKÅT");
        g.setColour (gst >= 0 ? sodium : muted);
        g.drawText (sub, mid.withTrimmedTop (46).withTrimmedBottom (8), juce::Justification::centred);
        if (p.klav && proc.engine.notesHeld.load() == 0)
        {
            g.setColour (muted); g.setFont (juce::FontOptions (10.5f));
            g.drawText (String::fromUTF8 ("Håll en tangent så smälter ugnen"), b.removeFromBottom (16), juce::Justification::centred);
        }
        if (p.source != SrcIngang && file == nullptr)
        {
            g.setColour (sodium); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (String::fromUTF8 ("Dra in en ljudfil, eller tryck LADDA FIL"), b.removeFromTop (18), juce::Justification::centred);
        }
    }

private:
    static juce::Point<float> polar (juce::Point<float> c, float r, double turns)
    {
        const double a = turns * juce::MathConstants<double>::twoPi - juce::MathConstants<double>::halfPi;
        return { c.x + r * (float) std::cos (a), c.y + r * (float) std::sin (a) };
    }
    MasugnProcessor& proc;
    std::array<int, kForms> lastHits {};
    std::array<float, kForms> flash {};
};

//==============================================================================
// GJUTFORMARNA: välj form med flikarna, ställ in den nedanför
class FormPanel : public juce::Component
{
public:
    explicit FormPanel (MasugnProcessor& p) : proc (p)
    {
        for (int f = 0; f < kForms; ++f)
        {
            auto& t = tabs[(size_t) f];
            t.setButtonText ("FORM " + String (f + 1));
            t.setColour (juce::TextButton::buttonOnColourId, formColour (f));
            t.setColour (juce::TextButton::textColourOnId, ground);
            t.setTooltip (String::fromUTF8 ("Välj formen. Färgad = påslagen"));
            t.onClick = [this, f] { select (f); };
            addAndMakeVisible (t);
        }
        onBtn.setButtonText (String::fromUTF8 ("PÅ"));
        onBtn.setClickingTogglesState (true);
        onBtn.setTooltip (String::fromUTF8 ("Slå på eller av den valda formen"));
        addAndMakeVisible (onBtn);
        rate.addItemList (rateNames(), 1); back.addItemList (backNames(), 1);
        rate.setTooltip (String::fromUTF8 ("Hur fort formen slår"));
        back.setTooltip (String::fromUTF8 ("Varifrån formen hämtar: hur långt tillbaka i degeln. 1/8 sedan = beat-repeat på det som just hände"));
        addAndMakeVisible (rate); addAndMakeVisible (back);
        ettan.addItemList (ettanNames(), 1);
        ettanAtt = std::make_unique<ComboAtt> (proc.apvts, "ettan", ettan);
        ettan.setTooltip (String::fromUTF8 ("Var N:e takt börjar alla formerna om på ettan"));
        addAndMakeVisible (ettan);
        for (auto& k : knobs) addAndMakeVisible (k);
        static const char* tips[] = { "Hur många steg ringen har", "Hur många slag, jämnt utspridda (euklidiskt)", "Vrider mönstret",
                                      "Hur lång bit som gjuts, del av steget", "Tonhöjd för formens korn", "Antal korn per slag: 2-8 blir en stammande rulle",
                                      "Chans att kornen går baklänges", "Formens volym" };
        for (size_t k = 0; k < knobs.size(); ++k) knobs[k].slider.setTooltip (String::fromUTF8 (tips[k]));
        select (0);
    }
    void select (int f)
    {
        sel = f;
        static const char* ids[] = { "steg", "slag", "vrid", "langd", "ton", "korn", "bakl", "niva" };
        static const char* names[] = { "STEG", "SLAG", "VRID", u8"LÄNGD", "TON", "KORN", u8"BAKLÄNGES", u8"NIVÅ" };
        for (size_t k = 0; k < knobs.size(); ++k) { knobs[k].attach (proc.apvts, fid (f, ids[k]), String::fromUTF8 (names[k])); knobs[k].setAccent (formColour (f)); }
        rateAtt.reset(); backAtt.reset(); onAtt.reset();
        onBtn.setColour (juce::TextButton::buttonOnColourId, formColour (f));
        onAtt = std::make_unique<ButtonAtt> (proc.apvts, fid (f, "on"), onBtn);
        rateAtt = std::make_unique<ComboAtt> (proc.apvts, fid (f, "takt"), rate);
        backAtt = std::make_unique<ComboAtt> (proc.apvts, fid (f, "bak"), back);
        refreshTabs();
        repaint();
    }
    // flikarna lyser i formens färg när formen är påslagen
    void refreshTabs()
    {
        for (int f = 0; f < kForms; ++f)
            tabs[(size_t) f].setToggleState (proc.apvts.getRawParameterValue (fid (f, "on"))->load() > 0.5f, juce::dontSendNotification);
    }
    void paint (juce::Graphics& g) override
    {
        drawPanel (g, getLocalBounds(), "GJUTFORMAR", String::fromUTF8 ("rytmiska skurar i takt"));
        g.setColour (formColour (sel));
        const auto t = tabs[(size_t) sel].getBounds().toFloat();
        g.fillRoundedRectangle (t.getX() + 6, t.getBottom() + 2, t.getWidth() - 12, 2.5f, 1.0f);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 8).withTrimmedTop (24);
        auto row = r.removeFromTop (26);
        for (auto& t : tabs) { t.setBounds (row.removeFromLeft (82)); row.removeFromLeft (6); }
        ettan.setBounds (row.removeFromRight (140));
        r.removeFromTop (10);
        row = r.removeFromTop (26);
        onBtn.setBounds (row.removeFromLeft (52)); row.removeFromLeft (8);
        rate.setBounds (row.removeFromLeft (90)); row.removeFromLeft (8);
        back.setBounds (row.removeFromLeft (140));
        r.removeFromTop (6);
        const int w = r.getWidth() / (int) knobs.size();
        for (auto& k : knobs) k.setBounds (r.removeFromLeft (w));
    }
private:
    MasugnProcessor& proc;
    int sel = 0;
    std::array<juce::TextButton, kForms> tabs;
    juce::TextButton onBtn;
    std::unique_ptr<ButtonAtt> onAtt;
    juce::ComboBox rate, back, ettan;
    std::unique_ptr<ComboAtt> rateAtt, backAtt, ettanAtt;
    std::array<Knob, 8> knobs;
};
} // namespace

//==============================================================================
class MasugnContent : public juce::Component, private juce::Timer
{
public:
    explicit MasugnContent (MasugnProcessor& p) : proc (p), furnace (p), forms (p)
    {
        addAndMakeVisible (furnace);
        addAndMakeVisible (forms);

        refreshPresetBox();
        presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id > 0) proc.applyPreset (id - 1); };
        presetBox.setTextWhenNothingSelected (String::fromUTF8 ("Eget läge"));
        addAndMakeVisible (presetBox);
        prev.setButtonText ("<"); next.setButtonText (">");
        prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); };
        addAndMakeVisible (prev); addAndMakeVisible (next);
        allt.onClick = [this] { allt.roll(); proc.randomiseAll(); };
        addAndMakeVisible (allt);

        source.addItemList (sourceNames(), 1);
        sourceAtt = std::make_unique<ComboAtt> (proc.apvts, "kalla", source);
        source.setTooltip (String::fromUTF8 ("INGÅNG: smälter det som går in i effekten. FIL: smälter filen du laddat (även på ett tomt spår). BÅDA: filen spelar in i degeln tillsammans med ingången"));
        addAndMakeVisible (source);
        loadBtn.setButtonText ("LADDA FIL");
        loadBtn.setTooltip (String::fromUTF8 ("En loop, ett ljud eller en hel låt (högst 3 minuter). Du kan också dra in filen var som helst i fönstret"));
        loadBtn.onClick = [this] { chooseFile(); };
        addAndMakeVisible (loadBtn);
        for (auto* t : { &frys, &klav }) { t->setClickingTogglesState (true); addAndMakeVisible (*t); }
        frys.setButtonText ("FRYS"); klav.setButtonText ("KLAVIATUR");
        frys.setTooltip (String::fromUTF8 ("Degeln slutar fyllas: det som finns i den smälts om och om igen"));
        klav.setTooltip (String::fromUTF8 ("Instrumentläge: ugnen smälter bara när du håller tangenter, i deras tonhöjd (C3 = originaltonhöjd)"));
        frysAtt = std::make_unique<ButtonAtt> (proc.apvts, "frys", frys);
        klavAtt = std::make_unique<ButtonAtt> (proc.apvts, "klav", klav);
        mix.attach (proc.apvts, "mix", "MIX"); ut.attach (proc.apvts, "ut", "UT");
        addAndMakeVisible (mix); addAndMakeVisible (ut);

        // smälta
        static const char* sIds[] = { "tathet", "storlek", "position", "jitter", "moln", "tonhojd", "spridning", "baklanges", "stereo" };
        static const char* sNames[] = { u8"TÄTHET", "STORLEK", "POSITION", "JITTER", "MOLN", u8"TONHÖJD", "SPRIDNING", u8"BAKLÄNGES", "STEREO" };
        static const char* sTips[] = {
            u8"Hur många korn per sekund", u8"Hur långa kornen är", u8"Hur långt bak i degeln molnet läser (i FIL: var i filen)",
            u8"Slump i var kornen läser", u8"Molnets volym", u8"Kornens tonhöjd", u8"Slump i tonhöjd, i den valda skalan",
            u8"Chans att ett korn går baklänges", u8"Hur brett kornen sprids" };
        for (int k = 0; k < 9; ++k)
        {
            sKnobs[(size_t) k].attach (proc.apvts, sIds[k], String::fromUTF8 (sNames[k]));
            sKnobs[(size_t) k].slider.setTooltip (String::fromUTF8 (sTips[k]));
            addAndMakeVisible (sKnobs[(size_t) k]);
        }
        sKnobs[5].setAccent (cold); sKnobs[6].setAccent (cold);
        skala.addItemList (pitchScaleNames(), 1); form.addItemList (windowNames(), 1);
        skalaAtt = std::make_unique<ComboAtt> (proc.apvts, "skala", skala);
        formAtt = std::make_unique<ComboAtt> (proc.apvts, "form", form);
        skala.setTooltip (String::fromUTF8 ("Skalan som SPRIDNING väljer toner ur"));
        form.onChange = [this] { form.setTooltip (windowHelp()[form.getSelectedItemIndex()]); };
        addAndMakeVisible (skala); addAndMakeVisible (form);

        // ässjan
        static const char* aIds[] = { "glod", "filter", "rymd", "omsmalt", "skanna", "dejavu", "kaos" };
        static const char* aNames[] = { u8"GLÖD", "FILTER", "RYMD", u8"OMSMÄLTNING", "SKANNA", u8"DÉJÀ VU", "KAOS" };
        static const char* aTips[] = {
            u8"Mättnad: metallen glöder", u8"Vänster mörkare, höger tunnare, mitten av", u8"Ugnens rum",
            u8"Kornen matas tillbaka in i degeln och smälts om igen, och igen", u8"I FIL: läshuvudet vandrar genom filen. Plus framåt, minus bakåt",
            u8"Låser gjutformarnas slump per ETTAN-period: samma variationer kommer tillbaka", u8"Slag faller bort och toner hoppar en oktav" };
        for (int k = 0; k < 7; ++k)
        {
            aKnobs[(size_t) k].attach (proc.apvts, aIds[k], String::fromUTF8 (aNames[k]));
            aKnobs[(size_t) k].slider.setTooltip (String::fromUTF8 (aTips[k]));
            addAndMakeVisible (aKnobs[(size_t) k]);
        }
        aKnobs[5].setAccent (cold); aKnobs[6].setAccent (cold);

        about = std::make_unique<AboutOverlay> ("MASUGN", String::fromUTF8 ("granulär smältugn"));
        addChildComponent (*about);
        startTimerHz (40);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (ground);
        auto top = getLocalBounds().removeFromTop (60).reduced (18, 8);
        g.setColour (sodium);
        g.setFont (juce::FontOptions (40.0f, juce::Font::bold).withHorizontalScale (0.82f));
        g.drawText ("MASUGN", top.removeFromLeft (160), juce::Justification::centredLeft);
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        auto sub = top.removeFromLeft (150);
        g.drawText ("MASKINHALLEN", sub.removeFromTop (sub.getHeight() / 2), juce::Justification::bottomLeft);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (String::fromUTF8 ("granulär smältugn"), sub, juce::Justification::topLeft);

        drawPanel (g, furnaceArea, "");
        drawPanel (g, smaltaArea, String::fromUTF8 ("SMÄLTA"), String::fromUTF8 ("molnet av korn"));
        drawPanel (g, assjaArea, String::fromUTF8 ("ÄSSJAN"), String::fromUTF8 ("glöd, rum, omsmältning och minne"));
        drawPanel (g, infoArea, "");
        // info: filen och gesterna
        auto r = infoArea.reduced (14, 8);
        const auto file = proc.getFile();
        g.setColour (ArmColours::text); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        String f = proc.fileLoading.load() ? String::fromUTF8 ("Läser filen...") : (file ? "FIL: " + file->name + "  (" + String (file->buf.getNumSamples() / file->sampleRate, 1) + " s)" : String::fromUTF8 ("Ingen fil laddad"));
        g.drawText (f, r.removeFromTop (18), juce::Justification::centredLeft);
        g.setColour (muted); g.setFont (juce::FontOptions (10.5f));
        g.drawText (String::fromUTF8 ("MIDI-gester: C0 FRYS  ·  C#0 SMÄLT  ·  D0 STELNA  ·  D#0 BAKÅT  ·  C2 och uppåt: klaviaturen (C3 = originaltonhöjd)"), r.removeFromTop (18), juce::Justification::centredLeft);
        g.drawText (String::fromUTF8 ("Dra in en ljudfil var som helst i fönstret. Klicka på loggan för Docklands."), r.removeFromTop (18), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (60).reduced (18, 13);
        logoArea = { 18, 8, 300, 44 };
        top.removeFromLeft (300);
        auto mx = getLocalBounds().removeFromTop (62).removeFromRight (180).reduced (8, 2);
        ut.setBounds (mx.removeFromRight (80)); mix.setBounds (mx.removeFromRight (80));
        top.removeFromRight (176);
        klav.setBounds (top.removeFromRight (92)); top.removeFromRight (6);
        frys.setBounds (top.removeFromRight (58)); top.removeFromRight (6);
        loadBtn.setBounds (top.removeFromRight (86)); top.removeFromRight (6);
        source.setBounds (top.removeFromRight (96)); top.removeFromRight (12);
        allt.setBounds (top.removeFromRight (74)); top.removeFromRight (8);
        presetBox.setBounds (top);
        prev.setBounds ({}); next.setBounds ({});

        r.reduce (16, 0); r.removeFromBottom (14);
        auto left = r.removeFromLeft (540);
        r.removeFromLeft (14);
        furnaceArea = left.removeFromTop (540);
        furnace.setBounds (furnaceArea.reduced (4));
        left.removeFromTop (10);
        infoArea = left;

        smaltaArea = r.removeFromTop (240);
        r.removeFromTop (10);
        forms.setBounds (r.removeFromTop (222));
        r.removeFromTop (10);
        assjaArea = r;
        {
            auto a = smaltaArea.reduced (12, 8).withTrimmedTop (24);
            auto row1 = a.removeFromTop (a.getHeight() / 2), row2 = a;
            const int w = row1.getWidth() / 5;
            for (int k = 0; k < 5; ++k) sKnobs[(size_t) k].setBounds (row1.removeFromLeft (w));
            auto combos = row2.removeFromRight (w).reduced (2, 12);
            skala.setBounds (combos.removeFromTop (26)); combos.removeFromTop (10);
            form.setBounds (combos.removeFromTop (26));
            for (int k = 5; k < 9; ++k) sKnobs[(size_t) k].setBounds (row2.removeFromLeft (w));
        }
        {
            auto a = assjaArea.reduced (12, 8).withTrimmedTop (22);
            const int w = a.getWidth() / 7;
            for (auto& k : aKnobs) k.setBounds (a.removeFromLeft (w));
        }
        about->setBounds (getLocalBounds());
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (logoArea.contains (e.getPosition())) { about->setVisible (true); about->toFront (false); }
    }

private:
    void timerCallback() override
    {
        furnace.tick();
        if (slow % 4 == 0) forms.refreshTabs();
        if (++slow % 8 == 0) repaint (infoArea);
        const int cur = proc.currentPreset.load();
        if (presetBox.getSelectedId() != cur + 1) presetBox.setSelectedId (cur >= 0 ? cur + 1 : 0, juce::dontSendNotification);
    }
    void chooseFile()
    {
        chooser = std::make_unique<juce::FileChooser> (String::fromUTF8 ("Välj en ljudfil att smälta"),
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile()) { proc.loadFile (f); proc.setParam ("kalla", (float) SrcFil); }
        });
    }
    void refreshPresetBox()
    {
        presetBox.clear (juce::dontSendNotification);
        const auto& all = presets();
        for (const auto& cat : presetCats())
        {
            presetBox.addSectionHeading (cat);
            for (int i = 0; i < (int) all.size(); ++i)
                if (String::fromUTF8 (all[(size_t) i].cat) == cat) presetBox.addItem (String::fromUTF8 (all[(size_t) i].name), i + 1);
        }
    }
    void step (int d)
    {
        const int n = (int) presets().size();
        int cur = proc.currentPreset.load();
        cur = cur < 0 ? (d > 0 ? 0 : n - 1) : (cur + d + n) % n;
        proc.applyPreset (cur);
    }

    MasugnProcessor& proc;
    Furnace furnace;
    FormPanel forms;
    juce::ComboBox presetBox, source, skala, form;
    std::unique_ptr<ComboAtt> sourceAtt, skalaAtt, formAtt;
    juce::TextButton prev, next, loadBtn, frys, klav;
    std::unique_ptr<ButtonAtt> frysAtt, klavAtt;
    DiceButton allt { String::fromUTF8 ("Slumpa ett helt nytt läge"), "ALLT" };
    Knob mix, ut;
    std::array<Knob, 9> sKnobs;
    std::array<Knob, 7> aKnobs;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<AboutOverlay> about;
    juce::TooltipWindow tips { this, 600 };
    juce::Rectangle<int> furnaceArea, smaltaArea, assjaArea, infoArea, logoArea;
    int slow = 0;
};

//==============================================================================
MasugnEditor::MasugnEditor (MasugnProcessor& p) : juce::AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    content = std::make_unique<MasugnContent> (p);
    addAndMakeVisible (*content);
    setSize (kW, kH);
}

MasugnEditor::~MasugnEditor() { setLookAndFeel (nullptr); }

void MasugnEditor::resized() { content->setBounds (getLocalBounds()); }

bool MasugnEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (MasugnProcessor::isAudioFile (juce::File (f))) return true;
    return false;
}

void MasugnEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (MasugnProcessor::isAudioFile (juce::File (f)))
        {
            proc.loadFile (juce::File (f));
            // på ett tomt spår (ingen ingång) vill man nästan alltid smälta filen
            if ((int) proc.apvts.getRawParameterValue ("kalla")->load() == SrcIngang) proc.setParam ("kalla", (float) SrcFil);
            break;
        }
}
