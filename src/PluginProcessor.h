#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "WsgEngine.h"

class WsgProcessor : public juce::AudioProcessor
{
public:
    WsgProcessor();
    ~WsgProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return juce::String::fromUTF8 ("D\xc3\xa9" "faut"); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getState() { return state; }

    // Clavier : 0 = libre (comme l'appareil), 1 = les notes allument, 2 = elles allument et donnent la hauteur
    enum KeyboardMode { free = 0, gate = 1, pitch = 2 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void readControls();
    void updateKeyboard();
    void handleMidi (const juce::MidiMessage&);

    juce::AudioProcessorValueTreeState state;
    wsg::Engine engine;

    struct VoiceParams { std::atomic<float> *wackyFreq, *zanyFreq, *zaniness, *weirdFreq, *wackiness, *wackyToo, *unusual; };
    VoiceParams voiceParams[2] {};
    std::atomic<float> *coarse = nullptr, *fine = nullptr, *reson = nullptr, *power = nullptr, *keyboard = nullptr, *volume = nullptr;

    // Notes tenues, de la plus ancienne à la plus récente (la dernière l'emporte)
    std::array<int, 128> held {};
    int numHeld = 0;
    int lastNote = 60;
    double bend = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WsgProcessor)
};
