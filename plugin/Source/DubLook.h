#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** The Dub order form's look, carried over from the app (index.html):
    canary carbonless paper, spot-blue form ink, typewriter ribbon, stamp red. */
namespace dub::look
{
    inline const juce::Colour canary     { 0xffF6ECB0 };
    inline const juce::Colour canaryDeep { 0xffEFE19A };
    inline const juce::Colour canaryLight{ 0xffFFF8D2 };
    inline const juce::Colour ink        { 0xff233F8C };
    inline const juce::Colour inkSoft    { 0xff5D70A8 };
    inline const juce::Colour ribbon     { 0xff2B2724 };
    inline const juce::Colour red        { 0xffA8282C };

    /** Printed form furniture: a condensed grotesque. */
    inline juce::Font printed (float height, bool bold = true)
    {
       #if JUCE_MAC
        const char* name = "Avenir Next Condensed";
       #elif JUCE_WINDOWS
        const char* name = "Franklin Gothic Medium";
       #else
        const char* name = "DejaVu Sans Condensed";
       #endif
        return juce::Font (juce::FontOptions (name, height, bold ? juce::Font::bold : juce::Font::plain));
    }

    /** What's typed in, or filled in by the machine. */
    inline juce::Font typed (float height, bool bold = false)
    {
       #if JUCE_MAC || JUCE_WINDOWS
        const char* name = "Courier New";
       #else
        const char* name = "DejaVu Sans Mono";
       #endif
        return juce::Font (juce::FontOptions (name, height, bold ? juce::Font::bold : juce::Font::plain));
    }

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            setColour (juce::ResizableWindow::backgroundColourId, canary);
            setColour (juce::DocumentWindow::textColourId, ink);

            setColour (juce::TextButton::buttonColourId, ink);
            setColour (juce::TextButton::buttonOnColourId, ink);
            setColour (juce::TextButton::textColourOffId, canary);
            setColour (juce::TextButton::textColourOnId, canary);

            setColour (juce::TextEditor::backgroundColourId, canaryLight);
            setColour (juce::TextEditor::textColourId, ribbon);
            setColour (juce::TextEditor::outlineColourId, ink);
            setColour (juce::TextEditor::focusedOutlineColourId, red);
            setColour (juce::TextEditor::highlightColourId, inkSoft.withAlpha (0.35f));
            setColour (juce::TextEditor::highlightedTextColourId, ribbon);
            setColour (juce::CaretComponent::caretColourId, ribbon);

            setColour (juce::ComboBox::backgroundColourId, canary);
            setColour (juce::ComboBox::textColourId, ribbon);
            setColour (juce::ComboBox::outlineColourId, ink);
            setColour (juce::ComboBox::arrowColourId, ink);
            setColour (juce::ComboBox::focusedOutlineColourId, red);

            setColour (juce::PopupMenu::backgroundColourId, canary);
            setColour (juce::PopupMenu::textColourId, ribbon);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, ink);
            setColour (juce::PopupMenu::highlightedTextColourId, canary);

            setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            setColour (juce::ListBox::outlineColourId, ink);
            setColour (juce::ScrollBar::thumbColourId, inkSoft);

            setColour (juce::Label::textColourId, ink);
            setColour (juce::ToggleButton::textColourId, ink);
            setColour (juce::ToggleButton::tickColourId, ribbon);
            setColour (juce::ToggleButton::tickDisabledColourId, inkSoft);

            setColour (juce::AlertWindow::backgroundColourId, canary);
            setColour (juce::AlertWindow::textColourId, ribbon);
            setColour (juce::AlertWindow::outlineColourId, ink);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                   bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat();
            const bool quiet = b.getProperties().getWithDefault ("quiet", false);
            const bool toggledOn = b.getToggleState();

            if (quiet && ! toggledOn)
            {
                // A textual button: printed, with an outline, like a box on the form.
                g.setColour (over && b.isEnabled() ? canaryLight : canary);
                g.fillRect (r);
                g.setColour (b.isEnabled() ? ink : inkSoft.withAlpha (0.6f));
                g.drawRect (r, 1.5f);
                return;
            }
            auto fill = ! b.isEnabled() ? inkSoft : down ? ink.darker (0.35f) : over ? ink.darker (0.2f) : ink;
            g.setColour (fill);
            g.fillRect (r);
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
        {
            const bool quiet = b.getProperties().getWithDefault ("quiet", false);
            g.setFont (printed (juce::jmin (17.0f, b.getHeight() * 0.56f)));
            g.setColour (quiet && ! b.getToggleState() ? (b.isEnabled() ? ink : inkSoft.withAlpha (0.6f)) : canary);
            g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 2),
                              juce::Justification::centred, 1);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int h) override { return printed (juce::jmin (17.0f, h * 0.56f)); }
        juce::Font getComboBoxFont (juce::ComboBox&) override { return typed (15.0f); }
        juce::Font getPopupMenuFont() override { return typed (15.0f); }
        juce::Font getLabelFont (juce::Label&) override { return printed (13.0f); }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            juce::Rectangle<float> r (0, 0, (float) w, (float) h);
            g.setColour (box.isEnabled() ? canary : canaryDeep);
            g.fillRect (r);
            g.setColour (box.hasKeyboardFocus (false) ? red : ink);
            g.drawRect (r, 1.5f);

            juce::Path arrow;
            const auto ax = (float) w - 16.0f, ay = (float) h * 0.5f;
            arrow.addTriangle (ax - 5, ay - 3, ax + 5, ay - 3, ax, ay + 4);
            g.setColour (box.isEnabled() ? ink : inkSoft);
            g.fillPath (arrow);
        }

        void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
        {
            label.setBounds (6, 1, box.getWidth() - 28, box.getHeight() - 2);
            label.setFont (getComboBoxFont (box));
        }

        void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
        {
            g.setColour (e.findColour (juce::TextEditor::backgroundColourId));
            g.fillRect (0, 0, w, h);
        }

        void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
        {
            g.setColour (e.hasKeyboardFocus (true) ? red : ink);
            g.drawRect (juce::Rectangle<float> (0, 0, (float) w, (float) h), e.hasKeyboardFocus (true) ? 2.0f : 1.5f);
        }

        void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        {
            g.fillAll (canary);
            g.setColour (ink);
            g.drawRect (0, 0, w, h, 1);
        }
    };
}
