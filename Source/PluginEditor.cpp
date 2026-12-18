#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace {
    //Layout constants, in unscaled (base) pixels
    namespace UI {
        constexpr int width = 700;
        constexpr int padding = 16, gap = 8;
        constexpr int headerH = 40;
        constexpr int titleRowH = 40, cardBodyH = 116, footerH = 36;
        constexpr int cardH = titleRowH + cardBodyH + footerH;
        constexpr int distortionCardW = 252, multibandCardW = 200;  //Dynamics takes the remaining width
        constexpr int drawerTitleH = 30, drawerCardH = 156, drawerCaptionH = 16, drawerPadding = 10;
        constexpr int mainHeight = padding + headerH + gap + cardH + padding;
        constexpr int advancedHeight = mainHeight + gap + drawerTitleH + drawerCardH;
        constexpr int largeKnob = 84, smallKnob = 54, knobLabelH = 18;
        constexpr int largeKnobW = largeKnob + 16, smallKnobW = smallKnob + 16;
        constexpr int largeKnobH = largeKnob + knobLabelH, smallKnobH = smallKnob + knobLabelH;
        constexpr int titleTextX = 28;     //Title text offset inside a card (after the power dot)
        constexpr float cardRadius = 8.0f;
        constexpr float minScale = 0.75f, maxScale = 2.0f;
    }

    //Editor-only settings, stored as properties on the APVTS state so they're saved with the project
    const juce::Identifier uiScaleID { "uiScale" };
    const juce::Identifier uiAdvancedID { "uiAdvanced" };

    const juce::String routeDistFirst = juce::String::fromUTF8 ("DIST \xe2\x86\x92 COMP");
    const juce::String routeCompFirst = juce::String::fromUTF8 ("COMP \xe2\x86\x92 DIST");

    juce::RangedAudioParameter& getParam (AudioPluginAudioProcessor& p, const juce::String& id) {
        auto* param = p.getState().getParameter (id);
        jassert (param != nullptr);  //Parameter IDs must match createParameters()
        return *param;
    }

    void drawPanelBackground (juce::Graphics& g, const juce::Rectangle<int> area) {
        const auto r = area.toFloat();
        g.setColour (DynaColours::panel);
        g.fillRoundedRectangle (r, UI::cardRadius);
        g.setColour (DynaColours::divider);
        g.drawRoundedRectangle (r.reduced (0.5f), UI::cardRadius, 1.0f);
    }

    void drawCard (juce::Graphics& g, const juce::Rectangle<int> card, const juce::String& title, const bool on) {
        drawPanelBackground (g, card);

        g.setColour (DynaColours::textPrimary.withAlpha (on ? 1.0f : 0.4f));
        g.setFont (DynaFonts::font (11.0f, true, 0.08f));
        g.drawText (title, card.getX() + UI::titleTextX, card.getY(), 110, UI::titleRowH,
                    juce::Justification::centredLeft, false);

        //Footer divider
        g.setColour (DynaColours::divider);
        g.drawHorizontalLine (card.getBottom() - UI::footerH, (float) card.getX() + 1.0f, (float) card.getRight() - 1.0f);
    }

    //Drawer cards: no title row or footer, just a small caption naming the section they belong to
    void drawDrawerCard (juce::Graphics& g, const juce::Rectangle<int> card, const juce::String& caption, const bool on) {
        drawPanelBackground (g, card);
        g.setColour (DynaColours::textSecondary.withAlpha (on ? 1.0f : 0.4f));
        g.setFont (DynaFonts::font (9.5f, true, 0.08f));
        g.drawText (caption, card.reduced (UI::drawerPadding).removeFromTop (UI::drawerCaptionH),
                    juce::Justification::centredLeft, false);
    }

    //Small knobs side by side, centred as a group. Each sits at the bottom of the row so the labels line up.
    void layoutKnobRow (const juce::Rectangle<int> row, std::initializer_list<juce::Component*> knobs, const int spacing = 16) {
        const int n = static_cast<int> (knobs.size());
        const int itemW = juce::jmin (UI::smallKnobW, (row.getWidth() - spacing * (n - 1)) / n);
        auto r = row.withSizeKeepingCentre (itemW * n + spacing * (n - 1), row.getHeight());
        for (auto* knob : knobs) {
            knob->setBounds (r.removeFromLeft (itemW).removeFromBottom (UI::smallKnobH));
            r.removeFromLeft (spacing);
        }
    }
}

//==============================================================================
DynaPanel::DynaPanel (AudioPluginAudioProcessor& p)
    : processorRef (p),

    masterKnob (p.getState(), "masterGain", "MASTER", " dB", 1, true, Knob::Layout::Horizontal),

    distortionButtonAttachment (p.getState(), "distortionButton", distortionButton),
    driveKnob (p.getState(), "drive", "DRIVE", " dB", 1),
    mixKnob (p.getState(), "mix", "MIX", "%", 0),
    outputKnob (p.getState(), "output", "OUTPUT", " dB", 1, true),
    distortionPasses (getParam (p, "distortionPasses"), "PASSES"),

    compressorButtonAttachment (p.getState(), "compressorButton", compressorButton),
    ratioKnob (p.getState(), "compRatio", "RATIO", ":1", 1),
    compressorPasses (getParam (p, "compressorPasses"), "PASSES"),

    envelopeButtonAttachment (p.getState(), "envelopeButton", envelopeButton),
    dynamixKnob (p.getState(), "envDynamix", "DYNAMIX", "%", 0),

    threshKnob (p.getState(), "thresh", "THRESH", " dB", 1),
    oversampleButtonAttachment (p.getState(), "oversampleButton", oversampleButton),
    threshRange (getParam (p, "compThreshLow"), getParam (p, "compThreshHigh")),
    compAttackKnob (p.getState(), "compAttack", "ATTACK", " ms", 1),
    compReleaseKnob (p.getState(), "compRelease", "RELEASE", " ms", 1),
    envAttackKnob (p.getState(), "envAttack", "ATTACK", " ms", 1),
    envReleaseKnob (p.getState(), "envRelease", "RELEASE", " ms", 1),
    envCurveKnob (p.getState(), "envCurve", "CURVE", "", 2, true)  //Bipolar: 12 o'clock is the default exponential curve
{
    //Header------------------------------------------------------------------------------------------------------------
    visual.setSamplesPerBlock (64);   //Samples per column. Higher = slower scroll
    visual.setRepaintRate (60);
    visual.setColours (DynaColours::panel, DynaColours::accent.withAlpha (0.6f));
    addAndMakeVisible (visual);
    startTimerHz (60);

    addAndMakeVisible (masterKnob);

    //Not a parameter: whether the drawer is open is an editor setting, saved with the project
    advancedButton.setButtonText ("ADVANCED");
    advancedButton.getProperties().set ("style", "pill");
    advancedButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    advancedButton.setToggleState (p.getState().state.getProperty (uiAdvancedID, false), juce::dontSendNotification);
    advancedButton.onClick = [this] {
        setAdvancedOpen (advancedButton.getToggleState());
        if (onAdvancedToggled != nullptr)
            onAdvancedToggled();
    };
    addAndMakeVisible (advancedButton);

    //Distortion--------------------------------------------------------------------------------------------------------
    setupPowerButton (distortionButton);

    //Items must be added before the attachment is created; IDs 1..n map to choice indices 0..n-1.
    //Downsample is hidden from users for now (also commented out of the parameter's choices in createParameters()).
    algBox.addItemList ({ "SOFT CLIP", "HARD CLIP", "FOLDBACK" /*, "DOWNSAMPLE" */ }, 1);
    algBox.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    algBox.setRepaintsOnMouseActivity (true);
    addAndMakeVisible (algBox);
    algAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.getState(), "algButton", algBox);
    //Fires for user selections and for host/preset changes (the attachment notifies synchronously)
    algBox.onChange = [this] { applyAlgorithmUI (algBox.getSelectedItemIndex()); };
    applyAlgorithmUI (algBox.getSelectedItemIndex());

    addAndMakeVisible (driveKnob);
    addAndMakeVisible (mixKnob);
    addAndMakeVisible (outputKnob);
    addAndMakeVisible (distortionPasses);

    //Multiband---------------------------------------------------------------------------------------------------------
    setupPowerButton (compressorButton);
    addAndMakeVisible (ratioKnob);
    addAndMakeVisible (compressorPasses);

    //Dynamics----------------------------------------------------------------------------------------------------------
    setupPowerButton (envelopeButton);
    addAndMakeVisible (dynamixKnob);

    //Advanced drawer---------------------------------------------------------------------------------------------------
    //Routing pill: two choices, so a click flips between them. Bound to the parameter so it saves and automates.
    routingButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    routingAttachment = std::make_unique<juce::ParameterAttachment> (getParam (p, "routingButton"),
        [this] (const float v) { routingButton.setButtonText (juce::roundToInt (v) == 0 ? routeDistFirst : routeCompFirst); });
    routingAttachment->sendInitialUpdate();
    routingButton.onClick = [this] {
        const bool distFirst = juce::roundToInt (processorRef.getState().getRawParameterValue ("routingButton")->load()) == 0;
        routingAttachment->setValueAsCompleteGesture (distFirst ? 1.0f : 0.0f);
    };

    oversampleButton.setButtonText (juce::String::fromUTF8 ("4\xc3\x97 OS"));
    oversampleButton.getProperties().set ("style", "pill");
    oversampleButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);

    for (auto* c : drawerComponents())
        addChildComponent (c);   //Shown by setAdvancedOpen()

    updateSectionDimming();
    setAdvancedOpen (isAdvancedOpen());
    setSize (UI::width, getBaseHeight());
}

std::array<juce::Component*, 9> DynaPanel::drawerComponents()
{
    return { &routingButton, &threshKnob, &oversampleButton, &threshRange, &compAttackKnob, &compReleaseKnob,
             &envAttackKnob, &envReleaseKnob, &envCurveKnob };
}

int DynaPanel::getBaseHeight() const
{
    return isAdvancedOpen() ? UI::advancedHeight : UI::mainHeight;
}

void DynaPanel::setAdvancedOpen (const bool open)
{
    advancedButton.setToggleState (open, juce::dontSendNotification);
    processorRef.getState().state.setProperty (uiAdvancedID, open, nullptr);
    for (auto* c : drawerComponents())
        c->setVisible (open);
    resized();
    repaint();
}

void DynaPanel::timerCallback()
{
    visual.pushBuffer (processorRef.visualizerBuffer);
}

void DynaPanel::setupPowerButton (juce::ToggleButton& button)
{
    button.getProperties().set ("style", "power");
    button.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    //onClick also fires when the attachment updates the button from the host or a preset
    button.onClick = [this] { updateSectionDimming(); };
    addAndMakeVisible (button);
}

void DynaPanel::applyAlgorithmUI (int idx)
{
    //Downsample is hidden from users for now, so every remaining algorithm uses the default DRIVE/THRESH UI.
    //To bring it back: restore "DOWNSAMPLE" in algBox, the "Downsample" choice in createParameters(),
    //and this block.
    /*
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
    */
    juce::ignoreUnused (idx);
}

void DynaPanel::updateSectionDimming()
{
    //Sections that are off dim to 40% but stay editable, including their controls in the drawer
    const auto dim = [] (const bool on, std::initializer_list<juce::Component*> components) {
        for (auto* c : components)
            c->setAlpha (on ? 1.0f : 0.4f);
    };

    dim (distortionButton.getToggleState(),
         { &algBox, &driveKnob, &mixKnob, &outputKnob, &distortionPasses, &threshKnob, &oversampleButton });
    dim (compressorButton.getToggleState(),
         { &ratioKnob, &compressorPasses, &threshRange, &compAttackKnob, &compReleaseKnob });
    dim (envelopeButton.getToggleState(),
         { &dynamixKnob, &envAttackKnob, &envReleaseKnob, &envCurveKnob });

    repaint();  //Section titles are painted by the panel
}

//==============================================================================
void DynaPanel::paint (juce::Graphics& g)
{
    g.fillAll (DynaColours::background);

    g.setColour (DynaColours::textPrimary);
    g.setFont (DynaFonts::font (14.0f, true, 0.15f));
    g.drawText ("DYNAFAT", headerArea.withWidth (140), juce::Justification::centredLeft, false);

    drawCard (g, distortionCard, "DISTORTION", distortionButton.getToggleState());
    drawCard (g, multibandCard, "MULTIBAND", compressorButton.getToggleState());
    drawCard (g, dynamicsCard, "DYNAMICS", envelopeButton.getToggleState());

    if (! isAdvancedOpen())
        return;

    g.setColour (DynaColours::textPrimary);
    g.setFont (DynaFonts::font (11.0f, true, 0.08f));
    g.drawText ("ADVANCED", drawerTitleArea.withTrimmedLeft (4), juce::Justification::centredLeft, false);

    g.setColour (DynaColours::textSecondary);
    g.setFont (DynaFonts::font (10.0f, true, 0.06f));
    g.drawText ("ROUTING", routingLabelArea, juce::Justification::centredRight, false);

    drawDrawerCard (g, distortionDrawer, "DISTORTION", distortionButton.getToggleState());
    drawDrawerCard (g, multibandDrawer, "MULTIBAND", compressorButton.getToggleState());
    drawDrawerCard (g, dynamicsDrawer, "ENVELOPE", envelopeButton.getToggleState());
}

void DynaPanel::resized()
{
    //Laid out from fixed base sizes (not getHeight()), so the drawer can be laid out before the window grows
    auto bounds = juce::Rectangle<int> (UI::width, UI::advancedHeight).reduced (UI::padding);

    //Header: name (painted) | visualizer | master | advanced toggle
    headerArea = bounds.removeFromTop (UI::headerH);
    bounds.removeFromTop (UI::gap);

    auto headerRight = headerArea;
    advancedButton.setBounds (headerRight.removeFromRight (84).withSizeKeepingCentre (84, 22));
    headerRight.removeFromRight (12);
    masterKnob.setBounds (headerRight.removeFromRight (100).withSizeKeepingCentre (100, 34));
    headerRight.removeFromRight (12);
    visual.setBounds (headerRight.removeFromRight (120).withSizeKeepingCentre (120, 32));
    visual.setBufferSize (visual.getWidth());   //1 column per pixel

    //Cards
    auto cardRow = bounds.removeFromTop (UI::cardH);
    distortionCard = cardRow.removeFromLeft (UI::distortionCardW);
    cardRow.removeFromLeft (UI::gap);
    multibandCard = cardRow.removeFromLeft (UI::multibandCardW);
    cardRow.removeFromLeft (UI::gap);
    dynamicsCard = cardRow;

    //Splits a card into title row / body / footer, and places the power dot
    const auto splitCard = [] (juce::Rectangle<int> card, juce::ToggleButton& power,
                               juce::Rectangle<int>& title, juce::Rectangle<int>& body, juce::Rectangle<int>& footer) {
        title = card.removeFromTop (UI::titleRowH);
        footer = card.removeFromBottom (UI::footerH).reduced (8, 6);
        body = card;
        power.setBounds (title.getX() + 6, title.getCentreY() - 9, 18, 18);
    };

    juce::Rectangle<int> title, body, footer;

    //Distortion: DRIVE, then MIX and OUTPUT with their labels lined up with DRIVE's
    splitCard (distortionCard, distortionButton, title, body, footer);
    algBox.setBounds (title.withTrimmedRight (10).removeFromRight (100).withSizeKeepingCentre (100, 24));
    {
        auto row = body.withSizeKeepingCentre (UI::largeKnobW + 2 * UI::smallKnobW, UI::largeKnobH);
        driveKnob.setBounds (row.removeFromLeft (UI::largeKnobW));
        mixKnob.setBounds (row.removeFromLeft (UI::smallKnobW).removeFromBottom (UI::smallKnobH));
        outputKnob.setBounds (row.removeFromLeft (UI::smallKnobW).removeFromBottom (UI::smallKnobH));
    }
    distortionPasses.setBounds (footer.removeFromLeft (82));

    //Multiband
    splitCard (multibandCard, compressorButton, title, body, footer);
    ratioKnob.setBounds (body.withSizeKeepingCentre (UI::largeKnobW, UI::largeKnobH));
    compressorPasses.setBounds (footer.removeFromLeft (82));

    //Dynamics
    splitCard (dynamicsCard, envelopeButton, title, body, footer);
    dynamixKnob.setBounds (body.withSizeKeepingCentre (UI::largeKnobW, UI::largeKnobH));

    //Advanced drawer: one card under each section, plus a title strip holding the routing pill
    bounds.removeFromTop (UI::gap);
    drawerTitleArea = bounds.removeFromTop (UI::drawerTitleH);
    {
        auto strip = drawerTitleArea;
        routingButton.setBounds (strip.removeFromRight (116).withSizeKeepingCentre (116, 22));
        strip.removeFromRight (8);
        routingLabelArea = strip.removeFromRight (60);
    }

    const auto drawerRow = bounds.removeFromTop (UI::drawerCardH);
    distortionDrawer = drawerRow.withX (distortionCard.getX()).withWidth (distortionCard.getWidth());
    multibandDrawer = drawerRow.withX (multibandCard.getX()).withWidth (multibandCard.getWidth());
    dynamicsDrawer = drawerRow.withX (dynamicsCard.getX()).withWidth (dynamicsCard.getWidth());

    const auto drawerContent = [] (const juce::Rectangle<int> card) {
        return card.reduced (UI::drawerPadding).withTrimmedTop (UI::drawerCaptionH);
    };

    //Distortion: THRESH, with the oversampling pill level with the knob's centre
    {
        auto content = drawerContent (distortionDrawer);
        constexpr int pillW = 48, spacing = 16;
        auto row = content.removeFromBottom (UI::smallKnobH).withSizeKeepingCentre (UI::smallKnobW + spacing + pillW, UI::smallKnobH);
        threshKnob.setBounds (row.removeFromLeft (UI::smallKnobW));
        row.removeFromLeft (spacing);
        oversampleButton.setBounds (row.removeFromLeft (pillW).withHeight (UI::smallKnob).withSizeKeepingCentre (pillW, 20));
    }

    //Multiband: thresholds bar, then ATTACK/RELEASE
    {
        auto content = drawerContent (multibandDrawer);
        layoutKnobRow (content.removeFromBottom (UI::smallKnobH), { &compAttackKnob, &compReleaseKnob });
        threshRange.setBounds (content.removeFromTop (40).reduced (4, 0));
    }

    //Envelope follower: ATTACK/RELEASE/CURVE
    layoutKnobRow (drawerContent (dynamicsDrawer).removeFromBottom (UI::smallKnobH),
                   { &envAttackKnob, &envReleaseKnob, &envCurveKnob }, 4);
}

//==============================================================================
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor (AudioPluginAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), panel (p)
{
    //Read before anything resizes the window, since resized() overwrites the saved scale
    const float savedScale = static_cast<float> (static_cast<double> (p.getState().state.getProperty (uiScaleID, 1.0)));

    addAndMakeVisible (panel);
    setLookAndFeel (&lookAndFeel);  //After adding the panel, so the change reaches every component

    panel.onAdvancedToggled = [this] {
        const float scale = static_cast<float> (getWidth()) / static_cast<float> (UI::width);
        updateSizeLimits();
        setScale (scale);
    };

    //Host resizing plus a drag corner in the bottom right
    setResizable (true, true);
    updateSizeLimits();
    setScale (savedScale);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void AudioPluginAudioProcessorEditor::updateSizeLimits()
{
    //Same aspect ratio as the panel, which changes when the drawer opens or closes
    const int baseH = panel.getBaseHeight();
    setResizeLimits (juce::roundToInt (UI::width * UI::minScale), juce::roundToInt (static_cast<float> (baseH) * UI::minScale),
                     juce::roundToInt (UI::width * UI::maxScale), juce::roundToInt (static_cast<float> (baseH) * UI::maxScale));
    getConstrainer()->setFixedAspectRatio (static_cast<double> (UI::width) / baseH);
}

void AudioPluginAudioProcessorEditor::setScale (float scale)
{
    scale = juce::jlimit (UI::minScale, UI::maxScale, scale);
    setSize (juce::roundToInt (static_cast<float> (UI::width) * scale),
             juce::roundToInt (static_cast<float> (panel.getBaseHeight()) * scale));
}

//==============================================================================
void AudioPluginAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (DynaColours::background);  //Covers any rounding gap at the panel's edges
}

void AudioPluginAudioProcessorEditor::resized()
{
    //Fit the panel inside the window, in case a host ignores the aspect ratio
    const float scale = juce::jmin (static_cast<float> (getWidth()) / static_cast<float> (UI::width),
                                    static_cast<float> (getHeight()) / static_cast<float> (panel.getBaseHeight()));
    if (scale <= 0.0f)
        return;

    panel.setTransform (juce::AffineTransform::scale (scale));
    panel.setBounds (0, 0, UI::width, panel.getBaseHeight());
    processorRef.getState().state.setProperty (uiScaleID, scale, nullptr);
}
