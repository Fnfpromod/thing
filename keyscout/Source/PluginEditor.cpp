#include "PluginEditor.h"

namespace
{
constexpr float W = 780.f, H = 600.f;
const juce::Colour BG (0xff18222b), LINE (0xff2b3947), INK (0xffe6edf2), MUTE (0xff92a1ae), ACC (0xff4fc3d0),
    ACCSOFT (0xff1f4047), SIG (0xffff7a59), KEYOFF (0xff33424f), WHITEKEY (0xffdfe6ea);

const char* SHARP[12] = { "C", "C\xE2\x99\xAF", "D", "D\xE2\x99\xAF", "E", "F", "F\xE2\x99\xAF", "G", "G\xE2\x99\xAF", "A", "A\xE2\x99\xAF", "B" };
const char* FLAT[12]  = { "C", "D\xE2\x99\xAD", "D", "E\xE2\x99\xAD", "E", "F", "G\xE2\x99\xAD", "G", "A\xE2\x99\xAD", "A", "B\xE2\x99\xAD", "B" };

juce::Font ui (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Segoe UI", size, bold ? juce::Font::bold : juce::Font::plain));
}
juce::Font serif (float size)
{
    return juce::Font (juce::FontOptions ("Georgia", size, juce::Font::bold));
}
} // namespace

juce::String KeyscoutEditor::noteName (int pc) const
{
    return juce::String::fromUTF8 ((useFlats ? FLAT : SHARP)[((pc % 12) + 12) % 12]);
}
juce::String KeyscoutEditor::keyName (int k) const
{
    return noteName (k / 2) + ((k & 1) ? " minor" : " major");
}

KeyscoutEditor::KeyscoutEditor (KeyscoutProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    for (auto* s : { &tau, &a4 })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
        s->setColour (juce::Slider::trackColourId, ACC);
        s->setColour (juce::Slider::backgroundColourId, KEYOFF);
        s->setColour (juce::Slider::thumbColourId, INK);
        s->setColour (juce::Slider::textBoxTextColourId, INK);
        s->setColour (juce::Slider::textBoxOutlineColourId, LINE);
        addAndMakeVisible (*s);
    }
    tauA = std::make_unique<SA> (proc.apvts, "tau", tau);
    a4A = std::make_unique<SA> (proc.apvts, "a4", a4);
    tau.setTextValueSuffix (" s");
    a4.setTextValueSuffix (" Hz");

    for (auto* b : { &flats, &hold, &midiOut })
    {
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonColourId, BG);
        b->setColour (juce::TextButton::buttonOnColourId, ACC);
        b->setColour (juce::TextButton::textColourOffId, INK);
        b->setColour (juce::TextButton::textColourOnId, BG);
        addAndMakeVisible (*b);
    }
    relearn.setColour (juce::TextButton::buttonColourId, ACC);
    relearn.setColour (juce::TextButton::textColourOffId, BG);
    relearn.onClick = [this] { proc.requestRelearn(); };
    addAndMakeVisible (relearn);
    flatsA = std::make_unique<BA> (proc.apvts, "flats", flats);
    holdA = std::make_unique<BA> (proc.apvts, "hold", hold);
    midiA = std::make_unique<BA> (proc.apvts, "midi", midiOut);

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setResizeLimits (585, 450, 1560, 1200);
    setSize (780, 600);
    t0 = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

KeyscoutEditor::~KeyscoutEditor() { stopTimer(); }

void KeyscoutEditor::resized()
{
    const float s = (float) getWidth() / W;
    auto r = [s] (float x, float y, float w, float h) { return juce::Rectangle<int> ((int) (x * s), (int) (y * s), (int) (w * s), (int) (h * s)); };
    tau.setBounds (r (452, 402, 304, 24));
    a4.setBounds (r (452, 446, 304, 24));
    flats.setBounds (r (452, 484, 96, 30));
    hold.setBounds (r (558, 484, 96, 30));
    midiOut.setBounds (r (664, 484, 92, 30));
    relearn.setBounds (r (452, 526, 304, 32));
}

void KeyscoutEditor::timerCallback()
{
    auto& d = proc.detector;
    for (size_t i = 0; i < 12; ++i) chroma[i] = d.chroma[i].load();
    for (size_t i = 0; i < 4; ++i) { candI[i] = d.candI[i].load(); candP[i] = d.candP[i].load(); }
    key = d.keyOut.load(); conf = d.conf.load(); level = d.level.load(); learn = d.learn.load();
    useFlats = proc.apvts.getRawParameterValue ("flats")->load() > 0.5f;
    held = proc.apvts.getRawParameterValue ("hold")->load() > 0.5f;

    const int ep = proc.epoch.load();
    if (ep != seenEpoch) { seenEpoch = ep; log.clear(); seenKey = -1; t0 = juce::Time::getMillisecondCounterHiRes(); }
    if (key != seenKey && key >= 0)
    {
        log.insert (log.begin(), { key, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0 });
        if (log.size() > 5) log.pop_back();
    }
    seenKey = key;
    repaint();
}

void KeyscoutEditor::paint (juce::Graphics& g)
{
    using J = juce::Justification;
    const float s = (float) getWidth() / W;
    g.fillAll (BG);
    g.addTransform (juce::AffineTransform::scale (s));

    auto text = [&] (const juce::String& t, float x, float y, float w, float h, juce::Font f, juce::Colour c, int just = J::left)
    {
        g.setFont (f); g.setColour (c);
        g.drawText (t, juce::Rectangle<float> (x, y, w, h), juce::Justification (just), false);
    };

    // header and dividers
    g.setColour (LINE);
    g.drawLine (0, 48, W, 48);
    g.drawLine (432, 48, 432, H);
    text ("Keyscout", 24, 8, 200, 32, serif (24), INK);
    const bool learning = learn < 1.f;
    juce::String status = held ? "Held" : (learn <= 0.f ? "Waiting for sound" : learning ? "Learning " + juce::String ((int) (learn * 100)) + "%" : "Listening");
    g.setColour (learn > 0.f ? SIG : MUTE);
    g.fillEllipse (W - 24 - 170 - 18, 19, 10, 10);
    text (status, W - 24 - 170, 12, 170, 24, ui (14), MUTE, J::right);

    // big readout
    const juce::String rootStr = key >= 0 ? noteName (key / 2) : juce::String::fromUTF8 ("\xE2\x80\x93");
    const auto bigFont = serif (118);
    juce::GlyphArrangement ga; ga.addLineOfText (bigFont, rootStr, 0, 0);
    const float bigW = ga.getBoundingBox (0, -1, true).getWidth();
    text (rootStr, 20, 54, 300, 130, bigFont, INK);
    if (key >= 0) text ((key & 1) ? "minor" : "major", 20 + bigW + 14, 118, 200, 50, serif (38), ACC);

    // confidence
    text ("Confidence", 24, 196, 90, 20, ui (14), MUTE);
    g.setColour (KEYOFF); g.fillRoundedRectangle (116, 202, 250, 8, 4);
    g.setColour (ACC); g.fillRoundedRectangle (116, 202, 250 * (key >= 0 ? conf : 0.f), 8, 4);
    text (key >= 0 ? juce::String ((int) std::round (conf * 100)) + "%" : "-", 372, 196, 44, 20, ui (14, true), INK, J::right);

    if (key >= 0)
    {
        const int* st = ks::scaleSteps ((key & 1) != 0);
        juce::String notes;
        for (int i = 0; i < 7; ++i) notes << noteName (key / 2 + st[i]) << "  ";
        text ("Notes", 24, 226, 70, 20, ui (14), MUTE);
        text (notes.trim(), 116, 226, 300, 20, ui (14, true), INK);
        const int rel = (key & 1) ? (key / 2 + 3) % 12 : (key / 2 + 9) % 12;
        text ("Relative", 24, 250, 70, 20, ui (14), MUTE);
        text (noteName (rel) + ((key & 1) ? " major" : " minor"), 116, 250, 300, 20, ui (14, true), INK);
    }
    else text ("Play audio through this track to detect its key.", 24, 226, 390, 40, ui (14), MUTE);

    // chroma bars
    text ("Notes heard", 24, 284, 200, 20, ui (14, true), INK);
    std::array<bool, 12> inKey {}; if (key >= 0) { const int* st = ks::scaleSteps ((key & 1) != 0); for (int i = 0; i < 7; ++i) inKey[(size_t) ((key / 2 + st[i]) % 12)] = true; }
    const float bw = 396.f / 12.f;
    for (int i = 0; i < 12; ++i)
    {
        const float bh = juce::jmax (2.f, 70.f * chroma[(size_t) i]);
        const bool isRoot = key >= 0 && key / 2 == i;
        g.setColour (isRoot ? SIG : inKey[(size_t) i] ? ACC : KEYOFF);
        g.fillRoundedRectangle (24 + i * bw + 3, 380 - bh, bw - 6, bh, 2.f);
        text (noteName (i), 24 + i * bw, 382, bw, 16, ui (12, isRoot), isRoot ? INK : MUTE, J::centred);
    }

    // keyboard (two octaves)
    const float kx = 24, ky = 410, kw = 396.f / 14.f, kh = 70;
    const int white[7] = { 0, 2, 4, 5, 7, 9, 11 };
    for (int o = 0; o < 2; ++o)
        for (int i = 0; i < 7; ++i)
        {
            const int pc = white[i];
            g.setColour (key >= 0 && key / 2 == pc ? ACC : inKey[(size_t) pc] ? juce::Colour (0xff9fd8de) : WHITEKEY);
            g.fillRoundedRectangle (kx + (o * 7 + i) * kw + 1, ky, kw - 2, kh, 3.f);
        }
    const int blackPc[5] = { 1, 3, 6, 8, 10 }, blackPos[5] = { 1, 2, 4, 5, 6 };
    for (int o = 0; o < 2; ++o)
        for (int i = 0; i < 5; ++i)
        {
            const int pc = blackPc[i];
            g.setColour (key >= 0 && key / 2 == pc ? SIG : inKey[(size_t) pc] ? ACC : juce::Colour (0xff0f161c));
            g.fillRoundedRectangle (kx + (o * 7 + blackPos[i]) * kw - kw * 0.3f, ky, kw * 0.6f, kh * 0.6f, 2.f);
        }

    // key change log
    text ("Key changes", 24, 496, 200, 20, ui (14, true), INK);
    if (log.empty()) text ("Changes are listed here as they are detected.", 24, 518, 390, 20, ui (13), MUTE);
    for (size_t i = 0; i < log.size() && i < 3; ++i)
    {
        const int sec = (int) log[i].t;
        text (keyName (log[i].key), 24, 518 + (float) i * 22, 220, 20, ui (14, i == 0), i == 0 ? INK : MUTE);
        text (juce::String (sec / 60) + ":" + juce::String (sec % 60).paddedLeft ('0', 2), 330, 518 + (float) i * 22, 90, 20, ui (13), MUTE, J::right);
    }

    // circle of fifths
    const float cx = 596, cy = 176;
    int selM = -1;
    if (key >= 0) selM = (((key & 1) ? (key / 2 + 3) % 12 : key / 2) * 7) % 12;
    auto ring = [&] (float rOut, float rIn, bool minorRing)
    {
        for (int i = 0; i < 12; ++i)
        {
            const float a0 = ((float) i - 0.5f) * juce::MathConstants<float>::pi / 6.f + 0.02f;
            const float a1 = ((float) i + 0.5f) * juce::MathConstants<float>::pi / 6.f - 0.02f;
            juce::Path p;
            p.addPieSegment (juce::Rectangle<float> (cx - rOut, cy - rOut, rOut * 2, rOut * 2), a0, a1, rIn / rOut);
            const int dist = key >= 0 ? juce::jmin ((i - selM + 12) % 12, (selM - i + 12) % 12) : 9;
            const bool isSel = key >= 0 && i == selM && ((key & 1) != 0) == minorRing;
            const bool isRel = key >= 0 && i == selM && !isSel;
            g.setColour (isSel ? ACC : isRel ? ACC.withAlpha (0.45f) : dist == 1 ? ACCSOFT : KEYOFF);
            g.fillPath (p);
            const int root = (i * 7) % 12, pc = minorRing ? (root + 9) % 12 : root;
            const float rm = (rOut + rIn) * 0.5f, ang = (float) i * juce::MathConstants<float>::pi / 6.f;
            text (noteName (pc) + (minorRing ? "m" : ""), cx + std::sin (ang) * rm - 22, cy - std::cos (ang) * rm - 10, 44, 20,
                  ui (minorRing ? 12.f : 15.f, isSel), isSel ? BG : INK, J::centred);
        }
    };
    ring (122, 82, false);
    ring (78, 46, true);

    // candidates
    text ("Other candidates", 452, 312, 300, 20, ui (14, true), INK);
    for (int i = 0; i < 4; ++i)
    {
        const float y = 336.f + (float) i * 15.f;
        if (candI[(size_t) i] < 0) continue;
        text (keyName (candI[(size_t) i]), 452, y, 110, 16, ui (12), i == 0 ? INK : MUTE);
        g.setColour (KEYOFF); g.fillRoundedRectangle (566, y + 5, 140, 5, 2.5f);
        g.setColour (ACC); g.fillRoundedRectangle (566, y + 5, 140 * candP[(size_t) i], 5, 2.5f);
        text (juce::String ((int) std::round (candP[(size_t) i] * 100)) + "%", 712, y, 44, 16, ui (12), MUTE, J::right);
    }

    // settings labels and level meter
    text ("Response time", 452, 382, 200, 18, ui (13), MUTE);
    text ("Reference pitch (A4)", 452, 426, 200, 18, ui (13), MUTE);
    text ("Input", 452, 568, 40, 16, ui (12), MUTE);
    g.setColour (KEYOFF); g.fillRoundedRectangle (494, 573, 262, 6, 3.f);
    g.setColour (SIG); g.fillRoundedRectangle (494, 573, 262 * level, 6, 3.f);
}
