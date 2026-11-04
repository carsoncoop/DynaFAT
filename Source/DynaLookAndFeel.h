#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

//Palette from UI_DESIGN.md. Every colour in the UI should come from here.
namespace DynaColours {
    inline const juce::Colour background    { 0xff121214 };
    inline const juce::Colour panel         { 0xff1a1a1e };
    inline const juce::Colour panelRaised   { 0xff222228 };
    inline const juce::Colour divider       { 0xff2a2a31 };
    inline const juce::Colour accent        { 0xff8b7cff };
    inline const juce::Colour accentHover   { 0xffa99fff };
    inline const juce::Colour accentDim     { 0x2e8b7cff };  //accent at 18% alpha
    inline const juce::Colour textPrimary   { 0xffececef };
    inline const juce::Colour textSecondary { 0xff8a8a94 };
    inline const juce::Colour disabled      { 0xff4a4a52 };
}

namespace DynaFonts {
    //System sans-serif for now. Swap in an embedded typeface (e.g. Inter via BinaryData) here later.
    inline juce::Font font (const float height, const bool bold = false, const float kerning = 0.0f) {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain)
                               .withKerningFactor (kerning));
    }
}

//Flat, minimal LookAndFeel. Controls opt into special styles through component properties:
//  Slider    "bipolar" = true   -> value arc grows from 12 o'clock
//  ToggleButton "style" = "power" -> section on/off dot
//  ToggleButton "style" = "pill"  -> text toggle (e.g. 4x OS)
class DynaLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    DynaLookAndFeel() {
        using namespace DynaColours;
        setColour (juce::ResizableWindow::backgroundColourId, background);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, textPrimary);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accentDim);
        setColour (juce::PopupMenu::highlightedTextColourId, textPrimary);
        setColour (juce::ComboBox::backgroundColourId, panelRaised);
        setColour (juce::ComboBox::textColourId, textPrimary);
        setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::focusedOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::arrowColourId, textSecondary);
        setColour (juce::TextButton::buttonColourId, panelRaised);
        setColour (juce::TextButton::textColourOffId, textPrimary);
        setColour (juce::TextButton::textColourOnId, textPrimary);
        setColour (juce::Label::textColourId, textSecondary);
    }

    //Knobs-------------------------------------------------------------------------------------------------------------
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider& slider) override {
        using namespace DynaColours;
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
        constexpr float stroke = 3.0f;
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - stroke * 0.5f;
        const auto centre = bounds.getCentre();
        const juce::PathStrokeType strokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        const float valueAngle = startAngle + sliderPos * (endAngle - startAngle);
        const bool bipolar = slider.getProperties()["bipolar"];
        const float originAngle = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

        const bool enabled = slider.isEnabled();
        const auto arcColour = ! enabled ? disabled : (slider.isMouseOverOrDragging() ? accentHover : accent);

        //Track
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        g.setColour (divider);
        g.strokePath (track, strokeType);

        //Value arc
        if (std::abs (valueAngle - originAngle) > 0.001f) {
            juce::Path valueArc;
            valueArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                                    juce::jmin (originAngle, valueAngle), juce::jmax (originAngle, valueAngle), true);
            g.setColour (arcColour);
            g.strokePath (valueArc, strokeType);
        }

        //Flat centre with a value tick
        const float innerRadius = radius - stroke - juce::jmax (1.5f, radius * 0.12f);
        if (innerRadius > 1.0f) {
            g.setColour (panelRaised);
            g.fillEllipse (juce::Rectangle<float> (innerRadius * 2.0f, innerRadius * 2.0f).withCentre (centre));

            juce::Path tick;
            tick.startNewSubPath (centre.getPointOnCircumference (innerRadius * 0.35f, valueAngle));
            tick.lineTo (centre.getPointOnCircumference (innerRadius * 0.85f, valueAngle));
            g.setColour (arcColour);
            g.strokePath (tick, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    //Range bar (two-value horizontal slider)---------------------------------------------------------------------------
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style,
                           juce::Slider& slider) override {
        if (style != juce::Slider::TwoValueHorizontal) {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
            return;
        }

        using namespace DynaColours;
        const juce::PathStrokeType strokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        const float cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const bool active = slider.isMouseOverOrDragging();
        const auto colour = ! slider.isEnabled() ? disabled : (active ? accentHover : accent);

        juce::Path track;
        track.startNewSubPath (static_cast<float> (x), cy);
        track.lineTo (static_cast<float> (x + width), cy);
        g.setColour (divider);
        g.strokePath (track, strokeType);

        juce::Path range;
        range.startNewSubPath (minSliderPos, cy);
        range.lineTo (maxSliderPos, cy);
        g.setColour (colour);
        g.strokePath (range, strokeType);

        constexpr float r = 6.0f;
        for (const float px : { minSliderPos, maxSliderPos }) {
            const auto thumb = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre ({ px, cy });
            g.setColour (panelRaised);
            g.fillEllipse (thumb);
            g.setColour (colour);
            g.drawEllipse (thumb.reduced (1.0f), 2.0f);
        }
    }

    int getSliderThumbRadius (juce::Slider&) override { return 7; }

    //Toggle buttons----------------------------------------------------------------------------------------------------
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool highlighted, bool down) override {
        using namespace DynaColours;
        const auto style = button.getProperties()["style"].toString();
        const bool on = button.getToggleState();

        if (style == "power") {
            const auto dot = juce::Rectangle<float> (10.0f, 10.0f).withCentre (button.getLocalBounds().toFloat().getCentre());
            if (on) {
                g.setColour (highlighted ? accentHover : accent);
                g.fillEllipse (dot);
            }
            else {
                g.setColour (highlighted ? textSecondary : disabled);
                g.drawEllipse (dot.reduced (0.75f), 1.5f);
            }
            return;
        }

        if (style == "pill") {
            const auto r = button.getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (on ? accentDim : panelRaised);
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (on ? (highlighted ? accentHover : accent) : (highlighted ? textPrimary : textSecondary));
            g.setFont (DynaFonts::font (10.0f, true, 0.04f));
            g.drawText (button.getButtonText(), r, juce::Justification::centred, false);
            return;
        }

        LookAndFeel_V4::drawToggleButton (g, button, highlighted, down);
    }

    //Text buttons (routing pill)---------------------------------------------------------------------------------------
    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                               bool highlighted, bool down) override {
        using namespace DynaColours;
        const auto r = button.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (down ? divider : (highlighted ? panelRaised.brighter (0.06f) : panelRaised));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool highlighted, bool) override {
        g.setFont (DynaFonts::font (10.0f, true, 0.06f));
        g.setColour (highlighted ? DynaColours::accentHover : DynaColours::textPrimary);
        g.drawText (button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, false);
    }

    //Combo box (algorithm pill)----------------------------------------------------------------------------------------
    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override {
        using namespace DynaColours;
        const bool hover = box.isMouseOver (true);
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (0.5f);
        g.setColour (hover ? panelRaised.brighter (0.06f) : panelRaised);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);

        //Chevron
        const float cx = r.getRight() - 12.0f;
        const float cy = r.getCentreY();
        juce::Path arrow;
        arrow.startNewSubPath (cx - 3.5f, cy - 1.5f);
        arrow.lineTo (cx, cy + 2.0f);
        arrow.lineTo (cx + 3.5f, cy - 1.5f);
        g.setColour (hover ? accentHover : textSecondary);
        g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return DynaFonts::font (10.0f, true, 0.04f); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override {
        label.setBounds (10, 0, box.getWidth() - 26, box.getHeight());
        label.setFont (getComboBoxFont (box));
    }

    //Popup menus-------------------------------------------------------------------------------------------------------
    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override {
        g.fillAll (DynaColours::panel);
        g.setColour (DynaColours::divider);
        g.drawRect (0, 0, width, height, 1);
    }

    juce::Font getPopupMenuFont() override { return DynaFonts::font (13.0f); }
};