#pragma once

// MASKINHALLEN – GULD-tidslinjen: vågform, markering, bokmärken och
// dra-ut till DAW:en som wav eller MIDI. Delas mellan SPÅN och VENTIL.

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Guld.h"
#include "Sprak.h"

namespace mh
{
struct GuldPalette
{
    juce::Colour bg, line, wave, sel, mark, text, muted, accent;
};

// ---------------------------------------------------------------- export
inline juce::File guldFolder (const juce::String& product)
{
    auto d = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Phunkshunz").getChildFile (product + " GULD");
    d.createDirectory();
    return d;
}

inline juce::String guldStamp()
{
    return juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S");
}

inline bool writeWav (const juce::File& f, const std::vector<float>& l, const std::vector<float>& r, double sr)
{
    if (l.empty()) return false;
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (os == nullptr) return false;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    if (w == nullptr) return false;
    os.release();
    const float* ch[2] = { l.data(), r.data() };
    return w->writeFromFloatArrays (ch, 2, (int) l.size());
}

inline bool writeMidi (const juce::File& f, const std::vector<GuldEvent>& ev, uint64_t from, double sr, double bpm,
                       const std::function<juce::String (int)>& laneName, int numLanes)
{
    juce::MidiFile mf;
    const int ppq = 960;
    mf.setTicksPerQuarterNote (ppq);
    const double ticksPerSample = ppq * bpm / 60.0 / sr;
    const double ticksPer16 = ppq / 4.0;
    juce::MidiMessageSequence tempo;
    tempo.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);
    tempo.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
    mf.addTrack (tempo);
    bool any = false;
    for (int lane = 0; lane < numLanes; ++lane)
    {
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, laneName (lane)), 0);
        for (const auto& e : ev)
        {
            if (e.lane != lane) continue;
            const double t = (double) (e.pos - from) * ticksPerSample;
            const int ch = 1 + (lane % 16);
            seq.addEvent (juce::MidiMessage::noteOn (ch, e.note, (juce::uint8) e.vel), t);
            seq.addEvent (juce::MidiMessage::noteOff (ch, e.note), t + std::max (30.0, ticksPer16 * e.len16 * 0.9));
            any = true;
        }
        seq.updateMatchedPairs();
        mf.addTrack (seq);
    }
    if (! any) return false;
    f.deleteFile();
    juce::FileOutputStream os (f);
    if (! os.openedOk()) return false;
    return mf.writeTo (os, 1);
}

// Knapp som man kan dra ut en fil ur (till Bitwig). Klick = spara i Musik-mappen.
class DragOutButton : public juce::TextButton
{
public:
    std::function<juce::File()> makeFile;
    std::function<void (const juce::File&)> onSaved;
    using juce::TextButton::TextButton;

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6 || ! makeFile) return;
        dragging = true;
        const auto f = makeFile();
        if (f.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
        else dragging = false;
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool wasDrag = e.getDistanceFromDragStart() >= 6;
        juce::TextButton::mouseUp (e);
        if (! wasDrag && makeFile && isMouseOver())
        {
            const auto f = makeFile();
            if (f.existsAsFile() && onSaved) onSaved (f);
        }
        dragging = false;
    }

private:
    bool dragging = false;
};

// ---------------------------------------------------------------- tidslinjen
class GuldTimeline : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onBookmark;
    std::function<void (int)> onRecall;                     // index
    std::function<std::pair<uint64_t, bool> (int)> bookmarkAt; // pos, used
    int numBookmarks = 0;
    juce::String product = "MASKINHALLEN";
    std::function<juce::String (int)> laneName = [] (int i) { return "Spår " + juce::String (i + 1); };
    int numLanes = 1;
    bool hasMidi = true;

    GuldTimeline (GuldRecorder& r, GuldPalette p) : rec (r), pal (p)
    {
        auto styleBtn = [this] (juce::TextButton& b) { addAndMakeVisible (b); b.setColour (juce::TextButton::buttonColourId, pal.bg.brighter (0.08f)); b.setColour (juce::TextButton::textColourOffId, pal.text); b.setColour (juce::TextButton::textColourOnId, pal.text); };
        styleBtn (guldBtn); styleBtn (wavBtn); styleBtn (midiBtn); styleBtn (recallBtn);
        guldBtn.setColour (juce::TextButton::buttonColourId, pal.accent.withAlpha (0.25f));
        guldBtn.setColour (juce::TextButton::textColourOffId, pal.text);
        guldBtn.onClick = [this] { if (onBookmark) onBookmark(); };
        recallBtn.onClick = [this] { recallNearest(); };
        wavBtn.makeFile = [this] { return exportWav(); };
        midiBtn.makeFile = [this] { return exportMidi(); };
        auto saved = [this] (const juce::File& f) { status = sprak::trU ("Sparad: ") + f.getFileName(); statusTime = juce::Time::getMillisecondCounter(); f.revealToUser(); repaint(); };
        wavBtn.onSaved = saved; midiBtn.onSaved = saved;
        wavBtn.setTooltip (sprak::trU ("Dra ut markeringen till Bitwig som wav. Klick = spara i Musik/Phunkshunz."));
        midiBtn.setTooltip (sprak::trU ("Dra ut markeringen som MIDI, ett spår per SPÅN-spår."));
        guldBtn.setTooltip (sprak::trU ("Sätt ett bokmärke här och nu. Mönstret sparas också."));
        recallBtn.setTooltip (sprak::trU ("Spela vidare från bokmärket i markeringen."));
        startTimerHz (15);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8);
        auto top = r.removeFromTop (22);
        auto right = top.removeFromRight (hasMidi ? 360 : 280);
        guldBtn.setBounds (right.removeFromLeft (90).reduced (2, 0));
        recallBtn.setBounds (right.removeFromLeft (90).reduced (2, 0));
        wavBtn.setBounds (right.removeFromLeft (90).reduced (2, 0));
        midiBtn.setVisible (hasMidi);
        if (hasMidi) midiBtn.setBounds (right.removeFromLeft (90).reduced (2, 0));
        waveArea = r.withTrimmedTop (6);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (pal.bg);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (pal.line);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
        auto title = getLocalBounds().reduced (12, 8).removeFromTop (22);
        g.setColour (pal.accent);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (sprak::tr ("GULD"), title.removeFromLeft (48), juce::Justification::centredLeft);
        g.setColour (pal.muted);
        g.setFont (juce::FontOptions (10.5f));
        const auto cap = rec.capacity();
        const double sr = rec.sampleRate();
        const juce::String info = juce::Time::getMillisecondCounter() - statusTime < 4000 && status.isNotEmpty() ? status
            : sprak::trU ("alltid på · senaste ") + juce::String ((int) std::round (cap / sr / 60.0)) + " min · markera och dra ut";
        g.drawText (sprak::tr (info), title, juce::Justification::centredLeft);

        g.setColour (pal.bg.darker (0.3f));
        g.fillRoundedRectangle (waveArea.toFloat(), 4.0f);
        if (cap == 0) return;
        const uint64_t w = rec.totalWritten();
        const uint64_t start = w > cap ? w - cap : 0;
        const int W = waveArea.getWidth();
        const float mid = (float) waveArea.getCentreY(), half = waveArea.getHeight() * 0.45f;
        // markering
        if (selTo > selFrom)
        {
            const float x1 = xFor (selFrom, start, cap), x2 = xFor (selTo, start, cap);
            g.setColour (pal.sel.withAlpha (0.22f));
            g.fillRect (juce::Rectangle<float> (x1, (float) waveArea.getY(), std::max (1.0f, x2 - x1), (float) waveArea.getHeight()));
            g.setColour (pal.sel);
            g.drawVerticalLine ((int) x1, (float) waveArea.getY(), (float) waveArea.getBottom());
            g.drawVerticalLine ((int) x2, (float) waveArea.getY(), (float) waveArea.getBottom());
        }
        // vågform
        g.setColour (pal.wave);
        for (int x = 0; x < W; ++x)
        {
            const uint64_t a = start + (uint64_t) ((double) x / W * cap);
            const uint64_t b = start + (uint64_t) ((double) (x + 1) / W * cap);
            float pk = 0.0f;
            for (uint64_t p = a; p < b; p += GuldRecorder::kPeakBlock) pk = std::max (pk, rec.peakAt (p));
            if (pk > 0.0f) g.drawVerticalLine (waveArea.getX() + x, mid - pk * half, mid + pk * half);
        }
        // bokmärken
        for (int i = 0; i < numBookmarks && bookmarkAt; ++i)
        {
            const auto [pos, used] = bookmarkAt (i);
            if (! used || pos < start) continue;
            const float x = xFor (pos, start, cap);
            g.setColour (pal.mark);
            juce::Path tri; tri.addTriangle (x - 5, (float) waveArea.getY(), x + 5, (float) waveArea.getY(), x, (float) waveArea.getY() + 8);
            g.fillPath (tri);
            g.drawVerticalLine ((int) x, (float) waveArea.getY(), (float) waveArea.getBottom());
        }
        // skrivhuvud
        g.setColour (pal.text.withAlpha (0.6f));
        g.drawVerticalLine (waveArea.getRight() - 1, (float) waveArea.getY(), (float) waveArea.getBottom());
        g.setColour (pal.muted);
        g.setFont (juce::FontOptions (9.5f));
        if (selTo > selFrom)
        {
            const double secs = (double) (selTo - selFrom) / sr;
            const double bars = secs * rec.bpm.load() / 240.0;
            g.drawText (juce::String (secs, 1) + " s  ·  " + juce::String (bars, 1) + " takter", waveArea.reduced (6, 3), juce::Justification::topLeft);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! waveArea.contains (e.getPosition())) return;
        dragStart = posFor (e.x);
        selFrom = selTo = dragStart;
        userSelected = true;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! userSelected) return;
        const auto p = posFor (e.x);
        selFrom = std::min (dragStart, p); selTo = std::max (dragStart, p);
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { userSelected = false; defaultSelection(); repaint(); }

private:
    void timerCallback() override
    {
        if (! userSelected) defaultSelection();
        repaint();
    }

    // standard: de senaste 32 takterna
    void defaultSelection()
    {
        const uint64_t w = rec.totalWritten();
        const double sr = rec.sampleRate();
        const uint64_t len = (uint64_t) (32.0 * 240.0 / std::max (40.0, rec.bpm.load()) * sr);
        selTo = w;
        selFrom = w > len ? w - len : 0;
        selFrom = std::max (selFrom, rec.oldestAvailable());
    }

    float xFor (uint64_t pos, uint64_t start, uint64_t cap) const
    {
        return (float) waveArea.getX() + (float) ((double) (pos - std::min (pos, start)) / (double) cap * waveArea.getWidth());
    }
    uint64_t posFor (int x) const
    {
        const uint64_t cap = rec.capacity(), w = rec.totalWritten();
        const uint64_t start = w > cap ? w - cap : 0;
        const double t = juce::jlimit (0.0, 1.0, (double) (x - waveArea.getX()) / std::max (1, waveArea.getWidth()));
        return std::min (w, start + (uint64_t) (t * cap));
    }

    juce::File exportWav()
    {
        std::vector<float> l, r;
        if (rec.copyOut (selFrom, selTo, l, r) <= 0) return {};
        const auto f = guldFolder (product).getChildFile (product + " GULD " + guldStamp() + ".wav");
        return writeWav (f, l, r, rec.sampleRate()) ? f : juce::File();
    }
    juce::File exportMidi()
    {
        const auto ev = rec.eventsIn (selFrom, selTo);
        const auto f = guldFolder (product).getChildFile (product + " GULD " + guldStamp() + ".mid");
        return writeMidi (f, ev, selFrom, rec.sampleRate(), rec.bpm.load(), laneName, numLanes) ? f : juce::File();
    }
    void recallNearest()
    {
        if (! bookmarkAt || ! onRecall) return;
        int best = -1; uint64_t bestPos = 0;
        for (int i = 0; i < numBookmarks; ++i)
        {
            const auto [pos, used] = bookmarkAt (i);
            if (! used) continue;
            const bool inSel = pos >= selFrom && pos <= selTo;
            if (inSel && (best < 0 || pos > bestPos)) { best = i; bestPos = pos; }
        }
        if (best < 0)   // inget i markeringen: ta senaste
            for (int i = 0; i < numBookmarks; ++i) { const auto [pos, used] = bookmarkAt (i); if (used && (best < 0 || pos > bestPos)) { best = i; bestPos = pos; } }
        if (best >= 0) { onRecall (best); status = sprak::trU ("Återkallat bokmärke"); statusTime = juce::Time::getMillisecondCounter(); }
    }

    GuldRecorder& rec;
    GuldPalette pal;
    juce::TextButton guldBtn { "GULD" }, recallBtn { sprak::trU ("ÅTERKALLA") };
    DragOutButton wavBtn { sprak::trU ("DRA UT WAV") }, midiBtn { "DRA UT MIDI" };
    juce::Rectangle<int> waveArea;
    uint64_t selFrom = 0, selTo = 0, dragStart = 0;
    bool userSelected = false;
    juce::String status;
    juce::uint32 statusTime = 0;
};
} // namespace mh
