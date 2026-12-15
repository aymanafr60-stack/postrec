// Renders the plugin interface to a PNG (dev tool): PostrecShot out.png [presetIndex] [scale]
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    PostrecProcessor proc;
    if (argc > 2) proc.applyPreset (juce::String (argv[2]).getIntValue());
    proc.prepareToPlay (48000.0, 512);

    // feed it a palm-muted low E so the meters have something to show
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    double ph = 0, t = 0;
    for (int b = 0; b < 300; ++b)
    {
        for (int i = 0; i < 512; ++i, t += 1.0 / 48000.0)
        {
            ph += 41.2 / 48000.0; ph -= std::floor (ph);
            const double env = std::exp (-std::fmod (t, 0.25) / 0.05);
            const float v = (float) (std::tanh (10.0 * (2 * ph - 1)) * 0.3 * env);
            buf.setSample (0, i, v); buf.setSample (1, i, v);
        }
        proc.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (900, 820);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    const float scale = argc > 3 ? juce::String (argv[3]).getFloatValue() : 1.0f;
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
