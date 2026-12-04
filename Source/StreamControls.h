/*
  ==============================================================================

    StreamControls.h

    How 3 points and Triangle make their sound, in a row of controls:

      Streams   each point has a noise and a filter of its own that never stop,
                and the sequence opens a smooth window on each in turn, so a
                point sounds the same however short its turn. Off, each hit is
                a new burst, with the panel's attack and release.
      overlap   how long a window is, in turns: at 1 a point ends as the next
                begins; at 2 each fades out as the next fades in.
      Frozen    a point's noise is the same stretch of noise every time.
      Flutter   every point sounds at once, each swelling and fading at a rate
                of its own, so they're heard apart without taking turns.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CalibrationPlayer.h"
#include "CalibrationSettings.h"

class StreamControls : public juce::Component
{
public:
    StreamControls (CalibrationPlayer& p, juce::ValueTree s) : player (p), state (s)
    {
        streamsButton.setTooltip ("Each point has a noise and a filter of its own that never stop, and a smooth window opens on each in turn: "
                                  "it comes up in the panel's Attack time and fades over the rest of its window. Off, each hit is a new burst, with the panel's attack and release.");
        frozenButton.setTooltip ("A point's noise is the same stretch of noise every time its window opens, so it sounds exactly the same each time. "
                                 "Very fast, the repeating can buzz.");
        flutterButton.setTooltip ("Every point sounds at once, each swelling and fading at a rate of its own (3 to 17 times a second), "
                                  "so they're heard apart, each in its place, without taking turns. Speed does nothing to it.");
        for (auto* button : { &streamsButton, &frozenButton, &flutterButton })
        {
            button->setClickingTogglesState (false);
            button->onClick = [this, button]
            {
                set (button == &streamsButton ? ! player.isStreamsOn() : player.isStreamsOn(), player.getStreamOverlap(),
                     button == &flutterButton ? ! player.isStreamFlutter() : player.isStreamFlutter(),
                     button == &frozenButton ? ! player.isStreamFrozen() : player.isStreamFrozen());
            };
            addAndMakeVisible (*button);
        }
        overlapSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        overlapSlider.setRange (CalibrationPlayer::minStreamOverlap, CalibrationPlayer::maxStreamOverlap, 0.1);
        overlapSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultStreamOverlap);
        overlapSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 78, 20);
        overlapSlider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + "x overlap"; };
        overlapSlider.setTooltip ("How long a point's window is, in turns: at 1 it ends as the next begins; at 2 each fades out as the next fades in; "
                                  "more, and several sound at once. Double-click for 2.");
        overlapSlider.onValueChange = [this] { set (player.isStreamsOn(), (float) overlapSlider.getValue(), player.isStreamFlutter(), player.isStreamFrozen()); };
        addAndMakeVisible (overlapSlider);
        refresh();
    }

    void refresh()
    {
        const bool on = player.isStreamsOn();
        streamsButton.setToggleState (on, juce::dontSendNotification);
        frozenButton.setToggleState (player.isStreamFrozen(), juce::dontSendNotification);
        flutterButton.setToggleState (player.isStreamFlutter(), juce::dontSendNotification);
        frozenButton.setEnabled (on);
        flutterButton.setEnabled (on);
        overlapSlider.setEnabled (on && ! player.isStreamFlutter());
        overlapSlider.setValue (player.getStreamOverlap(), juce::dontSendNotification);
        overlapSlider.updateText();
    }

    void visibilityChanged() override { refresh(); }

    void resized() override
    {
        auto row = getLocalBounds();
        streamsButton.setBounds (row.removeFromLeft (70));
        row.removeFromLeft (6);
        overlapSlider.setBounds (row.removeFromLeft (std::min (220, std::max (120, row.getWidth() - 160))));
        row.removeFromLeft (6);
        frozenButton.setBounds (row.removeFromLeft (64));
        row.removeFromLeft (6);
        flutterButton.setBounds (row.removeFromLeft (64));
    }

private:
    void set (bool on, float overlap, bool flutter, bool frozen)
    {
        CalibrationSettings::setStreams (state, player, on, overlap, flutter, frozen);
        refresh();
    }

    CalibrationPlayer& player;
    juce::ValueTree state;
    juce::TextButton streamsButton { "Streams" }, frozenButton { "Frozen" }, flutterButton { "Flutter" };
    juce::Slider overlapSlider;
};
