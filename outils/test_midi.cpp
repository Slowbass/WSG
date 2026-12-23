// Vérifie que chaque CC agit sur la bonne commande, sur le son puis sur le paramètre affiché.
#include "../src/PluginProcessor.h"
#include <cstdio>

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    WsgProcessor p;
    p.setPlayConfigDetails (0, 2, 48000, 512);
    p.prepareToPlay (48000, 512);
    int errors = 0;
    auto send = [&] (int cc, int value)
    {
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (3, cc, value), 100);
        p.processBlock (audio, midi);
    };

    // Le son réagit avant même que le minuteur n'ait mis l'interface à jour : extinction par le CC 30
    send (30, 0);
    double tail = 0;
    for (int i = 0; i < 300; ++i)
    {
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer none;
        p.processBlock (audio, none);
        tail = audio.getMagnitude (0, 512);
    }
    if (tail > 1.0e-4) { ++errors; std::puts ("CC 30 : le son ne s'eteint pas"); }

    juce::MessageManager::getInstance()->runDispatchLoopUntil (80);
    int tested = 0;
    for (auto* base : p.getParameters())
    {
        auto* param = dynamic_cast<juce::RangedAudioParameter*> (base);
        const int cc = WsgProcessor::controllerFor (param->paramID);
        for (int value : { 0, 127 })
        {
            std::vector<float> before;
            for (auto* q : p.getParameters()) before.push_back (q->getValue());
            send (cc, value);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (80);
            for (int i = 0; i < p.getParameters().size(); ++i)
            {
                auto* q = p.getParameters()[i];
                const float expected = q == base ? (float) value / 127.0f : before[(size_t) i];
                if (std::abs (q->getValue() - expected) > 1.0e-4f) { ++errors; std::printf ("CC %d : erreur sur %s\n", cc, q->getName (60).toRawUTF8()); }
            }
        }
        ++tested;
    }
    std::printf ("%d commandes testees, %d erreurs\n", tested, errors);
    return errors == 0 ? 0 : 1;
}
