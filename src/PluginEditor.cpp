#include "PluginEditor.h"

namespace
{
const juce::Colour plate { 0xfff4f2ec };
const juce::Colour ink   { 0xff111111 };

constexpr float deg (float d) { return d * juce::MathConstants<float>::pi / 180.0f; }
juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

juce::Rectangle<float> disc (juce::Point<float> c, float r) { return juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c); }

//==============================================================================
class Knob : public juce::Slider
{
public:
    explicit Knob (float r) : radius (r)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setRotaryParameters (deg (210.0f), deg (510.0f), true);      // -150° à +150°
        setMouseDragSensitivity (320);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float angle = deg (-150.0f + 300.0f * (float) valueToProportionOfLength (getValue()));

        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillEllipse (disc (c.translated (1.5f, 2.5f), radius + 0.5f));
        g.setColour (juce::Colour (0xff161616));
        g.fillEllipse (disc (c, radius));
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        for (int i = 0; i < 40; ++i)
        {
            const float a = (float) i / 40.0f * juce::MathConstants<float>::twoPi;
            g.drawLine ({ c.getPointOnCircumference (radius * 0.80f, a), c.getPointOnCircumference (radius - 0.6f, a) }, 0.9f);
        }
        const float top = radius * 0.76f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff474747), c.x - top * 0.6f, c.y - top * 0.8f,
                                                 juce::Colour (0xff101010), c.x + top * 0.5f, c.y + top * 0.9f, true));
        g.fillEllipse (disc (c, top));

        juce::Path needle;
        needle.addRoundedRectangle (-1.4f, -radius * 0.97f, 2.8f, radius * 0.70f, 1.2f);
        g.setColour (juce::Colours::white);
        g.fillPath (needle, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }

private:
    float radius;
};

//==============================================================================
// Interrupteur à levier : vers le haut = On
class Lever : public juce::ToggleButton
{
public:
    Lever() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float dir = getToggleState() ? -1.0f : 1.0f;

        auto metal = [&] (float r) { return juce::ColourGradient (juce::Colour (0xfff2f2f2), c.x - r, c.y - r, juce::Colour (0xff8d9094), c.x + r, c.y + r, false); };
        g.setGradientFill (metal (22.0f));
        g.fillEllipse (disc (c, 22.0f));
        g.setColour (ink);
        g.drawEllipse (disc (c, 22.0f), 1.2f);

        juce::Path nut;
        nut.addPolygon (c, 6, 17.5f, 0.0f);
        g.setGradientFill (metal (14.0f));
        g.fillPath (nut);
        g.setColour (ink.withAlpha (over ? 1.0f : 0.8f));
        g.strokePath (nut, juce::PathStrokeType (1.2f));
        g.setColour (juce::Colour (0xff202020));
        g.fillEllipse (disc (c, 9.0f));

        juce::Path stem;
        stem.startNewSubPath (c.x - 3.0f, c.y);
        stem.lineTo (c.x + 3.0f, c.y);
        stem.lineTo (c.x + 5.0f, c.y + dir * 17.0f);
        stem.lineTo (c.x - 5.0f, c.y + dir * 17.0f);
        stem.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - 5.0f, c.y, juce::Colour (0xff85888c), c.x + 5.0f, c.y, false));
        g.fillPath (stem);
        g.setColour (ink);
        g.strokePath (stem, juce::PathStrokeType (0.8f));
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - 5.0f, c.y, juce::Colour (0xff85888c), c.x + 5.0f, c.y, false));
        g.fillEllipse (disc (c.translated (0.0f, dir * 17.0f), 5.6f));
        g.setColour (ink);
        g.drawEllipse (disc (c.translated (0.0f, dir * 17.0f), 5.6f), 1.0f);
    }
};

//==============================================================================
class Facade : public juce::Component
{
public:
    Facade (WsgProcessor& p, juce::Component& popupParentIn) : state (p.getState()), popupParent (popupParentIn)
    {
        const auto wacky    = utf8 ("Wacky : oscillateur rapide. Il ne s'entend que si Wackiness ou Wacky Too est sur On");
        const auto zany     = utf8 ("Zany : vitesse de l'oscillateur lent, celui qui fait bouger la hauteur");
        const auto zaniness = utf8 ("Zaniness : force de cette modulation");
        const auto weird    = utf8 ("Weird : hauteur de l'oscillateur principal de la voix");
        const auto wness    = utf8 ("Wackiness : l'oscillateur Wacky hache l'oscillateur Weird");
        const auto wtoo     = utf8 ("Wacky Too : on entend aussi directement l'oscillateur Wacky");
        const auto unusual  = utf8 ("Unusual : adoucit la modulation Zany (glissements au lieu de sauts)");

        const float xa[] { 121, 246, 371, 496 }, sa[] { 68, 151, 238 }, sb[] { 347, 429, 515 };
        for (int i = 0; i < 2; ++i)
        {
            const juce::String v = i == 0 ? "a_" : "b_";
            const float y = i == 0 ? 147.0f : 429.0f, dx = i == 0 ? 0.0f : 2.0f;
            const float* s = i == 0 ? sa : sb;
            addKnob (v + "wacky",    "Wacky Freq.", { xa[0] + dx, y }, big, wacky);
            addKnob (v + "zany",     "Zany Freq.",  { xa[1] + dx, y }, big, zany);
            addKnob (v + "zaniness", "Zaniness",    { xa[2] + dx, y }, big, zaniness);
            addKnob (v + "weird",    "Weird Freq.", { xa[3] + dx, y }, big, weird);
            addLever (v + "wackiness", "Wackiness", { s[0], 283 }, wness);
            addLever (v + "wackytoo",  "Wacky Too", { s[1], 283 }, wtoo);
            addLever (v + "unusual",   "Unusual",   { s[2], 283 }, unusual);
        }
        addKnob ("coarse", "Coarse", { 651, 134 }, small, utf8 ("Fr\xc3\xa9quence du filtre, r\xc3\xa9glage principal"));
        addKnob ("fine",   "Fine",   { 651, 236 }, small, utf8 ("Fr\xc3\xa9quence du filtre, r\xc3\xa9glage fin"));
        addKnob ("reson",  "Reson.", { 651, 343 }, small, utf8 ("R\xc3\xa9sonance du filtre"));
        addLever ("twilight", "Twighlight Zone", { 650, 458 }, utf8 ("Marche / arr\xc3\xaat. \xc3\x80 l'extinction, le son s'effondre comme quand la pile se vide"));
        addKnob ("volume", {}, { 684, 556 }, small, utf8 ("Volume de sortie (n'existe pas sur l'appareil). Double-clic : 0 dB"));

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("clavier")))
            keyboard.addItemList (choice->choices, 1);
        keyboard.setColour (juce::ComboBox::backgroundColourId, juce::Colours::white);
        keyboard.setColour (juce::ComboBox::textColourId, ink);
        keyboard.setColour (juce::ComboBox::outlineColourId, ink);
        keyboard.setColour (juce::ComboBox::arrowColourId, ink);
        keyboard.setTooltip (withController (utf8 ("Libre : le son est continu, comme sur l'appareil. Sinon, il ne sonne que tant qu'une note est tenue"), "clavier"));
        keyboard.setBounds (330, 556, 250, 26);
        keyboardAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, "clavier", keyboard);
        addAndMakeVisible (keyboard);

        setSize (WsgEditor::baseW, WsgEditor::baseH);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (plate);
        g.fillRoundedRectangle (13, 12, 716, 490, 9);
        g.fillRoundedRectangle (13, 511, 716, 90, 9);
        g.setColour (ink);
        g.drawRoundedRectangle (13, 12, 716, 490, 9, 3.0f);
        g.drawRoundedRectangle (13, 511, 716, 90, 9, 3.0f);

        // Cadres des deux voix (emboîtés) et du filtre
        juce::Path a, b;
        a.startNewSubPath (22, 58);  a.lineTo (569, 58);  a.lineTo (569, 212); a.lineTo (285, 212); a.lineTo (285, 330); a.lineTo (22, 330); a.closeSubPath();
        b.startNewSubPath (290, 217); b.lineTo (569, 217); b.lineTo (569, 490); b.lineTo (22, 490);  b.lineTo (22, 335);  b.lineTo (290, 335); b.closeSubPath();
        const juce::PathStrokeType line (2.6f);
        g.strokePath (a.createPathWithRoundedCorners (9.0f), line);
        g.strokePath (b.createPathWithRoundedCorners (9.0f), line);
        g.drawRoundedRectangle (576, 58, 144, 340, 9, 2.6f);

        text (g, "WSG", 28, 18, 100, 32, 27.0f, juce::Justification::centredLeft);
        text (g, "Weird Sound Generator", 104, 22, 260, 28, 17.0f, juce::Justification::centredLeft);
        text (g, utf8 ("simulation d'apr\xc3\xa8s le sch\xc3\xa9ma"), 460, 22, 256, 28, 13.0f, juce::Justification::centredRight);

        verticalText (g, "Voice A", { 40, 147 });
        verticalText (g, "Voice B", { 40, 412 });
        text (g, "Oddness Filter", 580, 62, 142, 16, 13.0f);

        for (const auto& k : dials) drawDial (g, k);
        for (const auto& s : levers)
        {
            text (g, s.title, s.centre.x - 60, s.centre.y - 59, 120, 16, 13.0f);
            text (g, "On",  s.centre.x - 20, s.centre.y - 38, 40, 14, 12.0f);
            text (g, "Off", s.centre.x - 20, s.centre.y + 24, 40, 14, 12.0f);
        }

        text (g, "WSG", 28, 528, 100, 32, 27.0f, juce::Justification::centredLeft);
        text (g, juce::String ("simulation v") + JucePlugin_VersionString, 28, 562, 200, 18, 12.0f, juce::Justification::centredLeft);
        text (g, "Clavier", 330, 532, 250, 18, 13.0f, juce::Justification::centredLeft);
        text (g, "Volume", 588, 546, 62, 20, 13.0f, juce::Justification::centredRight);
    }

private:
    static constexpr float big = 21.0f, small = 15.5f;

    struct Dial  { juce::String title; juce::Point<float> centre; float radius; };
    struct Label { juce::String title; juce::Point<float> centre; };

    static juce::String withController (const juce::String& tip, const juce::String& id)
    {
        return tip + "\nMIDI : CC " + juce::String (WsgProcessor::controllerFor (id));
    }

    void addKnob (const juce::String& id, const juce::String& title, juce::Point<float> c, float r, const juce::String& tip)
    {
        auto k = std::make_unique<Knob> (r);
        sliderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *k));
        if (auto* param = state.getParameter (id))
            k->setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        k->setTooltip (withController (tip, id));
        k->setPopupDisplayEnabled (true, false, &popupParent);
        k->setBounds (disc (c, r + 4.0f).getSmallestIntegerContainer());
        addAndMakeVisible (*k);
        knobs.push_back (std::move (k));
        dials.push_back ({ title, c, r });
    }

    void addLever (const juce::String& id, const juce::String& title, juce::Point<float> c, const juce::String& tip)
    {
        auto b = std::make_unique<Lever>();
        buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, *b));
        b->setTooltip (withController (tip, id));
        b->setBounds (disc (c, 25.0f).getSmallestIntegerContainer());
        addAndMakeVisible (*b);
        buttons.push_back (std::move (b));
        levers.push_back ({ title, c });
    }

    static void text (juce::Graphics& g, const juce::String& s, float x, float y, float w, float h, float size,
                      juce::Justification j = juce::Justification::centred)
    {
        g.setColour (ink);
        g.setFont (juce::FontOptions (size));
        g.drawText (s, juce::Rectangle<float> (x, y, w, h), j, false);
    }

    static void verticalText (juce::Graphics& g, const juce::String& s, juce::Point<float> c)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, c.x, c.y));
        text (g, s, c.x - 60, c.y - 15, 120, 30, 23.0f);
    }

    // Graduations 0 à 11 : grands traits aux chiffres, petits traits entre eux
    static void drawDial (juce::Graphics& g, const Dial& k)
    {
        const bool isBig = k.radius >= big;
        const float r1 = k.radius + 3.0f, r2 = isBig ? 45.0f : 29.5f, numbers = isBig ? 55.0f : 39.0f;
        const bool isVolume = k.title.isEmpty();
        const int marks = isVolume ? 10 : 11, sub = isBig ? 5 : isVolume ? 1 : 3;

        for (int i = 0; i <= marks * sub; ++i)
        {
            const float a = deg (-150.0f + 300.0f * (float) i / (float) (marks * sub));
            const bool main = i % sub == 0;
            g.setColour (ink);
            g.drawLine ({ k.centre.getPointOnCircumference (r1, a), k.centre.getPointOnCircumference (main ? r2 : r2 - 4.0f, a) },
                        main ? (isBig ? 2.6f : 1.8f) : 0.7f);
        }
        if (isVolume) return;
        for (int i = 0; i <= marks; ++i)
        {
            const auto p = k.centre.getPointOnCircumference (numbers, deg (-150.0f + 300.0f * (float) i / (float) marks));
            g.setFont (juce::FontOptions (isBig ? 13.0f : 11.5f, juce::Font::bold));
            g.drawText (juce::String (i), juce::Rectangle<float> (24, 14).withCentre (p), juce::Justification::centred, false);
        }
        const float titleY = isBig ? k.centre.y - 84.0f : k.centre.y - 57.0f;
        text (g, k.title, k.centre.x - 60, titleY, 120, 14, 13.0f);
    }

    juce::AudioProcessorValueTreeState& state;
    juce::Component& popupParent;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Lever>> buttons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;
    juce::ComboBox keyboard;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyboardAttachment;
    std::vector<Dial> dials;
    std::vector<Label> levers;
};
} // namespace

//==============================================================================
WsgEditor::WsgEditor (WsgProcessor& p) : AudioProcessorEditor (&p)
{
    facade = std::make_unique<Facade> (p, *this);
    addAndMakeVisible (*facade);

    setResizable (true, true);
    setResizeLimits (baseW * 6 / 10, baseH * 6 / 10, baseW * 2, baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);
}

WsgEditor::~WsgEditor() = default;

void WsgEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colour (0xff24262a)); }

void WsgEditor::resized()
{
    facade->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseW));
}
