#pragma once
#include "PluginProcessor.h"

class A80LookAndFeel : public juce::LookAndFeel_V4
{
public:
    A80LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class TapeA80Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TapeA80Editor (TapeA80Processor&);
    ~TapeA80Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };

    void timerCallback() override;
    void addKnob (Knob&, const char* id, const char* text);
    void addChoice (Choice&, const char* id, const char* text);
    void drawReel (juce::Graphics&, juce::Point<float> centre, float radius, float angle, float pack) const;
    void drawMeter (juce::Graphics&, juce::Rectangle<float>, float vuDb, const char* name) const;

    TapeA80Processor& proc;
    A80LookAndFeel lnf;
    std::array<Knob, 7> knobs;
    std::array<Choice, 5> choices;
    float reelAngle = 0.0f;
    std::array<float, 2> needle { -40.0f, -40.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapeA80Editor)
};
