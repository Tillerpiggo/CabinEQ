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
        prism = (bool) state.getProperty (idPrism, false);
        edgeMask = (int) state.getProperty (idEdges, 63);
        prismLength = juce::jlimit (minPrismLength, maxPrismLength, (float) state.getProperty (idPrismLength, defaultPrismLength));
        prismButton.setClickingTogglesState (false);
        prismButton.setToggleState (prism, juce::dontSendNotification);
        prismButton.setTooltip ("A tetrahedron: a fourth corner behind the triangle's middle, and so three more faces. Each face plays as the triangle does, "
                                "its three corners and the middles of its edges: the triangle, then the three behind it. Tilted, the fourth corner's off to the side as well.");
        prismButton.onClick = [this]
        {
            prism = ! prism;
            state.setProperty (idPrism, prism, nullptr);
            prismButton.setToggleState (prism, juce::dontSendNotification);
            prismLengthSlider.setVisible (prism);
            apply();
            repaint();
        };
        addAndMakeVisible (prismButton);
        prismLengthSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        prismLengthSlider.setRange (minPrismLength, maxPrismLength, 0.01);
        prismLengthSlider.setValue (prismLength, juce::dontSendNotification);
        prismLengthSlider.setDoubleClickReturnValue (true, defaultPrismLength);
        prismLengthSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 96, 20);
        prismLengthSlider.textFromValueFunction = [] (double v) { return juce::String (v * (double) CalibrationPlayer::depthDbPerField, 1) + " dB deep"; };
        prismLengthSlider.updateText();
        prismLengthSlider.setTooltip ("How far behind the triangle the fourth corner is: flat, that many dB quieter. Double-click for 6 dB.");
        prismLengthSlider.onValueChange = [this]
        {
            prismLength = (float) prismLengthSlider.getValue();
            state.setProperty (idPrismLength, prismLength, nullptr);
            apply (false);
            repaint();
        };
        addChildComponent (prismLengthSlider);
        prismLengthSlider.setVisible (prism);
    }

    void resized() override
    {
        auto bottom = getLocalBounds().reduced (10, 0).removeFromBottom (72);
        auto row = bottom.removeFromTop (24);
        prismButton.setBounds (row.removeFromLeft (96));
        row.removeFromLeft (6);
        prismLengthSlider.setBounds (row.removeFromLeft (std::min (260, row.getWidth())));
        bottom.removeFromTop (4);
        streamControls.setBounds (bottom.removeFromTop (24));
    }

    /// How many points play: the triangle's six, or as a tetrahedron, six for each of its four faces
    int count() const { return prism ? 24 : 6; }

    /// A place on the field (y up), and how far toward you it is, in fields
    struct Place
    {
        juce::Point<float> field;
        float depth;
    };
    /// One of its corners (0 to 2, clockwise from the first), or the tetrahedron's fourth, behind the triangle's middle.
    /// Tilted, the triangle's narrower the further it's turned about its upright and shorter about its level, its top
    /// (and its right) come forward, and the fourth corner's off to the side as well as behind.
    Place vertex (int which) const
    {
        const float sx = std::sin (tiltX), sy = std::sin (tiltY);
        if (which >= 3)
            return { centre + juce::Point<float> (sy, sx) * prismLength, -prismLength * std::sqrt (std::max (0.0f, 1.0f - sx * sx - sy * sy)) };
        const float at = angle + juce::MathConstants<float>::twoPi * (float) which / 3.0f; // from straight up, clockwise
        const auto flat = juce::Point<float> (std::sin (at), std::cos (at)) * radius;
        return { centre + juce::Point<float> (flat.x * std::cos (tiltY), flat.y * std::cos (tiltX)), flat.y * sx + flat.x * sy };
    }
    /// One of the points it plays, six to a face: a corner, the middle of the edge after it, the next corner, and so
    /// on. The first face is the triangle; the tetrahedron's other three each have one of its edges and the fourth corner.
    Place place (int index) const
    {
        static constexpr int faces[4][3] { { 0, 1, 2 }, { 0, 1, 3 }, { 1, 2, 3 }, { 2, 0, 3 } };
        const auto& face = faces[juce::jlimit (0, 3, index / 6)];
        const int along = index % 6;
        const auto first = vertex (face[along / 2]);
        if (along % 2 == 0)
            return first;
        const auto next = vertex (face[(along / 2 + 1) % 3]);
        return { (first.field + next.field) * 0.5f, 0.5f * (first.depth + next.depth) };
    }
    juce::Point<float> point (int index) const { return place (index).field; }
    float depth (int index) const { return place (index).depth; }

    /// Its lines: the triangle's three edges, and the tetrahedron's three to its fourth corner. Each is clicked on or off.
    static constexpr int edges[6][2] { { 0, 1 }, { 1, 2 }, { 2, 0 }, { 0, 3 }, { 1, 3 }, { 2, 3 } };
    int edgeCount() const { return prism ? 6 : 3; }
    bool edgePlays (int edge) const { return ((edgeMask >> edge) & 1) != 0; }
    bool allEdgesPlay() const
    {
        for (int edge = 0; edge < edgeCount(); ++edge)
            if (! edgePlays (edge))
                return false;
        return true;
    }
    struct Played
    {
        Place place;
        bool corner;
    };
    /// What plays, in order. With every line on, face by face, as ever. With some off, the lines that are on, one
    /// after another: an end, its middle, its other end (once, where the next line starts from it).
    std::vector<Played> played() const
    {
        std::vector<Played> list;
        if (allEdgesPlay())
        {
            for (int i = 0; i < count(); ++i)
                list.push_back ({ place (i), i % 2 == 0 });
            return list;
        }
        int first = -1, last = -1, lines = 0;
        for (int edge = 0; edge < edgeCount(); ++edge)
        {
            if (! edgePlays (edge))
                continue;
            const auto from = vertex (edges[edge][0]), to = vertex (edges[edge][1]);
            if (edges[edge][0] != last)
                list.push_back ({ from, true });
            if (first < 0)
                first = edges[edge][0];
            list.push_back ({ { (from.field + to.field) * 0.5f, 0.5f * (from.depth + to.depth) }, false });
            list.push_back ({ to, true });
            last = edges[edge][1];
            ++lines;
        }
        if (lines > 1 && last == first)
            list.pop_back(); // round to where it began: that corner once
        return list;
    }

    /// Gives the player its points; restarting plays from the first
    void apply (bool restart = true)
    {
        std::vector<CalibrationPlayer::SequenceBurst> bursts;
        for (const auto& playing : played())
        {
            const auto at = playing.place.field;
            CalibrationPlayer::SequenceBurst burst;
            burst.pan = juce::jlimit (0.0f, 1.0f, at.x);
            burst.cutoff = CalibrationPlayer::Square::cutoffAt (juce::jlimit (0.0f, 1.0f, at.y), player.getHeights());
            burst.levelDb = CalibrationPlayer::depthDbPerField * playing.place.depth; // nearer is louder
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
        // Its lines: the ones that play brighter when some are off
        const bool all = allEdgesPlay();
        for (int edge = 0; edge < edgeCount(); ++edge)
        {
            const bool plays = edgePlays (edge), front = edge < 3;
            g.setColour (! plays ? Theme::accent.withAlpha (0.18f) : all ? Theme::accent.withAlpha (front ? 0.6f : 0.35f) : Theme::accentBright.withAlpha (0.9f));
            g.drawLine ({ toView (vertex (edges[edge][0]).field), toView (vertex (edges[edge][1]).field) }, plays && ! all ? 2.0f : front ? 1.4f : 1.0f);
        }

        const auto drawDot = [&] (const Place& at, bool corner, bool isCurrent, float alpha)
        {
            const float size = (corner ? 14.0f : 11.0f) * juce::jlimit (0.6f, 1.6f, 1.0f + 1.2f * at.depth); // nearer is bigger
            const auto dot = juce::Rectangle<float> (size, size).withCentre (toView (at.field));
            if (isCurrent)
            {
                g.setColour (Theme::accent.withAlpha (0.3f));
                g.fillEllipse (dot.expanded (size * 0.45f));
            }
            g.setColour ((isCurrent ? Theme::accentBright : corner ? Theme::raisedHover.brighter (0.3f) : Theme::raisedHover.brighter (0.1f)).withAlpha (alpha));
            g.fillEllipse (dot);
        };
        if (! all) // every corner and middle faintly, so the lines that are off can be seen
            for (int i = 0; i < count(); ++i)
                drawDot (place (i), i % 2 == 0, false, 0.3f);
        const auto list = played();
        const int sounding = player.isPlaying() ? player.getCurrentPosition() : -1;
        for (int pass = 0; pass < 2; ++pass) // the one that's playing last, on top of any at the same place
            for (int i = (int) list.size() - 1; i >= 0; --i)
                if ((i == sounding) == (pass == 1))
                    drawDot (list[(size_t) i].place, list[(size_t) i].corner, i == sounding, 1.0f);

        g.setColour (Theme::textDim);
        g.setFont (Theme::font (11.0f));
        if (std::abs (tiltX) > 0.01f || std::abs (tiltY) > 0.01f)
            g.drawText ("Tilted " + juce::String (juce::roundToInt (juce::radiansToDegrees (tiltX))) + " deg top forward, "
                            + juce::String (juce::roundToInt (juce::radiansToDegrees (tiltY))) + " deg right forward", fieldArea().reduced (6.0f).removeFromTop (14.0f), juce::Justification::topRight);
        g.drawText ("Drag inside to move it, a corner to resize and turn it; Alt-drag tilts it in depth (double-click: flat). Click a line to turn it off or on.",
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

    void mouseUp (const juce::MouseEvent& event) override
    {
        if (! event.mouseWasDraggedSinceMouseDown() && dragging <= 1 && ! event.mods.isAltDown())
        {
            // A click on a line: it's off, or on again. Never none: then they're all on.
            int nearest = -1;
            float best = 7.0f;
            for (int edge = 0; edge < edgeCount(); ++edge)
            {
                juce::Point<float> onLine;
                const juce::Line<float> line (toView (vertex (edges[edge][0]).field), toView (vertex (edges[edge][1]).field));
                if (const float distance = line.getDistanceFromPoint (event.position, onLine); distance <= best)
                    best = distance, nearest = edge;
            }
            if (nearest >= 0)
            {
                edgeMask ^= 1 << nearest;
                bool any = false;
                for (int edge = 0; edge < edgeCount(); ++edge)
                    any |= edgePlays (edge);
                if (! any)
                    edgeMask = 63;
                state.setProperty (idEdges, edgeMask, nullptr);
                apply();
            }
        }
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
    const juce::Identifier idX { "calibrationTriangleX" }, idY { "calibrationTriangleY" }, idRadius { "calibrationTriangleRadius" }, idAngle { "calibrationTriangleAngle" },
                           idTiltX { "calibrationTriangleTiltX" }, idTiltY { "calibrationTriangleTiltY" },
                           idPrism { "calibrationTrianglePrism" }, idEdges { "calibrationTriangleEdges" }, idPrismLength { "calibrationTrianglePrismLength" };
    juce::Point<float> centre { 0.5f, 0.5f }, grab;
    float radius = defaultRadius, angle = 0.0f; // its corners' distance from its middle; how far its first corner's turned from straight up, clockwise
    static constexpr float maxTilt = 1.4f; // about 80 degrees
    float tiltX = 0.0f, tiltY = 0.0f, tiltFromX = 0.0f, tiltFromY = 0.0f; // how far its top's turned toward you, and its right
    int dragging = 0; // 1: the whole of it; 2 to 4: a corner; 5: tilting
    int shown = -1;
    static constexpr float minPrismLength = 0.05f, maxPrismLength = 1.0f, defaultPrismLength = 1.0f / 3.0f; // in fields: 18 dB each
    bool prism = false;
    int edgeMask = 63; // which of its lines play: a bit each
    float prismLength = defaultPrismLength;
    juce::TextButton prismButton { "Tetrahedron" };
    juce::Slider prismLengthSlider;
    StreamControls streamControls { player, state };
};
