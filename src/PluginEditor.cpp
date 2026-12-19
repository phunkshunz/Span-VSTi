#include "Tele.h"
#include "PluginEditor.h"
#include "GuldView.h"
#include "Sprak.h"

using namespace sp;
using namespace ArmColours;

namespace
{
juce::String U (const char* s) { return sprak::trU (s); }

void label (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& t, juce::Colour c = muted, float size = 9.5f, juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (c);
    g.setFont (juce::FontOptions (size, juce::Font::bold));
    g.drawText (sprak::tr (t), r, j, false);
}

// ---------------------------------------------------------------- loggan
class Logo : public juce::Component
{
public:
    std::function<void()> onClick;
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        g.setColour (sodium);
        g.setFont (juce::FontOptions (44.0f, juce::Font::bold).withHorizontalScale (0.85f));
        tele::plaque(g,(r.removeFromTop (48) .withWidth(111)).toFloat().reduced(1),U ("SPÅN"));
        g.setColour (muted);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        if (SpanProcessor::isDemo) g.setColour (sodium);
        g.drawText (SpanProcessor::isDemo ? sprak::tr ("DEMO · MASKINHALLEN") : sprak::tr ("MASKINHALLEN"), r.removeFromTop (12), juce::Justification::centredLeft);
        g.setColour (muted);
        g.setFont (juce::FontOptions (9.0f));
        g.drawText (sprak::tr ("Phunkshunz AUDIO"), r.removeFromTop (12), juce::Justification::centredLeft);
        // spånstrimlor
        for (int i = 0; i < 9; ++i)
        {
            const float x = 116.0f + i * 5.5f, h = 6.0f + (float) ((i * 7) % 5) * 4.0f;
            g.setColour (i % 3 == 0 ? cold : sodium.withAlpha (0.8f));
            g.fillRoundedRectangle (x, 34.0f - h, 3.0f, h, 1.5f);
        }
    }
    void mouseUp (const juce::MouseEvent&) override { if (onClick) onClick(); }
    void mouseEnter (const juce::MouseEvent&) override { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
};

// ---------------------------------------------------------------- spårremsan
class LaneStrip : public juce::Component
{
public:
    LaneStrip (SpanProcessor& p, int laneIndex, std::function<void (int)> openShop) : proc (p), lane (laneIndex), open (std::move (openShop))
    {
        nameBtn.setButtonText (U (laneName (lane)));
        nameBtn.setColour (juce::TextButton::buttonColourId, tema::paperHi);
        nameBtn.setColour (juce::TextButton::textColourOffId, ArmColours::lane (lane));
        nameBtn.setTooltip (U ("Öppna verkstaden för ") + U (laneName (lane)));
        nameBtn.onClick = [this] { open (lane); };
        addAndMakeVisible (nameBtn);
        auto& s = proc.apvts;
        if (lane == LKick)
        {
            knobs[0].attach (s, lid (lane, "niva"), U ("NIVÅ"));
            knobs[1].attach (s, "k_ton", "TON");
            knobs[2].attach (s, "k_langd", U ("LÄNGD"));
            knobs[3].attach (s, "k_klick", "KLICK");
            frys.setButtonText ("TYST");
            frys.attach (s, lid (lane, "tyst"));
            frys.setTooltip (U ("Tysta kicken. Den muteras aldrig av sig själv: den är ankaret."));
        }
        else
        {
            knobs[0].attach (s, lid (lane, "niva"), U ("NIVÅ"));
            knobs[1].attach (s, lid (lane, "drift"), "DRIFT");
            knobs[2].attach (s, lid (lane, "tathet"), U ("TÄTHET"));
            knobs[3].attach (s, lid (lane, "farg"), U ("FÄRG"));
            frys.setButtonText ("FRYS");
            frys.attach (s, lid (lane, "frys"));
            frys.setTooltip (U ("Lås spåret som det är. Håll FRYS och tryck NÄSTA = ARV: nya varianter som ärver det frysta."));
            nextBtn.setTooltip (U ("Ny variant av bara det här spåret, med samma känsla."));
            nextBtn.onClick = [this] { proc.nextLane (lane); };
            addAndMakeVisible (nextBtn);
        }
        frys.setColour (juce::TextButton::buttonOnColourId, concrete);
        addAndMakeVisible (frys);
        dice.accent = ArmColours::lane (lane);
        dice.setTooltip (U ("Slumpa ") + U (laneName (lane)) + U (": nya inställningar inom gränser som passar spåret, och ett nytt mönster."));
        dice.onClick = [this] { proc.randomiseLane (lane); };
        addAndMakeVisible (dice);
        for (auto& k : knobs) { k.setAccent (ArmColours::lane (lane)); addAndMakeVisible (k); }
    }

    void setView (const View& v) { view = v; repaint (rollArea); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (4, 3);
        nameBtn.setBounds (r.removeFromLeft (66).reduced (0, 9));
        r.removeFromLeft (4);
        for (auto& k : knobs) k.setBounds (r.removeFromLeft (40));
        r.removeFromLeft (4);
        frys.setBounds (r.removeFromLeft (44).reduced (0, 12));
        r.removeFromLeft (4);
        auto nb = r.removeFromLeft (50).reduced (0, 12);
        nextBtn.setBounds (nb);
        r.removeFromLeft (4);
        dice.setBounds (r.removeFromLeft (24).withSizeKeepingCentre (22, 22));
        r.removeFromLeft (4);
        rollArea = r;
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 5.0f);
        auto ra = rollArea.toFloat();
        g.setColour (tema::paperHi);
        g.fillRoundedRectangle (ra, 4.0f);

        const auto& pat = view.cur[lane];
        const float gain = view.laneGain[lane];
        const juce::Colour col = ArmColours::lane (lane);
        const float px = ra.getWidth() / 26.0f;
        const float x0 = ra.getX() + ra.getWidth() * 0.27f;
        const float now = view.sixteenth;
        const float frac = now - std::floor (now);
        const int len = std::max (1, pat.len);
        const float stepPos = view.stepPos[lane];
        const int baseStep = (int) std::floor (stepPos);

        // takt-streck
        for (int s = -7; s <= 19; ++s)
        {
            const double abs16 = std::floor (now) + s;
            const float x = x0 + ((float) s - frac) * px;
            if (x < ra.getX() || x > ra.getRight()) continue;
            if (((int64_t) abs16 % 16 + 16) % 16 == 0) { g.setColour (line2); g.drawVerticalLine ((int) x, ra.getY() + 2, ra.getBottom() - 2); }
            else if (((int64_t) abs16 % 4 + 4) % 4 == 0) { g.setColour (line.withAlpha (0.6f)); g.drawVerticalLine ((int) x, ra.getY() + 8, ra.getBottom() - 8); }
        }
        // spånen glider förbi spelhuvudet
        for (int s = -7; s <= 19; ++s)
        {
            const int idx = ((baseStep + s) % len + len) % len;
            const auto& st = pat.steps[idx];
            if (! st.on) continue;
            const float x = x0 + ((float) s - frac + st.micro * 0.01f) * px;
            if (x < ra.getX() + 2 || x > ra.getRight() - 4) continue;
            const float h = (st.accent ? 0.86f : (st.ghost ? 0.36f : 0.62f)) * (ra.getHeight() - 8.0f);
            const float a = (s < 0 ? 0.35f : 1.0f) * (0.35f + 0.65f * gain);
            g.setColour (col.withAlpha (a));
            const float w = std::max (3.0f, px * 0.55f);
            g.fillRoundedRectangle (x, ra.getBottom() - 4.0f - h, w, h, 1.5f);
            if (st.rev) { g.setColour (ground.withAlpha (a)); g.fillRect (x, ra.getBottom() - 4.0f - h, w, 2.0f); }
        }
        // spelhuvud
        g.setColour (text.withAlpha (0.25f + 0.6f * view.hitFlash[lane]));
        g.fillRect (x0 - 1.0f, ra.getY() + 1, 2.0f, ra.getHeight() - 2);
        // info
        g.setColour (muted);
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        juce::String info = juce::String (len) + " steg";
        if (pat.tone > 0.05f) info << U (" · ljusare"); else if (pat.tone < -0.05f) info << U (" · mörkare");
        g.drawText (sprak::tr (info), rollArea.reduced (6, 3), juce::Justification::topRight, false);
        if (gain < 0.5f && lane != LKick)
        {
            g.setColour (muted.withAlpha (0.8f));
            g.drawText (U ("vilar (Bågen)"), rollArea.reduced (6, 3), juce::Justification::bottomRight, false);
        }
        // nivåmätare
        const float lv = juce::jlimit (0.0f, 1.0f, view.level[lane] * 1.4f);
        g.setColour (col.withAlpha (0.7f));
        g.fillRect (ra.getX() + 2, ra.getBottom() - 2.0f, (ra.getWidth() - 4) * lv, 2.0f);
        // frysta spår får en kall kant
        if (frys.getToggleState() && lane != LKick)
        {
            g.setColour (concrete.withAlpha (0.8f));
            g.drawRoundedRectangle (ra.reduced (0.5f), 4.0f, 1.4f);
        }
    }

public:
    void lockForDemo (std::vector<juce::Component*>& l) { l.push_back (&nameBtn); l.push_back (&nextBtn); l.push_back (&dice); for (int k = 1; k < 4; ++k) l.push_back (&knobs[k]); }
private:
    SpanProcessor& proc;
    int lane;
    std::function<void (int)> open;
    juce::TextButton nameBtn, nextBtn { U ("NÄSTA") };
    ParamToggle frys;
    DiceButton dice;
    MiniKnob knobs[4];
    juce::Rectangle<int> rollArea;
    View view;
};

// ---------------------------------------------------------------- lådorna
class BoxesPanel : public juce::Component
{
public:
    explicit BoxesPanel (SpanProcessor& p) : proc (p)
    {
        auto& s = proc.apvts;
        addBtn (loadBtn, U ("LADDA LJUD…"), U ("Välj filer eller hela mappar. Du kan också dra in dem var som helst i fönstret."));
        addBtn (factoryBtn, "FABRIK", U ("Tillbaka till det inbyggda råmaterialet."));
        addBtn (clearBtn, "RENSA", U ("Töm biblioteket."));
        addBtn (ventilBtn, U ("HÄMTA VENTIL"), U ("Läs in VENTILs senast sparade ljud som spöken (om SLINGAN inte når fram direkt)."));
        loadBtn.onClick = [this] { choose(); };
        newDice.accent = cold;
        newDice.setTooltip (U ("Nya spån: hackar en slumpad fil ur ditt bibliotek, eller räknar fram nytt fabriksmaterial."));
        newDice.onClick = [this] { proc.newSounds(); };
        addAndMakeVisible (newDice);
        factoryBtn.onClick = [this] { proc.reloadFactory(); };
        clearBtn.onClick = [this] { proc.clearLibrary(); };
        ventilBtn.onClick = [this] { proc.fetchVentilFallback(); };
        radio.setButtonText ("RADIO");
        radio.attach (s, "radio");
        radio.setTooltip (U ("Radiosökaren vrider själv: byter källfil ur ditt bibliotek med jämna mellanrum."));
        addAndMakeVisible (radio);
        radioTakt.attach (s, "radiotakt"); addAndMakeVisible (radioTakt);
        spokeSrc.attach (s, "spokekalla"); addAndMakeVisible (spokeSrc);
        spokeSrc.setTooltip (U ("Var spöket hämtar sina spån: ditt eget utljud, VENTIL via SLINGAN, båda, eller sidokedjan."));
        kanal.attach (s, "slingakanal", "KANAL");
        kanal.setAccent (box (5));
        addAndMakeVisible (kanal);
        // SPÅN 2: KÄLLA, SPELA MIDI, SVAR, ÄTA
        kalla.attach (s, "kalla"); addAndMakeVisible (kalla);
        kalla.setTooltip (U ("Hur nytt ljud hackas. AUTO = som förut. TRUMMOR = korta slag. SYNT och RÖST = hela toner. PAD = mjuka korn. LOOP = åttondelar i takt."));
        midiBtn.setButtonText (U ("SPELA MIDI"));
        midiBtn.attach (s, "midispel");
        midiBtn.setColour (juce::TextButton::buttonOnColourId, cold);
        midiBtn.setTooltip (U ("Spela SPÅN med tangenter. C1–G1 slår an de åtta spåren, från C3 och uppåt spelas TON-spånen i tonhöjd."));
        addAndMakeVisible (midiBtn);
        svar.attach (s, "svar", U ("SVAR")); svar.setAccent (cold);
        svar.slider.setTooltip (U ("Spånen svarar i luckorna: de viker undan när sidokedjan spelar. Skicka ett spår till SPÅNs sidokedja i Bitwig."));
        addAndMakeVisible (svar);
        ata.attach (s, "ata", U ("ÄTA")); ata.setAccent (box (5));
        ata.slider.setTooltip (U ("Spökets mat sprids ut i alla lådor, lite var 8:e sekund. Med SIDOKEDJA matar vilket spår som helst SPÅN. Med EGET äter SPÅN sig själv."));
        addAndMakeVisible (ata);
    }

    void setView (const View& v) { view = v; repaint(); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8);
        newDice.setBounds (getWidth() - 34, 6, 22, 22);
        r.removeFromTop (22);
        rows = r.removeFromTop (6 * 20);
        r.removeFromTop (4);
        auto row = r.removeFromTop (24);
        loadBtn.setBounds (row.removeFromLeft (row.getWidth() / 2 + 20).reduced (2, 0));
        factoryBtn.setBounds (row.reduced (2, 0));
        r.removeFromTop (4);
        row = r.removeFromTop (24);
        radio.setBounds (row.removeFromLeft (70).reduced (2, 0));
        radioTakt.setBounds (row.reduced (2, 0));
        r.removeFromTop (4);
        row = r.removeFromTop (24);
        clearBtn.setBounds (row.removeFromLeft (70).reduced (2, 0));
        status = row;
        r.removeFromTop (8);
        auto spokeRow = r.removeFromTop (58);
        spokeTitle = spokeRow.removeFromTop (14);
        kanal.setBounds (spokeRow.removeFromRight (46));
        spokeSrc.setBounds (spokeRow.withSizeKeepingCentre (spokeRow.getWidth(), 24).reduced (2, 0));
        r.removeFromTop (4);
        ventilBtn.setBounds (r.removeFromTop (24).reduced (2, 0));
        // SPÅN 2
        r.removeFromTop (4);
        nyTitle = r.removeFromTop (14);
        auto ny = r.removeFromTop (44);
        ata.setBounds (ny.removeFromRight (40));
        svar.setBounds (ny.removeFromRight (40));
        kalla.setBounds (ny.removeFromTop (22).reduced (2, 0));
        midiBtn.setBounds (ny.withTrimmedTop (2).reduced (2, 0));
    }

    void paint (juce::Graphics& g) override
    {
        drawPanel (g, getLocalBounds(), U ("LÅDOR"), {});
        auto r = rows;
        for (int b = 0; b < kAllBoxes; ++b)
        {
            auto row = r.removeFromTop (20).reduced (0, 2);
            const int c = view.bankCount[b];
            label (g, row.removeFromLeft (58), U (b < kNumBoxes ? mh::boxName (b) : "SPÖKE"), box (b), 10.0f);
            auto num = row.removeFromRight (34);
            label (g, num, juce::String (c), text, 10.0f, juce::Justification::centredRight);
            g.setColour (ground);
            g.fillRoundedRectangle (row.toFloat(), 3.0f);
            // en hög av spån: staplar som växer med antalet
            const int bars = std::min (40, (c + 9) / 10);
            const float w = (float) row.getWidth() / 40.0f;
            for (int i = 0; i < bars; ++i)
            {
                const float h = row.getHeight() * (0.35f + 0.6f * (float) ((i * 37) % 11) / 10.0f);
                g.setColour (box (b).withAlpha (0.75f));
                g.fillRect (row.getX() + i * w + 0.5f, (float) row.getBottom() - h, std::max (1.0f, w - 1.0f), h);
            }
        }
        label (g, spokeTitle, U ("SPÖKETS KÄLLA · SLINGAN"), muted, 9.0f);
        label (g, nyTitle, U ("KÄLLA · SPELA · SVAR · ÄTA"), muted, 9.0f);

        juce::String st;
        const int lib = proc.librarySize();
        if (proc.busyJobs.load() > 0) st = U ("hackar…");
        else if (lib > 0) st = juce::String (lib) + " filer";
        else st = U ("fabriksljud");
        if (proc.ventilAlive()) st << U ("  ·  VENTIL ✓");
        if (proc.engine.sideLevel.load() > 0.001f) st << U ("  ·  IN ✓");
        label (g, status, st, muted, 9.5f, juce::Justification::centredRight);
    }

private:
    void addBtn (juce::TextButton& b, const juce::String& t, const juce::String& tip) { b.setButtonText (t); b.setTooltip (tip); addAndMakeVisible (b); }
    void choose()
    {
        chooser = std::make_unique<juce::FileChooser> (U ("Välj ljudfiler eller mappar"), juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectDirectories | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this] (const juce::FileChooser& fc)
                              {
                                  juce::StringArray paths;
                                  for (auto& f : fc.getResults()) paths.add (f.getFullPathName());
                                  if (! paths.isEmpty()) proc.addToLibrary (paths);
                              });
    }

    SpanProcessor& proc;
    View view;
    juce::TextButton loadBtn, factoryBtn, clearBtn, ventilBtn;
    DiceButton newDice;
    ParamToggle radio;
    ParamCombo radioTakt, spokeSrc;
    MiniKnob kanal, svar, ata;
    ParamCombo kalla;
    ParamToggle midiBtn;
    juce::Rectangle<int> rows, status, spokeTitle, nyTitle;
    std::unique_ptr<juce::FileChooser> chooser;
};

// ---------------------------------------------------------------- verkstaden
class Workshop : public juce::Component
{
public:
    explicit Workshop (SpanProcessor& p) : proc (p)
    {
        for (auto& k : knobs) addAndMakeVisible (k);
        addAndMakeVisible (age); addAndMakeVisible (lada); addAndMakeVisible (tyst);
        closeBtn.onClick = [this] { setVisible (false); };
        addAndMakeVisible (closeBtn);
        tyst.setButtonText ("TYST");
        tyst.setColour (juce::TextButton::buttonOnColourId, sodium);
    }

    void openLane (int l)
    {
        lane = l;
        auto& s = proc.apvts;
        const juce::Colour c = ArmColours::lane (lane);
        for (auto& k : knobs) { k.setAccent (c); k.setVisible (true); }
        if (lane == LKick)
        {
            knobs[0].attach (s, "k_ton", "TON");
            knobs[1].attach (s, "k_langd", U ("LÄNGD"));
            knobs[2].attach (s, "k_klick", "KLICK");
            knobs[3].attach (s, "k_driv", "DRIV");
            knobs[4].setVisible (false); knobs[5].setVisible (false);
            age.setVisible (false); lada.setVisible (false);
        }
        else
        {
            knobs[0].attach (s, lid (lane, "steg"), "STEG");
            knobs[1].attach (s, lid (lane, "ton"), "TON");
            knobs[2].attach (s, lid (lane, "langd"), U ("LÄNGD"));
            knobs[3].attach (s, lid (lane, "bakl"), U ("BAKLÄNGES"));
            knobs[4].attach (s, lid (lane, "pan"), "SPRIDNING");
            if (lane == LBas) knobs[5].attach (s, "glid", "GLID");
            else knobs[5].attach (s, lid (lane, "drift"), "DRIFT");
            const bool spans = lane >= LKlick;
            age.setVisible (spans); lada.setVisible (spans);
            if (spans) { age.attach (s, lid (lane, "alder")); lada.attach (s, lid (lane, "lada")); }
        }
        tyst.attach (s, lid (lane, "tyst"));
        setVisible (true);
        toFront (false);
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (18, 14);
        auto top = r.removeFromTop (28);
        closeBtn.setBounds (top.removeFromRight (90));
        r.removeFromTop (16);
        auto row = r.removeFromTop (84);
        for (auto& k : knobs) k.setBounds (row.removeFromLeft (78).reduced (4, 0));
        r.removeFromTop (18);
        auto row2 = r.removeFromTop (26);
        ageArea = row2.removeFromLeft (190);
        age.setBounds (ageArea.withTrimmedLeft (60));
        row2.removeFromLeft (20);
        ladaArea = row2.removeFromLeft (190);
        lada.setBounds (ladaArea.withTrimmedLeft (50));
        row2.removeFromLeft (20);
        tyst.setBounds (row2.removeFromLeft (80));
        helpArea = r.withTrimmedTop (16);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (ground.withAlpha (0.96f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (ArmColours::lane (lane));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.2f);
        auto t = getLocalBounds().reduced (18, 14).removeFromTop (28);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.setColour (text);
        g.drawText (U ("VERKSTAD  ·  ") + U (laneName (lane)), t, juce::Justification::centredLeft);
        if (age.isVisible()) { label (g, ageArea.withWidth (56), U ("ÅLDER")); label (g, ladaArea.withWidth (46), U ("LÅDA")); }
        g.setColour (muted);
        g.setFont (juce::FontOptions (12.0f));
        juce::String help;
        if (lane == LKick) help = U ("Kicken är ankaret: den muteras aldrig och ligger alltid i fas med basen. Allt under 120 Hz blir mono.");
        else if (lane == LBas) help = U ("STEG 0 = AUTO (mönster ur rytmbiblioteket). GLID = chansen att basen glider ett halvt tonsteg inför ett frasslut. TON flyttar hela basen.");
        else help = U ("STEG 0 = AUTO: mönster ur rytmbiblioteket. Välj 3–32 för egen polymeter (allt landar ändå på ettan). "
                       "LÅDA väljer vilka spån spåret spelar. ÅLDER ger 90/00-talets samplarfärg.");
        g.drawFittedText (sprak::tr (help), helpArea, juce::Justification::topLeft, 3);
    }

private:
    SpanProcessor& proc;
    int lane = 0;
    Knob knobs[6];
    ParamCombo age, lada;
    ParamToggle tyst;
    juce::TextButton closeBtn { U ("STÄNG") };
    juce::Rectangle<int> ageArea, ladaArea, helpArea;
};
} // namespace

// ---------------------------------------------------------------- innehållet
class SpanContent : public juce::Component, private juce::Timer
{
public:
    explicit SpanContent (SpanProcessor& p)
        : proc (p), boxes (p), workshop (p),
          guld (p.engine.guld, { panel, line, sodium.withAlpha (0.8f), cold, concrete, text, muted, cold })
    {
        auto& s = proc.apvts;
        logo.onClick = [this] { about.setVisible (true); about.toFront (false); };
        addAndMakeVisible (logo);

        presetBox.setTextWhenNothingSelected ("PRESET");
        juce::String group;
        int itemId = 1;
        for (const auto& pr : presets())
        {
            const int idx = itemId++;
            if (! SpanProcessor::presetAllowed (idx - 1)) continue;
            if (pr.group != group) { group = pr.group; presetBox.addSectionHeading (group); }
            presetBox.addItem (pr.name, idx);
        }
        presetBox.onChange = [this] { const int i = presetBox.getSelectedId() - 1; if (i >= 0) proc.applyPreset (i); };
        if (proc.currentPreset.load() >= 0) presetBox.setSelectedId (proc.currentPreset.load() + 1, juce::dontSendNotification);
        addAndMakeVisible (presetBox);

        auto combo = [&] (ParamCombo& c, const char* id, const juce::String& tip) { c.attach (s, id); c.setTooltip (tip); addAndMakeVisible (c); };
        combo (tonart, "tonart", U ("Tonart. Basen och TON-spånen pitchas in i den. Håll en MIDI-ton för att byta live."));
        combo (skala, "skala", U ("Skala för TON och BAS."));
        combo (dna, "dna", U ("Groove-DNA: mikrotiming, betoning och spökslag från 90/00-talets maskiner och skivbolag."));
        combo (bageLen, "bagelangd", U ("Hur lång Bågen är. 45 min = det långa läget, för hela kvällar."));
        combo (ettan, "ettan", U ("Hur ofta skeva polymeter-spår nollställs och landar på ettan."));
        combo (alder, "alder", U ("Samplarfärg: NY, MJUK 12, GRUS 12 eller VARM."));
        egenBtn.setButtonText (U ("EGEN…"));
        egenBtn.setTooltip (U ("Dra in eller välj ett trumloop: SPÅN plockar ut dess sväng till EGEN."));
        egenBtn.onClick = [this] { chooseGroove(); };
        addAndMakeVisible (egenBtn);

        auto knob = [&] (Knob& k, const char* id, const juce::String& name, juce::Colour c, const juce::String& tip)
        { k.attach (s, id, name); k.setAccent (c); k.slider.setTooltip (tip); addAndMakeVisible (k); };
        knob (svang, "svang", U ("SVÄNG"), sodium, U ("0 = rakt, 100 = fullt DNA, 120 = lite förbi för extra fylla."));
        knob (bage, "bage", U ("BÅGE"), cold, U ("0 = statiskt jam. Upp = SPÅN kör en lång kurva: intro, topp, break, tillbaka. Tar hellre bort än lägger till."));
        knob (glid, "glid", "GLID", sodium, U ("Halvstegs-basen: chansen att basen glider ett halvt tonsteg inför ett frasslut."));
        knob (skiva, "skiva", "SKIVA", concrete, U ("Vinylsus och lätt wow, väldigt diskret."));
        knob (band, "band", "BAND", concrete, U ("Bandmättnad på summan."));
        knob (ut, "ut", "UT", text, U ("Utnivå. Golvgarantin håller toppen under -0,3 dBFS."));

        nextBtn.setButtonText (U ("NÄSTA"));
        nextBtn.setColour (juce::TextButton::buttonColourId, sodium);
        nextBtn.setColour (juce::TextButton::textColourOffId, tema::paperHi);
        nextBtn.setTooltip (U ("Ny variant av allt, med samma känsla. Frysta spår står kvar och ger känslan (ARV)."));
        nextBtn.onClick = [this] { proc.nextAll(); };
        addAndMakeVisible (nextBtn);
        backBtn.setButtonText ("TILLBAKA");
        backBtn.setTooltip (U ("Stega bakåt genom de 16 senaste varianterna. Inget går förlorat."));
        backBtn.onClick = [this] { proc.back(); };
        addAndMakeVisible (backBtn);
        allBtn.setColour (juce::TextButton::buttonColourId, sodium);
        allBtn.setTooltip (U ("Slumpa allt: tonart, groove, färg och alla spår, inom gränser som låter bra. ÅNGRA tar tillbaka."));
        allBtn.onClick = [this] { proc.randomiseAll(); };
        undoBtn.setTooltip (U ("Tillbaka till hur det var före senaste slumpen eller presetet."));
        undoBtn.onClick = [this] { proc.undo(); };
        addAndMakeVisible (allBtn); addAndMakeVisible (undoBtn);

        for (int i = 0; i < kLanes; ++i)
        {
            strips[(size_t) i] = std::make_unique<LaneStrip> (proc, i, [this] (int l) { workshop.openLane (l); });
            addAndMakeVisible (*strips[(size_t) i]);
        }
        addAndMakeVisible (boxes);

        guld.product = U ("SPÅN");
        guld.numLanes = kLanes;
        guld.laneName = [] (int i) { return U (laneName (i)); };
        guld.numBookmarks = Engine::kMaxBookmarks;
        guld.bookmarkAt = [this] (int i) { const auto b = proc.engine.bookmarkInfo (i); return std::make_pair (b.pos, b.used); };
        guld.onBookmark = [this] { proc.bookmark(); };
        guld.onRecall = [this] (int i) { proc.recall (i); };
        addAndMakeVisible (guld);

        addChildComponent (workshop);
        addChildComponent (about);
        if (SpanProcessor::isDemo) setupDemo();
        startTimerHz (30);
    }

    // ---------------- demo ----------------
    // Öppet: lägena, NÄSTA/TILLBAKA, groove-DNA, SVÄNG, BÅGE, UT, nivå och frys per spår
    void setupDemo()
    {
        std::vector<juce::Component*> l { &tonart, &skala, &egenBtn, &bageLen, &ettan, &alder, &glid, &skiva, &band, &boxes, &guld };
        for (auto& st : strips) st->lockForDemo (l);
        demoLocked = l;
        const auto tip = U ("Finns i fullversionen");
        for (auto* c : demoLocked)
        {
            c->setEnabled (false);
            c->setAlpha (0.35f);
            if (auto* k = dynamic_cast<Knob*> (c)) k->slider.setTooltip (tip);
            else if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (c)) t->setTooltip (tip);
        }
        allBtn.setVisible (false); undoBtn.setVisible (false); // köpknappen sitter där
        buyBtn.setButtonText (U ("KÖP FULLVERSION"));
        buyBtn.setTooltip (U ("Lås upp allt i SPÅN: €20, eller alla 13 maskiner för €89"));
        buyBtn.setColour (juce::TextButton::buttonColourId, sodium);
        buyBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
        buyBtn.onClick = [] { juce::URL ("https://payhip.com/b/IFrN9").launchInDefaultBrowser(); };
        addAndMakeVisible (buyBtn);
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (! SpanProcessor::isDemo || about.isVisible()) return;
        for (auto* c : demoLocked)
        {
            if (! c->isShowing() || c->getWidth() < 12) continue;
            const auto b = getLocalArea (c->getParentComponent(), c->getBounds()).toFloat();
            const float w = 8.0f, h = 6.0f;
            juce::Rectangle<float> body (b.getRight() - w - 1.0f, b.getY() + 5.0f, w, h);
            g.setColour (sodium);
            g.fillRoundedRectangle (body, 1.2f);
            juce::Path shackle;
            shackle.addCentredArc (body.getCentreX(), body.getY(), w * 0.32f, w * 0.38f, 0.0f,
                                   -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
            g.strokePath (shackle, juce::PathStrokeType (1.3f));
        }
    }

    void resized() override
    {
        logo.setBounds (14, 10, 160, 76);
        presetBox.setBounds (182, 12, 230, 26);
        tonart.setBounds (418, 12, 58, 26);
        skala.setBounds (482, 12, 104, 26);
        dna.setBounds (592, 12, 132, 26);
        egenBtn.setBounds (728, 12, 58, 26);
        int x = 182;
        for (auto* k : { &svang, &bage, &glid, &skiva, &band, &ut }) { k->setBounds (x, 42, 52, 58); x += 54; }
        bageLen.setBounds (512, 66, 88, 24);
        ettan.setBounds (606, 66, 88, 24);
        alder.setBounds (700, 66, 86, 24);
        nextBtn.setBounds (812, 10, 176, 36);
        allBtn.setBounds (812, 50, 110, 20);
        undoBtn.setBounds (926, 50, 62, 20);
        buyBtn.setBounds (812, 49, 176, 22);
        backBtn.setBounds (812, 74, 84, 24);
        energyArea = { 902, 74, 86, 24 };
        int y = 106;
        for (auto& s : strips) { s->setBounds (8, y, 784, 52); y += 52; }
        boxes.setBounds (798, 106, 194, 416);
        workshop.setBounds (8, 106, 784, 416);
        guld.setBounds (8, 528, 984, 104);
        about.setBounds (getLocalBounds());
    }

    void paint (juce::Graphics& g) override
    {
        tele::chassis(g,getWidth(),getHeight());
        tele::enamel (g, { 4.0f, 3.0f, (float) getWidth() - 8.0f, 96.0f });   // krämvit rubrikpanel
        label (g, { 512, 52, 88, 14 }, U ("BÅGENS LÄNGD"));
        label (g, { 606, 52, 88, 14 }, "ETTAN");
        label (g, { 700, 52, 86, 14 }, U ("ÅLDER"));
        // energi + takt
        g.setColour (raised);
        g.fillRoundedRectangle (energyArea.toFloat(), 4.0f);
        auto e = energyArea.reduced (3);
        g.setColour (cold.withAlpha (0.8f));
        g.fillRoundedRectangle (e.withWidth ((int) (e.getWidth() * view.energy)).toFloat(), 3.0f);
        label (g, energyArea.reduced (6, 0), view.playing ? U ("TAKT ") + juce::String (view.bar + 1) : U ("STOPP"), tema::paperHi, 11.0f, juce::Justification::centred);
    }

    bool overGroove (juce::Point<int> p) const { return dna.getBounds().expanded (4).contains (p) || egenBtn.getBounds().expanded (4).contains (p); }

private:
    void timerCallback() override
    {
        if (proc.engine.readView ([this] (const View& v) { view = v; }))
        {
            for (auto& s : strips) s->setView (view);
            boxes.setView (view);
            repaint (energyArea);
        }
        const int cp = proc.currentPreset.load();
        if (cp >= 0 && presetBox.getSelectedId() != cp + 1) presetBox.setSelectedId (cp + 1, juce::dontSendNotification);
        undoBtn.setEnabled (proc.canUndo());
    }

    void chooseGroove()
    {
        chooser = std::make_unique<juce::FileChooser> (U ("Välj ett trumloop"), juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.loadGroove (fc.getResult()); });
    }

    SpanProcessor& proc;
    View view;
    Logo logo;
    juce::ComboBox presetBox;
    ParamCombo tonart, skala, dna, bageLen, ettan, alder;
    juce::TextButton egenBtn, nextBtn, backBtn, allBtn { "SLUMPA ALLT" }, undoBtn { sprak::trU ("ÅNGRA") };
    juce::TextButton buyBtn;
    std::vector<juce::Component*> demoLocked;
    Knob svang, bage, glid, skiva, band, ut;
    std::array<std::unique_ptr<LaneStrip>, kLanes> strips;
    BoxesPanel boxes;
    Workshop workshop;
    mh::GuldTimeline guld;
    AboutOverlay about { U ("SPÅN"), U ("svarven i Maskinhallen") + " · v2.0" };
    juce::Rectangle<int> energyArea;
    std::unique_ptr<juce::FileChooser> chooser;
};

// ---------------------------------------------------------------- editorn
SpanEditor::SpanEditor (SpanProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    sprak::laddaOm();
    byggPanel();
    sprakKnapp.accent = sodium;
    sprakKnapp.onClick = [this]
    {
        sprak::sattEngelska (! sprak::engelska());
        // bygg om panelen efter klicket, aldrig mitt i det
        juce::Component::SafePointer<SpanEditor> self (this);
        juce::MessageManager::callAsync ([self] { if (self != nullptr) self->byggPanel(); });
    };
    addAndMakeVisible (sprakKnapp);
    if (! SpanProcessor::isDemo) addChildComponent (licensRuta);
    setResizable (true, true);
    setResizeLimits (kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    setSize (kW, kH);
}

SpanEditor::~SpanEditor() { setLookAndFeel (nullptr); }

void SpanEditor::byggPanel()
{
    content.reset();
    content = std::make_unique<SpanContent> (proc);
    sprak::oversattAllt (*content);
    addAndMakeVisible (*content);
    content->setBounds (0, 0, kW, kH);
    sprakKnapp.toFront (false);
    licensRuta.texter();
    licensRuta.toFront (false);
    sprakKnapp.repaint();
    if (getWidth() > 0) resized();
}

void SpanEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    content->setTransform (juce::AffineTransform::scale (s));
    // SV | EN, i samma skala som panelen
    sprakKnapp.setTransform (juce::AffineTransform::scale (s));
    sprakKnapp.setBounds (14 + 118, 10 + 56, 38, 14);
    licensRuta.setBounds (getLocalBounds());
    licensRuta.toFront (false);
}

bool SpanEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) { const juce::File file (f); if (file.isDirectory() || SpanProcessor::isAudioFile (file)) return true; }
    return false;
}

void SpanEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    const float s = (float) getWidth() / (float) kW;
    const juce::Point<int> p ((int) (x / s), (int) (y / s));
    if (content->overGroove (p) && files.size() == 1 && juce::File (files[0]).existsAsFile()) { proc.loadGroove (juce::File (files[0])); return; }
    proc.addToLibrary (files);
}
