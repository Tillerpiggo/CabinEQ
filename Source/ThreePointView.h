/*
  ==============================================================================

    ThreePointView.h

    The calibration panel's "3 points" mode: three sounds at a time, the two
    ends of a line and the point halfway along it, played there and back
    (end, middle, other end, middle). It asks one thing: does the middle one
    sit on the straight line between the other two, halfway along? The line
    isn't drawn. Next goes on to the next line; what you hear you put right
    on the curve yourself.

    The lines are 50 of the straight lines of a grid of points 5 across (far
    left, left, centre, right, far right), 4 up (bottom, low, high, top) and
    3 deep (far, mid, near), on a stage that's pan across, height up (the low
    cut) and depth (level: nearer is louder). They're in a set order, the one
    that leaves the least distortion once the lines so far are all straight;
    most are on the left side or cross the midline, the right being its mirror.

    After the last it's the first again, another round: putting one line right
    can bend the ones before it.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CalibrationPlayer.h"
#include "Theme.h"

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
        Place first, last;
        juce::String middle; // the halfway point's name
    };

    static constexpr float low = 0.1f, high = 0.9f, mid = 0.5f;
    static constexpr float depthSpanDb = 12.0f; // from the far side to the near

    /// One of the grid's points: 0 to 4 from the far left, 0 to 3 from the bottom, 0 to 2 from the far side
    static Place place (int across, int up, int deep)
    {
        static const char* const acrossNames[] { "Far left", "Left", "Centre", "Right", "Far right" };
        static const char* const upNames[] { "bottom", "low", "high", "top" };
        static const char* const deepNames[] { "far", "mid", "near" };
        return { low + (high - low) * (float) across / 4.0f, low + (high - low) * (float) up / 3.0f, 0.5f * (float) deep,
                 juce::String (acrossNames[across]) + " / " + upNames[up] + " / " + deepNames[deep] };
    }

    static const std::vector<Step>& steps()
    {
        static const std::vector<Step> all = []
        {
            // An end, the middle, the other end: each across, up, deep
            static const int lines[][3][3] {
            { { 1, 0, 0 }, { 2, 1, 1 }, { 3, 2, 2 } },
            { { 1, 2, 0 }, { 2, 1, 0 }, { 3, 0, 0 } },
            { { 1, 0, 2 }, { 2, 1, 1 }, { 3, 2, 0 } },
            { { 1, 1, 0 }, { 1, 2, 1 }, { 1, 3, 2 } },
            { { 1, 1, 2 }, { 2, 2, 1 }, { 3, 3, 0 } },
            { { 0, 1, 0 }, { 2, 2, 0 }, { 4, 3, 0 } },
            { { 0, 2, 2 }, { 2, 2, 1 }, { 4, 2, 0 } },
            { { 0, 2, 1 }, { 1, 1, 1 }, { 2, 0, 1 } },
            { { 0, 1, 2 }, { 1, 2, 2 }, { 2, 3, 2 } },
            { { 0, 0, 0 }, { 1, 0, 1 }, { 2, 0, 2 } },
            { { 0, 3, 2 }, { 2, 3, 1 }, { 4, 3, 0 } },
            { { 0, 2, 2 }, { 2, 1, 2 }, { 4, 0, 2 } },
            { { 0, 3, 2 }, { 1, 3, 1 }, { 2, 3, 0 } },
            { { 0, 2, 2 }, { 1, 1, 2 }, { 2, 0, 2 } },
            { { 0, 0, 0 }, { 0, 1, 0 }, { 0, 2, 0 } },
            { { 0, 0, 0 }, { 0, 1, 1 }, { 0, 2, 2 } },
            { { 0, 3, 0 }, { 1, 2, 1 }, { 2, 1, 2 } },
            { { 0, 0, 2 }, { 0, 1, 1 }, { 0, 2, 0 } },
            { { 0, 0, 2 }, { 2, 0, 1 }, { 4, 0, 0 } },
            { { 1, 1, 2 }, { 2, 2, 2 }, { 3, 3, 2 } },
            { { 0, 1, 0 }, { 0, 2, 1 }, { 0, 3, 2 } },
            { { 0, 0, 2 }, { 1, 0, 1 }, { 2, 0, 0 } },
            { { 0, 2, 0 }, { 1, 1, 0 }, { 2, 0, 0 } },
            { { 0, 1, 2 }, { 1, 2, 1 }, { 2, 3, 0 } },
            { { 0, 2, 0 }, { 1, 2, 0 }, { 2, 2, 0 } },
            { { 0, 3, 0 }, { 1, 3, 0 }, { 2, 3, 0 } },
            { { 0, 1, 2 }, { 0, 2, 1 }, { 0, 3, 0 } },
            { { 0, 0, 2 }, { 1, 0, 2 }, { 2, 0, 2 } },
            { { 0, 3, 2 }, { 1, 3, 2 }, { 2, 3, 2 } },
            { { 0, 0, 0 }, { 1, 1, 0 }, { 2, 2, 0 } },
            { { 0, 0, 2 }, { 0, 1, 2 }, { 0, 2, 2 } },
            { { 1, 0, 2 }, { 1, 1, 2 }, { 1, 2, 2 } },
            { { 0, 3, 2 }, { 2, 2, 1 }, { 4, 1, 0 } },
            { { 0, 2, 2 }, { 2, 2, 2 }, { 4, 2, 2 } },
            { { 0, 2, 0 }, { 2, 1, 0 }, { 4, 0, 0 } },
            { { 0, 3, 2 }, { 2, 3, 2 }, { 4, 3, 2 } },
            { { 1, 0, 0 }, { 1, 1, 1 }, { 1, 2, 2 } },
            { { 0, 2, 0 }, { 1, 1, 1 }, { 2, 0, 2 } },
            { { 1, 1, 0 }, { 1, 2, 0 }, { 1, 3, 0 } },
            { { 0, 3, 2 }, { 1, 2, 2 }, { 2, 1, 2 } },
            { { 0, 0, 0 }, { 1, 0, 0 }, { 2, 0, 0 } },
            { { 0, 3, 0 }, { 2, 3, 0 }, { 4, 3, 0 } },
            { { 1, 1, 0 }, { 2, 2, 1 }, { 3, 3, 2 } },
            { { 0, 0, 2 }, { 2, 0, 2 }, { 4, 0, 2 } },
            { { 0, 1, 0 }, { 0, 2, 0 }, { 0, 3, 0 } },
            { { 0, 2, 2 }, { 1, 1, 1 }, { 2, 0, 0 } },
            { { 0, 1, 0 }, { 2, 1, 0 }, { 4, 1, 0 } },
            { { 0, 0, 2 }, { 1, 1, 1 }, { 2, 2, 0 } },
            { { 1, 0, 2 }, { 2, 1, 2 }, { 3, 2, 2 } },
            { { 0, 1, 2 }, { 2, 2, 1 }, { 4, 3, 0 } },
            };
            std::vector<Step> made;
            for (const auto& line : lines)
                made.push_back ({ place (line[0][0], line[0][1], line[0][2]), place (line[2][0], line[2][1], line[2][2]),
                                  place (line[1][0], line[1][1], line[1][2]).name });
            return made;
        }();
        return all;
    }

    /// The four bursts a line plays, round and round: an end, the halfway point, the other end, the halfway point
    static std::vector<CalibrationPlayer::SequenceBurst> bursts (const Step& step, const CalibrationPlayer::Heights& heights)
    {
        const auto burst = [&] (float across, float up, float deep)
        {
            CalibrationPlayer::SequenceBurst b;
            b.pan = across;
            b.cutoff = CalibrationPlayer::Square::cutoffAt (up, heights);
            b.levelDb = -(1.0f - deep) * depthSpanDb;
            return b;
        };
        const auto a = burst (step.first.across, step.first.up, step.first.deep), c = burst (step.last.across, step.last.up, step.last.deep),
                   b = burst (0.5f * (step.first.across + step.last.across), 0.5f * (step.first.up + step.last.up), 0.5f * (step.first.deep + step.last.deep));
        return { a, b, c, b };
    }

    explicit ThreePointView (CalibrationPlayer& p) : player (p)
    {
        backButton.onClick = [this] { goTo (index - 1); };
        nextButton.onClick = [this] { goTo (index + 1); };
        showButton.setClickingTogglesState (true);
        showButton.setTooltip ("Says which three points this line is. Off, you only hear it.");
        showButton.onClick = [this] { repaint(); };
        backButton.setTooltip ("The line before");
        nextButton.setTooltip ("The next line. After the last, it's the first again: another round.");
        for (auto* button : { &backButton, &nextButton, &showButton })
            addAndMakeVisible (*button);
    }

    int getIndex() const noexcept { return index; }

    /// Gives the player this line's bursts. It starts from the line's first point.
    void apply() { player.setSequence (bursts (steps()[(size_t) index], player.getHeights())); }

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
        g.setColour (Theme::accentBright);
        g.setFont (Theme::font (11.0f, true));
        g.drawText ("LINE " + juce::String (index + 1) + " OF " + juce::String ((int) steps().size()) + (round > 1 ? "   ROUND " + juce::String (round) : juce::String()), area.removeFromTop (16), juce::Justification::centredLeft);
        area.removeFromTop (6);
        g.setColour (Theme::text);
        g.setFont (Theme::font (14.0f, true));
        g.drawFittedText ("Does the middle sound sit on the straight line between the other two, halfway along?", area.removeFromTop (40), juce::Justification::topLeft, 2);
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (12.0f));
        g.drawFittedText ("It plays an end, the middle, the other end, the middle, round and round. Put right what you hear on the curve, then Next.",
                          area.removeFromTop (34), juce::Justification::topLeft, 2);
        area.removeFromTop (6);
        if (showButton.getToggleState())
        {
            g.setColour (Theme::text);
            g.setFont (Theme::font (12.0f));
            g.drawFittedText (step.first.name + "  -  " + step.middle + "  -  " + step.last.name, area.removeFromTop (18), juce::Justification::centredLeft, 1);
        }
    }

    void resized() override
    {
        auto row = getLocalBounds().reduced (16, 12).removeFromBottom (28);
        backButton.setBounds (row.removeFromLeft (70));
        row.removeFromLeft (6);
        nextButton.setBounds (row.removeFromLeft (90));
        row.removeFromLeft (14);
        showButton.setBounds (row.removeFromLeft (70));
    }

private:
    CalibrationPlayer& player;
    int index = 0, round = 1;
    juce::TextButton backButton { "Back" }, nextButton { "Next" }, showButton { "Show" };
};
