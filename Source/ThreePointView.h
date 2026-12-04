/*
  ==============================================================================

    ThreePointView.h

    The calibration panel's "3 points" mode: three sounds at a time, the two
    ends of a line and the point halfway along it, played there and back
    (end, middle, other end, middle). It asks one thing: does the middle one
    sit on the straight line between the other two, halfway along? The line
    isn't drawn. Next goes on to the next line; what you hear you put right
    on the curve yourself.

    The lines are the ones FreeLineTests.h chooses: 50, each the line whose
    passing takes the most expected distortion out of the whole space given
    the ones before it, on a stage that's pan across, height up (the low cut)
    and depth (level: nearer is louder). They're on the left or cross the
    midline: Mirror plays a line's mirror image on the right instead.

    After the last it's the first again, another round: putting one line right
    can bend the ones before it.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CalibrationPlayer.h"
#include "FreeLineTests.h"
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
        juce::String middle;  // the halfway point's name
        float percentLeft;    // the distortion expected to be left once this line and all before it pass
    };

    static constexpr float low = 0.1f, high = 0.9f, mid = 0.5f;
    static constexpr float depthSpanDb = 12.0f; // from the far side to the near

    /// A point of the chooser's space (each of horizontal, height and depth from -1 to 1, -1 being near), on the stage
    static Place place (const FreeLineTests::Point& point)
    {
        const auto number = [] (double v) { return juce::String (v, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); };
        return { low + (high - low) * 0.5f * (float) (point[0] + 1.0), low + (high - low) * 0.5f * (float) (point[1] + 1.0), 0.5f * (float) (1.0 - point[2]),
                 "across " + number (point[0]) + ", up " + number (point[1]) + ", " + (point[2] < -0.5 ? "near" : point[2] > 0.5 ? "far" : "mid") };
    }

    static const std::vector<Step>& steps()
    {
        static const std::vector<Step> all = []
        {
            std::vector<Step> made;
            for (const auto& test : FreeLineTests::choose().tests)
                made.push_back ({ place (test.a), place (test.b), place (test.m).name, (float) test.percentLeft });
            return made;
        }();
        return all;
    }

    /// The four bursts a line plays, round and round: an end, the halfway point, the other end, the halfway point
    static std::vector<CalibrationPlayer::SequenceBurst> bursts (const Step& step, const CalibrationPlayer::Heights& heights, bool mirrored = false)
    {
        const auto burst = [&] (float across, float up, float deep)
        {
            CalibrationPlayer::SequenceBurst b;
            b.pan = mirrored ? 1.0f - across : across;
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
        mirrorButton.setClickingTogglesState (true);
        mirrorButton.setTooltip ("Plays the line's mirror image, on the right, instead: each line stands for both.");
        mirrorButton.onClick = [this] { apply(); repaint(); };
        backButton.setTooltip ("The line before");
        nextButton.setTooltip ("The next line. After the last, it's the first again: another round.");
        for (auto* button : { &backButton, &nextButton, &showButton, &mirrorButton })
            addAndMakeVisible (*button);
    }

    int getIndex() const noexcept { return index; }

    /// Gives the player this line's bursts. It starts from the line's first point.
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
        g.setColour (Theme::accentBright);
        g.setFont (Theme::font (11.0f, true));
        g.drawText ("LINE " + juce::String (index + 1) + " OF " + juce::String ((int) steps().size()) + (round > 1 ? "   ROUND " + juce::String (round) : juce::String())
                        + "   " + juce::String (juce::roundToInt (step.percentLeft)) + "% OF THE DISTORTION LEFT ONCE IT PASSES", area.removeFromTop (16), juce::Justification::centredLeft);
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
            g.drawFittedText (step.first.name + "   |   " + step.middle + "   |   " + step.last.name + (mirrorButton.getToggleState() ? "   (mirrored: across the other way)" : ""),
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
        row.removeFromLeft (6);
        mirrorButton.setBounds (row.removeFromLeft (70));
    }

private:
    CalibrationPlayer& player;
    int index = 0, round = 1;
    juce::TextButton backButton { "Back" }, nextButton { "Next" }, showButton { "Show" }, mirrorButton { "Mirror" };
};
