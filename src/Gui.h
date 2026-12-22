#include "Tele.h"
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Sprak.h"

// Utseende: MASKINHALLEN-temat (Tele.h) — krämvita paneler, kolgrå tryck och SPÅNs ockra signalfärg.
namespace ArmColours
{
const juce::Colour ground   = tema::chassis;
const juce::Colour panel    = tema::paper;
const juce::Colour raised   = tema::knob;
const juce::Colour line     { 0xffcfc6b5 };
const juce::Colour line2    { 0xff9b9486 };
const juce::Colour text     = tema::ink;
const juce::Colour muted    = tema::inkSoft;
const juce::Colour sodium   = tema::accent;   // koppar (huvudfärgen)
const juce::Colour sodiumDk = tema::accentDk;
const juce::Colour cold     { 0xff3c6e9e };   // mässing
const juce::Colour coldDk   { 0xff2d5479 };
const juce::Colour concrete { 0xffb89b3a };   // kallt stålblått
const juce::Colour steel    { 0xff6b767d };

// lådornas färger: KLICK, TICK, RÖST, TON, BRUS, SPÖKE
inline juce::Colour box (int b)
{
    static const juce::Colour c[] = { juce::Colour (0xffd0602a), juce::Colour (0xffb8901a), juce::Colour (0xffb84f7a),
                                      juce::Colour (0xff3c6e9e), juce::Colour (0xff4f8a5c), juce::Colour (0xff6f5bb0) };
    return c[(size_t) juce::jlimit (0, 5, b)];
}

// spårens färger
inline juce::Colour lane (int i)
{
    static const juce::Colour c[] = { tema::ink, juce::Colour (0xffd0602a), juce::Colour (0xffc98216), juce::Colour (0xffb8901a),
                                      juce::Colour (0xffb84f7a), juce::Colour (0xff3c6e9e), juce::Colour (0xff4f8a5c), juce::Colour (0xff6f5bb0) };
    return c[(size_t) juce::jlimit (0, 7, i)];
}
} // namespace ArmColours

inline juce::String utf8 (const char* s) { return sprak::trU (s); }

class ArmLnF : public juce::LookAndFeel_V4
{
public:
    ArmLnF()
    {
        using namespace ArmColours;
        setColour (juce::ResizableWindow::backgroundColourId, ground);
        setColour (juce::TextButton::buttonColourId, raised);
        setColour (juce::TextButton::buttonOnColourId, sodium);
        setColour (juce::TextButton::textColourOffId, tema::screenInk);
        setColour (juce::TextButton::textColourOnId, tema::paperHi);
        setColour (juce::ComboBox::backgroundColourId, raised);
        setColour (juce::ComboBox::textColourId, tema::ink);
        setColour (juce::ComboBox::outlineColourId, line2);
        setColour (juce::ComboBox::arrowColourId, sodium);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, sodium);
        setColour (juce::PopupMenu::highlightedTextColourId, tema::paperHi);
        setColour (juce::PopupMenu::headerTextColourId, muted);
        setColour (juce::Slider::rotarySliderFillColourId, sodium);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxBackgroundColourId, tema::paperHi);
        setColour (juce::Slider::backgroundColourId, line);
        setColour (juce::Slider::textBoxOutlineColourId, line2);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ListBox::backgroundColourId, panel);
        setColour (juce::ScrollBar::thumbColourId, line2);
        setColour (juce::ToggleButton::textColourId, text);
        setColour (juce::ToggleButton::tickColourId, sodium);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace juce;
        const float a0=startAngle,a1=endAngle;juce::ignoreUnused(s);
        const float d=std::max(8.f,std::min(68.f,std::min(float(w),float(h))*.72f));
        const float u=d/68.f;
        Rectangle<float> b(float(x)+(w-d)*.5f,float(y)+(h-d)*.5f,d,d);
        g.setGradientFill(ColourGradient(Colour(0xffe1d7bc),b.getX(),b.getY(),Colour(0xff716451),b.getRight(),b.getBottom(),false));g.fillEllipse(b.expanded(4*u));
        g.setColour(Colour(0xff302923));g.drawEllipse(b.expanded(3*u),1.2f);g.setColour(Colour(0xff4a4139));
        for(int i=0;i<13;++i){const float a=a0+(a1-a0)*float(i)/12.f;auto c=b.getCentre();auto q=Point<float>(std::sin(a),-std::cos(a));g.drawLine(Line<float>(c+q*(d*.5f+6.f*u),c+q*(d*.5f+9.f*u)),1.f);}
        Path track;track.addCentredArc(b.getCentreX(),b.getCentreY(),d*.5f+3*u,d*.5f+3*u,0,a0,a1,true);g.setColour(Colour(0xff6e6556));g.strokePath(track,PathStrokeType(2.f));
        Path arc;arc.addCentredArc(b.getCentreX(),b.getCentreY(),d*.5f+3*u,d*.5f+3*u,0,a0,a0+(a1-a0)*pos,true);
        g.setColour(ArmColours::sodium.brighter(.12f));g.strokePath(arc,PathStrokeType(std::max(1.3f,3.1f*u)));
        g.setGradientFill(ColourGradient(Colour(0xff6a6865),b.getX(),b.getY(),Colour(0xff26282a),b.getRight(),b.getBottom(),false));g.fillEllipse(b);g.setColour(Colour(0xffb3a99b));g.drawEllipse(b.reduced(.7f),.8f);
        g.setColour(Colour(0xff151719));g.drawEllipse(b.reduced(3.0f*u),1.3f);g.setColour(Colour(0xff85817a).withAlpha(.55f));g.drawEllipse(b.reduced(4.5f*u),.7f);
        float a=a0+(a1-a0)*pos;auto c=b.getCentre();g.setColour(tema::paperHi);
        g.drawLine(Line<float>(c+Point<float>(std::sin(a),-std::cos(a))*d*.17f,c+Point<float>(std::sin(a),-std::cos(a))*d*.40f),std::max(1.2f,2.2f*u));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool over, bool down) override
    {
        using namespace ArmColours;
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : bg;
        if (down) c = c.brighter (0.15f);
        else if (over) c = c.brighter (0.06f);
        tele::metal(g,r,c);
        g.setColour (b.getToggleState() ? c.darker (0.3f) : (over ? sodium : juce::Colours::black.withAlpha (0.6f)));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::FontOptions (juce::jmin (14.0f, h * 0.56f), juce::Font::bold); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.0f, juce::Font::bold); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions (14.0f); }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace ArmColours;
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        tele::metal (g, r, tema::paperHi, 4.0f);
        g.setColour (box.hasKeyboardFocus (true) ? sodium : line2); g.drawRoundedRectangle (r, 4.0f, 1.0f);
        juce::Path arrow;
        const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (sodium); g.fillPath (arrow);
    }

    void drawComboBoxTextWhenNothingSelected (juce::Graphics& g, juce::ComboBox& box, juce::Label& label) override
    {
        g.setColour (tema::ink.withAlpha (0.8f));
        g.setFont (getComboBoxFont (box));
        g.drawFittedText (box.getTextWhenNothingSelected(), label.getBounds().reduced (2, 1), juce::Justification::centredLeft, 1, 1.0f);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }
};

// Ratt med namn under och värde som visas när man skruvar.
class Knob : public juce::Component
{
public:
    Knob()
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.onValueChange = [this] { repaint(); };
        slider.setDoubleClickReturnValue (false, 0.0);
        addAndMakeVisible (slider);
    }

    void attach (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& label)
    {
        attachment.reset();
        name = label;
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
        if (auto* p = state.getParameter (id))
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        repaint();
    }

    void setAccent (juce::Colour c) { slider.setColour (juce::Slider::rotarySliderFillColourId, c); }

    void paint (juce::Graphics& g) override
    {
        using namespace ArmColours;
        auto r = getLocalBounds();
        auto bottom=r.removeFromBottom(22);
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawFittedText(sprak::tr(name),bottom.removeFromTop(11),juce::Justification::centred,1);
        g.setColour (text);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawFittedText(slider.getTextFromValue(slider.getValue()),bottom,juce::Justification::centred,1);
    }

    void resized() override { slider.setBounds (getLocalBounds().withTrimmedBottom(22)); }

    juce::Slider slider;

private:
    juce::String name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Rubrik + mörk ruta, återanvänds för alla paneler.
inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, const juce::String& sub = {})
{
    using namespace ArmColours;
    tele::enamel(g,r.toFloat());
    if (title.isNotEmpty())
    {
        auto t = r.reduced (17, 8).removeFromTop (16);
        g.setColour (text);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawText (sprak::tr (title), t, juce::Justification::centredLeft, true);
        if (sub.isNotEmpty())
        {
            g.setColour (muted);
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (sprak::tr (sub), t, juce::Justification::centredRight, true);
        }
    }
}

// Liten ratt för spårremsorna: namn under, värdet visas medan man skruvar.
class MiniKnob : public juce::Component
{
public:
    MiniKnob()
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.onValueChange = [this] { repaint(); };
        slider.onDragStart = [this] { dragging = true; repaint(); };
        slider.onDragEnd = [this] { dragging = false; repaint(); };
        addAndMakeVisible (slider);
    }
    void attach (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& label)
    {
        attachment.reset();
        name = label;
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
        if (auto* p = state.getParameter (id))
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTooltip (label);
        repaint();
    }
    void setAccent (juce::Colour c) { slider.setColour (juce::Slider::rotarySliderFillColourId, c); }
    void paint (juce::Graphics& g) override
    {
        using namespace ArmColours;
        g.setColour (dragging ? text : muted);
        g.setFont (juce::FontOptions (9.0f, dragging ? juce::Font::bold : juce::Font::plain));
        g.drawText (dragging ? slider.getTextFromValue (slider.getValue()) : name, getLocalBounds().removeFromBottom (11), juce::Justification::centred, false);
    }
    void resized() override { slider.setBounds (getLocalBounds().withTrimmedBottom (11)); }
    juce::Slider slider;
private:
    juce::String name;
    bool dragging = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Rullgardin kopplad till en val-parameter.
class ParamCombo : public juce::ComboBox
{
public:
    void attach (juce::AudioProcessorValueTreeState& state, const juce::String& id)
    {
        att.reset();
        clear (juce::dontSendNotification);
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id)))
            addItemList (p->choices, 1);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *this);
    }
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

// Av/på-knapp kopplad till en bool-parameter.
class ParamToggle : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    void attach (juce::AudioProcessorValueTreeState& state, const juce::String& id)
    {
        setClickingTogglesState (true);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, *this);
    }
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

// Tärning: slumpknapp. Ritar en tärning med prickar (ingen font behövs).
class DiceButton : public juce::Button
{
public:
    explicit DiceButton (const juce::String& tip = {}) : juce::Button ("slump") { setTooltip (tip); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    juce::Colour accent = ArmColours::sodium;
    int face = 5;
    void clicked() override { face = 1 + juce::Random::getSystemRandom().nextInt (6); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        using namespace ArmColours;
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float s = std::min (r.getWidth(), r.getHeight());
        auto b = juce::Rectangle<float> (s, s).withCentre (r.getCentre());
        g.setColour(down?accent:raised);g.fillRoundedRectangle(r,4);
        b=b.reduced(3);g.setColour(juce::Colour(0xffe7d2a7));g.fillRoundedRectangle(b,3);
        g.setColour (over || down ? accent : line2);
        g.drawRoundedRectangle (b.reduced (0.5f), s * 0.22f, 1.0f);
        g.setColour(accent.darker(.65f));
        const float d = s * 0.17f;
        auto dot = [&] (float x, float y) { g.fillEllipse (b.getX() + b.getWidth() * x - d * 0.5f, b.getY() + b.getHeight() * y - d * 0.5f, d, d); };
        const int f = face;
        if (f % 2 == 1) dot (0.5f, 0.5f);
        if (f >= 2) { dot (0.27f, 0.27f); dot (0.73f, 0.73f); }
        if (f >= 4) { dot (0.73f, 0.27f); dot (0.27f, 0.73f); }
        if (f == 6) { dot (0.27f, 0.5f); dot (0.73f, 0.5f); }
    }
};
