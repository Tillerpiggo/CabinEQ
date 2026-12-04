/*
  ==============================================================================

    ThreePointView.h

    The calibration panel's "3 points" mode: a few sounds at a time, heard and
    not shown, on a stage that's pan across, height up (the low cut) and depth
    (level: nearer is louder). What you hear you put right on the curve
    yourself; Next goes on to the next.

      Triangles   six triangles, each played as six points: a corner, the
                  middle of the side after it, the next corner, and so on. One
                  passes when every middle is heard on its side, halfway
                  between its corners. About 28% of the distortion is expected
                  to be left once all six pass.
      Lines       the 50 lines FreeLineTests.h chooses, each an end, its
                  halfway point, the other end, the halfway point.

    Each stands for its mirror image too: Mirror plays that instead. After the
    last it's the first again, another round: putting one right can bend the
    ones before it.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CalibrationPlayer.h"
#include "FreeLineTests.h"
#include "Theme.h"
#include "StreamControls.h"

class ThreePointView : public juce::Component
{
public:
    /// A place on the stage: across (0 left, 1 right), up (0 bottom, 1 top), deep (0 far, 1 near)
    struct Place
    {
        float across, up, deep;
        juce::String name;
    };
    struct Step
    {
        std::vector<Place> points; // in the order they play, round and round
        float percentLeft;         // the distortion expected to be left once this one and all before it pass
    };

    static constexpr float low = 0.1f, high = 0.9f, mid = 0.5f;
    static constexpr float depthSpanDb = 12.0f; // from the far side to the near

    /// A point of the chooser's space (each of horizontal, height and depth from -1 to 1, -1 being near), on the stage
    static Place place (const FreeLineTests::Point& point)
    {
        const auto number = [] (double v) { return juce::String (v, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); };
        return { low + (high - low) * 0.5f * (float) (point[0] + 1.0), low + (high - low) * 0.5f * (float) (point[1] + 1.0), 0.5f * (float) (1.0 - point[2]),
                 "(" + number (point[0]) + ", " + number (point[1]) + ", " + (point[2] < -0.5 ? "near" : point[2] > 0.5 ? "far" : "mid") + ")" };
    }

    /// The lines: an end, the halfway point, the other end, the halfway point
    static const std::vector<Step>& lines()
    {
        static const std::vector<Step> all = []
        {
            std::vector<Step> made;
            for (const auto& test : FreeLineTests::choose().tests)
                made.push_back ({ { place (test.a), place (test.m), place (test.b), place (test.m) }, (float) test.percentLeft });
            return made;
        }();
        return all;
    }

    /// The six triangles: each its corners and the middles of its sides, a corner, the middle of the side after it,
    /// the next corner, and so on. A side from near to far has its middle at mid depth.
    static const std::vector<Step>& triangles()
    {
        static const std::vector<Step> all = []
        {
            constexpr double near = -1.0, far = 1.0;
            struct Triangle { FreeLineTests::Point corners[3]; float percentLeft; };
            static const Triangle chosen[] {
                { { { -0.65, -0.35, near }, { -0.35, 0.65, far }, { 0.75, -0.45, far } }, 81.0f },
                { { { 0.60, 0.00, far }, { -0.65, 0.75, near }, { -0.10, -1.00, near } }, 64.0f },
                { { { 0.45, -0.90, far }, { -0.15, 0.40, far }, { -0.85, 0.45, near } }, 52.0f },
                { { { -0.75, 0.55, far }, { -0.75, -0.80, near }, { 1.00, -0.25, near } }, 42.0f },
                { { { -0.75, 0.75, far }, { -0.80, -0.85, far }, { 0.25, 0.80, near } }, 34.0f },
                { { { 0.10, -0.70, far }, { 0.60, 0.85, far }, { -0.90, 0.15, far } }, 28.0f },
            };
            std::vector<Step> made;
            for (const auto& triangle : chosen)
            {
                Step step { {}, triangle.percentLeft };
                for (int corner = 0; corner < 3; ++corner)
                {
                    const auto& from = triangle.corners[corner];
                    const auto& to = triangle.corners[(corner + 1) % 3];
                    step.points.push_back (place (from));
                    step.points.push_back (place ({ 0.5 * (from[0] + to[0]), 0.5 * (from[1] + to[1]), 0.5 * (from[2] + to[2]) }));
                }
                made.push_back (step);
            }
            return made;
        }();
        return all;
    }

    /// The bursts a line or a triangle plays, round and round
    static std::vector<CalibrationPlayer::SequenceBurst> bursts (const Step& step, const CalibrationPlayer::Heights& heights, bool mirrored = false)
    {
        std::vector<CalibrationPlayer::SequenceBurst> made;
        for (const auto& point : step.points)
        {
            CalibrationPlayer::SequenceBurst b;
            b.pan = mirrored ? 1.0f - point.across : point.across;
            b.cutoff = CalibrationPlayer::Square::cutoffAt (point.up, heights);
            b.levelDb = -(1.0f - point.deep) * depthSpanDb;
            made.push_back (b);
        }
        return made;
    }

    ThreePointView (CalibrationPlayer& p, juce::ValueTree state) : player (p), streamControls (p, state)
    {
        addAndMakeVisible (streamControls);
        backButton.onClick = [this] { goTo (index - 1); };
        nextButton.onClick = [this] { goTo (index + 1); };
        showButton.setClickingTogglesState (true);
        showButton.setTooltip ("Says which points these are. Off, you only hear them.");
        showButton.onClick = [this] { repaint(); };
        mirrorButton.setClickingTogglesState (true);
        mirrorButton.setTooltip ("Plays the mirror image, left for right, instead: each line or triangle stands for both.");
        mirrorButton.onClick = [this] { apply(); repaint(); };
        trianglesButton.setClickingTogglesState (true);
        trianglesButton.setToggleState (true, juce::dontSendNotification);
        trianglesButton.setTooltip ("Six triangles, each its three corners and the middles of its sides. Off, it's the 50 lines, three points each.");
        trianglesButton.onClick = [this]
        {
            index = 0;
            round = 1;
            apply();
            repaint();
        };
        backButton.setTooltip ("The one before");
        nextButton.setTooltip ("The next one. After the last, it's the first again: another round.");
        for (auto* button : { &backButton, &nextButton, &showButton, &mirrorButton, &trianglesButton })
            addAndMakeVisible (*button);
    }

    int getIndex() const noexcept { return index; }
    bool isTriangles() const { return trianglesButton.getToggleState(); }
    const std::vector<Step>& steps() const { return isTriangles() ? triangles() : lines(); }

    /// Gives the player this one's bursts. It starts from its first point.
    void apply() { player.setSequence (bursts (steps()[(size_t) index], player.getHeights(), mirrorButton.getToggleState())); }

    void goTo (int step)
    {
        const int count = (int) steps().size();
        if (step >= count)
            ++round; // round again: putting one right can bend the ones before
        index = ((step % count) + count) % count;
        apply();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().reduced (16, 12);
        const auto& step = steps()[(size_t) index];
        const bool triangle = isTriangles();
        g.setColour (Theme::accentBright);
        g.setFont (Theme::font (11.0f, true));
        g.drawText (juce::String (triangle ? "TRIANGLE " : "LINE ") + juce::String (index + 1) + " OF " + juce::String ((int) steps().size()) + (round > 1 ? "   ROUND " + juce::String (round) : juce::String())
                        + "   " + juce::String (juce::roundToInt (step.percentLeft)) + "% OF THE DISTORTION LEFT ONCE IT PASSES", area.removeFromTop (16), juce::Justification::centredLeft);
        area.removeFromTop (6);
        g.setColour (Theme::text);
        g.setFont (Theme::font (14.0f, true));
        g.drawFittedText (triangle ? "Is every side's middle heard on its side, halfway between its two corners?"
                                   : "Does the middle sound sit on the straight line between the other two, halfway along?", area.removeFromTop (40), juce::Justification::topLeft, 2);
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (12.0f));
        g.drawFittedText (triangle ? "It plays a corner, the middle of the next side, the next corner, and so on, round and round: six points. The three middles should make "
                                     "a half-size, upside-down copy of the triangle. Put right one side at a time on the curve, till all three pass together, then Next."
                                   : "It plays an end, the middle, the other end, the middle, round and round. Put right what you hear on the curve, then Next.",
                          area.removeFromTop (triangle ? 50 : 34), juce::Justification::topLeft, 3);
        area.removeFromTop (6);
        if (showButton.getToggleState())
        {
            g.setColour (Theme::text);
            g.setFont (Theme::font (12.0f));
            juce::String corners, middles;
            if (triangle)
            {
                for (size_t i = 0; i < step.points.size(); ++i)
                    (i % 2 == 0 ? corners : middles) << (i < 2 ? "" : "   ") << step.points[i].name;
                g.drawFittedText ("Corners (across, up, depth):   " + corners, area.removeFromTop (18), juce::Justification::centredLeft, 1);
                g.drawFittedText ("Middles of the sides:   " + middles, area.removeFromTop (18), juce::Justification::centredLeft, 1);
            }
            else
            {
                g.drawFittedText (step.points[0].name + "   |   " + step.points[1].name + "   |   " + step.points[2].name + "   (across, up, depth)", area.removeFromTop (18), juce::Justification::centredLeft, 1);
            }
            if (mirrorButton.getToggleState())
            {
                g.setColour (Theme::textDim);
                g.drawFittedText ("Mirrored: across the other way.", area.removeFromTop (18), juce::Justification::centredLeft, 1);
            }
        }
    }

    void resized() override
    {
        auto bottom = getLocalBounds().reduced (16, 12);
        auto row = bottom.removeFromBottom (28);
        bottom.removeFromBottom (8);
        streamControls.setBounds (bottom.removeFromBottom (24));
        backButton.setBounds (row.removeFromLeft (70));
        row.removeFromLeft (6);
        nextButton.setBounds (row.removeFromLeft (90));
        row.removeFromLeft (14);
        showButton.setBounds (row.removeFromLeft (70));
        row.removeFromLeft (6);
        mirrorButton.setBounds (row.removeFromLeft (70));
        row.removeFromLeft (14);
        trianglesButton.setBounds (row.removeFromLeft (84));
    }

private:
    CalibrationPlayer& player;
    int index = 0, round = 1;
    juce::TextButton backButton { "Back" }, nextButton { "Next" }, showButton { "Show" }, mirrorButton { "Mirror" }, trianglesButton { "Triangles" };
    StreamControls streamControls;
};
