#include "ChaosEditor.h"

static const juce::Colour kRed (0xffd8222a);

//==============================================================================
void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float pos, float startAngle, float endAngle, juce::Slider&)
{
    const float radius = (float) juce::jmin (width, height) * 0.5f - 8.0f;
    const float cx = (float) x + (float) width * 0.5f;
    const float cy = (float) y + (float) height * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // Escala de peligro roja, con marcas más contundentes.
    for (int i = 0; i <= 12; ++i)
    {
        const float a = startAngle + (float) i / 12.0f * (endAngle - startAngle);
        const float inner = radius + 3.0f;
        const float outer = radius + (i % 3 == 0 ? 13.0f : 8.0f);
        const float x1 = cx + std::sin (a) * inner;
        const float y1 = cy - std::cos (a) * inner;
        const float x2 = cx + std::sin (a) * outer;
        const float y2 = cy - std::cos (a) * outer;
        g.setColour (kRed.withAlpha (i % 3 == 0 ? 1.0f : 0.72f));
        g.drawLine (x1, y1, x2, y2, i % 3 == 0 ? 2.8f : 1.6f);
    }

    // Sombra
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillEllipse (cx - radius, cy - radius + 4.0f, radius * 2.0f, radius * 2.0f);

    // Cuerpo
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4d4d4d), cx - radius * 0.5f, cy - radius * 0.7f,
                                             juce::Colour (0xff0b0b0b), cx + radius * 0.6f, cy + radius,
                                             false));
    g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    g.setColour (juce::Colour (0xff1c1c1c));
    g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 2.5f);

    g.setColour (juce::Colour (0xff2a2a2a));
    g.drawEllipse (cx - radius * 0.62f, cy - radius * 0.62f, radius * 1.24f, radius * 1.24f, 1.5f);
    g.setColour (kRed.withAlpha (0.55f));
    g.drawEllipse (cx - radius * 0.86f, cy - radius * 0.86f, radius * 1.72f, radius * 1.72f, 1.0f);

    // Indicador
    juce::Path p;
    p.addRoundedRectangle (-2.0f, -radius + 4.0f, 4.0f, radius * 0.5f, 1.5f);
    p.applyTransform (juce::AffineTransform::rotation (angle).translated (cx, cy));
    g.setColour (juce::Colours::white);
    g.fillPath (p);
}

//==============================================================================
void Footswitch::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (4.0f);
    const float d = juce::jmin (b.getWidth(), b.getHeight());
    auto c = juce::Rectangle<float> (d, d).withCentre (b.getCentre());

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillEllipse (c.translated (0.0f, on ? 1.0f : 5.0f));

    g.setGradientFill (juce::ColourGradient (juce::Colour (on ? 0xff8d8d8d : 0xffd6d6d6), c.getX(), c.getY(),
                                             juce::Colour (0xff343434), c.getRight(), c.getBottom(),
                                             false));
    g.fillEllipse (c);

    g.setColour (on ? juce::Colour (0xffff3038) : kRed.withAlpha (0.9f));
    g.drawEllipse (c.reduced (4.0f), on ? 5.0f : 3.0f);

    g.setColour (juce::Colour (0xff090909));
    g.fillEllipse (c.reduced (d * 0.32f));
    g.setColour (juce::Colours::white.withAlpha (on ? 0.8f : 0.22f));
    g.drawEllipse (c.reduced (d * 0.32f), 1.0f);
}

//==============================================================================
KenZoChaosEditor::KenZoChaosEditor (KenZoChaosProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    setupKnob (panicKnob,  "PANIC",  "panic");
    setupKnob (chaosKnob,  "CHAOS",  "chaos");
    setupKnob (speedKnob,  "SPEED",  "speed");
    setupKnob (glideKnob,  "TIME",   "glide");
    setupKnob (blendKnob,  "BLEND",  "blend");
    setupKnob (outputKnob, "OUTPUT", "output");
    setupKnob (gritKnob,   "GRIT",   "grit");

    latchButton.setColour (juce::ToggleButton::textColourId, juce::Colours::lightgrey);
    latchButton.setColour (juce::ToggleButton::tickColourId, kRed);
    latchButton.setColour (juce::ToggleButton::tickDisabledColourId, juce::Colours::grey);
    addAndMakeVisible (latchButton);
    latchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, "latch", latchButton);

    setupFootswitch (foot1, foot1Attachment, "oct1");
    setupFootswitch (foot2, foot2Attachment, "oct2");

    foot1Label.setText ("+1 OCTAVE", juce::dontSendNotification);
    foot2Label.setText ("+2 OCTAVES", juce::dontSendNotification);
    for (auto* l : { &foot1Label, &foot2Label })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setColour (juce::Label::textColourId, kRed);
        addAndMakeVisible (*l);
    }

    setSize (520, 700);
    startTimerHz (30);
}

KenZoChaosEditor::~KenZoChaosEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

bool KenZoChaosEditor::isLatchOn() const
{
    return proc.apvts.getRawParameterValue ("latch")->load() > 0.5f;
}

void KenZoChaosEditor::setupKnob (Knob& k, const juce::String& name, const juce::String& paramId)
{
    k.slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible (k.slider);

    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, juce::Colour (0xffff3942));
    k.label.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, paramId, k.slider);
}

void KenZoChaosEditor::setupFootswitch (Footswitch& fs, std::unique_ptr<juce::ParameterAttachment>& att,
                                        const juce::String& paramId)
{
    addAndMakeVisible (fs);

    att = std::make_unique<juce::ParameterAttachment> (
        *proc.apvts.getParameter (paramId),
        [&fs] (float v) { fs.setOn (v > 0.5f); });
    att->sendInitialUpdate();

    juce::ParameterAttachment* a = att.get();

    fs.onDown = [this, &fs, a]
    {
        if (isLatchOn())
        {
            a->setValueAsCompleteGesture (fs.isOn() ? 0.0f : 1.0f);
        }
        else
        {
            a->beginGesture();
            a->setValueAsPartOfGesture (1.0f);
        }
    };

    fs.onUp = [this, a]
    {
        if (! isLatchOn())
        {
            a->setValueAsPartOfGesture (0.0f);
            a->endGesture();
        }
    };
}

void KenZoChaosEditor::timerCallback()
{
    repaint (logoArea);
}

void KenZoChaosEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff050505));

    auto box = getLocalBounds().toFloat().reduced (8.0f);

    // Caja negra de metal con textura
    g.setColour (juce::Colour (0xff0e0e0e));
    g.fillRoundedRectangle (box, 16.0f);

    if (texture.isValid())
        g.drawImageAt (texture, 0, 0);

    // Garabatos en el panel
    g.setColour (kRed.withAlpha (0.16f));
    for (auto& s : scribbles)
        g.strokePath (s, juce::PathStrokeType (1.3f));

    g.setColour (juce::Colour (0xff2c2c2c));
    g.drawRoundedRectangle (box, 16.0f, 3.0f);

    // Identidad más agresiva: bisel rojo, franjas de advertencia y marcas de corte.
    g.setColour (kRed.withAlpha (0.95f));
    g.drawRoundedRectangle (box.reduced (5.0f), 13.0f, 1.5f);
    auto warning = juce::Rectangle<float> (box.getX() + 18.0f, box.getY() + 28.0f,
                                            box.getWidth() - 36.0f, 7.0f);
    g.saveState();
    g.reduceClipRegion (warning.toNearestInt());
    g.setColour (juce::Colour (0xffb5121b));
    for (float x = warning.getX() - 20.0f; x < warning.getRight() + 20.0f; x += 22.0f)
    {
        juce::Path stripe;
        stripe.startNewSubPath (x, warning.getBottom());
        stripe.lineTo (x + 9.0f, warning.getY());
        g.strokePath (stripe, juce::PathStrokeType (4.0f));
    }
    g.restoreState();

    g.setColour (juce::Colour (0xffff3038).withAlpha (0.8f));
    juce::Path slash;
    slash.startNewSubPath (box.getX() + 22.0f, box.getY() + 145.0f);
    slash.lineTo (box.getX() + 39.0f, box.getY() + 128.0f);
    slash.lineTo (box.getX() + 50.0f, box.getY() + 128.0f);
    g.strokePath (slash, juce::PathStrokeType (3.0f));
    juce::Path slash2;
    slash2.startNewSubPath (box.getRight() - 22.0f, box.getY() + 145.0f);
    slash2.lineTo (box.getRight() - 39.0f, box.getY() + 128.0f);
    slash2.lineTo (box.getRight() - 50.0f, box.getY() + 128.0f);
    g.strokePath (slash2, juce::PathStrokeType (3.0f));

    // Tornillos
    g.setColour (juce::Colour (0xff3a3a3a));
    const float sx[2] = { box.getX() + 16.0f, box.getRight() - 16.0f };
    const float sy[2] = { box.getY() + 16.0f, box.getBottom() - 16.0f };
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            g.fillEllipse (sx[i] - 5.0f, sy[j] - 5.0f, 10.0f, 10.0f);

    // Logo: KEN-ZO + CHAOS con el LED dentro de la "O"
    auto logo = logoArea;
    g.setColour (juce::Colour (0xffff3038));
    g.setFont (juce::Font (juce::FontOptions (17.0f, juce::Font::bold)));
    g.drawText ("KEN-ZO // NOISE DIVISION", logo.removeFromTop (22), juce::Justification::centred);

    const char letters[5] = { 'C', 'H', 'A', 'O', 'S' };
    const int cellW = 58;
    const int startX = logo.getCentreX() - (cellW * 5) / 2;
    const float led = proc.ledLevel.load();

    g.setFont (juce::Font (juce::FontOptions (58.0f, juce::Font::bold)));
    for (int i = 0; i < 5; ++i)
    {
        juce::Rectangle<int> cell (startX + i * cellW, logo.getY(), cellW, logo.getHeight());

        if (i == 3)
        {
            const float cx = (float) cell.getCentreX();
            const float cy = (float) cell.getCentreY();

            g.setColour (juce::Colour (0xfff0f0f0));
            g.drawEllipse (cx - 20.0f, cy - 22.0f, 40.0f, 44.0f, 6.0f);

            if (led > 0.02f)
            {
                g.setColour (kRed.withAlpha (0.25f * led));
                g.fillEllipse (cx - 16.0f, cy - 16.0f, 32.0f, 32.0f);
            }

            g.setColour (kRed.withAlpha (0.2f + 0.8f * led));
            g.fillEllipse (cx - 7.0f, cy - 7.0f, 14.0f, 14.0f);
        }
        else
        {
            g.setColour (juce::Colour (0xfff0f0f0));
            g.drawText (juce::String::charToString ((juce::juce_wchar) letters[i]), cell,
                        juce::Justification::centred);
        }
    }

    g.setColour (juce::Colour (0xff8e171e));
    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    g.drawText ("PITCH DESTRUCTION  /  UNSTABLE BY DESIGN", getLocalBounds().reduced (18).removeFromBottom (18),
                juce::Justification::centred);
}

void KenZoChaosEditor::resized()
{
    // Textura de metal y garabatos (se generan con semilla fija)
    if (getWidth() > 0 && getHeight() > 0)
    {
        texture = juce::Image (juce::Image::ARGB, getWidth(), getHeight(), true);
        juce::Graphics tg (texture);
        juce::Random r (1234);

        for (int n = 0; n < getWidth() * getHeight() / 10; ++n)
        {
            tg.setColour (juce::Colours::white.withAlpha (r.nextFloat() * 0.07f));
            tg.fillRect (r.nextInt (getWidth()), r.nextInt (getHeight()), 1, 1);
        }

        scribbles.clear();
        juce::Random sr (77);
        for (int s = 0; s < 7; ++s)
        {
            juce::Path path;
            float px = sr.nextFloat() * (float) getWidth();
            float py = sr.nextFloat() * (float) getHeight();
            path.startNewSubPath (px, py);

            for (int k = 0; k < 14; ++k)
            {
                px += (sr.nextFloat() - 0.5f) * 50.0f;
                py += (sr.nextFloat() - 0.5f) * 50.0f;
                path.lineTo (px, py);
            }

            scribbles.push_back (path);
        }
    }

    auto area = getLocalBounds().reduced (24);

    auto rowA = area.removeFromTop (200);
    auto rowB = area.removeFromTop (170);
    auto rowC = area.removeFromTop (110);
    auto rowD = area;

    auto layoutKnob = [] (Knob& k, juce::Rectangle<int> r)
    {
        k.label.setBounds (r.removeFromTop (20));
        k.slider.setBounds (r);
    };

    // Fila A: tres mandos grandes
    const int wA = rowA.getWidth() / 3;
    layoutKnob (panicKnob, rowA.removeFromLeft (wA));
    layoutKnob (chaosKnob, rowA.removeFromLeft (wA));
    layoutKnob (speedKnob, rowA);

    // Fila B: logo con LED y mando pequeno de tiempo en el centro
    logoArea = rowB.removeFromTop (80);
    layoutKnob (glideKnob, rowB.withSizeKeepingCentre (120, rowB.getHeight()));

    // Fila C: mandos extra y latch
    const int wC = rowC.getWidth() / 4;
    layoutKnob (blendKnob,  rowC.removeFromLeft (wC));
    layoutKnob (outputKnob, rowC.removeFromLeft (wC));
    layoutKnob (gritKnob,   rowC.removeFromLeft (wC));
    latchButton.setBounds (rowC.withSizeKeepingCentre (100, 30));

    // Fila D: los dos pedales
    const int wD = rowD.getWidth() / 2;
    auto cell1 = rowD.removeFromLeft (wD);
    auto cell2 = rowD;

    foot1Label.setBounds (cell1.removeFromBottom (26));
    foot1.setBounds (cell1.withSizeKeepingCentre (110, 110));
    foot2Label.setBounds (cell2.removeFromBottom (26));
    foot2.setBounds (cell2.withSizeKeepingCentre (110, 110));
}
