#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> processor (createPluginFilter());
    processor->setRateAndBufferSizeDetails (48000, 512);
    processor->prepareToPlay (48000, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    if (! editor || ! editor->isResizable()) return 1;
    auto* bounds = editor->getConstrainer();
    if (! bounds || bounds->getMinimumWidth() <= 0 ||
        bounds->getMaximumWidth() <= bounds->getMinimumWidth()) return 2;
    const auto normal = editor->getLocalBounds();
    for (auto width : { bounds->getMinimumWidth(), bounds->getMaximumWidth(), normal.getWidth() })
    {
        const auto height = juce::roundToInt (width / bounds->getFixedAspectRatio());
        editor->setSize (width, height);
        bool fitted = false;
        for (auto* child : editor->getChildren())
        {
            auto r = child->getBoundsInParent();
            if (child->isVisible() && std::abs (r.getWidth() - width) <= 3 &&
                std::abs (r.getHeight() - height) <= 3)
                fitted = true;
        }
        std::cout << width << " x " << height << " fitted=" << fitted << std::endl;
        if (! fitted) return 3;
        auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        if (! image.isValid()) return 4;
        if (width == normal.getWidth())
        {
            juce::FileOutputStream stream (juce::File::getCurrentWorkingDirectory().getChildFile ("panel.png"));
            if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream)) return 5;
        }
    }
    editor.reset();
    processor->releaseResources();
}
