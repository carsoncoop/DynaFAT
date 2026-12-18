#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "DynaLookAndFeel.h"

//Inline text box for typing an exact value. Enter or clicking away commits, Escape cancels.
//Starts hidden; the owner calls begin() and handles the text in onCommit.
class ValueEntry final : public juce::TextEditor {
public:
    std::function<void (const juce::String&)> onCommit;

    ValueEntry() {
        using namespace DynaColours;
        setJustification (juce::Justification::centred);
        setSelectAllWhenFocused (true);
        setInputRestrictions (10, "0123456789.-");
        setFont (DynaFonts::font (12.0f, true));
        setIndents (2, 0);
        setColour (backgroundColourId, panelRaised);
        setColour (textColourId, accent);
        setColour (highlightColourId, accentDim);
        setColour (highlightedTextColourId, textPrimary);
        setColour (outlineColourId, juce::Colours::transparentBlack);
        setColour (focusedOutlineColourId, accent.withAlpha (0.5f));
        setColour (juce::CaretComponent::caretColourId, accent);
        setVisible (false);

        onReturnKey = [this] { finish (true); };
        onEscapeKey = [this] { finish (false); };
        onFocusLost = [this] { finish (true); };
    }

    void begin (const juce::Rectangle<int> area, const juce::String& initialText) {
        setBounds (area);
        setText (initialText, false);
        active = true;
        setVisible (true);
        grabKeyboardFocus();
        selectAll();
    }

    bool isActive() const { return active; }

private:
    void finish (const bool commit) {
        if (! active)
            return;
        active = false;  //Set first: hiding the box loses focus, which calls finish() again
        const auto text = getText().trim();
        setVisible (false);
        if (commit && text.containsAnyOf ("0123456789") && onCommit != nullptr)
            onCommit (text);
        if (auto* parent = getParentComponent())
            parent->repaint();
    }

    bool active = false;
};

//Sets a parameter from typed text as one undoable gesture. The parameter's own text parser handles suffixes
//like " ms", and the result is clamped to the parameter's range.
inline void setParameterFromText (juce::RangedAudioParameter& param, const juce::String& text) {
    param.beginChangeGesture();
    param.setValueNotifyingHost (param.getValueForText (text));
    param.endChangeGesture();
}

//Rotary slider with relative vertical drag. Shift-drag is 10x finer. No popup menu or popup bubble.
//Right-click is left to the owning Knob (it opens value entry), so it never starts a drag gesture.
class DynaKnobSlider final : public juce::Slider {
public:
    DynaKnobSlider() : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox) {
        //-135 deg to +135 deg, measured clockwise from 12 o'clock
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setPopupMenuEnabled (false);
        setRepaintsOnMouseActivity (true);
    }

    void mouseDown (const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu())
            return;
        dragProportion = valueToProportionOfLength (getValue());
        lastDragY = e.position.y;
        juce::Slider::mouseDown (e);  //Starts the drag gesture (attachment begin/end) and handles double-click
    }

    void mouseDrag (const juce::MouseEvent& e) override {
        if (! isEnabled() || e.mods.isPopupMenu())
            return;

        const float dy = lastDragY - e.position.y;
        lastDragY = e.position.y;

        //Relative movement, so pressing/releasing shift mid-drag never makes the value jump
        const double pixelsForFullRange = e.mods.isShiftDown() ? 2000.0 : 200.0;
        dragProportion = juce::jlimit (0.0, 1.0, dragProportion + static_cast<double> (dy) / pixelsForFullRange);
        setValue (proportionOfLengthToValue (dragProportion), juce::sendNotificationSync);
    }

private:
    double dragProportion = 0.0;
    float lastDragY = 0.0f;
};

//Knob + label. While hovered or dragged, the label is replaced in place by the value readout (accent colour),
//and switches back 600 ms after the mouse leaves. Double-click resets to the parameter default.
//Right-click the knob, or click its label/readout, to type an exact value.
class Knob final : public juce::Component, private juce::Timer {
public:
    enum class Layout { Vertical, Horizontal };  //Vertical: knob above label. Horizontal: label left of knob.

    Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID, const juce::String& name,
          const juce::String& suffix, const int decimals_, const bool bipolar = false, const Layout layout = Layout::Vertical)
        : labelText (name), layoutMode (layout), decimals (decimals_), param (apvts.getParameter (paramID)),
          attachment (apvts, paramID, slider)
    {
        slider.getProperties().set ("bipolar", bipolar);

        //Replaces the attachment's text function with a compact one for the readout
        slider.textFromValueFunction = [suffix, d = decimals] (const double v) {
            return (d > 0 ? juce::String (v, d) : juce::String (juce::roundToInt (v))) + suffix;
        };

        if (param != nullptr)
            slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

        slider.addMouseListener (this, false);
        slider.onValueChange = [this] { repaint(); };
        slider.onDragStart = [this] { dragging = true; showValue = true; stopTimer(); repaint(); };
        slider.onDragEnd = [this] { dragging = false; if (! hovering) startTimer (600); };
        addAndMakeVisible (slider);

        entry.onCommit = [this] (const juce::String& text) { if (param != nullptr) setParameterFromText (*param, text); };
        addChildComponent (entry);
    }

    juce::Slider& getSlider() { return slider; }

    void setLabelText (const juce::String& text) {
        labelText = text;
        repaint();
    }

    //Receives clicks from both this component and the slider (registered as a mouse listener)
    void mouseDown (const juce::MouseEvent& e) override {
        const bool onLabel = e.eventComponent == this && labelArea.contains (e.getPosition());
        if (e.mods.isPopupMenu() || onLabel)
            showEntry();
    }

    void paint (juce::Graphics& g) override {
        if (entry.isActive())
            return;  //The text box covers the label

        const bool valueMode = showValue && isEnabled();
        const bool vertical = layoutMode == Layout::Vertical;

        g.setColour (! isEnabled() ? DynaColours::disabled
                                   : (valueMode ? DynaColours::accent : DynaColours::textSecondary));
        g.setFont (valueMode && vertical ? DynaFonts::font (12.0f, true) : DynaFonts::font (10.0f, true, 0.06f));
        g.drawText (valueMode ? slider.getTextFromValue (slider.getValue()) : labelText, labelArea,
                    vertical ? juce::Justification::centred : juce::Justification::centredRight, false);
    }

    void resized() override {
        auto r = getLocalBounds();
        if (layoutMode == Layout::Vertical) {
            labelArea = r.removeFromBottom (18);
            const int d = juce::jmin (r.getWidth(), r.getHeight());
            slider.setBounds (r.withSizeKeepingCentre (d, d));
        }
        else {
            slider.setBounds (r.removeFromRight (r.getHeight()));
            labelArea = r.withTrimmedRight (4);
        }
    }

    //Receives events from both this component and the slider (registered as a mouse listener)
    void mouseEnter (const juce::MouseEvent&) override { hovering = true; showValue = true; stopTimer(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovering = false; if (! dragging) startTimer (600); }

    void enablementChanged() override { repaint(); }

private:
    void timerCallback() override {
        stopTimer();
        if (! hovering && ! dragging) {
            showValue = false;
            repaint();
        }
    }

    void showEntry() {
        if (! isEnabled() || param == nullptr)
            return;
        const double v = slider.getValue();
        entry.begin (labelArea.expanded (2, 0).constrainedWithin (getLocalBounds()),
                     decimals > 0 ? juce::String (v, decimals) : juce::String (juce::roundToInt (v)));
        repaint();
    }

    juce::String labelText;
    Layout layoutMode;
    int decimals;
    juce::RangedAudioParameter* param;
    DynaKnobSlider slider;  //Must be declared before the attachment
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    ValueEntry entry;
    juce::Rectangle<int> labelArea;
    bool hovering = false, dragging = false, showValue = false;
};

//Compact integer stepper: "PASSES < 1 >". Click the arrows, or drag vertically on the label/number.
//Double-click the number to reset to the default.
class Stepper final : public juce::Component {
public:
    Stepper (juce::RangedAudioParameter& p, const juce::String& name)
        : param (p), labelText (name),
          attachment (p, [this] (const float v) { value = juce::roundToInt (v); repaint(); })
    {
        const auto& range = param.getNormalisableRange();
        minValue = juce::roundToInt (range.start);
        maxValue = juce::roundToInt (range.end);
        defaultValue = juce::roundToInt (param.convertFrom0to1 (param.getDefaultValue()));
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setRepaintsOnMouseActivity (true);
    }

    void paint (juce::Graphics& g) override {
        using namespace DynaColours;
        const bool hover = isMouseOverOrDragging();

        g.setFont (DynaFonts::font (10.0f, true, 0.04f));
        g.setColour (textSecondary);
        g.drawText (labelText, labelArea, juce::Justification::centredRight, false);

        g.setFont (DynaFonts::font (12.0f, true));
        g.setColour (dragging ? accent : textPrimary);
        g.drawText (juce::String (value), numberArea, juce::Justification::centred, false);

        drawChevron (g, leftArrow.toFloat(), true, value > minValue, hover);
        drawChevron (g, rightArrow.toFloat(), false, value < maxValue, hover);
    }

    void resized() override {
        auto r = getLocalBounds();
        rightArrow = r.removeFromRight (12);
        numberArea = r.removeFromRight (14);
        leftArrow = r.removeFromRight (12);
        labelArea = r.withTrimmedRight (2);
    }

    void mouseDown (const juce::MouseEvent& e) override {
        const auto pos = e.getPosition();
        if (leftArrow.contains (pos))
            attachment.setValueAsCompleteGesture (static_cast<float> (juce::jlimit (minValue, maxValue, value - 1)));
        else if (rightArrow.contains (pos))
            attachment.setValueAsCompleteGesture (static_cast<float> (juce::jlimit (minValue, maxValue, value + 1)));
        else {
            dragging = true;
            dragAccum = 0.0f;
            lastY = e.position.y;
            attachment.beginGesture();
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override {
        if (! dragging)
            return;
        dragAccum += lastY - e.position.y;
        lastY = e.position.y;
        constexpr float pixelsPerStep = 12.0f;
        while (dragAccum >= pixelsPerStep) { dragAccum -= pixelsPerStep; setInGesture (value + 1); }
        while (dragAccum <= -pixelsPerStep) { dragAccum += pixelsPerStep; setInGesture (value - 1); }
    }

    void mouseUp (const juce::MouseEvent&) override {
        if (dragging) {
            dragging = false;
            attachment.endGesture();
            repaint();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override {
        const auto pos = e.getPosition();
        if (leftArrow.contains (pos) || rightArrow.contains (pos))
            return;
        //The second mouseDown of a double-click already opened a gesture, so stay inside it (no nested gestures)
        if (dragging)
            setInGesture (defaultValue);
        else
            attachment.setValueAsCompleteGesture (static_cast<float> (defaultValue));
    }

private:
    void setInGesture (const int newValue) {
        attachment.setValueAsPartOfGesture (static_cast<float> (juce::jlimit (minValue, maxValue, newValue)));
    }

    static void drawChevron (juce::Graphics& g, const juce::Rectangle<float> area, const bool pointsLeft,
                             const bool canStep, const bool hot) {
        const auto c = area.getCentre();
        constexpr float s = 3.0f;
        const float dir = pointsLeft ? 1.0f : -1.0f;
        juce::Path p;
        p.startNewSubPath (c.x + dir * s * 0.6f, c.y - s);
        p.lineTo (c.x - dir * s * 0.6f, c.y);
        p.lineTo (c.x + dir * s * 0.6f, c.y + s);
        g.setColour (! canStep ? DynaColours::disabled : (hot ? DynaColours::accentHover : DynaColours::textSecondary));
        g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::RangedAudioParameter& param;
    juce::String labelText;
    int value = 1, minValue = 1, maxValue = 4, defaultValue = 1;
    bool dragging = false;
    float dragAccum = 0.0f, lastY = 0.0f;
    juce::Rectangle<int> labelArea, leftArrow, numberArea, rightArrow;
    juce::ParameterAttachment attachment;  //Declared last: its callback touches the members above
};

//Low/High threshold bar: one two-thumb slider bound to two parameters. Low can never exceed High:
//dragging one thumb into the other pushes it, like the old linkMinMaxSliders. Double-click a thumb to reset it.
class RangeBar final : public juce::Component {
public:
    RangeBar (juce::RangedAudioParameter& low, juce::RangedAudioParameter& high)
        : lowParam (low), highParam (high),
          lowAttachment (low, [this] (const float v) { slider.setMinValue (v, juce::dontSendNotification); repaint(); }),
          highAttachment (high, [this] (const float v) { slider.setMaxValue (v, juce::dontSendNotification); repaint(); })
    {
        const auto& range = lowParam.getNormalisableRange();
        slider.setSliderStyle (juce::Slider::TwoValueHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange (range.start, range.end, 0.0);
        slider.setPopupMenuEnabled (false);
        slider.setScrollWheelEnabled (false);
        slider.setRepaintsOnMouseActivity (true);

        lowAttachment.sendInitialUpdate();
        highAttachment.sendInitialUpdate();

        //Dragging one thumb into the other pushes it along (JUCE nudges the other value), so both parameters
        //are written during a drag. ParameterAttachment only notifies the host for the one that actually changed.
        slider.onDragStart = [this] {
            draggedThumb = slider.getThumbBeingDragged();
            lowAttachment.beginGesture();
            highAttachment.beginGesture();
            repaint();
        };
        //JUCE sends two-value changes asynchronously, so this can also arrive after the drag has ended
        slider.onValueChange = [this] {
            if (draggedThumb > 0)
                pushValuesToParameters();
            repaint();
        };
        slider.onDragEnd = [this] {
            pushValuesToParameters();  //Flush the final position before closing the gestures
            lowAttachment.endGesture();
            highAttachment.endGesture();
            draggedThumb = -1;
            repaint();
        };

        slider.addMouseListener (this, false);
        addAndMakeVisible (slider);

        //Typed values are clamped so Low can never go above High (or High below Low)
        entry.onCommit = [this] (const juce::String& text) {
            if (editingLow) {
                const float v = lowParam.convertFrom0to1 (lowParam.getValueForText (text));
                lowAttachment.setValueAsCompleteGesture (juce::jmin (v, static_cast<float> (slider.getMaxValue())));
            }
            else {
                const float v = highParam.convertFrom0to1 (highParam.getValueForText (text));
                highAttachment.setValueAsCompleteGesture (juce::jmax (v, static_cast<float> (slider.getMinValue())));
            }
        };
        addChildComponent (entry);
    }

    //Click a dB readout (below the bar) to type a value. Clicks on the slider itself arrive here too, so ignore those.
    void mouseDown (const juce::MouseEvent& e) override {
        if (e.eventComponent != this || ! valueArea.contains (e.getPosition()) || ! isEnabled())
            return;
        editingLow = e.getPosition().x < valueArea.getCentreX();
        constexpr int boxW = 56;
        entry.begin (editingLow ? valueArea.withWidth (boxW) : valueArea.withLeft (valueArea.getRight() - boxW),
                     juce::String (editingLow ? slider.getMinValue() : slider.getMaxValue(), 1));
        repaint();
    }

    //Double-click arrives while the second click's drag gesture is still open, so set the value inside it
    //(Clamped so a reset can never put Low above High)
    void mouseDoubleClick (const juce::MouseEvent&) override {
        if (draggedThumb == 1) {
            const float def = lowParam.convertFrom0to1 (lowParam.getDefaultValue());
            lowAttachment.setValueAsPartOfGesture (juce::jmin (def, static_cast<float> (slider.getMaxValue())));
        }
        else if (draggedThumb == 2) {
            const float def = highParam.convertFrom0to1 (highParam.getDefaultValue());
            highAttachment.setValueAsPartOfGesture (juce::jmax (def, static_cast<float> (slider.getMinValue())));
        }
    }

    void paint (juce::Graphics& g) override {
        using namespace DynaColours;
        g.setFont (DynaFonts::font (10.0f, true, 0.06f));
        g.setColour (textSecondary);
        g.drawText ("LOW", lowLabelArea, juce::Justification::centredLeft, false);
        g.drawText ("HIGH", highLabelArea, juce::Justification::centredRight, false);

        //The readout being typed into is covered by the text box
        g.setFont (DynaFonts::font (11.0f, true));
        if (! (entry.isActive() && editingLow)) {
            g.setColour (draggedThumb == 1 ? accent : textPrimary);
            g.drawText (formatDb (slider.getMinValue()), valueArea, juce::Justification::centredLeft, false);
        }
        if (! (entry.isActive() && ! editingLow)) {
            g.setColour (draggedThumb == 2 ? accent : textPrimary);
            g.drawText (formatDb (slider.getMaxValue()), valueArea, juce::Justification::centredRight, false);
        }
    }

    void resized() override {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (22);
        lowLabelArea = top.removeFromLeft (32);
        highLabelArea = top.removeFromRight (34);
        slider.setBounds (top);
        valueArea = r;
    }

private:
    void pushValuesToParameters() {
        lowAttachment.setValueAsPartOfGesture (static_cast<float> (slider.getMinValue()));
        highAttachment.setValueAsPartOfGesture (static_cast<float> (slider.getMaxValue()));
    }

    static juce::String formatDb (const double v) { return juce::String (v, 1) + " dB"; }

    juce::RangedAudioParameter& lowParam;
    juce::RangedAudioParameter& highParam;
    juce::Slider slider;
    ValueEntry entry;
    bool editingLow = true;
    int draggedThumb = -1;
    juce::Rectangle<int> lowLabelArea, highLabelArea, valueArea;
    juce::ParameterAttachment lowAttachment, highAttachment;  //Declared last: their callbacks touch the slider
};