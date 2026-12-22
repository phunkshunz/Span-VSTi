#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Params.h"
#include "Presets.h"
#include "Slingan.h"
#include "LoopTransport.h"
#include <bitset>

// DEMO: byggs med -DSPAN_DEMO=ON. Samma kod, men bara några rattar öppna.
#ifndef SPAN_DEMO
 #define SPAN_DEMO 0
#endif

class SpanProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    SpanProcessor();
    ~SpanProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    static constexpr bool isDemo = SPAN_DEMO != 0;
    const juce::String getName() const override { return juce::String::fromUTF8 (isDemo ? "SPÅN DEMO" : "SPÅN"); }
    // Demons lägen: det första i varje grupp (index i presets())
    static const std::vector<int>& demoPresets();
    static bool presetAllowed (int index);
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); } // aldrig sövas av DAW:en (Bitwig)
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- användaråtgärder (meddelandetråden)
    void setParam (const juce::String& id, float realValue);
    void applyPreset (int index);
    void nextAll();
    void nextLane (int lane);
    void back();

    // Slump och ångra
    void randomiseLane (int lane);
    void randomiseAll();
    void newSounds();          // nya spån: en slumpad fil ur biblioteket, eller nytt fabriksmaterial
    bool undo();
    bool canUndo() const { return ! undoStack.empty(); }
    void bookmark();
    void recall (int index);

    // Radiosökaren: filer/mappar in i biblioteket. Hackas i bakgrunden.
    void addToLibrary (const juce::StringArray& paths);
    void clearLibrary();
    void reloadFactory();
    int missingReferences() const;
    int relinkMissing(const juce::File& directory);
    void loadGroove (const juce::File& f);      // EGEN groove ur ett trumloop
    void fetchVentilFallback();                 // HÄMTA VENTIL
    int librarySize() const { const juce::ScopedLock sl (libLock); return library.size(); }
    juce::String lastLoaded() const { const juce::ScopedLock sl (libLock); return lastName; }
    std::atomic<int> busyJobs { 0 };
    bool ventilAlive() const { return slingan.isAlive (slingaChannel()); }

    static bool isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"); }

    juce::AudioProcessorValueTreeState apvts;
    sp::Engine engine;
    std::atomic<int> currentPreset { -1 };
    int bookmarkCount() const { return nextBookmark.load(); }

private:
    void pushUndo();
    std::vector<juce::MemoryBlock> undoStack;
    void restoreState(const void*,int,bool);
    void timerCallback() override;
    void installBank (std::shared_ptr<sp::Bank> b, uint64_t generation=0);
    std::atomic<uint64_t> bankEpoch{1};
    std::shared_ptr<sp::Bank> currentBank() const { const juce::ScopedLock sl (bankLock); return bank; }
    void chopIntoBank (const juce::File& f, int maxSpans, float replaceFraction,uint64_t generation);
    void refreshSpoke(uint64_t generation);
    int slingaChannel() const { return juce::jlimit (0, 3, (int) std::lround (sp::pv (apvts, "slingakanal")) - 1); }

    sp::ParamCache cache;
    sp::EngineParams params;
    double freePpq = 0.0;
    std::bitset<128> held;
    tf::LoopTimeline timeline;
    int spokeToggle=0;
    juce::AudioBuffer<float> sideBuf { 2, 8192 };
    std::atomic<float>* midiSpel = nullptr;

    mutable juce::CriticalSection bankLock, libLock;
    std::shared_ptr<sp::Bank> bank;
    std::vector<std::pair<std::shared_ptr<sp::Bank>, juce::uint32>> retired;
    juce::StringArray library;
    std::atomic<int> missingCount{0};
    juce::String lastName;
    juce::ThreadPool pool { 1 };
    std::shared_ptr<int> alive = std::make_shared<int> (0);
    int64_t lastRadioBar = -1;
    juce::uint32 lastSpoke = 0;
    sp::Dna customDna;
    bool hasCustomDna = false;
    std::atomic<int> nextBookmark { 0 };
    mh::Slingan slingan;
    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpanProcessor)
};
