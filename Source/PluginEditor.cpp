#include "PluginEditor.h"

namespace
{
const juce::Colour kPanel { 0xff2b2d30 }, kPanelDark { 0xff1c1d1f }, kMetal { 0xffb9bcc0 },
    kMetalDark { 0xff7d8186 }, kText { 0xffd9d6cc }, kAccent { 0xffc8442b }, kFace { 0xffefe6c8 };
constexpr int kW = 880, kH = 540;
}

A80LookAndFeel::A80LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, kText);
    setColour (juce::ComboBox::backgroundColourId, kPanelDark);
    setColour (juce::ComboBox::outlineColourId, kMetalDark.withAlpha (0.5f));
    setColour (juce::ComboBox::textColourId, kText);
    setColour (juce::ComboBox::arrowColourId, kMetal);
    setColour (juce::PopupMenu::backgroundColourId, kPanelDark);
    setColour (juce::PopupMenu::textColourId, kText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccent);
}

void A80LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, juce::Slider&)
{
    auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (kPanelDark);
    g.strokePath (track, juce::PathStrokeType (3.0f));
    juce::Path value;
    value.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, angle, true);
    g.setColour (kAccent);
    g.strokePath (value, juce::PathStrokeType (3.0f));

    const float kr = r - 7.0f;
    g.setGradientFill (juce::ColourGradient (kMetal, c.x, c.y - kr, kMetalDark.darker (0.5f), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (kPanelDark);
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.2f);
    g.drawLine ({ c.getPointOnCircumference (kr * 0.35f, angle), c.getPointOnCircumference (kr * 0.92f, angle) }, 2.6f);
}

TapeA80Editor::TapeA80Editor (TapeA80Processor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);

    static constexpr const char* knobIds[7][2] = { { "input", "INPUT" }, { "bias", "BIAS" }, { "wow", "WOW" },
        { "flutter", "FLUTTER" }, { "hiss", "HISS" }, { "crosstalk", "CROSSTALK" }, { "output", "OUTPUT" } };
    for (size_t i = 0; i < knobs.size(); ++i) addKnob (knobs[i], knobIds[i][0], knobIds[i][1]);

    static constexpr const char* choiceIds[5][2] = { { "speed", "SPEED" }, { "eq", "EQ" }, { "tape", "TAPE" },
        { "cal", "CALIBRATION" }, { "os", "OVERSAMPLING" } };
    for (size_t i = 0; i < choices.size(); ++i) addChoice (choices[i], choiceIds[i][0], choiceIds[i][1]);

    setSize (kW, kH);
    startTimerHz (30);
}

TapeA80Editor::~TapeA80Editor() { setLookAndFeel (nullptr); }

void TapeA80Editor::addKnob (Knob& k, const char* id, const char* text)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
    addAndMakeVisible (k.slider);
    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    addAndMakeVisible (k.label);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
}

void TapeA80Editor::addChoice (Choice& c, const char* id, const char* text)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (param->choices, 1);
    addAndMakeVisible (c.box);
    c.label.setText (text, juce::dontSendNotification);
    c.label.setJustificationType (juce::Justification::centredLeft);
    c.label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    addAndMakeVisible (c.label);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
}

void TapeA80Editor::resized()
{
    auto row = juce::Rectangle<int> (24, 318, kW - 48, 52);
    const int cw = row.getWidth() / (int) choices.size();
    for (auto& c : choices)
    {
        auto cell = row.removeFromLeft (cw).reduced (6, 0);
        c.label.setBounds (cell.removeFromTop (18));
        c.box.setBounds (cell.removeFromTop (28));
    }

    auto kr = juce::Rectangle<int> (24, 388, kW - 48, 136);
    const int kw = kr.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto cell = kr.removeFromLeft (kw);
        k.label.setBounds (cell.removeFromTop (18));
        k.slider.setBounds (cell.reduced (10, 0));
    }
}

void TapeA80Editor::timerCallback()
{
    const int sp = (int) proc.apvts.getRawParameterValue ("speed")->load();
    reelAngle += (float) (a80::kSpeedIps[(size_t) juce::jlimit (0, 2, sp)] * 0.012);
    if (reelAngle > juce::MathConstants<float>::twoPi) reelAngle -= juce::MathConstants<float>::twoPi;

    for (size_t i = 0; i < 2; ++i)
    {
        const float target = juce::jlimit (-40.0f, 6.0f, proc.engine.vuDb[i].load());
        needle[i] += (target - needle[i]) * 0.35f;
    }
    repaint (0, 0, kW, 310);
}

void TapeA80Editor::drawReel (juce::Graphics& g, juce::Point<float> c, float r, float angle, float pack) const
{
    g.setColour (juce::Colour (0xff3a2a22)); // tape pack
    const float pr = r * pack;
    g.fillEllipse (c.x - pr, c.y - pr, pr * 2.0f, pr * 2.0f);

    juce::Path flange;
    flange.addEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    flange.setUsingNonZeroWinding (false);
    for (int i = 0; i < 3; ++i)
    {
        const float a = angle + (float) i * juce::MathConstants<float>::twoPi / 3.0f;
        juce::Path win;
        win.addPieSegment (c.x - r * 0.84f, c.y - r * 0.84f, r * 1.68f, r * 1.68f, a - 0.72f, a + 0.72f, 0.42f);
        flange.addPath (win);
    }
    g.setGradientFill (juce::ColourGradient (kMetal.withAlpha (0.92f), c.x - r, c.y - r,
                                             kMetalDark.withAlpha (0.92f), c.x + r, c.y + r, false));
    g.fillPath (flange);
    g.setColour (kPanelDark);
    g.strokePath (flange, juce::PathStrokeType (1.0f));

    const float hr = r * 0.2f;
    g.setColour (kPanelDark);
    g.fillEllipse (c.x - hr, c.y - hr, hr * 2.0f, hr * 2.0f);
    g.setColour (kMetal);
    for (int i = 0; i < 3; ++i)
        g.drawLine ({ c, c.getPointOnCircumference (hr * 0.8f, angle + (float) i * juce::MathConstants<float>::twoPi / 3.0f) }, 2.0f);
}

void TapeA80Editor::drawMeter (juce::Graphics& g, juce::Rectangle<float> b, float vu, const char* name) const
{
    g.setColour (kPanelDark);
    g.fillRoundedRectangle (b.expanded (4.0f), 5.0f);
    g.setColour (kFace);
    g.fillRoundedRectangle (b, 3.0f);

    const juce::Point<float> pivot (b.getCentreX(), b.getBottom() + b.getHeight() * 0.25f);
    const float len = b.getHeight() * 1.05f, sweep = 0.78f;
    auto angleFor = [sweep] (float db)
    {
        const float lin = std::pow (10.0f, db / 20.0f) / std::pow (10.0f, 3.0f / 20.0f);
        return -sweep + 2.0f * sweep * juce::jlimit (0.0f, 1.0f, lin);
    };

    g.setFont (juce::FontOptions (9.5f));
    for (int db : { -20, -10, -7, -5, -3, -1, 0, 1, 2, 3 })
    {
        const float a = angleFor ((float) db);
        g.setColour (db > 0 ? kAccent : juce::Colours::black);
        g.drawLine ({ pivot.getPointOnCircumference (len * 0.86f, a), pivot.getPointOnCircumference (len * 0.93f, a) }, 1.2f);
        const auto tp = pivot.getPointOnCircumference (len * 0.78f, a);
        g.drawText (juce::String (std::abs (db)), juce::Rectangle<float> (18.0f, 10.0f).withCentre (tp), juce::Justification::centred);
    }
    juce::Path red;
    red.addCentredArc (pivot.x, pivot.y, len * 0.93f, len * 0.93f, 0.0f, angleFor (0.0f), angleFor (3.0f), true);
    g.setColour (kAccent);
    g.strokePath (red, juce::PathStrokeType (2.5f));

    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("VU", b.withTrimmedTop (b.getHeight() * 0.55f), juce::Justification::centred);
    g.setFont (juce::FontOptions (9.5f));
    g.drawText (name, b.reduced (6.0f, 3.0f), juce::Justification::bottomRight);

    g.saveState();
    g.reduceClipRegion (b.toNearestInt());
    g.setColour (juce::Colour (0xff222222));
    g.drawLine ({ pivot, pivot.getPointOnCircumference (len * 0.95f, angleFor (vu)) }, 1.6f);
    g.restoreState();
}

void TapeA80Editor::paint (juce::Graphics& g)
{
    g.fillAll (kPanel);

    auto deck = juce::Rectangle<float> (12.0f, 44.0f, kW - 24.0f, 258.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4d51), 0.0f, deck.getY(), juce::Colour (0xff36383b), 0.0f, deck.getBottom(), false));
    g.fillRoundedRectangle (deck, 6.0f);
    g.setColour (kPanelDark);
    g.drawRoundedRectangle (deck, 6.0f, 1.5f);

    g.setColour (kText);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("TAPE A80", 24, 10, 300, 26, juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (kText.withAlpha (0.6f));
    g.drawText ("two-track master recorder model  v0.1", kW - 324, 10, 300, 26, juce::Justification::centredRight);

    // tape path
    const juce::Point<float> lc (150.0f, 168.0f), rc (kW - 150.0f, 168.0f);
    const float rr = 104.0f;
    g.setColour (juce::Colour (0xff3a2a22));
    juce::Path tape;
    tape.startNewSubPath (lc.x + rr * 0.3f, lc.y + rr * 0.68f);
    tape.lineTo (kW * 0.5f - 90.0f, 284.0f);
    tape.lineTo (kW * 0.5f + 90.0f, 284.0f);
    tape.lineTo (rc.x - rr * 0.3f, rc.y + rr * 0.68f);
    g.strokePath (tape, juce::PathStrokeType (2.2f));

    drawReel (g, lc, rr, reelAngle, 0.78f);
    drawReel (g, rc, rr, reelAngle * 1.3f, 0.6f);

    // head block
    auto hb = juce::Rectangle<float> (kW * 0.5f - 86.0f, 250.0f, 172.0f, 40.0f);
    g.setColour (kPanelDark);
    g.fillRoundedRectangle (hb, 4.0f);
    for (int i = 0; i < 3; ++i)
    {
        auto h = juce::Rectangle<float> (26.0f, 26.0f).withCentre ({ hb.getX() + 36.0f + (float) i * 50.0f, hb.getCentreY() + 4.0f });
        g.setColour (kMetal);
        g.fillRoundedRectangle (h, 3.0f);
        g.setColour (kPanelDark);
        g.drawLine (h.getCentreX(), h.getY() + 3.0f, h.getCentreX(), h.getBottom() - 3.0f, 1.0f);
    }

    drawMeter (g, { kW * 0.5f - 150.0f, 76.0f, 140.0f, 92.0f }, needle[0], "CH 1");
    drawMeter (g, { kW * 0.5f + 10.0f, 76.0f, 140.0f, 92.0f }, needle[1], "CH 2");
}
