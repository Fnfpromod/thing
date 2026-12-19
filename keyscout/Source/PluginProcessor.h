#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "KeyDetector.h"

class KeyscoutProcessor : public juce::AudioProcessor
{
public:
    KeyscoutProcessor();
    ~KeyscoutProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Keyscout"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void requestRelearn() { relearn = true; }

    juce::AudioProcessorValueTreeState apvts;
    ks::KeyDetector detector;
    std::atomic<int> epoch { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float> *tauP {}, *a4P {}, *holdP {}, *midiP {};
    juce::RangedAudioParameter *detRootP {}, *detScaleP {};
    std::atomic<bool> relearn { false };
    std::vector<float> mono;
    int lastKey = -1, heldCount = 0;
    bool midiOn = false;
    int held[8] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyscoutProcessor)
};
