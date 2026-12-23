#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Interface dessinée d'après la façade du WSG : mêmes boutons gradués de 0 à 11, mêmes interrupteurs,
// mêmes emplacements. Seul le bandeau du bas est propre au plugin (clavier et volume).
// Dessin à une taille de référence, puis mis à l'échelle quand on redimensionne la fenêtre.
class WsgEditor : public juce::AudioProcessorEditor
{
public:
    explicit WsgEditor (WsgProcessor&);
    ~WsgEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseW = 742, baseH = 612;

private:
    std::unique_ptr<juce::Component> facade;
    juce::TooltipWindow tooltips { this, 700 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WsgEditor)
};
