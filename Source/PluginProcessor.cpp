#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String percent (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
}

PostrecProcessor::PostrecProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "POSTREC", createLayout())
{
    pTuning   = apvts.getRawParameterValue ("tuning");
    pTight    = apvts.getRawParameterValue ("tight");
    pChug     = apvts.getRawParameterValue ("chug");
    pMud      = apvts.getRawParameterValue ("mud");
    pFizz     = apvts.getRawParameterValue ("fizz");
    pOutput   = apvts.getRawParameterValue ("output");
    pAutoGain = apvts.getRawParameterValue ("autoGain");
    pTightOn  = apvts.getRawParameterValue ("tightOn");
    pChugOn   = apvts.getRawParameterValue ("chugOn");
    pMudOn    = apvts.getRawParameterValue ("mudOn");
    pFizzOn   = apvts.getRawParameterValue ("fizzOn");
}

juce::AudioProcessorValueTreeState::ParameterLayout PostrecProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto& d = kPresets[0]; // defaults = DJENT TIGHT

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "tuning", 1 }, "Tuning",
        StringArray { "8-string drop E", "6-string drop A", "6-string drop B", "6-string drop C", "6-string E standard" }, 0));

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tight", 1 }, "Tight", NormalisableRange<float> (0.0f, 1.0f), d.tight,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            { return String (roundToInt (pr::Chain::tightHz (v))) + " Hz"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "chug", 1 }, "Chug", NormalisableRange<float> (0.0f, 1.0f), d.chug,
        AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mud", 1 }, "Mud", NormalisableRange<float> (0.0f, 1.0f), d.mud,
        AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fizz", 1 }, "Fizz", NormalisableRange<float> (0.0f, 1.0f), d.fizz,
        AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; })));

    l.add (std::make_unique<AudioParameterBool> (ParameterID { "autoGain", 1 }, "Auto-gain", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "tightOn", 1 }, "Tight on", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "chugOn", 1 }, "Chug on", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mudOn", 1 }, "Mud on", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "fizzOn", 1 }, "Fizz on", true));
    return l;
}

bool PostrecProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

pr::Settings PostrecProcessor::readSettings() const
{
    pr::Settings s;
    s.tuning = juce::jlimit (0, 4, (int) pTuning->load());
    s.tight = pTight->load();
    s.chug = pChug->load();
    s.mud = pMud->load();
    s.fizz = pFizz->load();
    s.outDb = pOutput->load();
    s.autoGain = pAutoGain->load() > 0.5f;
    s.tightOn = pTightOn->load() > 0.5f;
    s.chugOn = pChugOn->load() > 0.5f;
    s.mudOn = pMudOn->load() > 0.5f;
    s.fizzOn = pFizzOn->load() > 0.5f;
    return s;
}

void PostrecProcessor::prepareToPlay (double sampleRate, int)
{
    chain.setSettings (readSettings());
    chain.prepare (sampleRate);
}

void PostrecProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    chain.setSettings (readSettings());
    chain.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
}

void PostrecProcessor::setParam (const char* id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

void PostrecProcessor::applyPreset (int index)
{
    index = juce::jlimit (0, kNumPresets - 1, index);
    const auto& p = kPresets[index];
    if (p.tuning >= 0) setParam ("tuning", (float) p.tuning);
    setParam ("tight", p.tight);
    setParam ("chug", p.chug);
    setParam ("mud", p.mud);
    setParam ("fizz", p.fizz);
    setParam ("tightOn", 1.0f);
    setParam ("chugOn", p.chugOn ? 1.0f : 0.0f);
    setParam ("mudOn", 1.0f);
    setParam ("fizzOn", 1.0f);
    setParam ("output", 0.0f);
    presetIndex.store (index);
    tab.store (p.category);
}

const juce::String PostrecProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, kNumPresets) ? juce::String (kPresets[index].name) : juce::String();
}

void PostrecProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", presetIndex.load(), nullptr);
    state.setProperty ("tab", tab.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PostrecProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            presetIndex.store (juce::jlimit (0, kNumPresets - 1, (int) tree.getProperty ("preset", 0)));
            tab.store (juce::jlimit (0, 1, (int) tree.getProperty ("tab", 0)));
            apvts.replaceState (tree);
        }
    }
}

juce::AudioProcessorEditor* PostrecProcessor::createEditor() { return new PostrecEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PostrecProcessor(); }
