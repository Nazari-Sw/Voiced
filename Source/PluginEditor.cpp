#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

namespace vc
{
static Font makeFont (float size, bool bold = false, bool italic = false)
{
    const int style = (bold ? Font::bold : Font::plain) | (italic ? Font::italic : Font::plain);
   #if JUCE_MAJOR_VERSION >= 8
    return Font (FontOptions (size, style));
   #else
    return Font (size, style);
   #endif
}

static ColourGradient brandGradient (Rectangle<float> r, float alpha = 1.0f)
{
    ColourGradient g (colours::teal.withAlpha (alpha), r.getX(), r.getY(),
                      colours::purple.withAlpha (alpha), r.getRight(), r.getBottom(), false);
    g.addColour (0.5, colours::blue.withAlpha (alpha));
    return g;
}

static void drawPanel (Graphics& g, Rectangle<float> r)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (colours::outline);
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (Slider::textBoxTextColourId, colours::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, colours::blue);
    setColour (Label::textWhenEditingColourId, colours::text);
    setColour (TextEditor::backgroundColourId, colours::panelLight);
    setColour (TextEditor::textColourId, colours::text);
    setColour (TextEditor::focusedOutlineColourId, colours::teal);
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, Slider& s)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float trackW = radius > 50.0f ? 6.0f : 4.5f;
    const float arcR = radius - trackW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::outline);
    g.strokePath (track, PathStrokeType (trackW, PathStrokeType::curved, PathStrokeType::rounded));

    // Para parámetros con 0 dB en el medio (Trim) el arco parte del punto 0
    float fromAngle = startAngle;
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
        fromAngle = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);

    if (std::abs (angle - fromAngle) > 0.001f)
    {
        Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, jmin (fromAngle, angle), jmax (fromAngle, angle), true);
        g.setGradientFill (brandGradient (bounds));
        g.strokePath (value, PathStrokeType (trackW, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float bodyR = radius - trackW - 6.0f;
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (Rectangle<float> (bodyR * 2, bodyR * 2).withCentre (centre.translated (0, 3)));
    g.setGradientFill (ColourGradient (colours::panelLight.brighter (0.15f), centre.x, centre.y - bodyR,
                                       colours::panel, centre.x, centre.y + bodyR, false));
    g.fillEllipse (Rectangle<float> (bodyR * 2, bodyR * 2).withCentre (centre));
    g.setColour (colours::outline);
    g.drawEllipse (Rectangle<float> (bodyR * 2, bodyR * 2).withCentre (centre), 1.0f);

    const auto tip = centre.getPointOnCircumference (bodyR - 5.0f, angle);
    const auto base = centre.getPointOnCircumference (bodyR * 0.35f, angle);
    g.setColour (colours::text);
    g.drawLine ({ base, tip }, radius > 50.0f ? 3.0f : 2.5f);
}

Label* LookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (makeFont (14.0f, true));
    l->setJustificationType (Justification::centred);
    return l;
}

//==============================================================================
Knob::Knob (AudioProcessorValueTreeState& st, const String& paramId,
            const String& t, const String& sub, bool isLarge)
    : title (t), subtitle (sub), large (isLarge)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 22);
    slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    slider.setColour (Slider::textBoxTextColourId, colours::text);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    auto* p = st.getParameter (paramId);
    slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (st, paramId, slider);
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (large ? 40 : 20));
}

void Knob::setActivity (float a)
{
    if (std::abs (a - activity) > 0.01f)
    {
        activity = a;
        repaint();
    }
}

void Knob::paint (Graphics& g)
{
    auto top = getLocalBounds();
    g.setColour (colours::text);
    g.setFont (makeFont (large ? 15.0f : 11.5f, true));
    g.drawText (title.toUpperCase(), top.removeFromTop (large ? 20 : 16), Justification::centred);
    if (subtitle.isNotEmpty())
    {
        g.setColour (colours::textDim);
        g.setFont (makeFont (11.5f));
        g.drawText (subtitle, top.removeFromTop (16), Justification::centred);
    }

    // Halo de actividad detrás de la perilla
    if (activity > 0.0f)
    {
        const auto knobArea = slider.getBounds().withTrimmedBottom (22).toFloat();
        const float r = jmin (knobArea.getWidth(), knobArea.getHeight()) * 0.5f;
        const auto c = knobArea.getCentre();
        ColourGradient glow (colours::teal.withAlpha (0.45f * activity), c.x, c.y,
                             colours::purple.withAlpha (0.0f), c.x + r * 1.25f, c.y, true);
        glow.addColour (0.6, colours::blue.withAlpha (0.25f * activity));
        g.setGradientFill (glow);
        g.fillEllipse (Rectangle<float> (r * 2.5f, r * 2.5f).withCentre (c));
    }
}

//==============================================================================
void OutputMeter::setLevel (float linearPeak)
{
    const float db = Decibels::gainToDecibels (linearPeak, -60.0f);
    const float l = jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);   // -60..+6 dB
    if (std::abs (l - level) > 0.002f)
    {
        level = l;
        repaint();
    }
}

void OutputMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::background);
    g.fillRoundedRectangle (r, 4.0f);

    auto fill = r.reduced (2.0f);
    fill = fill.removeFromBottom (fill.getHeight() * level);
    const float zeroDbY = r.getY() + 2.0f + (r.getHeight() - 4.0f) * (6.0f / 66.0f);

    ColourGradient grad (colours::purple, 0, r.getY(), colours::teal, 0, r.getBottom(), false);
    grad.addColour (0.3, colours::blue);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (fill, 3.0f);
    if (fill.getY() < zeroDbY)   // por encima de 0 dB
    {
        g.setColour (Colour (0xffe0565b));
        g.fillRoundedRectangle (fill.withBottom (zeroDbY), 3.0f);
    }

    g.setColour (colours::textDim.withAlpha (0.6f));
    g.drawHorizontalLine ((int) zeroDbY, r.getX(), r.getRight());
}
} // namespace vc

//==============================================================================
VoicedAudioProcessorEditor::VoicedAudioProcessorEditor (VoicedAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      midKnob  (p.apvts, "mid",  "Mid Air",  "Presence", true),
      highKnob (p.apvts, "high", "High Air", "Brilliance", true),
      trimKnob (p.apvts, "trim", "Trim", {}, false)
{
    setLookAndFeel (&lnf);
    logo = ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    titleImage   = ImageCache::getFromMemory (BinaryData::title_voiced_png, BinaryData::title_voiced_pngSize);
    companyImage = ImageCache::getFromMemory (BinaryData::title_nazari_png, BinaryData::title_nazari_pngSize);

    for (auto* c : std::initializer_list<Component*> { &midKnob, &highKnob, &trimKnob, &meter })
        addAndMakeVisible (c);

    setSize (600, 380);
    startTimerHz (30);
}

VoicedAudioProcessorEditor::~VoicedAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VoicedAudioProcessorEditor::paint (Graphics& g)
{
    using namespace vc;
    g.fillAll (colours::background);

    // Cabecera
    auto header = getLocalBounds().removeFromTop (72).toFloat();
    g.setGradientFill (ColourGradient (colours::panel, 0, 0, colours::background, 0, header.getBottom(), false));
    g.fillRect (header);
    g.setGradientFill (brandGradient (header.withHeight (2.0f).withY (header.getBottom() - 2.0f)));
    g.fillRect (header.withHeight (2.0f).withY (header.getBottom() - 2.0f));

    // Dibuja una imagen de texto pre-renderizada (Dekatron Italic) a una altura dada
    const auto drawTitle = [&g] (const Image& img, float x, float y, float h, bool alignRight)
    {
        if (! img.isValid()) return;
        const float w = h * (float) img.getWidth() / (float) img.getHeight();
        g.drawImage (img, Rectangle<float> (alignRight ? x - w : x, y, w, h), RectanglePlacement::stretchToFit);
    };

    // Izquierda: nombre del plugin
    drawTitle (titleImage, 22.0f, 13.0f, 30.0f, false);
    g.setColour (colours::textDim);
    g.setFont (makeFont (11.5f, true));
    g.drawText ("VOCAL  AIR  ENHANCER", Rectangle<int> (23, 48, 300, 16), Justification::centredLeft);

    // Derecha: logo + formato + empresa
    const float logoSize = 52.0f;
    const float logoX = (float) getWidth() - 20.0f - logoSize;
    if (logo.isValid())
        g.drawImage (logo, Rectangle<float> (logoX, 10.0f, logoSize, logoSize), RectanglePlacement::centred);

    const float textRight = logoX - 14.0f;
    auto pill = Rectangle<float> (textRight - 52.0f, 13.0f, 52.0f, 20.0f);
    g.setGradientFill (brandGradient (pill));
    g.fillRoundedRectangle (pill, 10.0f);
    g.setColour (colours::text);
    g.setFont (makeFont (11.5f, true));
    g.drawText ("VST3", pill, Justification::centred);

    drawTitle (companyImage, textRight, 41.0f, 15.0f, true);

    // Paneles
    drawPanel (g, { 20.0f, 86.0f, 420.0f, 252.0f });
    drawPanel (g, { 456.0f, 86.0f, 124.0f, 252.0f });
    g.setColour (colours::outline);
    g.drawVerticalLine (230, 104.0f, 320.0f);

    g.setColour (colours::textDim);
    g.setFont (makeFont (10.5f, true));
    g.drawText ("OUT", Rectangle<int> (540, 96, 30, 14), Justification::centred);

    // Pie
    auto footer = getLocalBounds().removeFromBottom (28).reduced (20, 0);
    g.setColour (colours::outline);
    g.drawHorizontalLine (getHeight() - 28, 20.0f, (float) getWidth() - 20.0f);
    g.setColour (colours::textDim);
    g.setFont (makeFont (11.5f));
    g.drawText (String::fromUTF8 ("Voiced VST3 v" JucePlugin_VersionString "  \xc2\xb7  \xc2\xa9 2026 Nazari Software"),
                footer, Justification::centredLeft);
}

void VoicedAudioProcessorEditor::resized()
{
    midKnob.setBounds  (40, 100, 170, 226);
    highKnob.setBounds (250, 100, 170, 226);
    trimKnob.setBounds (464, 190, 80, 112);
    meter.setBounds    (548, 112, 14, 210);
}

void VoicedAudioProcessorEditor::timerCallback()
{
    const auto toActivity = [] (float lin)
    {
        const float db = Decibels::gainToDecibels (lin, -100.0f);
        return jlimit (0.0f, 1.0f, (db + 42.0f) / 36.0f);   // -42..-6 dB
    };
    midKnob.setActivity (toActivity (proc.uiMidActivity.load()));
    highKnob.setActivity (toActivity (proc.uiHighActivity.load()));
    meter.setLevel (proc.uiOutputPeak.load());
}
