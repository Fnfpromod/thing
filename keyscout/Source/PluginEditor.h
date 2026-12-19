#pragma once
#include "PluginProcessor.h"

class KeyscoutEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit KeyscoutEditor (KeyscoutProcessor&);
    ~KeyscoutEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    juce::String noteName (int pc) const;
    juce::String keyName (int key) const;

    KeyscoutProcessor& proc;
    juce::Slider tau, a4;
    juce::TextButton flats { "Flats" }, hold { "Hold" }, midiOut { "MIDI out" }, relearn { "Relearn" };
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> tauA, a4A;
    std::unique_ptr<BA> flatsA, holdA, midiA;

    struct Entry { int key; double t; };
    std::vector<Entry> log;
    double t0 = 0;
    int seenKey = -1, seenEpoch = -1;

    std::array<float, 12> chroma {};
    std::array<int, 4> candI {};
    std::array<float, 4> candP {};
    int key = -1;
    float conf = 0, level = 0, learn = 0;
    bool useFlats = false, held = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyscoutEditor)
};
