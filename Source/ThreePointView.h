/*
  ==============================================================================

    ThreePointView.h

    The calibration panel's "3 points" mode: three sounds at a time, the two
    ends of a line and the point halfway along it, played there and back
    (end, middle, other end, middle). It asks one thing: does the middle one
    sit on the straight line between the other two, halfway along? The line
    isn't drawn. Next goes on to the next line; what you hear you put right
    on the curve yourself.

    The lines are the 49 straight lines of a 3 x 3 x 3 grid of points, on a
    stage that's pan across, height up (the low cut) and depth (level: nearer
    is louder), longest first, as a longer line shows a bend more:

      1 to 4           the corner to corner lines, through the centre
      5 to 22          the lines as long as a face's diagonal: the 6 through the
                       centre, then the 12 on the outer faces
      23 to 49         the lines as long as an edge: the 3 through the centre,
                       then the other 24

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

    /// One of the grid's 27 points, each index 0, 1 or 2: from the left, from the bottom, from the far side
    static Place place (int across, int up, int deep)
    {
        static const char* const upNames[] { "Bottom", "", "Top" };
        static const char* const acrossNames[] { "left", "", "right" };
        static const char* const deepNames[] { "far", "", "near" };
        juce::String name (upNames[up]);
        if (across != 1)
            name << (name.isEmpty() ? "" : " ") << acrossNames[across];
        if (deep != 1)
            name << (name.isEmpty() ? "" : ", ") << deepNames[deep];
        if (name.isEmpty())
            name = "Centre";
        const float at[] { low, mid, high };
        return { at[across], at[up], 0.5f * (float) deep, name.substring (0, 1).toUpperCase() + name.substring (1) };
    }

    static const std::vector<Step>& steps()
    {
        static const std::vector<Step> all = []
        {
            std::vector<Step> lines;
            // Longest first: a direction with three parts to it, then two, then one; of a length, those through the centre first
            for (int parts = 3; parts >= 1; --parts)
                for (int throughCentre = 1; throughCentre >= 0; --throughCentre)
                    for (int dx = -1; dx <= 1; ++dx)
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dz = -1; dz <= 1; ++dz)
                            {
                                if (std::abs (dx) + std::abs (dy) + std::abs (dz) != parts)
                                    continue;
                                if (dx < 0 || (dx == 0 && (dy < 0 || (dy == 0 && dz < 0))))
                                    continue; // each line one way round only
                                for (int x = 0; x < 3; ++x)
                                    for (int y = 0; y < 3; ++y)
                                        for (int z = 0; z < 3; ++z)
                                        {
                                            const auto inside = [] (int v) { return v >= 0 && v <= 2; };
                                            if (! inside (x - dx) || ! inside (x + dx) || ! inside (y - dy) || ! inside (y + dy) || ! inside (z - dz) || ! inside (z + dz))
                                                continue;
                                            if ((x == 1 && y == 1 && z == 1) != (throughCentre == 1))
                                                continue;
                                            lines.push_back ({ place (x - dx, y - dy, z - dz), place (x + dx, y + dy, z + dz), place (x, y, z).name });
                                        }
                            }
            return lines;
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
