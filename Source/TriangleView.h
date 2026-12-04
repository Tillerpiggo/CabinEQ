/*
  ==============================================================================

    TriangleView.h

    The calibration panel's "Triangle" mode: a triangle on the field (across is
    pan, up is height, the low cut), played as six points clockwise round and
    round: a corner, the middle of the edge after it, the next corner, and so
    on. Its sides are equal on the field. Drag inside it to move it; drag a
    corner to resize and turn it, the corner following the mouse about the
    triangle's middle. Alt-drag tilts it in depth: what comes toward you is
    louder, and it looks narrower or shorter.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CalibrationPlayer.h"
#include "Theme.h"
#include "StreamControls.h"

class TriangleView : public juce::Component,
                     private juce::Timer
{
public:
    static constexpr float minRadius = 0.03f, maxRadius = 0.75f, defaultRadius = 0.3f;

    TriangleView (CalibrationPlayer& p, juce::ValueTree s) : player (p), state (s)
    {
        centre = { juce::jlimit (0.0f, 1.0f, (float) state.getProperty (idX, 0.5f)), juce::jlimit (0.0f, 1.0f, (float) state.getProperty (idY, 0.5f)) };
        radius = juce::jlimit (minRadius, maxRadius, (float) state.getProperty (idRadius, defaultRadius));
        angle = (float) state.getProperty (idAngle, 0.0f);
        tiltX = juce::jlimit (-maxTilt, maxTilt, (float) state.getProperty (idTiltX, 0.0f));
        tiltY = juce::jlimit (-maxTilt, maxTilt, (float) state.getProperty (idTiltY, 0.0f));
        addAndMakeVisible (streamControls);
    }

    void resized() override { streamControls.setBounds (getLocalBounds().reduced (10, 0).removeFromBottom (44).removeFromTop (24)); }

    /// One of its six points, flat: where it is from the triangle's middle, in the triangle's own plane (y up). The
    /// even ones are its corners, clockwise from the first; the odd ones the middles of the edges between
    juce::Point<float> flat (int index) const
    {
        const auto corner = [this] (int which)
        {
            const float at = angle + juce::MathConstants<float>::twoPi * (float) which / 3.0f; // from straight up, clockwise
            return juce::Point<float> (std::sin (at), std::cos (at)) * radius;
        };
        const auto first = corner (index / 2);
        return index % 2 == 0 ? first : (first + corner (index / 2 + 1)) * 0.5f;
    }
    /// Where it is on the field, tilted: narrower the further the triangle's turned about its upright, shorter about its level
    juce::Point<float> point (int index) const
    {
        const auto at = flat (index);
        return centre + juce::Point<float> (at.x * std::cos (tiltY), at.y * std::cos (tiltX));
    }
    /// How far toward you it is, in fields: tilted, its top (and its right) come forward
    float depth (int index) const
    {
        const auto at = flat (index);
        return at.y * std::sin (tiltX) + at.x * std::sin (tiltY);
    }

    /// Gives the player its six points; restarting plays from the first corner
    void apply (bool restart = true)
    {
        std::vector<CalibrationPlayer::SequenceBurst> bursts;
        for (int i = 0; i < 6; ++i)
        {
            const auto at = point (i);
            CalibrationPlayer::SequenceBurst burst;
            burst.pan = juce::jlimit (0.0f, 1.0f, at.x);
            burst.cutoff = CalibrationPlayer::Square::cutoffAt (juce::jlimit (0.0f, 1.0f, at.y), player.getHeights());
            burst.levelDb = CalibrationPlayer::depthDbPerField * depth (i); // nearer is louder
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

        juce::Path shape;
        shape.startNewSubPath (toView (point (0)));
        shape.lineTo (toView (point (2)));
        shape.lineTo (toView (point (4)));
        shape.closeSubPath();
        g.setColour (Theme::accent.withAlpha (dragging == 1 ? 0.16f : 0.08f));
        g.fillPath (shape);
        g.setColour (Theme::accent.withAlpha (0.6f));
        g.strokePath (shape, juce::PathStrokeType (1.4f));

        const int sounding = player.isPlaying() ? player.getCurrentPosition() : -1;
        for (int i = 0; i < 6; ++i)
        {
            const bool corner = i % 2 == 0, isCurrent = i == sounding;
            const float size = (corner ? 14.0f : 11.0f) * juce::jlimit (0.6f, 1.6f, 1.0f + 1.2f * depth (i)); // nearer is bigger
            const auto dot = juce::Rectangle<float> (size, size).withCentre (toView (point (i)));
            if (isCurrent)
            {
                g.setColour (Theme::accent.withAlpha (0.3f));
                g.fillEllipse (dot.expanded (size * 0.45f));
            }
            g.setColour (isCurrent ? Theme::accentBright : corner ? Theme::raisedHover.brighter (0.3f) : Theme::raisedHover.brighter (0.1f));
            g.fillEllipse (dot);
        }

        g.setColour (Theme::textDim);
        g.setFont (Theme::font (11.0f));
        if (std::abs (tiltX) > 0.01f || std::abs (tiltY) > 0.01f)
            g.drawText ("Tilted " + juce::String (juce::roundToInt (juce::radiansToDegrees (tiltX))) + " deg top forward, "
                            + juce::String (juce::roundToInt (juce::radiansToDegrees (tiltY))) + " deg right forward", fieldArea().reduced (6.0f).removeFromTop (14.0f), juce::Justification::topRight);
        g.drawText ("Drag inside the triangle to move it, a corner to resize and turn it; Alt-drag to tilt it in depth (nearer is louder). Double-click to lay it flat.",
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
        for (int corner = 0; corner < 3; ++corner)
            if (event.position.getDistanceFrom (toView (point (corner * 2))) <= 12.0f)
                dragging = 2 + corner;
        if (dragging == 0)
        {
            juce::Path shape;
            shape.addTriangle (toView (point (0)), toView (point (2)), toView (point (4)));
            if (shape.contains (event.position) || event.position.getDistanceFrom (toView (centre)) <= 12.0f)
            {
                dragging = 1;
                grab = toField (event.position) - centre; // so it doesn't jump to the mouse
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
            // Up turns its top toward you, right its right: a quarter turn for 190 pixels, snapping gently to flat
            const auto snapped = [] (float tilt) { return std::abs (tilt) < juce::degreesToRadians (4.0f) ? 0.0f : juce::jlimit (-maxTilt, maxTilt, tilt); };
            tiltX = snapped (tiltFromX - (float) event.getDistanceFromDragStartY() / 120.0f);
            tiltY = snapped (tiltFromY + (float) event.getDistanceFromDragStartX() / 120.0f);
        }
        else if (dragging == 1)
        {
            centre = { juce::jlimit (0.0f, 1.0f, at.x - grab.x), juce::jlimit (0.0f, 1.0f, at.y - grab.y) };
        }
        else
        {
            // The corner to the mouse, about the middle: how far out it is, and which way
            const auto shown = at - centre;
            const juce::Point<float> out (shown.x / std::max (0.2f, std::cos (tiltY)), shown.y / std::max (0.2f, std::cos (tiltX))); // as it is flat
            radius = juce::jlimit (minRadius, maxRadius, out.getDistanceFromOrigin());
            if (out.getDistanceFromOrigin() > 1.0e-4f)
                angle = std::atan2 (out.x, out.y) - juce::MathConstants<float>::twoPi * (float) (dragging - 2) / 3.0f;
        }
        state.setProperty (idX, centre.x, nullptr);
        state.setProperty (idY, centre.y, nullptr);
        state.setProperty (idRadius, radius, nullptr);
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
        apply (false); // the heights may have changed
        if (const int now = player.isPlaying() ? player.getCurrentPosition() : -1; now != shown)
        {
            shown = now;
            repaint();
        }
    }

    juce::Rectangle<float> fieldArea() const { return getLocalBounds().toFloat().reduced (10.0f, 6.0f).withTrimmedBottom (46.0f); }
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
    const juce::Identifier idX { "calibrationTriangleX" }, idY { "calibrationTriangleY" }, idRadius { "calibrationTriangleRadius" }, idAngle { "calibrationTriangleAngle" },
                           idTiltX { "calibrationTriangleTiltX" }, idTiltY { "calibrationTriangleTiltY" };
    juce::Point<float> centre { 0.5f, 0.5f }, grab;
    float radius = defaultRadius, angle = 0.0f; // its corners' distance from its middle; how far its first corner's turned from straight up, clockwise
    static constexpr float maxTilt = 1.4f; // about 80 degrees
    float tiltX = 0.0f, tiltY = 0.0f, tiltFromX = 0.0f, tiltFromY = 0.0f; // how far its top's turned toward you, and its right
    int dragging = 0; // 1: the whole of it; 2 to 4: a corner; 5: tilting
    int shown = -1;
    StreamControls streamControls { player, state };
};
