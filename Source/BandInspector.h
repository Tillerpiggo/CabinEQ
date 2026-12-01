/*
  ==============================================================================

    BandInspector.h

    The strip under the graph for reading and typing in the focused band's exact
    values: shape, frequency, gain, Q, which ears, on or off.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CabinEqAudioProcessor.h"
#include "ValueField.h"

class BandInspector : public juce::Component
{
public:
    explicit BandInspector (CabinEqAudioProcessor& processor);

    /// Shows this band, or a hint if it's -1. numSelected is shown when it's more than one.
    void showBand (int bandId, int bandNumber, int numSelected);

    std::function<void()> onEdited;
    std::function<void()> onDeleteClicked;
    std::function<float (float frequency)> layerBaseDb; // what the curve layer being edited sits on (the graph knows)

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::optional<Band> currentBand() const;
    std::optional<CurvePoint> currentPoint() const; // in curve mode, bandId is a point's id
    bool isCurveMode() const;
    void editPoint (std::function<void (CurvePoint&)> change);
    int layer() const; // what's being edited, a BandProfile::Layer: the shared curve, or (when split) an ear's tweak
    bool isSplit() const;
    juce::Rectangle<int> curveControlsArea() const; // the split switch and the ear buttons
    void setLayer (int layer);
    float baseAt (float frequency) const;
    void edit (const juce::String& name, std::function<void (Band&)> change);
    void updateControls();

    CabinEqAudioProcessor& processor;
    int bandId = -1, bandNumber = 0, numSelected = 0;

    juce::ComboBox shapeBox, channelBox;
    ValueField frequencyField { "Freq", Band::minFreq, Band::maxFreq, 1000.0, ValueField::Scale::logarithmic };
    ValueField gainField { "Gain", Band::minGain, Band::maxGain, 0.0 };
    ValueField qField { "Q", Band::minQ, Band::maxQ, Band::defaultQ, ValueField::Scale::logarithmic };
    // A band split between the ears: how much higher and louder the left ear has it than the right
    ValueField earFreqField { "L-R Freq", -Band::maxFreqSplit, Band::maxFreqSplit, 0.0 };
    ValueField earGainField { "L-R Gain", -Band::maxGainSplit, Band::maxGainSplit, 0.0 };
    juce::ToggleButton enabledToggle { "On" };
    juce::TextButton deleteButton { "Delete" };
    juce::ToggleButton splitToggle { "Split L/R" };
    juce::TextButton bothLayerButton { "Both" }, leftEarButton { "L" }, rightEarButton { "R" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandInspector)
};
