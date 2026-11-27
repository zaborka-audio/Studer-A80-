#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

TapeA80Processor::TapeA80Processor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

APVTS::ParameterLayout TapeA80Processor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using R = juce::NormalisableRange<float>;
    APVTS::ParameterLayout l;

    juce::StringArray tapes, cals;
    for (auto& t : a80::kTapes) tapes.add (t.name);
    for (auto f : a80::kCalFlux) cals.add (juce::String ((int) f) + " nWb/m");

    l.add (std::make_unique<F> (juce::ParameterID { "input", 1 }, "Input", R (-18.0f, 18.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<F> (juce::ParameterID { "output", 1 }, "Output", R (-18.0f, 18.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<C> (juce::ParameterID { "speed", 1 }, "Speed", juce::StringArray { "7.5 ips", "15 ips", "30 ips" }, 1));
    l.add (std::make_unique<C> (juce::ParameterID { "eq", 1 }, "EQ", juce::StringArray { "CCIR", "NAB" }, 0));
    l.add (std::make_unique<C> (juce::ParameterID { "tape", 1 }, "Tape", tapes, 0));
    l.add (std::make_unique<C> (juce::ParameterID { "cal", 1 }, "Calibration", cals, 2));
    l.add (std::make_unique<F> (juce::ParameterID { "bias", 1 }, "Bias", R (0.0f, 100.0f, 0.1f), 75.0f, juce::AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<F> (juce::ParameterID { "wow", 1 }, "Wow", R (0.0f, 300.0f, 1.0f), 100.0f, juce::AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<F> (juce::ParameterID { "flutter", 1 }, "Flutter", R (0.0f, 300.0f, 1.0f), 100.0f, juce::AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<F> (juce::ParameterID { "hiss", 1 }, "Hiss", R (a80::kOffDb, -30.0f, 0.5f), -62.0f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<F> (juce::ParameterID { "crosstalk", 1 }, "Crosstalk", R (a80::kOffDb, -30.0f, 0.5f), -55.0f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<C> (juce::ParameterID { "os", 1 }, "Oversampling", juce::StringArray { "2x", "4x", "8x" }, 1));
    return l;
}

a80::Settings TapeA80Processor::readSettings() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    a80::Settings s;
    s.inputDb = v ("input");
    s.outputDb = v ("output");
    s.speed = (int) v ("speed");
    s.eq = (int) v ("eq");
    s.tape = (int) v ("tape");
    s.cal = (int) v ("cal");
    s.bias = v ("bias") / 100.0f;
    s.wow = v ("wow") / 100.0f;
    s.flutter = v ("flutter") / 100.0f;
    s.hissDb = v ("hiss");
    s.crosstalkDb = v ("crosstalk");
    s.oversampling = (int) v ("os");
    return s;
}

void TapeA80Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, samplesPerBlock, getTotalNumInputChannels());
    setLatencySamples (engine.getLatencySamples());
}

bool TapeA80Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && out == layouts.getMainInputChannelSet();
}

void TapeA80Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    engine.setSettings (readSettings());
    if (const int lat = engine.getLatencySamples(); lat != getLatencySamples())
        setLatencySamples (lat);
    engine.process (buffer);
}

void TapeA80Processor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void TapeA80Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* TapeA80Processor::createEditor() { return new TapeA80Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TapeA80Processor(); }
