// Ritar SPÅN-panelen till PNG: SpanSnapshot ut.png [skala]
#include "PluginEditor.h"
#include <cstdio>
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "panel.png";
    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 1.0f;
    SpanProcessor p; p.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    for (int i = 0; i < 8; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (out)); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
    std::printf ("wrote %s (%dx%d)\n", out.toRawUTF8(), img.getWidth(), img.getHeight());
}
