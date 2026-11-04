#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace {
    //Layout constants (UI_DESIGN.md section 1 and 5)
    namespace UI {
        constexpr int width = 720, height = 420;
        constexpr int padding = 16, gap = 8;
        constexpr int headerH = 40;
        constexpr int titleRowH = 40, footerH = 36;
        constexpr int largeKnob = 84, smallKnob = 54, knobLabelH = 18;
        constexpr int largeKnobW = largeKnob + 16, smallKnobW = smallKnob + 24;
        constexpr int titleTextX = 28;     //Title text offset inside a card (after the power dot)
        constexpr float cardRadius = 8.0f;
    }

    const juce::String routeDistFirst = juce::String::fromUTF8 ("DIST \xe2\x86\x92 COMP");
    const juce::String routeCompFirst = juce::String::fromUTF8 ("COMP \xe2\x86\x92 DIST");

    juce::RangedAudioParameter& getParam (AudioPluginAudioProcessor& p, const juce::String& id) {
        auto* param = p.getState().getParameter (id);
        jassert (param != nullptr);  //Parameter IDs must match createParameters()
        return *param;
    }

    void drawCard (juce::Graphics& g, const juce::Rectangle<int> card, const juce::String& title, const bool on) {
        const auto r = card.toFloat();
        g.setColour (DynaColours::panel);
        g.fillRoundedRectangle (r, UI::cardRadius);
        g.setColour (DynaColours::divider);
        g.drawRoundedRectangle (r.reduced (0.5f), UI::cardRadius, 1.0f);

        g.setColour (DynaColours::textPrimary.withAlpha (on ? 1.0f : 0.4f));
        g.setFont (DynaFonts::font (11.0f, true, 0.08f));
        g.drawText (title, card.getX() + UI::titleTextX, card.getY(), 110, UI::titleRowH,
                    juce::Justification::centredLeft, false);

        //Footer divider
        g.setColour (DynaColours::divider);
        g.drawHorizontalLine (card.getBottom() - UI::footerH, r.getX() + 1.0f, r.getRight() - 1.0f);
    }

    //Two small knobs side by side, centred in the row
    void layoutPair (const juce::Rectangle<int> row, juce::Component& a, juce::Component& b) {
        auto r = row.withSizeKeepingCentre (UI::smallKnobW * 2 + 16, row.getHeight());
        a.setBounds (r.removeFromLeft (UI::smallKnobW));
        b.setBounds (r.removeFromRight (UI::smallKnobW));
    }

    //Large knob on top, pair of small knobs below, vertically centred in the card body
    void layoutLargeOverPair (juce::Rectangle<int> body, juce::Component& large, juce::Component& a, juce::Component& b) {
        constexpr int largeH = UI::largeKnob + UI::knobLabelH;
        constexpr int smallH = UI::smallKnob + UI::knobLabelH;
        constexpr int spacing = 20;
        body = body.withSizeKeepingCentre (body.getWidth(), largeH + spacing + smallH);
        large.setBounds (body.removeFromTop (largeH).withSizeKeepingCentre (UI::largeKnobW, largeH));
        body.removeFromTop (spacing);
        layoutPair (body.removeFromTop (smallH), a, b);
    }
}

//==============================================================================
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor (AudioPluginAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p),

    masterKnob (p.getState(), "masterGain", "MASTER", " dB", 1, true, Knob::Layout::Horizontal),

    distortionButtonAttachment (p.getState(), "distortionButton", distortionButton),
    driveKnob (p.getState(), "drive", "DRIVE", " dB", 1),
    threshKnob (p.getState(), "thresh", "THRESH", " dB", 1),
    mixKnob (p.getState(), "mix", "MIX", "%", 0),
    outputKnob (p.getState(), "output", "OUTPUT", " dB", 1, true, Knob::Layout::Horizontal),
    distortionPasses (getParam (p, "distortionPasses"), "PASSES"),
    oversampleButtonAttachment (p.getState(), "oversampleButton", oversampleButton),

    compressorButtonAttachment (p.getState(), "compressorButton", compressorButton),
    threshRange (getParam (p, "compThreshLow"), getParam (p, "compThreshHigh")),
    ratioKnob (p.getState(), "compRatio", "RATIO", ":1", 1),
    compAttackKnob (p.getState(), "compAttack", "ATTACK", " ms", 1),
    compReleaseKnob (p.getState(), "compRelease", "RELEASE", " ms", 1),
    compressorPasses (getParam (p, "compressorPasses"), "PASSES"),

    envelopeButtonAttachment (p.getState(), "envelopeButton", envelopeButton),
    dynamixKnob (p.getState(), "envDynamix", "DYNAMIX", "%", 0),
    envAttackKnob (p.getState(), "envAttack", "ATTACK", " ms", 1),
    envReleaseKnob (p.getState(), "envRelease", "RELEASE", " ms", 1)
{
    setLookAndFeel (&lookAndFeel);

    //Header------------------------------------------------------------------------------------------------------------
    //Routing pill: two choices, so a click flips between them. Bound to the parameter so it saves and automates.
    routingButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (routingButton);
    routingAttachment = std::make_unique<juce::ParameterAttachment> (getParam (p, "routingButton"),
        [this] (const float v) { routingButton.setButtonText (juce::roundToInt (v) == 0 ? routeDistFirst : routeCompFirst); });
    routingAttachment->sendInitialUpdate();
    routingButton.onClick = [this] {
        const bool distFirst = juce::roundToInt (processorRef.getState().getRawParameterValue ("routingButton")->load()) == 0;
        routingAttachment->setValueAsCompleteGesture (distFirst ? 1.0f : 0.0f);
    };

    visual.setSamplesPerBlock (64);   //Samples per column. Higher = slower scroll
    visual.setRepaintRate (60);
    visual.setColours (DynaColours::panel, DynaColours::accent.withAlpha (0.6f));
    addAndMakeVisible (visual);
    startTimerHz (60);

    addAndMakeVisible (masterKnob);

    //Distortion--------------------------------------------------------------------------------------------------------
    setupPowerButton (distortionButton);

    //Items must be added before the attachment is created; IDs 1..4 map to choice indices 0..3
    algBox.addItemList ({ "SOFT CLIP", "HARD CLIP", "FOLDBACK", "DOWNSAMPLE" }, 1);
    algBox.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    algBox.setRepaintsOnMouseActivity (true);
    addAndMakeVisible (algBox);
    algAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.getState(), "algButton", algBox);
    //Fires for user selections and for host/preset changes (the attachment notifies synchronously)
    algBox.onChange = [this] { applyAlgorithmUI (algBox.getSelectedItemIndex()); };
    applyAlgorithmUI (algBox.getSelectedItemIndex());

    addAndMakeVisible (driveKnob);
    addAndMakeVisible (threshKnob);
    addAndMakeVisible (mixKnob);
    addAndMakeVisible (outputKnob);
    addAndMakeVisible (distortionPasses);

    oversampleButton.setButtonText (juce::String::fromUTF8 ("4\xc3\x97 OS"));
    oversampleButton.getProperties().set ("style", "pill");
    oversampleButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (oversampleButton);

    //Multiband---------------------------------------------------------------------------------------------------------
    setupPowerButton (compressorButton);
    addAndMakeVisible (threshRange);
    addAndMakeVisible (ratioKnob);
    addAndMakeVisible (compAttackKnob);
    addAndMakeVisible (compReleaseKnob);
    addAndMakeVisible (compressorPasses);

    //Dynamics----------------------------------------------------------------------------------------------------------
    setupPowerButton (envelopeButton);
    addAndMakeVisible (dynamixKnob);
    addAndMakeVisible (envAttackKnob);
    addAndMakeVisible (envReleaseKnob);

    updateSectionDimming();
    setSize (UI::width, UI::height);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void AudioPluginAudioProcessorEditor::timerCallback()
{
    visual.pushBuffer (processorRef.visualizerBuffer);
}

void AudioPluginAudioProcessorEditor::setupPowerButton (juce::ToggleButton& button)
{
    button.getProperties().set ("style", "power");
    button.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    //onClick also fires when the attachment updates the button from the host or a preset
    button.onClick = [this] { updateSectionDimming(); };
    addAndMakeVisible (button);
}

void AudioPluginAudioProcessorEditor::applyAlgorithmUI (int idx)
{
    idx = juce::jlimit (0, 3, idx);
    auto& driveSlider = driveKnob.getSlider();

    if (idx == Downsample) {
        driveKnob.setLabelText ("CRUSH");
        threshKnob.setEnabled (false);
        driveSlider.textFromValueFunction = [] (const double v) { return juce::String (juce::roundToInt (v)) + " samples"; };
    }
    else {
        driveKnob.setLabelText ("DRIVE");
        threshKnob.setEnabled (true);
        driveSlider.textFromValueFunction = [] (const double v) { return juce::String (v, 1) + " dB"; };
    }
    driveKnob.repaint();
}

void AudioPluginAudioProcessorEditor::updateSectionDimming()
{
    //Sections that are off dim to 40% but stay editable
    const auto dim = [] (const bool on, std::initializer_list<juce::Component*> components) {
        for (auto* c : components)
            c->setAlpha (on ? 1.0f : 0.4f);
    };

    dim (distortionButton.getToggleState(),
         { &algBox, &driveKnob, &threshKnob, &mixKnob, &outputKnob, &distortionPasses, &oversampleButton });
    dim (compressorButton.getToggleState(),
         { &threshRange, &ratioKnob, &compAttackKnob, &compReleaseKnob, &compressorPasses });
    dim (envelopeButton.getToggleState(),
         { &dynamixKnob, &envAttackKnob, &envReleaseKnob });

    repaint();  //Section titles are painted by the editor
}

//==============================================================================
void AudioPluginAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (DynaColours::background);

    g.setColour (DynaColours::textPrimary);
    g.setFont (DynaFonts::font (14.0f, true, 0.15f));
    g.drawText ("DYNAFAT", headerArea.withWidth (140), juce::Justification::centredLeft, false);

    drawCard (g, distortionCard, "DISTORTION", distortionButton.getToggleState());
    drawCard (g, multibandCard, "MULTIBAND", compressorButton.getToggleState());
    drawCard (g, dynamicsCard, "DYNAMICS", envelopeButton.getToggleState());
}

void AudioPluginAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (UI::padding);

    //Header: name (painted) | routing pill (centred) | visualizer | master
    headerArea = bounds.removeFromTop (UI::headerH);
    bounds.removeFromTop (UI::gap);

    routingButton.setBounds (headerArea.withSizeKeepingCentre (116, 26));
    auto headerRight = headerArea;
    masterKnob.setBounds (headerRight.removeFromRight (100).withSizeKeepingCentre (100, 34));
    headerRight.removeFromRight (12);
    visual.setBounds (headerRight.removeFromRight (120).withSizeKeepingCentre (120, 32));
    visual.setBufferSize (visual.getWidth());   //1 column per pixel

    //Three equal cards
    const int cardW = (bounds.getWidth() - 2 * UI::gap) / 3;
    distortionCard = bounds.removeFromLeft (cardW);
    bounds.removeFromLeft (UI::gap);
    multibandCard = bounds.removeFromLeft (cardW);
    bounds.removeFromLeft (UI::gap);
    dynamicsCard = bounds;

    //Splits a card into title row / body / footer, and places the power dot
    const auto splitCard = [] (juce::Rectangle<int> card, juce::ToggleButton& power,
                               juce::Rectangle<int>& title, juce::Rectangle<int>& body, juce::Rectangle<int>& footer) {
        title = card.removeFromTop (UI::titleRowH);
        footer = card.removeFromBottom (UI::footerH).reduced (8, 6);
        body = card;
        power.setBounds (title.getX() + 6, title.getCentreY() - 9, 18, 18);
    };

    juce::Rectangle<int> title, body, footer;

    //Distortion
    splitCard (distortionCard, distortionButton, title, body, footer);
    algBox.setBounds (title.withTrimmedRight (10).removeFromRight (100).withSizeKeepingCentre (100, 24));
    layoutLargeOverPair (body, driveKnob, threshKnob, mixKnob);
    outputKnob.setBounds (footer.removeFromLeft (74));
    footer.removeFromLeft (4);
    oversampleButton.setBounds (footer.removeFromRight (42).withSizeKeepingCentre (42, 20));
    footer.removeFromRight (4);
    distortionPasses.setBounds (footer.removeFromLeft (82));

    //Multiband
    splitCard (multibandCard, compressorButton, title, body, footer);
    {
        constexpr int rangeH = 40, ratioH = UI::largeKnob + UI::knobLabelH, smallH = UI::smallKnob + UI::knobLabelH;
        constexpr int spacing = 12;
        auto content = body.withSizeKeepingCentre (body.getWidth(), rangeH + spacing + ratioH + spacing + smallH);
        threshRange.setBounds (content.removeFromTop (rangeH).reduced (14, 0));
        content.removeFromTop (spacing);
        ratioKnob.setBounds (content.removeFromTop (ratioH).withSizeKeepingCentre (UI::largeKnobW, ratioH));
        content.removeFromTop (spacing);
        layoutPair (content.removeFromTop (smallH), compAttackKnob, compReleaseKnob);
    }
    compressorPasses.setBounds (footer.removeFromLeft (82));

    //Dynamics
    splitCard (dynamicsCard, envelopeButton, title, body, footer);
    layoutLargeOverPair (body, dynamixKnob, envAttackKnob, envReleaseKnob);
}
