/*
  ==============================================================================

    FinderView.h

    The calibration panel's "Finder" mode, a frequency finder: five sine tones
    round a centre frequency, evenly spaced in log frequency (the same ratio
    between each and the next), all in the middle. It plays the top one, the
    bottom one, the one below the top, the one above the bottom, then the
    centre, round and round. The centre and the spacing are set here; how fast
    and how loud are the panel's Speed and Volume.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CalibrationPlayer.h"
#include "Theme.h"
#include "Format.h"

class FinderView : public juce::Component,
                   private juce::Timer
{
public:
    static constexpr int tones = 5;
    static constexpr float minCentre = 20.0f, maxCentre = 20000.0f, defaultCentre = 1000.0f;
    static constexpr float minSpacing = 0.01f, maxSpacing = 2.0f, defaultSpacing = 0.25f; // octaves from each tone to the next

    FinderView (CalibrationPlayer& p, juce::ValueTree s) : player (p), state (s)
    {
        centre = juce::jlimit (minCentre, maxCentre, (float) state.getProperty (idCentre, defaultCentre));
        spacing = juce::jlimit (minSpacing, maxSpacing, (float) state.getProperty (idSpacing, defaultSpacing));

        centreSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        centreSlider.setRange (minCentre, maxCentre, 0.1);
        centreSlider.setSkewFactorFromMidPoint (632.0);
        centreSlider.setValue (centre, juce::dontSendNotification);
        centreSlider.setDoubleClickReturnValue (true, defaultCentre);
        centreSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 90, 20);
        centreSlider.textFromValueFunction = [] (double v) { return juce::String (v, v < 1000.0 ? 1 : 0) + " Hz"; };
        centreSlider.updateText();
        centreSlider.setTooltip ("The centre tone's frequency: the other four are either side of it. Double-click for 1 kHz.");
        centreSlider.onValueChange = [this]
        {
            centre = (float) centreSlider.getValue();
            state.setProperty (idCentre, centre, nullptr);
            apply (false);
            repaint();
        };
        addAndMakeVisible (centreSlider);

        spacingSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        spacingSlider.setRange (minSpacing, maxSpacing, 0.005);
        spacingSlider.setSkewFactorFromMidPoint (0.25);
        spacingSlider.setValue (spacing, juce::dontSendNotification);
        spacingSlider.setDoubleClickReturnValue (true, defaultSpacing);
        spacingSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 90, 20);
        spacingSlider.textFromValueFunction = [] (double v) { return juce::String (v, 3) + " oct"; };
        spacingSlider.updateText();
        spacingSlider.setTooltip ("How far each tone is from the next, in octaves: the same ratio between each pair. Double-click for a quarter of an octave.");
        spacingSlider.onValueChange = [this]
        {
            spacing = (float) spacingSlider.getValue();
            state.setProperty (idSpacing, spacing, nullptr);
            apply (false);
            repaint();
        };
        addAndMakeVisible (spacingSlider);

        for (auto [label, text] : { std::pair { &centreLabel, "Centre" }, std::pair { &spacingLabel, "Spacing" } })
        {
            label->setText (text, juce::dontSendNotification);
            label->setFont (Theme::font (12.0f));
            label->setColour (juce::Label::textColourId, Theme::textDim);
            addAndMakeVisible (*label);
        }
    }

    /// A tone's frequency: 0 is the bottom one, 4 the top
    double frequency (int tone) const
    {
        return juce::jlimit (20.0, 20000.0, (double) centre * std::pow (2.0, (double) spacing * (double) (tone - tones / 2)));
    }

    /// Gives the player its tones in the order they play; restarting plays from the top one
    void apply (bool restart = true)
    {
        std::vector<CalibrationPlayer::SequenceBurst> bursts;
        for (int tone : order)
        {
            CalibrationPlayer::SequenceBurst burst;
            burst.pan = 0.5f;
            burst.cutoff = frequency (tone);
            burst.levelDb = 0.0f;
            bursts.push_back (burst);
        }
        player.setSequence (bursts, restart);
    }

    void visibilityChanged() override
    {
        if (isVisible())
            startTimerHz (30);
        else
            stopTimer();
    }

    void resized() override
    {
        auto bottom = getLocalBounds().reduced (10, 0).removeFromBottom (60);
        for (auto [label, slider] : { std::pair { &centreLabel, &centreSlider }, std::pair { &spacingLabel, &spacingSlider } })
        {
            auto row = bottom.removeFromTop (26);
            label->setBounds (row.removeFromLeft (60));
            slider->setBounds (row.removeFromLeft (std::min (460, row.getWidth())));
            bottom.removeFromTop (4);
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto field = getLocalBounds().toFloat().reduced (10.0f, 6.0f);
        field.removeFromBottom (66.0f);
        g.setColour (Theme::border.withAlpha (0.9f));
        g.drawRoundedRectangle (field, 4.0f, 1.0f);

        // The tones up the middle, by log frequency: 20 Hz at the bottom, 20 kHz at the top
        const int sounding = shown >= 0 && shown < tones ? order[(size_t) shown] : -1;
        for (int tone = 0; tone < tones; ++tone)
        {
            const double hz = frequency (tone);
            const float y = field.getBottom() - field.getHeight() * (float) (std::log (hz / 20.0) / std::log (1000.0));
            const bool isCurrent = tone == sounding;
            const float radius = isCurrent ? 7.0f : 5.0f;
            const juce::Point<float> at { field.getCentreX(), y };
            if (isCurrent)
            {
                g.setColour (Theme::accent.withAlpha (0.3f));
                g.fillEllipse (juce::Rectangle<float> (radius * 3.6f, radius * 3.6f).withCentre (at));
            }
            g.setColour (isCurrent ? Theme::accentBright : tone == tones / 2 ? Theme::text : Theme::raisedHover.brighter (0.15f));
            g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (at));
            g.setColour (isCurrent ? Theme::text : Theme::textDim);
            g.setFont (Theme::font (11.0f));
            // Left and right in turn, so close ones' can still be read
            const auto text = juce::String (hz, hz < 1000.0 ? 1 : 0) + " Hz";
            if (tone % 2 == 0)
                g.drawText (text, juce::Rectangle<float> (120.0f, 14.0f).withPosition (at.x + 14.0f, y - 7.0f), juce::Justification::centredLeft, false);
            else
                g.drawText (text, juce::Rectangle<float> (120.0f, 14.0f).withPosition (at.x - 134.0f, y - 7.0f), juce::Justification::centredRight, false);
        }
    }

private:
    void timerCallback() override
    {
        if (const int now = player.isPlaying() ? player.getCurrentPosition() : -1; now != shown)
        {
            shown = now;
            repaint();
        }
    }

    CalibrationPlayer& player;
    juce::ValueTree state;
    float centre = defaultCentre, spacing = defaultSpacing;
    int shown = -1; // which of the round's is sounding
    // The top, the bottom, the one below the top, the one above the bottom, the centre
    static constexpr std::array<int, tones> order { 4, 0, 3, 1, 2 };
    juce::Slider centreSlider, spacingSlider;
    juce::Label centreLabel, spacingLabel;
    const juce::Identifier idCentre { "calibrationFinderCentre" }, idSpacing { "calibrationFinderSpacing" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FinderView)
};
