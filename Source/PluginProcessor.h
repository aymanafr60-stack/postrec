#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include "Presets.h"

class PostrecProcessor : public juce::AudioProcessor
{
public:
    PostrecProcessor();
    ~PostrecProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Postrec"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return kNumPresets; }
    int getCurrentProgram() override { return presetIndex.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- used by the interface
    void applyPreset (int index);
    int getPresetIndex() const { return presetIndex.load(); }
    int getTab() const { return tab.load(); }
    void setTab (int t) { tab.store (juce::jlimit (0, 1, t)); }

    juce::AudioProcessorValueTreeState apvts;
    pr::Chain chain;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    pr::Settings readSettings() const;
    void setParam (const char* id, float plainValue);

    std::atomic<float>* pTuning = nullptr;
    std::atomic<float>* pTight = nullptr;
    std::atomic<float>* pChug = nullptr;
    std::atomic<float>* pMud = nullptr;
    std::atomic<float>* pFizz = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pAutoGain = nullptr;
    std::atomic<float>* pTightOn = nullptr;
    std::atomic<float>* pChugOn = nullptr;
    std::atomic<float>* pMudOn = nullptr;
    std::atomic<float>* pFizzOn = nullptr;

    std::atomic<int> presetIndex { 0 }, tab { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PostrecProcessor)
};
