#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

juce::String hertz (double f)
{
    if (f >= 1000.0) return juce::String (f / 1000.0, 1).replaceCharacter ('.', ',') + " kHz";
    if (f >= 10.0) return juce::String (juce::roundToInt (f)) + " Hz";
    return juce::String (f, 1).replaceCharacter ('.', ',') + " Hz";
}

// Bouton gradué de 0 à 11, comme la façade ; affiche aussi la fréquence quand elle est connue
std::unique_ptr<juce::AudioParameterFloat> knob (const juce::String& id, const juce::String& name, float init,
                                                std::function<double (double)> frequency = nullptr)
{
    auto attrs = juce::AudioParameterFloatAttributes()
                     .withStringFromValueFunction ([frequency] (float v, int)
                     {
                         auto t = juce::String (v, 2).replaceCharacter ('.', ',');
                         return frequency ? t + "  (" + hertz (frequency (v / 11.0)) + ")" : t;
                     })
                     .withValueFromStringFunction ([] (const juce::String& t)
                     {
                         return t.upToFirstOccurrenceOf ("(", false, false).replaceCharacter (',', '.').getFloatValue();
                     });
    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                                                        juce::NormalisableRange<float> (0.0f, 11.0f), init, attrs);
}

std::unique_ptr<juce::AudioParameterBool> toggle (const juce::String& id, const juce::String& name, bool init)
{
    return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, init);
}
} // namespace

WsgProcessor::WsgProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Sortie", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "WSG", createLayout())
{
    for (int i = 0; i < 2; ++i)
    {
        const juce::String v = i == 0 ? "a_" : "b_";
        auto get = [&] (const char* id) { return state.getRawParameterValue (v + id); };
        voiceParams[i] = { get ("wacky"), get ("zany"), get ("zaniness"), get ("weird"), get ("wackiness"), get ("wackytoo"), get ("unusual") };
    }
    coarse   = state.getRawParameterValue ("coarse");
    fine     = state.getRawParameterValue ("fine");
    reson    = state.getRawParameterValue ("reson");
    power    = state.getRawParameterValue ("twilight");
    keyboard = state.getRawParameterValue ("clavier");
    volume   = state.getRawParameterValue ("volume");
    setLatencySamples (wsg::Engine::halfTaps);
}

juce::AudioProcessorValueTreeState::ParameterLayout WsgProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const auto fast  = [] (double x) { return wsg::schmittFrequency (x, wsg::kCfast); };
    const auto slow  = [] (double x) { return wsg::schmittFrequency (x, wsg::kCslow); };
    const auto weird = [] (double x) { return wsg::schmittFrequency (x, wsg::kCfast, wsg::kRseries + wsg::kRoutput); };

    struct Defaults { float wacky, zany, zaniness, weird; bool wackiness, wackyToo, unusual; };
    const Defaults defaults[2] { { 5.0f, 3.0f, 4.5f, 8.5f, false, false, true },
                                 { 2.0f, 8.0f, 3.5f, 6.0f, true, false, false } };
    for (int i = 0; i < 2; ++i)
    {
        const juce::String id = i == 0 ? "a_" : "b_";
        const juce::String name = i == 0 ? "Voix A - " : "Voix B - ";
        const auto& d = defaults[i];
        layout.add (knob (id + "wacky", name + "Wacky Freq", d.wacky, fast),
                    knob (id + "zany", name + "Zany Freq", d.zany, slow),
                    knob (id + "zaniness", name + "Zaniness", d.zaniness),
                    knob (id + "weird", name + "Weird Freq", d.weird, weird),
                    toggle (id + "wackiness", name + "Wackiness", d.wackiness),
                    toggle (id + "wackytoo", name + "Wacky Too", d.wackyToo),
                    toggle (id + "unusual", name + "Unusual", d.unusual));
    }

    layout.add (knob ("coarse", "Filtre Oddness - Coarse", 9.0f, [] (double x) { return wsg::filterFrequency (x, 0.5); }),
                knob ("fine", "Filtre Oddness - Fine", 5.5f),
                knob ("reson", "Filtre Oddness - Reson.", 7.0f),
                toggle ("twilight", "Twighlight Zone (marche)", true));

    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "clavier", 1 }, "Clavier",
                    juce::StringArray { "Libre (sans clavier)", "Les notes allument", utf8 ("Notes + hauteur (do3 = r\xc3\xa9glage)") }, 0));

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "volume", 1 }, "Volume",
                    juce::NormalisableRange<float> (-40.0f, 12.0f, 0.1f), 0.0f,
                    juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return layout;
}

bool WsgProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void WsgProcessor::prepareToPlay (double sampleRate, int)
{
    numHeld = 0;
    bend = 0.0;
    readControls();
    updateKeyboard();
    engine.prepare (sampleRate);
}

void WsgProcessor::readControls()
{
    wsg::Controls c;
    for (int i = 0; i < 2; ++i)
    {
        const auto& p = voiceParams[i];
        auto& v = c.voice[i];
        v.wackyFreq = p.wackyFreq->load() / 11.0;
        v.zanyFreq  = p.zanyFreq->load() / 11.0;
        v.zaniness  = p.zaniness->load() / 11.0;
        v.weirdFreq = p.weirdFreq->load() / 11.0;
        v.wackiness = p.wackiness->load() > 0.5f;
        v.wackyToo  = p.wackyToo->load() > 0.5f;
        v.unusual   = p.unusual->load() > 0.5f;
    }
    c.coarse = coarse->load() / 11.0;
    c.fine   = fine->load() / 11.0;
    c.reson  = reson->load() / 11.0;
    c.gain   = juce::Decibels::decibelsToGain ((double) volume->load());
    engine.setControls (c);
}

void WsgProcessor::updateKeyboard()
{
    const int mode = juce::roundToInt (keyboard->load());
    const bool on = power->load() > 0.5f;
    engine.setPower (on && (mode == free || numHeld > 0));
    engine.setPitchRatio (mode == pitch ? std::exp2 ((lastNote - 60 + bend) / 12.0) : 1.0);
}

void WsgProcessor::handleMidi (const juce::MidiMessage& m)
{
    auto release = [this] (int note)
    {
        auto* end = std::remove (held.begin(), held.begin() + numHeld, note);
        numHeld = (int) (end - held.begin());
    };

    if (m.isNoteOn())
    {
        release (m.getNoteNumber());
        held[(size_t) numHeld++] = m.getNoteNumber();
    }
    else if (m.isNoteOff())                           release (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff())  numHeld = 0;
    else if (m.isPitchWheel())                        bend = 2.0 * (m.getPitchWheelValue() - 8192) / 8192.0;
    else return;

    if (numHeld > 0) lastNote = held[(size_t) numHeld - 1];
    updateKeyboard();
}

void WsgProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    readControls();
    updateKeyboard();

    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() == 0) return;
    float* out = buffer.getWritePointer (0);

    // Rendu découpé aux instants exacts des événements MIDI
    int pos = 0;
    for (const auto meta : midi)
    {
        const int when = juce::jlimit (0, numSamples, meta.samplePosition);
        if (when > pos) { engine.render (out + pos, when - pos); pos = when; }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples) engine.render (out + pos, numSamples - pos);

    // L'appareil est mono : même signal des deux côtés
    for (int ch = 1; ch < buffer.getNumChannels(); ++ch) buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
}

juce::AudioProcessorEditor* WsgProcessor::createEditor()
{
    return new WsgEditor (*this);
}

void WsgProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void WsgProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WsgProcessor();
}
