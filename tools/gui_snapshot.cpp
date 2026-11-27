// Renders the plugin editor to a PNG without a host: gui_snapshot out.png
#include "PluginProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "gui.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    return juce::PNGImageFormat().writeImageToStream (img, os) ? 0 : 1;
}
