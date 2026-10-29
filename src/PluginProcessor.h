#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Params.h"
#include "Engine.h"
#include "Presets.h"

class MasugnProcessor : public juce::AudioProcessor
{
public:
    MasugnProcessor();
    ~MasugnProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MASUGN"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void setParam (const juce::String& id, float realValue);
    void applyPreset (int index);
    void randomiseAll();

    // FILEN: läses in i bakgrunden (högst 3 minuter). Tom fil = ta bort.
    void loadFile (const juce::File& f);
    void clearFile();
    std::shared_ptr<const mu::FileData> getFile() const { return engine.currentFile(); }
    std::atomic<bool> fileLoading { false };
    static bool isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"); }

    mu::Patch readPatch() const;

    juce::AudioProcessorValueTreeState apvts;
    mu::Engine engine;
    std::atomic<int> currentPreset { -1 };
    std::atomic<bool> playingLive { false };

private:
    double freePpq = 0.0;
    std::vector<mu::MidiEv> midiEvents;
    juce::ThreadPool loader { 1 };
    std::shared_ptr<int> alive = std::make_shared<int> (0);
    juce::String filePath;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasugnProcessor)
};
