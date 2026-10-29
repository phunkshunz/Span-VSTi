#pragma once

#include "PluginProcessor.h"
#include "Gui.h"
#include "About.h"

class MasugnContent;

class MasugnEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget
{
public:
    explicit MasugnEditor (MasugnProcessor&);
    ~MasugnEditor() override;
    void resized() override;
    // dra in en ljudfil var som helst i fönstret
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    static constexpr int kW = 1120, kH = 716;
    MasugnProcessor& proc;

private:
    ArmLnF lnf;
    std::unique_ptr<MasugnContent> content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasugnEditor)
};
