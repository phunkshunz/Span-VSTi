#pragma once

#include "PluginProcessor.h"
#include "Gui.h"
#include "About.h"
#include "Licens.h"

class SpanContent;

class SpanEditor : public juce::AudioProcessorEditor,
                   public juce::FileDragAndDropTarget,
                   public juce::DragAndDropContainer
{
public:
    explicit SpanEditor (SpanProcessor&);
    ~SpanEditor() override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    static constexpr int kW = 1200, kH = 750;
    SpanProcessor& proc;

private:
    ArmLnF lnf;
    void byggPanel();
    std::unique_ptr<SpanContent> content;
    sprak::Knapp sprakKnapp;
    juce::TooltipWindow tips { this, 600 };
    licens::Ruta licensRuta; // fullversionen: ber om nyckeln tills maskinen är upplåst
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpanEditor)
};
