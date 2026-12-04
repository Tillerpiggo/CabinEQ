/*
  ==============================================================================

    RightAngleView.h

    The calibration panel's "Right angle" mode: two straight legs meeting at a
    right angle on the field (across is pan, up is height, the low cut), each
    with as many evenly spaced points as you ask for. It plays from the end of
    one leg in to the corner, out along the other to its end, and back again.
    The angle's a right angle as it's drawn, whatever the field's shape.

    Drag the corner (or a leg) to move it. Drag a leg's end to turn it and set
    that leg's length: the end follows the mouse, the other leg staying square
    to it.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CalibrationPlayer.h"
#include "Theme.h"
#include "StreamControls.h"

class RightAngleView : public juce::Component,
                       private juce::Timer
{
public:
    static constexpr float minLength = 0.05f, maxLength = 2.0f, defaultLength = 0.5f; // in field heights
    static constexpr int minPoints = 2, maxPoints = 16, defaultPoints = 6;

    RightAngleView (CalibrationPlayer& p, juce::ValueTree s) : player (p), state (s)
    {
        corner = { juce::jlimit (0.0f, 1.0f, (float) state.getProperty (idX, 0.3f)), juce::jlimit (0.0f, 1.0f, (float) state.getProperty (idY, 0.25f)) };
        lengths[0] = juce::jlimit (minLength, maxLength, (float) state.getProperty (idLengthA, defaultLength));
        lengths[1] = juce::jlimit (minLength, maxLength, (float) state.getProperty (idLengthB, defaultLength));
        angle = (float) state.getProperty (idAngle, 0.0f);
        points = juce::jlimit (minPoints, maxPoints, (int) state.getProperty (idPoints, defaultPoints));
        tiltX = juce::jlimit (-maxTilt, maxTilt, (float) state.getProperty (idTiltX, 0.0f));
        tiltY = juce::jlimit (-maxTilt, maxTilt, (float) state.getProperty (idTiltY, 0.0f));

        pointsSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        pointsSlider.setRange (minPoints, maxPoints, 1.0);
        pointsSlider.setValue (points, juce::dontSendNotification);
        pointsSlider.setDoubleClickReturnValue (true, defaultPoints);
        pointsSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 96, 20);
        pointsSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " a leg"; };
        pointsSlider.updateText();
        pointsSlider.setTooltip ("How many points each leg has, evenly spaced, its end and the corner among them (the corner's shared). Double-click for 6.");
        pointsSlider.onValueChange = [this]
        {
            points = (int) pointsSlider.getValue();
            state.setProperty (idPoints, points, nullptr);
            apply();
            repaint();
        };
        addAndMakeVisible (pointsSlider);
        bunch = juce::jlimit (minBunch, maxBunch, (float) state.getProperty (idBunch, defaultBunch));
        bunchSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        bunchSlider.setRange (minBunch, maxBunch, 0.1);
        bunchSlider.setValue (bunch, juce::dontSendNotification);
        bunchSlider.setDoubleClickReturnValue (true, defaultBunch);
        bunchSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 96, 20);
        bunchSlider.textFromValueFunction = [] (double v) { return v < 1.05 ? juce::String ("even") : juce::String (v, 1) + "x at corner"; };
        bunchSlider.updateText();
        bunchSlider.setTooltip ("How much the points bunch toward the corner: at 1 they're evenly spaced; higher, they're closer together near the corner "
                                "and further apart toward the legs' ends. Double-click for 2.");
        bunchSlider.onValueChange = [this]
        {
            bunch = (float) bunchSlider.getValue();
            state.setProperty (idBunch, bunch, nullptr);
            apply (false);
            repaint();
        };
        addAndMakeVisible (bunchSlider);
        addAndMakeVisible (streamControls);
    }

    void resized() override
    {
        auto bottom = getLocalBounds().reduced (10, 0).removeFromBottom (72);
        auto row = bottom.removeFromTop (24);
        pointsSlider.setBounds (row.removeFromLeft (std::min (260, row.getWidth() / 2)));
        row.removeFromLeft (10);
        bunchSlider.setBounds (row.removeFromLeft (std::min (280, row.getWidth())));
        bottom.removeFromTop (4);
        streamControls.setBounds (bottom.removeFromTop (24));
    }

    /// How many places there are: both legs', the corner once
    int placeCount() const { return 2 * points - 1; }
    /// One of them, on the field (y up): from the first leg's end in to the corner, then out along the second
    juce::Point<float> place (int index) const
    {
        const int leg = index < points ? 0 : 1;
        const float out = outAlong (leg == 0 ? points - 1 - index : index - (points - 1));
        return fromSquare (toSquare (corner) + tilted (direction (leg) * (lengths[leg] * out)));
    }
    /// How far out along its leg a point is, 0 at the corner and 1 at the leg's end: the points bunched toward the
    /// corner, each gap out from it bigger than the last
    float outAlong (int fromCorner) const { return std::pow ((float) fromCorner / (float) (points - 1), bunch); }
    /// How far toward you a place is, in field heights: tilted, what's above the corner (and what's right of it) comes forward
    float depth (int index) const
    {
        const int leg = index < points ? 0 : 1;
        const float out = outAlong (leg == 0 ? points - 1 - index : index - (points - 1));
        const auto flat = direction (leg) * (lengths[leg] * out);
        return flat.y * std::sin (tiltX) + flat.x * std::sin (tiltY);
    }
    /// Which place a burst of the round is at: there, and back again
    int placeOf (int burst) const { return burst < placeCount() ? burst : 2 * (placeCount() - 1) - burst; }

    /// Gives the player its points, there and back; restarting plays from the first leg's end
    void apply (bool restart = true)
    {
        std::vector<CalibrationPlayer::SequenceBurst> bursts;
        const int count = placeCount();
        for (int i = 0; i < 2 * count - 2; ++i)
        {
            const auto at = place (placeOf (i));
            CalibrationPlayer::SequenceBurst burst;
            burst.pan = juce::jlimit (0.0f, 1.0f, at.x);
            burst.cutoff = CalibrationPlayer::Square::cutoffAt (juce::jlimit (0.0f, 1.0f, at.y), player.getHeights());
            burst.levelDb = CalibrationPlayer::depthDbPerField * depth (placeOf (i)); // nearer is louder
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

    void paint (juce::Graphics& g) override
    {
        const auto field = fieldArea();
        g.setColour (Theme::border.withAlpha (0.9f));
        g.drawRoundedRectangle (field, 4.0f, 1.0f);
        g.setColour (Theme::border.withAlpha (0.4f));
        g.drawLine (field.getCentreX(), field.getY(), field.getCentreX(), field.getBottom(), 1.0f);
        g.drawLine (field.getX(), field.getCentreY(), field.getRight(), field.getCentreY(), 1.0f);

        {
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (field.expanded (8.0f).toNearestInt());
            const auto at = toView (corner);
            g.setColour (Theme::accent.withAlpha (0.6f));
            for (int leg = 0; leg < 2; ++leg)
                g.drawLine ({ at, toView (end (leg)) }, 1.4f);
            // The little square that says it's a right angle
            const auto a = toView (fromSquare (toSquare (corner) + tilted (direction (0) * 0.04f))), b = toView (fromSquare (toSquare (corner) + tilted (direction (1) * 0.04f)));
            g.setColour (Theme::accent.withAlpha (0.4f));
            g.drawLine ({ a, a + (b - at) }, 1.0f);
            g.drawLine ({ b, b + (a - at) }, 1.0f);

            const int sounding = player.isPlaying() ? placeOf (juce::jlimit (0, 2 * placeCount() - 3, player.getCurrentPosition())) : -1;
            for (int i = 0; i < placeCount(); ++i)
            {
                const bool handle = i == 0 || i == points - 1 || i == placeCount() - 1, isCurrent = i == sounding;
                const float size = (handle ? 13.0f : 9.0f) * juce::jlimit (0.6f, 1.6f, 1.0f + 1.2f * depth (i)); // nearer is bigger
                const auto dot = juce::Rectangle<float> (size, size).withCentre (toView (place (i)));
                if (isCurrent)
                {
                    g.setColour (Theme::accent.withAlpha (0.3f));
                    g.fillEllipse (dot.expanded (size * 0.45f));
                }
                g.setColour (isCurrent ? Theme::accentBright : handle ? Theme::raisedHover.brighter (0.3f) : Theme::raisedHover.brighter (0.1f));
                g.fillEllipse (dot);
            }
        }

        g.setColour (Theme::textDim);
        g.setFont (Theme::font (11.0f));
        if (std::abs (tiltX) > 0.01f || std::abs (tiltY) > 0.01f)
            g.drawText ("Tilted " + juce::String (juce::roundToInt (juce::radiansToDegrees (tiltX))) + " deg top forward, "
                            + juce::String (juce::roundToInt (juce::radiansToDegrees (tiltY))) + " deg right forward", fieldArea().reduced (6.0f).removeFromTop (14.0f), juce::Justification::topRight);
        g.drawText ("Drag the corner (or a leg) to move it, a leg's end to turn it and set its length; Alt-drag tilts it in depth, nearer louder (double-click: flat).",
                    getLocalBounds().removeFromBottom (18).reduced (8, 0), juce::Justification::centredLeft, true);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        dragging = 0;
        if (event.mods.isAltDown())
        {
            dragging = 5;
            tiltFromX = tiltX;
            tiltFromY = tiltY;
            return;
        }
        for (int leg = 0; leg < 2; ++leg)
            if (event.position.getDistanceFrom (toView (end (leg))) <= 12.0f)
                dragging = 2 + leg;
        if (dragging == 0)
        {
            bool near = event.position.getDistanceFrom (toView (corner)) <= 12.0f;
            for (int leg = 0; leg < 2 && ! near; ++leg)
            {
                juce::Point<float> onLine;
                near = juce::Line<float> (toView (corner), toView (end (leg))).getDistanceFromPoint (event.position, onLine) <= 8.0f;
            }
            if (near)
            {
                dragging = 1;
                grab = toField (event.position) - corner; // so it doesn't jump to the mouse
            }
        }
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (dragging == 0)
            return;
        const auto at = toField (event.position);
        if (dragging == 5)
        {
            // Up turns what's above the corner toward you, right what's right of it: snapping gently to flat
            const auto snapped = [] (float tilt) { return std::abs (tilt) < juce::degreesToRadians (4.0f) ? 0.0f : juce::jlimit (-maxTilt, maxTilt, tilt); };
            tiltX = snapped (tiltFromX - (float) event.getDistanceFromDragStartY() / 120.0f);
            tiltY = snapped (tiltFromY + (float) event.getDistanceFromDragStartX() / 120.0f);
        }
        else if (dragging == 1)
        {
            corner = { juce::jlimit (0.0f, 1.0f, at.x - grab.x), juce::jlimit (0.0f, 1.0f, at.y - grab.y) };
        }
        else
        {
            // The leg's end to the mouse: how long the leg is, and which way; the other stays square to it
            const int leg = dragging - 2;
            const auto seen = toSquare (at) - toSquare (corner);
            const juce::Point<float> out (seen.x / std::max (0.2f, std::cos (tiltY)), seen.y / std::max (0.2f, std::cos (tiltX))); // as it is flat
            lengths[leg] = juce::jlimit (minLength, maxLength, out.getDistanceFromOrigin());
            if (out.getDistanceFromOrigin() > 1.0e-4f)
                angle = std::atan2 (out.x, out.y) - (leg == 1 ? juce::MathConstants<float>::halfPi : 0.0f);
        }
        state.setProperty (idX, corner.x, nullptr);
        state.setProperty (idY, corner.y, nullptr);
        state.setProperty (idLengthA, lengths[0], nullptr);
        state.setProperty (idLengthB, lengths[1], nullptr);
        state.setProperty (idAngle, angle, nullptr);
        state.setProperty (idTiltX, tiltX, nullptr);
        state.setProperty (idTiltY, tiltY, nullptr);
        apply (false); // it goes on from where it was
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        tiltX = tiltY = 0.0f;
        state.setProperty (idTiltX, 0.0f, nullptr);
        state.setProperty (idTiltY, 0.0f, nullptr);
        apply (false);
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        dragging = 0;
        repaint();
    }

private:
    void timerCallback() override
    {
        apply (false); // the heights, or the field's shape, may have changed
        if (const int now = player.isPlaying() ? player.getCurrentPosition() : -1; now != shown)
        {
            shown = now;
            repaint();
        }
    }

    /// The field with both its ways measured in its height, so a right angle there is one as it's drawn
    float aspect() const
    {
        const auto field = fieldArea();
        return field.getHeight() > 1.0f ? field.getWidth() / field.getHeight() : 1.0f;
    }
    juce::Point<float> toSquare (juce::Point<float> onField) const { return { onField.x * aspect(), onField.y }; }
    juce::Point<float> fromSquare (juce::Point<float> square) const { return { square.x / aspect(), square.y }; }
    /// Which way a leg goes from the corner: the first up, turned clockwise by the angle; the second a quarter turn on
    juce::Point<float> direction (int leg) const
    {
        const float at = angle + (leg == 1 ? juce::MathConstants<float>::halfPi : 0.0f);
        return { std::sin (at), std::cos (at) };
    }
    /// Tilted in depth, it's narrower the further it's turned about its upright, and shorter about its level
    juce::Point<float> tilted (juce::Point<float> flat) const { return { flat.x * std::cos (tiltY), flat.y * std::cos (tiltX) }; }
    juce::Point<float> end (int leg) const { return fromSquare (toSquare (corner) + tilted (direction (leg) * lengths[leg])); }

    juce::Rectangle<float> fieldArea() const { return getLocalBounds().toFloat().reduced (10.0f, 6.0f).withTrimmedBottom (74.0f); }
    juce::Point<float> toView (juce::Point<float> onField) const
    {
        const auto field = fieldArea();
        return { field.getX() + onField.x * field.getWidth(), field.getBottom() - onField.y * field.getHeight() };
    }
    juce::Point<float> toField (juce::Point<float> onView) const
    {
        const auto field = fieldArea();
        return { (onView.x - field.getX()) / field.getWidth(), (field.getBottom() - onView.y) / field.getHeight() };
    }

    CalibrationPlayer& player;
    juce::ValueTree state;
    const juce::Identifier idX { "calibrationAngleX" }, idY { "calibrationAngleY" }, idLengthA { "calibrationAngleLengthA" }, idLengthB { "calibrationAngleLengthB" },
                           idAngle { "calibrationAngleTurn" }, idPoints { "calibrationAnglePoints" }, idBunch { "calibrationAngleBunch" },
                           idTiltX { "calibrationAngleTiltX" }, idTiltY { "calibrationAngleTiltY" };
    juce::Point<float> corner { 0.3f, 0.25f }, grab;
    float lengths[2] { defaultLength, defaultLength }; // each leg's, in field heights
    float angle = 0.0f; // how far its first leg's turned from straight up, clockwise
    int points = defaultPoints; // on each leg
    static constexpr float maxTilt = 1.4f; // about 80 degrees
    float tiltX = 0.0f, tiltY = 0.0f, tiltFromX = 0.0f, tiltFromY = 0.0f; // how far what's above the corner's turned toward you, and what's right of it
    int dragging = 0; // 1: the whole of it; 2, 3: a leg's end; 5: tilting
    int shown = -1;
    static constexpr float minBunch = 1.0f, maxBunch = 4.0f, defaultBunch = 2.0f;
    float bunch = defaultBunch; // the power the points' spacing along a leg is raised to: 1 is even
    juce::Slider pointsSlider, bunchSlider;
    StreamControls streamControls { player, state };
};
