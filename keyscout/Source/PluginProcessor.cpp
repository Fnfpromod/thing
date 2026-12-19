#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout KeyscoutProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tau", 1 }, "Response time",
                                                  NormalisableRange<float> (3.f, 40.f, 0.1f), 12.f,
                                                  AudioParameterFloatAttributes().withLabel ("s")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "a4", 1 }, "Reference pitch A4",
                                                  NormalisableRange<float> (415.f, 466.f, 0.1f), 440.f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "flats", 1 }, "Show flats", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "hold", 1 }, "Hold result", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "midi", 1 }, "Send scale as MIDI", false));
    // Outputs: link these to other parameters in FL Studio. 0 = C ... 11 = B, scale 0 = major, 1 = minor.
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "detRoot", 1 }, "Detected root (0=C)", 0, 11, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "detScale", 1 }, "Detected scale (0=maj 1=min)", 0, 1, 0));
    return l;
}

KeyscoutProcessor::KeyscoutProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    tauP = apvts.getRawParameterValue ("tau");
    a4P = apvts.getRawParameterValue ("a4");
    holdP = apvts.getRawParameterValue ("hold");
    midiP = apvts.getRawParameterValue ("midi");
    detRootP = apvts.getParameter ("detRoot");
    detScaleP = apvts.getParameter ("detScale");
    mono.assign (2048, 0.f);
}

void KeyscoutProcessor::prepareToPlay (double sr, int)
{
    detector.prepare (sr);
    lastKey = -1; heldCount = 0; midiOn = false;
    ++epoch;
}

bool KeyscoutProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void KeyscoutProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels(), n = buf.getNumSamples();
    for (int c = nIn; c < nOut; ++c) buf.clear (c, 0, n);

    detector.setParams (tauP->load(), a4P->load());
    detector.setHold (holdP->load() > 0.5f);

    if (relearn.exchange (false))
    {
        detector.reset();
        for (int i = 0; i < heldCount; ++i) midi.addEvent (juce::MidiMessage::noteOff (1, held[i]), 0);
        heldCount = 0; lastKey = -1; ++epoch;
    }

    // Analyse a mono mix. The audio itself passes through untouched.
    if (nIn > 0)
    {
        for (int done = 0; done < n;)
        {
            const int chunk = juce::jmin (n - done, (int) mono.size());
            std::fill (mono.begin(), mono.begin() + chunk, 0.f);
            for (int c = 0; c < nIn; ++c)
            {
                const float* in = buf.getReadPointer (c) + done;
                for (int i = 0; i < chunk; ++i) mono[(size_t) i] += in[i];
            }
            if (nIn > 1) for (int i = 0; i < chunk; ++i) mono[(size_t) i] /= (float) nIn;
            detector.push (mono.data(), chunk);
            done += chunk;
        }
    }

    const int key = detector.shownKey();
    const bool wantMidi = midiP->load() > 0.5f;
    if (key != lastKey || wantMidi != midiOn)
    {
        for (int i = 0; i < heldCount; ++i) midi.addEvent (juce::MidiMessage::noteOff (1, held[i]), 0);
        heldCount = 0;
        if (wantMidi && key >= 0)
        {
            const int* st = ks::scaleSteps ((key & 1) != 0);
            for (int i = 0; i < 7; ++i)
            {
                held[heldCount] = 60 + key / 2 + st[i];
                midi.addEvent (juce::MidiMessage::noteOn (1, held[heldCount], (juce::uint8) 80), 0);
                ++heldCount;
            }
        }
        if (key != lastKey && key >= 0)
        {
            detRootP->setValueNotifyingHost (detRootP->convertTo0to1 ((float) (key / 2)));
            detScaleP->setValueNotifyingHost (detScaleP->convertTo0to1 ((float) (key & 1)));
        }
        lastKey = key; midiOn = wantMidi;
    }
}

juce::AudioProcessorEditor* KeyscoutProcessor::createEditor() { return new KeyscoutEditor (*this); }

void KeyscoutProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void KeyscoutProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KeyscoutProcessor(); }
