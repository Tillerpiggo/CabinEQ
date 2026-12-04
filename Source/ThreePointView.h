/*
  ==============================================================================

    ThreePointView.h

    The calibration panel's "3 points" mode: three sounds at a time, the two
    ends of a line and the point halfway along it, played there and back
    (end, middle, other end, middle). It asks one thing: does the middle one
    sit on the straight line between the other two, halfway along? The line
    isn't drawn. Next goes on to the next line; what you hear you put right
    on the curve yourself.

    The lines, in order, on a stage that's pan across, height up (the low cut)
    and depth (level: nearer is louder):

      the anchors      left, right and top, never adjusted
      1                left, centre, right: the centre's the one to place
      2                top, centre, bottom: the bottom's
      3 to 10          each corner in two: the point halfway between two points
                       there already, then the corner on the line from the
                       centre through that point
      11 to 16         the four edges and the two diagonals, as checks
      17 to 25         the same in depth: straight back through the centre,
                       then lines from a near point through the centre to the
                       far one opposite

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
        const char* name;
    };
    struct Step
    {
        Place first, last;
        const char* middle;  // the halfway point's name
        const char* placing; // which of the three is the new one, or nullptr for a check
    };

    static constexpr float low = 0.1f, high = 0.9f, mid = 0.5f;
    static constexpr float depthSpanDb = 12.0f; // from the far side to the near

    static const std::vector<Step>& steps()
    {
        static const Place left { low, mid, mid, "Left" }, right { high, mid, mid, "Right" }, top { mid, high, mid, "Top" }, bottom { mid, low, mid, "Bottom" },
                           centre { mid, mid, mid, "Centre" },
                           topLeft { low, high, mid, "Top left" }, topRight { high, high, mid, "Top right" },
                           bottomLeft { low, low, mid, "Bottom left" }, bottomRight { high, low, mid, "Bottom right" },
                           near { mid, mid, 1.0f, "Near" }, far { mid, mid, 0.0f, "Far" },
                           leftNear { low, mid, 1.0f, "Left, near" }, rightFar { high, mid, 0.0f, "Right, far" },
                           leftFar { low, mid, 0.0f, "Left, far" }, rightNear { high, mid, 1.0f, "Right, near" },
                           topNear { mid, high, 1.0f, "Top, near" }, bottomFar { mid, low, 0.0f, "Bottom, far" },
                           topFar { mid, high, 0.0f, "Top, far" }, bottomNear { mid, low, 1.0f, "Bottom, near" },
                           topLeftNear { low, high, 1.0f, "Top left, near" }, bottomRightFar { high, low, 0.0f, "Bottom right, far" },
                           topRightNear { high, high, 1.0f, "Top right, near" }, bottomLeftFar { low, low, 0.0f, "Bottom left, far" },
                           topLeftFar { low, high, 0.0f, "Top left, far" }, bottomRightNear { high, low, 1.0f, "Bottom right, near" },
                           topRightFar { high, high, 0.0f, "Top right, far" }, bottomLeftNear { low, low, 1.0f, "Bottom left, near" };
        static const std::vector<Step> all {
            { left, right, "Centre", "Centre" },
            { top, bottom, "Centre", "Bottom" },
            { left, top, "Halfway, left to top", "Halfway, left to top" },
            { centre, topLeft, "Halfway, left to top", "Top left" },
            { top, right, "Halfway, top to right", "Halfway, top to right" },
            { centre, topRight, "Halfway, top to right", "Top right" },
            { right, bottom, "Halfway, right to bottom", "Halfway, right to bottom" },
            { centre, bottomRight, "Halfway, right to bottom", "Bottom right" },
            { bottom, left, "Halfway, bottom to left", "Halfway, bottom to left" },
            { centre, bottomLeft, "Halfway, bottom to left", "Bottom left" },
            { topLeft, topRight, "Top", nullptr },
            { topRight, bottomRight, "Right", nullptr },
            { bottomRight, bottomLeft, "Bottom", nullptr },
            { bottomLeft, topLeft, "Left", nullptr },
            { topLeft, bottomRight, "Centre", nullptr },
            { topRight, bottomLeft, "Centre", nullptr },
            { near, far, "Centre", nullptr },
            { leftNear, rightFar, "Centre", nullptr },
            { leftFar, rightNear, "Centre", nullptr },
            { topNear, bottomFar, "Centre", nullptr },
            { topFar, bottomNear, "Centre", nullptr },
            { topLeftNear, bottomRightFar, "Centre", nullptr },
            { topRightNear, bottomLeftFar, "Centre", nullptr },
            { topLeftFar, bottomRightNear, "Centre", nullptr },
            { topRightFar, bottomLeftNear, "Centre", nullptr },
        };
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
        nextButton.setTooltip ("The next line. After the last, it's the first again.");
        for (auto* button : { &backButton, &nextButton, &showButton })
            addAndMakeVisible (*button);
    }

    int getIndex() const noexcept { return index; }

    /// Gives the player this line's bursts. It starts from the line's first point.
    void apply() { player.setSequence (bursts (steps()[(size_t) index], player.getHeights())); }

    void goTo (int step)
    {
        const int count = (int) steps().size();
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
        g.drawText ("LINE " + juce::String (index + 1) + " OF " + juce::String ((int) steps().size()), area.removeFromTop (16), juce::Justification::centredLeft);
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
            g.drawFittedText (juce::String (step.first.name) + "  -  " + step.middle + "  -  " + step.last.name, area.removeFromTop (18), juce::Justification::centredLeft, 1);
            g.setColour (Theme::textDim);
            g.drawFittedText (step.placing != nullptr ? "The one to place: " + juce::String (step.placing) + ". The others are settled."
                                                      : juce::String ("A check: nothing to place. If it's off, go back to the corner's own lines."),
                              area.removeFromTop (18), juce::Justification::centredLeft, 1);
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
    int index = 0;
    juce::TextButton backButton { "Back" }, nextButton { "Next" }, showButton { "Show" };
};
