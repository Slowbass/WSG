// Enregistre une image de l'interface sans ouvrir de séquenceur : capture sortie.png
#include "../src/PluginProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditor());
    const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f);
    juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "interface.png"));
    file.deleteFile();
    juce::FileOutputStream out (file);
    return juce::PNGImageFormat().writeImageToStream (image, out) ? 0 : 1;
}
