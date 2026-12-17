/*
  ==============================================================================

    CalibrationPanel.cpp

  ==============================================================================
*/

#include "CalibrationPanel.h"
#include "Theme.h"
#include "CalibrationSettings.h"
#include "Format.h"

namespace
{
    const juce::Identifier idRows { "calibrationRows" };
    const juce::Identifier idColumns { "calibrationColumns" };
    const juce::Identifier idLevel { "calibrationLevel" };
    const juce::Identifier idDepth { "calibrationDepth" };
    const juce::Identifier idSpeed { "calibrationSpeed" };
    const juce::Identifier idRelease { "calibrationRelease" };
    const juce::Identifier idAttack { "calibrationAttack" };
    const juce::Identifier idFloor { "calibrationFloor" };
    const juce::Identifier idRepeats { "calibrationDepthRepeats" };
    const juce::Identifier idDepthUnit { "calibrationDepthUnit" };
    const juce::Identifier idConstant { "calibrationConstant" };
    const juce::Identifier idSine { "calibrationSine" };
    const juce::Identifier idNoiseFirst { "calibrationNoiseFirst" };
    const juce::Identifier idNoiseOnce { "calibrationNoiseOnce" };
    const juce::Identifier idSineFlat { "calibrationSineFlat" };
    const juce::Identifier idSineLoudness { "calibrationSineLoudness" };
    const juce::Identifier idSineReference { "calibrationSineReference" };
    const juce::Identifier idComparePan { "calibrationComparePan" };
    const juce::Identifier idGlide { "calibrationGlide" };
    const juce::Identifier idGlideSeconds { "calibrationGlideSeconds" };
    const juce::Identifier idGlideGap { "calibrationGlideGap" };
    const juce::Identifier idGlideNoise { "calibrationGlideNoise" };
    const juce::Identifier idLineShape { "calibrationLineShape" };
    const juce::Identifier idGlideNoiseWidth { "calibrationGlideNoiseWidth" };
    const juce::Identifier idCheckerRows { "calibrationCheckerRows" };
    const juce::Identifier idCheckerColumns { "calibrationCheckerColumns" };
    const juce::Identifier idCheckerPans { "calibrationCheckerPans" };
    const juce::Identifier idCheckerDelay { "calibrationCheckerDelay" };
    const juce::Identifier idCheckerCells { "calibrationCheckerCells" };
    const juce::Identifier idBands { "calibrationBands" };
    const juce::Identifier idBandsLow { "calibrationBandsLow" };
    const juce::Identifier idBandsHigh { "calibrationBandsHigh" };
    const juce::Identifier idBandsContext { "calibrationBandsContext" };
    const juce::Identifier idBandsPan { "calibrationBandsPan" };
    const juce::Identifier idBandsGain { "calibrationBandsGain" };
    const juce::Identifier idBandsColumns { "calibrationBandsColumns" };
    const juce::Identifier idBandsArea { "calibrationBandsArea" };
    const juce::Identifier idBandsAreas { "calibrationBandsAreas" };
    const juce::Identifier idBandsRelease { "calibrationBandsRelease" };
    const juce::Identifier idCheckerFlip { "calibrationCheckerFlip" };
    const juce::Identifier idCheckerInTurn { "calibrationCheckerInTurn" };
    const juce::Identifier idCheckerSides { "calibrationCheckerSides" };
    const juce::Identifier idCheckerAlternate { "calibrationCheckerAlternate" };
    const juce::Identifier idCheckerNull { "calibrationCheckerNull" };
    const juce::Identifier idCheckerContext { "calibrationCheckerContext" };
    const juce::Identifier idCheckerByColumn { "calibrationCheckerByColumn" };
    const juce::Identifier idCheckerByRow { "calibrationCheckerByRow" };
    const juce::Identifier idNoiseFive { "calibrationNoiseFive" };
    const juce::Identifier idNoiseSides { "calibrationNoiseSides" };
    const juce::Identifier idSidePan { "calibrationSidePan" };
    const juce::Identifier idSideGap { "calibrationSideGap" };
    const juce::Identifier idSineChord { "calibrationSineChord" };
    const juce::Identifier idSineHeld { "calibrationSineHeld" };
    const juce::Identifier idGridInverse { "calibrationGridInverse" };
    const juce::Identifier idSineRelease { "calibrationSineRelease" };
    const juce::Identifier idSineDb { "calibrationSineDb" };
    const juce::Identifier idSineRepeat { "calibrationSineRepeat" };
    const juce::Identifier idSineSwapped { "calibrationSineSwapped" };
    const juce::Identifier idDotSteps { "calibrationDotSteps" };
    const juce::Identifier idDepthReversed { "calibrationDepthReversed" };
    const juce::Identifier idHighPass { "calibrationHighPass" };
    const juce::Identifier idLowPass { "calibrationLowPass" }, idTopEdge { "calibrationTopEdge2" }, // a new name: everyone starts at Slide
                           idBandOctaves { "calibrationBandOctaves" }, idTiltRange { "calibrationTiltRange" }, idWindowWidth { "calibrationWindowWidth" }, idBandMels { "calibrationBandMels" };
    const juce::Identifier idSlope { "calibrationNoiseSlope" }, idTopLine { "calibrationNoiseTopLine" }; // new names: older saved ones aren't brought back
}

//==============================================================================
/// What the Pin button shows: whether the bottom and top heights are pinned, and to what
class HeightPinsPopup : public juce::Component
{
public:
    HeightPinsPopup (CalibrationPlayer::Heights heights, std::function<void (bool, float, float)> onChangeToUse)
        : onChange (std::move (onChangeToUse))
    {
        pinToggle.setButtonText ("Pin the bottom and top");
        pinToggle.setToggleState (heights.pinned, juce::dontSendNotification);
        pinToggle.setTooltip ("The lowest height is exactly the bottom frequency and the highest exactly the top, with the rest spaced between. "
                              "Off, they're spread between 20 Hz and 20 kHz with room left at both ends.");
        pinToggle.onClick = [this] { changed(); };
        addAndMakeVisible (pinToggle);

        for (auto* field : { &bottomField, &topField })
        {
            field->format = [] (double v) { return Format::frequency (v); };
            field->parse = Format::parseFrequency;
            field->setTooltip ("Drag, scroll or double-click to type");
            field->onValueChange = [this] (double) { changed(); };
            addAndMakeVisible (*field);
        }
        bottomField.setValue (heights.low);
        topField.setValue (heights.high);
        updateEnablement();
        setSize (236, 92);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);
        pinToggle.setBounds (area.removeFromTop (26));
        area.removeFromTop (8);
        bottomField.setBounds (area.removeFromLeft ((area.getWidth() - 8) / 2));
        area.removeFromLeft (8);
        topField.setBounds (area);
    }

private:
    void changed()
    {
        updateEnablement();
        onChange (pinToggle.getToggleState(), (float) bottomField.getValue(), (float) topField.getValue());
    }

    void updateEnablement()
    {
        bottomField.setEnabled (pinToggle.getToggleState());
        topField.setEnabled (pinToggle.getToggleState());
    }

    std::function<void (bool, float, float)> onChange;
    juce::ToggleButton pinToggle;
    ValueField bottomField { "Bottom", 20.0, 20000.0, CalibrationPlayer::defaultPinLow, ValueField::Scale::logarithmic },
               topField { "Top", 20.0, 20000.0, CalibrationPlayer::defaultPinHigh, ValueField::Scale::logarithmic };
};

//==============================================================================
/// What the Pan button shows: how positions across are spaced, and how they become a level in each ear
class PanOptionsPopup : public juce::Component
{
public:
    PanOptionsPopup (CabinEqAudioProcessor& p, std::function<void()> onChangeToUse)
        : processor (p), onChange (std::move (onChangeToUse))
    {
        const char* spacingNames[] { "Even", "Centre", "Sides" };
        const char* spacingTips[] { "Positions are evenly spaced from your left ear to your right. The usual.",
                                    "Positions bunch towards the middle, where small differences are easiest to hear",
                                    "Positions bunch out towards your ears" };
        const char* lawNames[] { "Power", "Linear", "dB" };
        const char* lawTips[] { "Equal power: as loud all the way across, with the middle 3 dB down in each ear. The usual.",
                                "A straight crossfade: the middle is 6 dB down in each ear, so it sounds quieter there",
                                "Every step across is the same number of dB between the ears, up to 30 dB at the ends, so hard left is still faintly in the right ear" };
        for (size_t i = 0; i < 3; ++i)
        {
            setUp (spacingButtons[i], spacingNames[i], spacingTips[i], i);
            spacingButtons[i].onClick = [this, i] { CalibrationSettings::setPanSpacing (processor.parameters.state, processor.getCalibration(), (CalibrationPlayer::PanSpacing) i); refresh(); };
            setUp (lawButtons[i], lawNames[i], lawTips[i], i);
            lawButtons[i].onClick = [this, i] { CalibrationSettings::setPanLaw (processor.parameters.state, processor.getCalibration(), (CalibrationPlayer::PanLaw) i); refresh(); };
        }
        refresh();
        setSize (250, 68);
    }

    void paint (juce::Graphics& g) override
    {
        g.setFont (Theme::font (12.0f));
        g.setColour (Theme::textDim);
        g.drawText ("Spacing", 4, 4, 56, 26, juce::Justification::centredLeft);
        g.drawText ("Law", 4, 38, 56, 26, juce::Justification::centredLeft);
    }

    void resized() override
    {
        for (size_t i = 0; i < 3; ++i)
        {
            spacingButtons[i].setBounds (64 + (int) i * 60, 4, 60, 26);
            lawButtons[i].setBounds (64 + (int) i * 60, 38, 60, 26);
        }
    }

private:
    void setUp (juce::TextButton& button, const char* name, const char* tip, size_t index)
    {
        button.setButtonText (name);
        button.setTooltip (tip);
        button.setConnectedEdges ((index > 0 ? juce::Button::ConnectedOnLeft : 0) | (index < 2 ? juce::Button::ConnectedOnRight : 0));
        addAndMakeVisible (button);
    }

    void refresh()
    {
        const auto& player = processor.getCalibration();
        for (size_t i = 0; i < 3; ++i)
        {
            spacingButtons[i].setToggleState ((int) i == (int) player.getPanSpacing(), juce::dontSendNotification);
            lawButtons[i].setToggleState ((int) i == (int) player.getPanLaw(), juce::dontSendNotification);
        }
        if (onChange)
            onChange();
    }

    CabinEqAudioProcessor& processor;
    std::function<void()> onChange;
    std::array<juce::TextButton, 3> spacingButtons, lawButtons;
};

//==============================================================================
CalibrationPanel::CalibrationPanel (CabinEqAudioProcessor& p)
    : processor (p), player (p.getCalibration()), guidedView (p)
{
    auto& state = processor.parameters.state;

    auto setUpSlider = [this] (juce::Slider& slider, juce::Slider::SliderStyle style, double min, double max, double step, double value)
    {
        slider.setSliderStyle (style);
        slider.setRange (min, max, step);
        slider.setValue (value, juce::dontSendNotification);
        slider.onValueChange = [this] { applySettings(); };
        addAndMakeVisible (slider);
    };
    auto setUpLabel = [this] (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (Theme::font (12.0f));
        label.setColour (juce::Label::textColourId, Theme::textDim);
        addAndMakeVisible (label);
    };

    // Rows up the side of the grid, columns along the bottom: the grid's own size, not a number to read
    setUpSlider (rowsSlider, juce::Slider::LinearVertical, 1, CalibrationPlayer::maxRows, 1, (int) state.getProperty (idRows, CalibrationPlayer::defaultRows));
    setUpSlider (columnsSlider, juce::Slider::LinearHorizontal, 1, CalibrationPlayer::maxColumns, 1, (int) state.getProperty (idColumns, CalibrationPlayer::defaultColumns));
    for (auto* slider : { &rowsSlider, &columnsSlider })
    {
        slider->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider->setPopupDisplayEnabled (true, true, this);
    }
    rowsSlider.setTooltip ("Rows: how many low cuts to step through");
    columnsSlider.setTooltip ("Columns: how many positions from your left ear to your right");

    setUpSlider (volumeSlider, juce::Slider::LinearHorizontal, -60, 0, 0.5, (double) state.getProperty (idLevel, -20.0));
    setUpSlider (depthSlider, juce::Slider::LinearHorizontal, 1, CalibrationPlayer::maxDepth, 1, (int) state.getProperty (idDepth, 1));
    setUpSlider (speedSlider, juce::Slider::LinearHorizontal, CalibrationPlayer::minRate, CalibrationPlayer::maxRate, 0.1,
                 (double) state.getProperty (idSpeed, CalibrationPlayer::defaultRate));
    speedSlider.setSkewFactorFromMidPoint (2.5);
    speedSlider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " / s"; };
    speedSlider.setTooltip ("How many bursts play each second");
    setUpSlider (releaseSlider, juce::Slider::LinearHorizontal, 0.0, CalibrationPlayer::maxReleaseMs, 10.0,
                 (double) state.getProperty (idRelease, CalibrationPlayer::defaultReleaseMs));
    releaseSlider.setSkewFactorFromMidPoint (600.0);
    releaseSlider.textFromValueFunction = [] (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " s" : juce::String ((int) v) + " ms"; };
    releaseSlider.setTooltip ("How long each burst takes to fade out. 0 ms cuts it off straight after the attack, for a short tick.");
    setUpSlider (sineReleaseSlider, juce::Slider::LinearHorizontal, 1.0, 20.0, 0.1, (double) state.getProperty (idSineRelease, 1.0));
    sineReleaseSlider.setSkewFactorFromMidPoint (4.0);
    sineReleaseSlider.setDoubleClickReturnValue (true, 1.0);
    sineReleaseSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    sineReleaseSlider.textFromValueFunction = [] (double v) { return "x " + juce::String (v, 1); };
    sineReleaseSlider.valueFromTextFunction = [] (const juce::String& text) { return text.retainCharacters ("0123456789.").getDoubleValue(); };
    sineReleaseSlider.updateText();
    sineReleaseSlider.setTooltip ("How much longer the sine tones take to fade out than the noise: their release is the Release times this. x 1: the same. Double-click for x 1.");
    setUpLabel (sineReleaseLabel, "Sine rel");
    setUpSlider (attackSlider, juce::Slider::LinearHorizontal, 0.0, CalibrationPlayer::maxAttackMs, 1.0,
                 (double) state.getProperty (idAttack, CalibrationPlayer::defaultAttackMs));
    attackSlider.setSkewFactorFromMidPoint (30.0);
    attackSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " ms"; };
    attackSlider.setTooltip ("How long each burst takes to reach full level. Longer softens the start; 0 ms is the sharpest.");
    setUpLabel (attackLabel, "Attack");
    setUpSlider (floorSlider, juce::Slider::LinearHorizontal, CalibrationPlayer::minFloorDb, 0.0, 1.0,
                 (double) state.getProperty (idFloor, CalibrationPlayer::defaultFloorDb));
    floorSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " dB"; };
    setUpLabel (floorLabel, "Floor");
    setUpSlider (sineDbSlider, juce::Slider::LinearHorizontal, -CalibrationPlayer::maxSineDb, CalibrationPlayer::maxSineDb, 0.5, (double) state.getProperty (idSineDb, 0.0));
    sineDbSlider.textFromValueFunction = [] (double v) { return (v > 0.0 ? "+" : "") + juce::String (v, 1) + " dB"; };
    sineDbSlider.setDoubleClickReturnValue (true, 0.0);
    sineDbSlider.setTooltip ("The sine tones' peak level against the noise's: dB up or down from where they come. Double-click for 0.");
    setUpLabel (sineDbLabel, "Sine dB");
    setUpSlider (comparePanSlider, juce::Slider::LinearHorizontal, 0.0, 1.0, 0.01, (double) state.getProperty (idComparePan, 0.5));
    comparePanSlider.textFromValueFunction = [] (double v)
    {
        const int along = juce::roundToInt ((v - 0.5) * 200.0);
        return along == 0 ? juce::String ("C") : (along < 0 ? "L " : "R ") + juce::String (std::abs (along));
    };
    comparePanSlider.setDoubleClickReturnValue (true, 0.5);
    comparePanSlider.setTooltip ("Where across 1k's tones and noise play, from the far left to the far right. Double-click for the centre.");
    setUpLabel (comparePanLabel, "1k pan");
    setUpSlider (glideSlider, juce::Slider::LinearHorizontal, 0.1, 30.0, 0.1, (double) state.getProperty (idGlideSeconds, 3.0));
    glideSlider.setSkewFactorFromMidPoint (3.0);
    glideSlider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " s"; };
    glideSlider.setDoubleClickReturnValue (true, 3.0);
    glideSlider.setTooltip ("Glide: how long the sine takes to slide from one of its two dots to the other. Double-click for 3 s.");
    setUpLabel (glideLabel, "Glide");
    setUpSlider (glideGapSlider, juce::Slider::LinearHorizontal, 0.0, 2.0, 0.01, (double) state.getProperty (idGlideGap, 0.0));
    glideGapSlider.textFromValueFunction = [] (double v) { return v <= 0.0 ? juce::String ("1 sine") : juce::String (v, 2) + " oct"; };
    glideGapSlider.setDoubleClickReturnValue (true, 0.0);
    glideGapSlider.setTooltip ("Glide's second sine: one that glides along with the first, this many octaves above it, in the same place. At 0 there's just the one. Double-click for 0.");
    setUpLabel (glideGapLabel, "Glide gap");
    setUpSlider (glideNoiseWidthSlider, juce::Slider::LinearHorizontal, 0.05, 6.0, 0.05, (double) state.getProperty (idGlideNoiseWidth, 1.0));
    glideNoiseWidthSlider.setSkewFactorFromMidPoint (1.0);
    glideNoiseWidthSlider.textFromValueFunction = [] (double v) { return juce::String (v, 2) + " oct"; };
    glideNoiseWidthSlider.setDoubleClickReturnValue (true, 1.0);
    glideNoiseWidthSlider.setTooltip ("How wide the gliding noise's band is, in octaves, about where the sine would be: half of it below, half above, cut sharply at both edges. Double-click for 1 octave.");
    setUpLabel (glideNoiseWidthLabel, "Band");
    glideNoiseButton.setClickingTogglesState (true);
    glideNoiseButton.setToggleState (state.getProperty (idGlideNoise, false), juce::dontSendNotification);
    player.setGlideNoise (glideNoiseButton.getToggleState());
    glideNoiseButton.setTooltip ("Sine or Noise, a click to switch. Noise: a steady band of noise glides along the line instead of a sine, Band octaves wide, with the same noise bursts under it. Sine dB sets how loud it is.");
    glideNoiseButton.onClick = [this]
    {
        player.setGlideNoise (glideNoiseButton.getToggleState());
        processor.parameters.state.setProperty (idGlideNoise, glideNoiseButton.getToggleState(), nullptr);
        updateSineControls();
    };
    addAndMakeVisible (glideNoiseButton);
    setUpSlider (checkerRowsSlider, juce::Slider::LinearHorizontal, 1, CalibrationPlayer::maxCheckerSize, 1, (int) state.getProperty (idCheckerRows, 2));
    checkerRowsSlider.setTooltip ("How many rows the board has, each as many octaves tall, 20 Hz at the bottom to 20 kHz at the top. Changing it puts the checker pattern back.");
    setUpLabel (checkerRowsLabel, "Rows");
    setUpSlider (checkerColumnsSlider, juce::Slider::LinearHorizontal, 1, CalibrationPlayer::maxCheckerSize, 1, (int) state.getProperty (idCheckerColumns, 2));
    checkerColumnsSlider.setTooltip ("How many columns the board has, left to right. Changing it puts the checker pattern back.");
    setUpLabel (checkerColumnsLabel, "Columns");
    setUpSlider (checkerPansSlider, juce::Slider::LinearHorizontal, 1, CalibrationPlayer::maxCheckerPans, 1, (int) state.getProperty (idCheckerPans, (int) checkerColumnsSlider.getValue()));
    checkerPansSlider.setDoubleClickReturnValue (true, checkerColumnsSlider.getValue());
    checkerPansSlider.setTooltip ("How many pannings there are across the whole field, each a noise of its own: a square is filled by as many as fall in its column. "
                                  "It follows the columns, one a square, whenever you change them; set it higher afterwards for more in each. Never fewer than the columns. Double-click for one a square.");
    checkerColumnsSlider.onValueChange = [this]
    {
        // The pannings follow the columns: one a square, until they're set otherwise
        checkerPansSlider.setDoubleClickReturnValue (true, checkerColumnsSlider.getValue());
        checkerPansSlider.setValue (checkerColumnsSlider.getValue(), juce::dontSendNotification);
        applySettings();
    };
    setUpLabel (checkerPansLabel, "Pans");
    setUpSlider (checkerDelaySlider, juce::Slider::LinearHorizontal, 0.0, 100.0, 1.0, (double) state.getProperty (idCheckerDelay, 10.0));
    checkerDelaySlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; };
    checkerDelaySlider.setDoubleClickReturnValue (true, 10.0);
    checkerDelaySlider.setTooltip ("How long after each panning the next one to its right starts, in the noise before the board and in the board. 0 is all at once. Double-click for 10 ms.");
    setUpLabel (checkerDelayLabel, "Pan delay");
    setUpSlider (checkerFlipSlider, juce::Slider::LinearHorizontal, 0, 16, 1, (int) state.getProperty (idCheckerFlip, 0));
    checkerFlipSlider.textFromValueFunction = [] (double v) { return (int) v <= 0 ? juce::String ("Off") : "every " + juce::String ((int) v); };
    checkerFlipSlider.setDoubleClickReturnValue (true, 0);
    checkerFlipSlider.setTooltip ("Flip: after this many boards, the squares that are on and the ones that are off change places, and back again after as many more. "
                                  "The board shows what's playing. Off never flips. Double-click for off.");
    setUpLabel (checkerFlipLabel, "Flip");
    // Col and Row: neither, a square at a time; one, a column or a row at a time; both, the whole board
    {
        const bool inTurn = state.getProperty (idCheckerInTurn, true), byColumn = state.getProperty (idCheckerByColumn, false), byRow = state.getProperty (idCheckerByRow, false);
        checkerColumnButton.setToggleState (! inTurn || byColumn, juce::dontSendNotification);
        checkerRowButton.setToggleState (! inTurn || byRow, juce::dontSendNotification);
    }
    checkerColumnButton.setTooltip ("A column's squares that are on play together, the columns in turn from the left. With Row on too, the whole board plays at once; "
                                    "with neither, one square at a time in reading order.");
    checkerRowButton.setTooltip ("A row's squares that are on play together, the rows in turn from the top. With Col on too, the whole board plays at once; "
                                 "with neither, one square at a time in reading order.");
    for (auto* button : { &checkerColumnButton, &checkerRowButton })
    {
        button->setClickingTogglesState (true);
        button->onClick = [this]
        {
            const bool column = checkerColumnButton.getToggleState(), row = checkerRowButton.getToggleState();
            player.setCheckerInTurn (! (column && row));
            player.setCheckerByColumn (column && ! row);
            player.setCheckerByRow (row && ! column);
            auto& tree = processor.parameters.state;
            tree.setProperty (idCheckerInTurn, ! (column && row), nullptr);
            tree.setProperty (idCheckerByColumn, column && ! row, nullptr);
            tree.setProperty (idCheckerByRow, row && ! column, nullptr);
            repaint();
        };
        addAndMakeVisible (*button);
    }
    checkerColumnButton.onClick(); // the player as the buttons are
    setUpLabel (checkerTogetherLabel, "Together");
    checkerSidesButton.setClickingTogglesState (true);
    checkerSidesButton.setToggleState (state.getProperty (idCheckerSides, false), juce::dontSendNotification);
    player.setCheckerSides (checkerSidesButton.getToggleState());
    checkerSidesButton.setTooltip ("The noise before a square also plays at the one panning to its left and the one to its right, where there is one. Off, it's just under the square.");
    checkerSidesButton.onClick = [this]
    {
        player.setCheckerSides (checkerSidesButton.getToggleState());
        processor.parameters.state.setProperty (idCheckerSides, checkerSidesButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (checkerSidesButton);
    checkerAlternateButton.setClickingTogglesState (true);
    checkerAlternateButton.setToggleState (state.getProperty (idCheckerAlternate, true), juce::dontSendNotification);
    player.setCheckerAlternate (checkerAlternateButton.getToggleState());
    checkerAlternateButton.setTooltip ("Alt: just the board, all of it at once: the squares that are on one turn, the others the next, and so on, with no context noise at all. "
                                       "Release sets how long each rings. Flip, Context, Null and Together do nothing while it's on.");
    checkerAlternateButton.onClick = [this]
    {
        player.setCheckerAlternate (checkerAlternateButton.getToggleState());
        processor.parameters.state.setProperty (idCheckerAlternate, checkerAlternateButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (checkerAlternateButton);
    checkerNullButton.setClickingTogglesState (true);
    checkerNullButton.setToggleState (state.getProperty (idCheckerNull, true), juce::dontSendNotification);
    player.setCheckerNull (checkerNullButton.getToggleState());
    checkerNullButton.setTooltip ("Null: no noise across the spectrum before the squares. Instead, while a square (or a column, or a row) plays, the rest of its pannings' spectrum, "
                                  "where it isn't, is hit over and over, Context times a second, in its own time. Off: the noise before each turn, as it was.");
    checkerNullButton.onClick = [this]
    {
        player.setCheckerNull (checkerNullButton.getToggleState());
        processor.parameters.state.setProperty (idCheckerNull, checkerNullButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (checkerNullButton);
    setUpSlider (checkerContextSlider, juce::Slider::LinearHorizontal, 0.0, 30.0, 0.1, (double) state.getProperty (idCheckerContext, 4.0));
    checkerContextSlider.setSkewFactorFromMidPoint (6.0);
    checkerContextSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    checkerContextSlider.setDoubleClickReturnValue (true, 4.0);
    checkerContextSlider.textFromValueFunction = [] (double v) { return v < 0.05 ? juce::String ("Off") : juce::String (v, 1) + " / s"; };
    checkerContextSlider.updateText();
    checkerContextSlider.setTooltip ("With Null on: how many times a second what the squares leave is hit, whatever the Speed is. Double-click for 4.");
    player.setCheckerContextRate ((float) checkerContextSlider.getValue());
    checkerContextSlider.onValueChange = [this]
    {
        player.setCheckerContextRate ((float) checkerContextSlider.getValue());
        processor.parameters.state.setProperty (idCheckerContext, checkerContextSlider.getValue(), nullptr);
    };
    setUpLabel (checkerContextLabel, "Context");
    {
        // The squares as they were left, if the board's the size it was; otherwise the checker pattern
        player.setChecker ((int) checkerRowsSlider.getValue(), (int) checkerColumnsSlider.getValue());
        const auto cells = state.getProperty (idCheckerCells).toString();
        const int boardRows = player.getCheckerRows(), boardColumns = player.getCheckerColumns();
        if (cells.length() == boardRows * boardColumns)
            for (int i = 0; i < cells.length(); ++i)
                player.setCheckerCell (i / boardColumns, i % boardColumns, cells[i] == '1');
        else
            resetCheckerCells();
    }
    // Bands: the spectrum cut into bands of noise, played from the top down
    bandsModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::bands); };
    bandsModeButton.setTooltip ("Just bands of noise: the spectrum, 20 Hz to 20 kHz, cut into so many, each played in its turn from the top one down, with a long release.");
    bandsModeButton.setClickingTogglesState (false);
    addAndMakeVisible (bandsModeButton);
    setUpSlider (bandsCountSlider, juce::Slider::LinearHorizontal, 2.0, (double) CalibrationPlayer::maxBands, 1.0, (double) (int) state.getProperty (idBands, 10));
    bandsCountSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    bandsCountSlider.setDoubleClickReturnValue (true, 10.0);
    bandsCountSlider.setTooltip ("How many bands the spectrum's cut into, each as many octaves wide as the others. Double-click for 10.");
    player.setBands ((int) bandsCountSlider.getValue());
    bandsCountSlider.onValueChange = [this]
    {
        player.setBands ((int) bandsCountSlider.getValue());
        processor.parameters.state.setProperty (idBands, (int) bandsCountSlider.getValue(), nullptr);
        repaint();
    };
    setUpLabel (bandsCountLabel, "Bands");
    setUpSlider (bandsReleaseSlider, juce::Slider::LinearHorizontal, 50.0, 10000.0, 10.0, (double) state.getProperty (idBandsRelease, 2000.0));
    bandsReleaseSlider.setSkewFactorFromMidPoint (1500.0);
    bandsReleaseSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    bandsReleaseSlider.setDoubleClickReturnValue (true, 2000.0);
    bandsReleaseSlider.textFromValueFunction = [] (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " s" : juce::String ((int) v) + " ms"; };
    bandsReleaseSlider.updateText();
    bandsReleaseSlider.setTooltip ("How long each band takes to fade out: Bands' own release, long to start, so each band rings on over the ones after it. Double-click for 2 s.");
    player.setBandsReleaseMs ((float) bandsReleaseSlider.getValue());
    bandsReleaseSlider.onValueChange = [this]
    {
        player.setBandsReleaseMs ((float) bandsReleaseSlider.getValue());
        processor.parameters.state.setProperty (idBandsRelease, bandsReleaseSlider.getValue(), nullptr);
    };
    setUpLabel (bandsReleaseLabel, "Band rel");
    // The range the bands are cut from, and how often what's outside it is hit
    bandsRangeSlider.setSliderStyle (juce::Slider::TwoValueHorizontal);
    bandsRangeSlider.setRange (20.0, 20000.0, 1.0);
    bandsRangeSlider.setSkewFactorFromMidPoint (632.0);
    bandsRangeSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    bandsRangeSlider.setMinAndMaxValues ((double) state.getProperty (idBandsLow, 20.0), (double) state.getProperty (idBandsHigh, 20000.0), juce::dontSendNotification);
    bandsRangeSlider.setTooltip ("The range the bands are cut from: the left thumb is its bottom, the right its top. What's below it and above it is the context: "
                                 "two bands of noise, cut as sharply, hit together in their own time.");
    player.setBandsRange ((float) bandsRangeSlider.getMinValue(), (float) bandsRangeSlider.getMaxValue());
    bandsRangeSlider.onValueChange = [this]
    {
        player.setBandsRange ((float) bandsRangeSlider.getMinValue(), (float) bandsRangeSlider.getMaxValue());
        processor.parameters.state.setProperty (idBandsLow, bandsRangeSlider.getMinValue(), nullptr);
        processor.parameters.state.setProperty (idBandsHigh, bandsRangeSlider.getMaxValue(), nullptr);
        repaint();
    };
    addAndMakeVisible (bandsRangeSlider);
    setUpLabel (bandsRangeLabel, "Range");
    setUpSlider (bandsContextSlider, juce::Slider::LinearHorizontal, 0.0, 30.0, 0.1, (double) state.getProperty (idBandsContext, 4.0));
    bandsContextSlider.setSkewFactorFromMidPoint (6.0);
    bandsContextSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    bandsContextSlider.setDoubleClickReturnValue (true, 4.0);
    bandsContextSlider.textFromValueFunction = [] (double v) { return v < 0.05 ? juce::String ("Off") : juce::String (v, 1) + " / s"; };
    bandsContextSlider.updateText();
    bandsContextSlider.setTooltip ("How many times a second the context is hit: the noise below the range and the noise above it, together, in its own time whatever the Speed is. "
                                   "It fades by the Ctx rel. Nothing plays if the range is the whole spectrum. Double-click for 4.");
    player.setBandsContextRate ((float) bandsContextSlider.getValue());
    bandsContextSlider.onValueChange = [this]
    {
        player.setBandsContextRate ((float) bandsContextSlider.getValue());
        processor.parameters.state.setProperty (idBandsContext, bandsContextSlider.getValue(), nullptr);
    };
    setUpLabel (bandsContextLabel, "Context");
    setUpSlider (bandsPanSlider, juce::Slider::LinearHorizontal, 0.0, 1.0, 0.01, (double) state.getProperty (idBandsPan, 0.5));
    bandsPanSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    bandsPanSlider.setDoubleClickReturnValue (true, 0.5);
    bandsPanSlider.textFromValueFunction = [] (double v)
    {
        const int along = juce::roundToInt ((v - 0.5) * 200.0);
        return along == 0 ? juce::String ("C") : (along < 0 ? "L " : "R ") + juce::String (std::abs (along));
    };
    bandsPanSlider.updateText();
    bandsPanSlider.setTooltip ("Where across the bands and their context play, from the far left to the far right. Double-click for the centre.");
    player.setBandsPan ((float) bandsPanSlider.getValue());
    bandsPanSlider.onValueChange = [this]
    {
        player.setBandsPan ((float) bandsPanSlider.getValue());
        processor.parameters.state.setProperty (idBandsPan, bandsPanSlider.getValue(), nullptr);
    };
    setUpLabel (bandsPanLabel, "Pan");
    setUpSlider (bandsGainSlider, juce::Slider::LinearHorizontal, -30.0, 12.0, 0.5, (double) state.getProperty (idBandsGain, 0.0));
    bandsGainSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    bandsGainSlider.setDoubleClickReturnValue (true, 0.0);
    bandsGainSlider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " dB"; };
    bandsGainSlider.updateText();
    bandsGainSlider.setTooltip ("The bands' level against their context's: dB up or down. Volume moves both. Double-click for 0.");
    player.setBandsGainDb ((float) bandsGainSlider.getValue());
    bandsGainSlider.onValueChange = [this]
    {
        player.setBandsGainDb ((float) bandsGainSlider.getValue());
        processor.parameters.state.setProperty (idBandsGain, bandsGainSlider.getValue(), nullptr);
    };
    setUpLabel (bandsGainLabel, "Band dB");
    setUpSlider (bandsColumnsSlider, juce::Slider::LinearHorizontal, 1.0, (double) CalibrationPlayer::maxBandsColumns, 1.0, (double) (int) state.getProperty (idBandsColumns, 1));
    bandsColumnsSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    bandsColumnsSlider.setDoubleClickReturnValue (true, 1.0);
    bandsColumnsSlider.setTooltip ("How many places across each band plays at, spread from the far left to the far right, all at once, each with noise of its own. 1 is just the one, where Pan puts it.");
    player.setBandsColumns ((int) bandsColumnsSlider.getValue());
    bandsColumnsSlider.onValueChange = [this]
    {
        player.setBandsColumns ((int) bandsColumnsSlider.getValue());
        processor.parameters.state.setProperty (idBandsColumns, (int) bandsColumnsSlider.getValue(), nullptr);
        repaint();
    };
    setUpLabel (bandsColumnsLabel, "Columns");
    // Its areas: the cells drawn in the field, several sets of them, one picked
    {
        const auto saved = juce::StringArray::fromTokens (state.getProperty (idBandsAreas, "").toString(), ",", "");
        for (int area = 0; area < CalibrationPlayer::maxBandsAreas; ++area)
            for (int row = 0; row < CalibrationPlayer::maxBands; ++row)
                player.setBandsRowCells (area, row, (uint32_t) saved[area * CalibrationPlayer::maxBands + row].getHexValue32());
    }
    setUpSlider (bandsAreaSlider, juce::Slider::LinearHorizontal, 1.0, (double) CalibrationPlayer::maxBandsAreas, 1.0, (double) (int) state.getProperty (idBandsArea, 1));
    bandsAreaSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 20);
    bandsAreaSlider.textFromValueFunction = [] (double v) { return juce::String::charToString ((juce::juce_wchar) ('A' + juce::roundToInt (v) - 1)); };
    bandsAreaSlider.updateText();
    bandsAreaSlider.setTooltip ("Which area plays and is drawn: A to H, each its own cells. Drag in the field to draw one: every cell of it plays at once, every turn. With none drawn, the bands play each in its turn.");
    player.setBandsArea ((int) bandsAreaSlider.getValue() - 1);
    bandsAreaSlider.onValueChange = [this]
    {
        player.setBandsArea ((int) bandsAreaSlider.getValue() - 1);
        processor.parameters.state.setProperty (idBandsArea, (int) bandsAreaSlider.getValue(), nullptr);
        repaint();
    };
    setUpLabel (bandsAreaLabel, "Area");
    bandsClearButton.setTooltip ("Clear this area's cells.");
    bandsClearButton.onClick = [this]
    {
        for (int row = 0; row < CalibrationPlayer::maxBands; ++row)
            player.setBandsRowCells (player.getBandsArea(), row, 0);
        saveBandsAreas();
        repaint();
    };
    addAndMakeVisible (bandsClearButton);
    checkerModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::checker); };
    checkerModeButton.setTooltip ("A board of squares of noise: across is pan, up is frequency (20 Hz to 20 kHz). Noise across the whole spectrum plays first, "
                                  "then the squares that are on, all at once. Click a square to turn it on or off.");
    checkerModeButton.setClickingTogglesState (false);
    addAndMakeVisible (checkerModeButton);
    glideButton.setClickingTogglesState (true);
    glideButton.setToggleState (state.getProperty (idGlide, false), juce::dontSendNotification);
    player.setGlide (glideButton.getToggleState());
    glideButton.setTooltip ("Glide: on the grid, with two dots picked (of more, the first and the last), one sine tone that never stops, sliding from one to the other and back: "
                            "its pitch, its place across and its level. At each turn (the Speed's), a burst of noise across the band pass plays under it, where it is.");
    glideButton.onClick = [this]
    {
        player.setGlide (glideButton.getToggleState());
        processor.parameters.state.setProperty (idGlide, glideButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (glideButton);
    setUpSlider (sidePanSlider, juce::Slider::LinearHorizontal, 0.01, 0.5, 0.01, (double) state.getProperty (idSidePan, 0.1));
    sidePanSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    sidePanSlider.setDoubleClickReturnValue (true, 0.1);
    sidePanSlider.setTooltip ("With x3: how far to either side of the sine tone its noise's two side hits are, as a share of the field's width. Double-click for 10%.");
    setUpLabel (sidePanLabel, "Side pan");
    setUpSlider (sideGapSlider, juce::Slider::LinearHorizontal, 10.0, 500.0, 5.0, (double) state.getProperty (idSideGap, 80.0));
    sideGapSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " ms"; };
    sideGapSlider.setDoubleClickReturnValue (true, 80.0);
    sideGapSlider.setTooltip ("With x3: how long from one of the noise's three hits to the next. Double-click for 80 ms.");
    setUpLabel (sideGapLabel, "Side gap");
    noiseSidesButton.setClickingTogglesState (true);
    noiseSidesButton.setToggleState (state.getProperty (idNoiseSides, false), juce::dontSendNotification);
    player.setNoiseSides (noiseSidesButton.getToggleState());
    noiseSidesButton.setTooltip ("x3: with Noise on, the noise before a sine tone is three hits in quick succession: a little to its left, where it is, then a little to its right. "
                                 "At the field's edge, the hit that would be past it is left out.");
    noiseSidesButton.onClick = [this]
    {
        player.setNoiseSides (noiseSidesButton.getToggleState());
        processor.parameters.state.setProperty (idNoiseSides, noiseSidesButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (noiseSidesButton);
    noiseFiveButton.setClickingTogglesState (true);
    noiseFiveButton.setToggleState (state.getProperty (idNoiseFive, false), juce::dontSendNotification);
    player.setNoiseFive (noiseFiveButton.getToggleState());
    noiseFiveButton.setTooltip ("x5: with Noise on, the noise before a sine tone is five bursts at once, evenly across the field from the far left to the far right, "
                                "rather than one where the tone is. It takes x3's place while it's on.");
    noiseFiveButton.onClick = [this]
    {
        player.setNoiseFive (noiseFiveButton.getToggleState());
        processor.parameters.state.setProperty (idNoiseFive, noiseFiveButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (noiseFiveButton);

    // The noise the bursts are made of: how fast each falls away, and how fast their bottom edges fall from one to the next
    for (auto [slider, label, name, id] : { std::tuple { &slopeSlider, &slopeLabel, "Slope", idSlope }, std::tuple { &topLineSlider, &topLineLabel, "Top line", idTopLine } })
    {
        setUpSlider (*slider, juce::Slider::LinearHorizontal, CalibrationPlayer::pinkDbPerOctave, CalibrationPlayer::maxSlopeDbPerOctave, 0.1,
                     (double) state.getProperty (id, 4.5));
        slider->setDoubleClickReturnValue (true, 4.5);
        slider->textFromValueFunction = [] (double v) { return "-" + juce::String (v, 1) + " dB/oct"; };
        slider->valueFromTextFunction = [] (const juce::String& text) { return std::abs (text.getDoubleValue()); };
        slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 76, 20);
        slider->updateText();
        setUpLabel (*label, name);
    }
    setUpSlider (lowPassSlider, juce::Slider::LinearHorizontal, CalibrationPlayer::minBandOctaves, CalibrationPlayer::maxBandOctaves, 0.05,
                 CalibrationPlayer::defaultBandOctaves);
    lowPassSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 76, 20);
    setUpLabel (lowPassLabel, "Width");

    // A band pass on top of whatever's playing: drag the left thumb for its low cut, the right for its low-pass
    bandPassSlider.setSliderStyle (juce::Slider::TwoValueHorizontal);
    bandPassSlider.setRange (CalibrationPlayer::minHighPass, CalibrationPlayer::maxLowPass, 1.0);
    bandPassSlider.setSkewFactorFromMidPoint (632.0);
    bandPassSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    bandPassSlider.setMinAndMaxValues ((double) state.getProperty (idHighPass, CalibrationPlayer::minHighPass),
                                       (double) state.getProperty (idLowPass, CalibrationPlayer::maxLowPass), juce::dontSendNotification);
    bandPassSlider.setTooltip ("A band pass on top of whatever the calibration's playing, 48 dB an octave at each end: the left thumb is its low cut, "
                               "the right its low-pass. All the way out at either end is off.");
    bandPassSlider.onValueChange = [this] { applySettings(); };
    addAndMakeVisible (bandPassSlider);
    setUpLabel (bandPassLabel, "Band pass");
    bandPassText.setFont (Theme::font (12.0f));
    bandPassText.setColour (juce::Label::textColourId, Theme::text);
    bandPassText.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (bandPassText);

    // Where the bursts' tops are: all at one low pass, or each a band that far above its own low cut
    // The buttons in order, and which each is
    const CalibrationPlayer::TopEdge edgeOrder[] { CalibrationPlayer::TopEdge::window, CalibrationPlayer::TopEdge::fixed, CalibrationPlayer::TopEdge::octaves,
                                                   CalibrationPlayer::TopEdge::mels, CalibrationPlayer::TopEdge::segments, CalibrationPlayer::TopEdge::tilt };
    const char* edgeNames[] { "Slide", "Cut", "Oct", "Mel", "Auto", "Tilt" };
    const char* edgeTips[] {
        "One window as wide as the whole spectrum, slid up and down it by the height, evenly in the Heights spacing: the middle is everything, "
        "lower is the low end with its top coming down, higher is the high end with its bottom going up. A sliver of the bottom at the very bottom, "
        "and a sliver of the top at the very top.",
        "Each burst is its height as a low cut, up to the top: the higher, the less of it",
        "Each burst is a band this many octaves wide, centred on its height, so the whole band moves with it",
        "Each burst is a band this many mels wide, centred on its height, as pitch is heard: narrow in octaves up high, wide down low",
        "The grid's rows split the spectrum (20 Hz to 20 kHz, or what's pinned) into as many bands as there are rows, side by side "
        "with no overlap, evenly in the Heights spacing; each row plays its own. Elsewhere it's as Cut.",
        "No cuts: the height tilts the slope. The middle is the noise as it is, the whole spectrum; lower falls faster with 20 Hz held, so it's "
        "darker and quieter; higher falls slower with 20 kHz held, so it's brighter and quieter. The slider under it is how far it tilts at the ends."
    };
    for (size_t i = 0; i < topEdgeButtons.size(); ++i)
    {
        auto& button = topEdgeButtons[i];
        button.setButtonText (edgeNames[i]);
        button.setTooltip (edgeTips[i]);
        button.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i + 1 < topEdgeButtons.size() ? juce::Button::ConnectedOnRight : 0));
        button.onClick = [this, edge = edgeOrder[i]] { setTopEdge (edge); };
        addChildComponent (button); // hidden for now: Slide is the only one, with its width under it
    }
    setUpLabel (topEdgeLabel, "Top");
    topEdgeLabel.setVisible (false);
    player.setLowPass ((float) bandPassSlider.getMaxValue());
    player.setHighPass ((float) bandPassSlider.getMinValue());
    player.setBandOctaves ((float) (double) state.getProperty (idBandOctaves, CalibrationPlayer::defaultBandOctaves));
    player.setBandMels ((float) (double) state.getProperty (idBandMels, CalibrationPlayer::defaultBandMels));
    player.setTiltRange ((float) (double) state.getProperty (idTiltRange, CalibrationPlayer::defaultTilt));
    player.setWindowWidth ((float) (double) state.getProperty (idWindowWidth, CalibrationPlayer::defaultWindowWidth));
    setTopEdge (CalibrationPlayer::TopEdge::window); // the others are hidden, so it's always Slide

    slopeSlider.setTooltip ("How fast each burst falls away above its lowest frequency, in dB an octave. -3 is pink noise. Double-click for -4.5.");
    topLineSlider.setTooltip ("How fast the bursts' bottom edges fall from one burst to the next: each burst's volume is set to put it on this line. "
                              "The same as the slope means every burst plays at the same level. Double-click for -4.5.");
    for (auto* slider : { &volumeSlider, &depthSlider, &speedSlider, &releaseSlider, &attackSlider, &floorSlider, &sineDbSlider, &sidePanSlider, &sideGapSlider, &glideSlider, &glideGapSlider, &comparePanSlider })
        slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    speedSlider.updateText();
    releaseSlider.updateText();
    attackSlider.updateText();
    floorSlider.updateText();
    sineDbSlider.updateText();
    glideGapSlider.updateText();
    comparePanSlider.updateText();
    glideSlider.updateText();
    sidePanSlider.updateText();
    sideGapSlider.updateText();
    setUpLabel (releaseLabel, "Release");
    setUpLabel (volumeLabel, "Volume");
    setUpLabel (depthLabel, "Depth");
    setUpLabel (speedLabel, "Speed");
    depthSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + (v > 1 ? " times" : " time"); };
    depthSlider.updateText();
    depthSlider.setTooltip ("Plays each row this many times before the next row, a level louder each time, from the floor up to the volume");
    volumeSlider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " dB"; };
    volumeSlider.updateText();
    volumeSlider.setTooltip ("How loud the calibration sounds are, separately from everything else");

    playButton.setClickingTogglesState (true);
    playButton.onClick = [this]
    {
        // Guided mode starts (or carries on) its search; the others just play
        if (! isGuidedMode())
            player.setPlaying (playButton.getToggleState());
        else if (playButton.getToggleState())
            guidedView.start();
        else
            guidedView.pause();
        updateButtons();
    };
    guidedView.onPlayingChanged = [this]
    {
        playButton.setToggleState (player.isPlaying(), juce::dontSendNotification);
        updateButtons();
    };
    addChildComponent (guidedView);
    addChildComponent (pointsView);
    addChildComponent (triangleView);
    addChildComponent (angleView);
    addChildComponent (finderView);
    if (isFinderMode())
        finderView.apply();
    else if (isAngleMode())
        angleView.apply();
    else if (isTriangleMode())
        triangleView.apply();
    else if (isPointsMode())
        pointsView.apply();
    allButton.onClick = [this]
    {
        player.setPickOrder ({});
        updateButtons();
    };
    allButton.setTooltip ("Go back to playing every position in turn");
    closeButton.onClick = [this] { if (onCloseClicked) onCloseClicked(); };

    // Hold (Constant): everything at once, held, rather than bursts in turn
    constantButton.setClickingTogglesState (true);
    constantButton.setToggleState (state.getProperty (idConstant, false), juce::dontSendNotification);
    player.setConstant (constantButton.getToggleState());
    constantButton.setTooltip ("Constant: play every position at once, as steady noise with no envelope, each with its own noise, "
                               "rather than a burst at a time. All of them together are about as loud as one.");
    constantButton.onClick = [this]
    {
        player.setConstant (constantButton.getToggleState());
        processor.parameters.state.setProperty (idConstant, constantButton.getToggleState(), nullptr); // not undoable, like the rest
        updateDepthControls();
        repaint();
    };

    depthReverseButton.setClickingTogglesState (true);
    depthReverseButton.setToggleState (state.getProperty (idDepthReversed, false), juce::dontSendNotification);
    player.setDepthReversed (depthReverseButton.getToggleState());
    depthReverseButton.setTooltip ("Reverse: the depth's levels loudest first, a level quieter each time, from the volume down to the floor");
    depthReverseButton.onClick = [this]
    {
        player.setDepthReversed (depthReverseButton.getToggleState());
        processor.parameters.state.setProperty (idDepthReversed, depthReverseButton.getToggleState(), nullptr);
    };
    {
        std::set<int> swapped;
        for (const auto& token : juce::StringArray::fromTokens (state.getProperty (idSineSwapped, "").toString(), ",", ""))
            if (token.isNotEmpty())
                swapped.insert (token.getIntValue());
        player.setSineSwapped (swapped);
    }
    for (const auto& token : juce::StringArray::fromTokens (state.getProperty (idDotSteps, "").toString(), ",", ""))
        if (token.containsChar (':'))
            player.setDotSteps (token.upToFirstOccurrenceOf (":", false, false).getIntValue(), token.fromFirstOccurrenceOf (":", false, false).getIntValue());
    sineRepeatButton.setClickingTogglesState (true);
    sineRepeatButton.setToggleState (state.getProperty (idSineRepeat, false), juce::dontSendNotification);
    player.setSineRepeat (sineRepeatButton.getToggleState());
    sineRepeatButton.setTooltip ("Repeat: each sine tone plays over and over through its turn, eight times as fast as the turns (and the noise before it, with Noise on) come, "
                                 "each one's release that much shorter");
    sineRepeatButton.onClick = [this]
    {
        player.setSineRepeat (sineRepeatButton.getToggleState());
        processor.parameters.state.setProperty (idSineRepeat, sineRepeatButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (sineRepeatButton);
    noiseFirstButton.setClickingTogglesState (true);
    noiseFirstButton.setToggleState (state.getProperty (idNoiseFirst, false), juce::dontSendNotification);
    player.setNoiseFirst (noiseFirstButton.getToggleState());
    noiseFirstButton.setTooltip ("Noise first: right before each sine tone, a burst of noise across the whole range (the band pass's two thumbs) plays in the same place, "
                                 "and the tone follows half a turn later");
    noiseFirstButton.onClick = [this]
    {
        player.setNoiseFirst (noiseFirstButton.getToggleState());
        processor.parameters.state.setProperty (idNoiseFirst, noiseFirstButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (noiseFirstButton);
    noiseOnceButton.setClickingTogglesState (true);
    noiseOnceButton.setToggleState (state.getProperty (idNoiseOnce, false), juce::dontSendNotification);
    player.setNoiseOnce (noiseOnceButton.getToggleState());
    noiseOnceButton.setTooltip ("Once: with Noise on, the noise plays only before the first sine tone of each cycle, not before every one");
    noiseOnceButton.onClick = [this]
    {
        player.setNoiseOnce (noiseOnceButton.getToggleState());
        processor.parameters.state.setProperty (idNoiseOnce, noiseOnceButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (noiseOnceButton);
    sineLoudnessButton.setClickingTogglesState (true);
    sineLoudnessButton.setToggleState (state.getProperty (idSineLoudness, false), juce::dontSendNotification);
    player.setSineLoudness (sineLoudnessButton.getToggleState());
    sineLoudnessButton.setTooltip ("Ear: the sine tones' levels turned by the equal-loudness contour (Fletcher-Munson, as ISO 226 has it) upside down, for how loud they're playing: "
                                   "what the ear hears less of is turned down, the bass most of all, and more so the quieter the volume. 1000 Hz stays as it is. Full volume's taken as 90 phons.");
    sineLoudnessButton.onClick = [this]
    {
        player.setSineLoudness (sineLoudnessButton.getToggleState());
        processor.parameters.state.setProperty (idSineLoudness, sineLoudnessButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (sineLoudnessButton);
    slopeModeButton.setTooltip ("-4.5, -3 or 0 dB an octave: click to go from one to the next. -4.5 and -3 set the slope and the top line, both at once, "
                                "for the noise's bursts and the sine tones' levels alike. 0 is white noise rather than pink, and every sine tone as loud as the next.");
    player.setSineFlat (state.getProperty (idSineFlat, false));
    slopeModeButton.onClick = [this]
    {
        // -4.5, -3, 0, and round again
        const bool wasFlat = player.isSineFlat(), toFlat = ! wasFlat && std::abs (topLineSlider.getValue() - 3.0) < 0.05;
        const double next = wasFlat ? 4.5 : 3.0;
        player.setSineFlat (toFlat);
        processor.parameters.state.setProperty (idSineFlat, toFlat, nullptr);
        slopeSlider.setValue (next, juce::dontSendNotification);
        topLineSlider.setValue (next, juce::dontSendNotification);
        applySettings();
    };
    addAndMakeVisible (slopeModeButton);
    sineReferenceButton.setClickingTogglesState (true);
    sineReferenceButton.setToggleState (state.getProperty (idSineReference, false), juce::dontSendNotification);
    player.setCompareOn (sineReferenceButton.getToggleState());
    sineReferenceButton.setTooltip ("1k: while you add or drag a band or a point of the curve on the EQ graph, and only then, it plays a 1000 Hz tone, noise, a tone at its frequency, noise, round and round "
                                    "at the Speed, all at the place across the 1k pan slider says. Let go and it stops.");
    sineReferenceButton.onClick = [this]
    {
        player.setCompareOn (sineReferenceButton.getToggleState());
        processor.parameters.state.setProperty (idSineReference, sineReferenceButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (sineReferenceButton);
    sineChordButton.setClickingTogglesState (true);
    sineChordButton.setToggleState (state.getProperty (idSineChord, false), juce::dontSendNotification);
    player.setSineChord (sineChordButton.getToggleState());
    sineChordButton.setTooltip ("Chord: on the grid, the picked sine tones in one column all play at once, in the turn of the topmost of them, rather than one after another");
    sineChordButton.onClick = [this]
    {
        player.setSineChord (sineChordButton.getToggleState());
        processor.parameters.state.setProperty (idSineChord, sineChordButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (sineChordButton);
    {
        const auto saved = state.getProperty (idSineHeld, 1);
        player.setSineHeld (saved.isBool() ? ((bool) saved ? 1 : 0) : (int) saved);
    }
    auto showSineHeld = [this]
    {
        const int how = player.getSineHeld();
        sineHeldButton.setButtonText (how == 0 ? "Hit" : how == 1 ? "Held" : "Beep");
        sineHeldButton.setToggleState (how != 0, juce::dontSendNotification);
    };
    showSineHeld();
    sineHeldButton.setTooltip ("Click to go round Hit, Held and Beep. Beep: on the grid the sine beeps over and over, eight to a turn, on the last dot hit, while the noise is hit in its own slower time under it, neither waiting for the other. Hit: the sine's hit each turn. Held: on the grid, Sine's sine sounds steadily instead of being hit again each turn, moving to each dot in its turn, with the noise hit under it each time (Once: only at the start of a cycle). With Chord on as well, a column's picked sines all sound steadily together, a dot added or taken away heard at once. Hit: the sine's hit each turn as before.");
    sineHeldButton.onClick = [this, showSineHeld]
    {
        player.setSineHeld ((player.getSineHeld() + 1) % 3);
        processor.parameters.state.setProperty (idSineHeld, player.getSineHeld(), nullptr);
        showSineHeld();
    };
    addAndMakeVisible (sineHeldButton);
    gridInverseButton.setClickingTogglesState (true);
    gridInverseButton.setToggleState (state.getProperty (idGridInverse, false), juce::dontSendNotification);
    player.setGridInverse (gridInverseButton.getToggleState());
    gridInverseButton.setTooltip ("Inv: on the grid, half a turn after each band of noise, everything but that band plays: the spectrum below it and above it together, as loud, with the same attack and release.");
    gridInverseButton.onClick = [this]
    {
        player.setGridInverse (gridInverseButton.getToggleState());
        processor.parameters.state.setProperty (idGridInverse, gridInverseButton.getToggleState(), nullptr);
    };
    addAndMakeVisible (gridInverseButton);
    sineButton.setClickingTogglesState (true);
    sineButton.setToggleState (state.getProperty (idSine, false), juce::dontSendNotification);
    player.setSine (sineButton.getToggleState());
    sineButton.setTooltip ("Sine: each dot plays a sine wave at its height's frequency, rather than noise from there up. Shift-click a dot on the grid to turn just that one the other way about.");
    sineButton.onClick = [this]
    {
        player.setSine (sineButton.getToggleState());
        processor.parameters.state.setProperty (idSine, sineButton.getToggleState(), nullptr);
        updateSineControls();
    };
    updateSineControls();
    for (auto* button : { &playButton, &allButton, &closeButton, &constantButton, &depthReverseButton, &sineButton })
        addAndMakeVisible (button);

    // How many times a row plays at each depth level
    setUpSlider (repeatsSlider, juce::Slider::LinearHorizontal, 1, CalibrationPlayer::maxDepthRepeats, 1, (int) state.getProperty (idRepeats, 1));
    repeatsSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    repeatsSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + (v > 1 ? " times" : " time"); };
    repeatsSlider.updateText();
    repeatsSlider.setTooltip ("Plays each row this many times at each depth level before going up to the next");
    setUpLabel (repeatsLabel, "Repeats");

    // What the depth and repeats work on
    // In the order they're shown: Dot, Row, Col, Cycle
    const char* unitNames[] { "Dot", "Row", "Col", "Cycle", "Path", "Picked" };
    const char* unitTips[] {
        "Each dot plays at every level (and its repeats) before the next dot",
        "Each row plays at every level (and its repeats) before the next row. On the graph, a row is a spot across its pan steps.",
        "Goes down each column in turn, and each column plays at every level (and its repeats) before the next column. "
        "On the graph, a column is one pan step down every spot.",
        "Every dot plays at one level (and its repeats), then every dot at the next level",
        "The grid's dots (or the picked ones) along the shortest way through them all, there and back. Each dot plays at every level (and its repeats) before the next.",
        "An order laid over the grid, round and round: click the dots in the order they should play, any dot as often as you like "
        "(its numbers show under it). Right-click a dot to take it out; Delete (or Play all) clears it. With none, every dot as it's read."
    };
    const auto& units = depthUnitShown;
    for (size_t i = 0; i < depthUnitButtons.size(); ++i)
    {
        auto& button = depthUnitButtons[i];
        button.setButtonText (unitNames[i]);
        button.setTooltip (unitTips[i]);
        button.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i + 1 < depthUnitButtons.size() ? juce::Button::ConnectedOnRight : 0));
        button.onClick = [this, unit = units[i]] { setDepthUnit (unit); };
        addAndMakeVisible (button);
    }
    setUpLabel (depthUnitLabel, "On each");
    setDepthUnit ((CalibrationPlayer::DepthUnit) juce::jlimit (0, 5, (int) state.getProperty (idDepthUnit, (int) CalibrationPlayer::DepthUnit::row)));

    // How the heights are spaced
    const char* spacingNames[] { "Log", "Mel", "Hz" };
    const char* spacingTips[] {
        "The low cuts are evenly spaced in octaves: each step up is the same ratio. The usual.",
        "The low cuts are evenly spaced in mels, roughly how pitch is heard: between the other two",
        "The low cuts are evenly spaced in Hz: each step up is the same number of Hz, so nearly all of them are high"
    };
    for (size_t i = 0; i < spacingButtons.size(); ++i)
    {
        auto& button = spacingButtons[i];
        button.setButtonText (spacingNames[i]);
        button.setTooltip (spacingTips[i]);
        button.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i + 1 < spacingButtons.size() ? juce::Button::ConnectedOnRight : 0));
        button.onClick = [this, i] { setHeightSpacing ((CalibrationPlayer::HeightSpacing) i); };
        addAndMakeVisible (button);
    }
    pinButton.setTooltip ("Pin the bottom and top heights to frequencies of your own, rather than spreading them between 20 Hz and 20 kHz");
    pinButton.onClick = [this] { showHeightPins(); };
    addAndMakeVisible (pinButton);
    panButton.setTooltip ("How positions across are spaced between your ears, and the pan law that turns a position into a level in each ear");
    panButton.onClick = [this] { showPanOptions(); };
    addAndMakeVisible (panButton);
    setUpLabel (spacingLabel, "Heights");
    spacingLabel.setJustificationType (juce::Justification::centredRight);

    // Spots on the EQ graph, the grid, or a square to drag about
    guidedModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::sequence); };
    guidedModeButton.setTooltip ("Experimental: a guided search. It gives you one change to the curve at a time to try by ear, and keeps the ones that hold up.");
    for (auto* button : { &spotsModeButton, &gridModeButton, &squareModeButton, &guidedModeButton })
    {
        button->setClickingTogglesState (false);
        addAndMakeVisible (*button);
    }
    squareModeButton.onClick = [this]
    {
        CalibrationSettings::setSymmetryOn (processor.parameters.state, player, false);
        setMode (CalibrationPlayer::Mode::square);
    };
    symmetryModeButton.onClick = [this]
    {
        CalibrationSettings::setSymmetryOn (processor.parameters.state, player, true);
        setMode (CalibrationPlayer::Mode::square);
    };
    symmetryModeButton.setTooltip ("Four dots in a rectangle centred on the middle of the soundstage. Drag any one and the others follow, "
                                   "mirrored left to right and top to bottom, as it plays.");
    symmetryModeButton.setClickingTogglesState (false);
    for (size_t i = 0; i < symmetryGroupButtons.size(); ++i)
    {
        auto& button = symmetryGroupButtons[i];
        button.setButtonText (i == 0 ? "1 group" : i == 1 ? "2 groups" : i == 2 ? "Radial" : "Box");
        button.setTooltip (i == 0 ? "Four dots in a rectangle centred on the middle, mirrored both ways"
                           : i == 1 ? "Two groups of four: a rectangle you put anywhere on the left, and its mirror image on the right, played a dot and then its twin"
                           : i == 2 ? "Dots evenly round a circle about the middle: drag any one to turn it and make it bigger or smaller. They play round in turn."
                                    : "Four corners anywhere, with a level line through the middle inside them by the padding: its dot steps across after the corners. "
                                      "Drag a corner to resize it, or inside it to move it.");
        button.setClickingTogglesState (false);
        button.onClick = [this, i]
        {
            CalibrationSettings::setSymmetryGroups (processor.parameters.state, player, (int) i + 1);
            if (i == 3)
                fitBoxLine();
            refreshSpots();
            repaint();
        };
        addChildComponent (button);
    }
    symmetrySquareButton.setTooltip ("Just a rectangle, anywhere and any shape: its four corners play, then a dot a step further round its edge each cycle. "
                                     "Drag inside it to move it, a corner to resize it.");
    symmetrySquareButton.setClickingTogglesState (false);
    symmetrySquareButton.onClick = [this]
    {
        auto& state = processor.parameters.state;
        CalibrationSettings::setSymmetryGroups (state, player, 5);
        CalibrationSettings::setSymmetryLineCircle (state, player, false);
        CalibrationSettings::setSymmetryLineWave (state, player, false);
        CalibrationSettings::setSymmetryLineRect (state, player, true);
        CalibrationSettings::setSymmetryLineZigzag (state, player, false);
        CalibrationSettings::setSymmetryLineMirror (state, player, false);
        setSymmetryLine (true, player.getSymmetryLineLow(), player.getSymmetryLineHigh(), player.getSymmetryLineStep());
        refreshSpots();
        repaint();
    };
    addChildComponent (symmetrySquareButton);
    symmetryFiveButton.setTooltip ("A rectangle, anywhere and any shape, with a dot at its centre: top left, top right, the centre, bottom left, bottom right. "
                                   "On the centre's spot: a louder dot, the centre (one cycle, a rest the next), then a quieter dot. "
                                   "Drag inside it to move it, a corner to resize it.");
    symmetryFiveButton.setClickingTogglesState (false);
    symmetryFiveButton.onClick = [this]
    {
        auto& state = processor.parameters.state;
        CalibrationSettings::setSymmetryGroups (state, player, 7);
        CalibrationSettings::setSymmetryCentre (state, player, 0);
        CalibrationSettings::setSymmetryLineCircle (state, player, false);
        CalibrationSettings::setSymmetryLineWave (state, player, false);
        CalibrationSettings::setSymmetryLineRect (state, player, true);
        CalibrationSettings::setSymmetryLineZigzag (state, player, false);
        CalibrationSettings::setSymmetryLineMirror (state, player, false);
        setSymmetryLine (true, player.getSymmetryLineLow(), player.getSymmetryLineHigh(), player.getSymmetryLineStep());
        symmetryLineDbSlider.updateText();
        refreshSpots();
        repaint();
    };
    addChildComponent (symmetryFiveButton);
    symmetryCircleOnlyButton.setTooltip ("Just a circle: a dot a step further round it each hit, and nothing else. Travel moves the whole circle along a path. "
                                         "Drag its edge to resize it; with Travel off, its middle to move it.");
    symmetryCircleOnlyButton.setClickingTogglesState (false);
    symmetryCircleOnlyButton.onClick = [this]
    {
        auto& state = processor.parameters.state;
        CalibrationSettings::setSymmetryGroups (state, player, 8);
        CalibrationSettings::setSymmetryCentre (state, player, 0);
        CalibrationSettings::setSymmetryLineZigzag (state, player, false);
        CalibrationSettings::setSymmetryLineWave (state, player, false);
        CalibrationSettings::setSymmetryLineRect (state, player, false);
        CalibrationSettings::setSymmetryLineCircle (state, player, true);
        CalibrationSettings::setSymmetryLineMirror (state, player, false);
        setSymmetryLine (true, player.getSymmetryLineLow(), player.getSymmetryLineHigh(), player.getSymmetryLineStep());
        refreshSpots();
        repaint();
    };
    symmetryLinePerDotButton.setTooltip ("The line's dot hits on every turn, at a steady tempo, and one of the dots hits along with every so many of its hits "
                                         "(as many as 'line hits'), at the same moment.");
    symmetryLinePerDotButton.setClickingTogglesState (false);
    symmetryLinePerDotButton.onClick = [this]
    {
        auto& state = processor.parameters.state;
        CalibrationSettings::setSymmetryLinePerDot (state, player, ! player.isSymmetryLinePerDot());
        refreshSpots();
        repaint();
    };
    lineCornersButton.setTooltip ("Four dots round the line, one above and one below each end: its upright edges stay upright, the other two lean "
                                  "as the line does. Drag a corner up or down for how far they are from the line; each plays as loud as its end.");
    lineCornersButton.setClickingTogglesState (false);
    lineCornersButton.onClick = [this]
    {
        auto& state = processor.parameters.state;
        const bool on = ! player.isLineCornersOn();
        CalibrationSettings::setLineCorners (state, player, on, player.getLineCornersGap());
        if (on && ! player.isSymmetryLineAcross())
            CalibrationSettings::setSymmetryLineAcross (state, player, true); // a line lying across, so its corners make a shape
        refreshSpots();
        repaint();
    };
    lineTravelButton.setTooltip ("The whole line moves along a path, keeping its length and tilt: a step further each cycle, back and forth. "
                                 "Drag the path's two ends to put it anywhere.");
    lineTravelButton.setClickingTogglesState (false);
    lineTravelButton.onClick = [this]
    {
        if (player.getSymmetryGroups() == 8)
            CalibrationSettings::setCircleTravelOn (processor.parameters.state, player, ! player.isCircleTravelOn()); // Circle only has its own
        else if (player.getSymmetryGroups() == 5)
            CalibrationSettings::setSquareTravelOn (processor.parameters.state, player, ! player.isSquareTravelOn()); // and Square
        else
            CalibrationSettings::setLineTravel (processor.parameters.state, player, ! player.isLineTravelOn(), player.getLineTravelPath(), player.getLineTravelStep());
        refreshSpots();
        repaint();
    };
    lineTravelStepSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    lineTravelStepSlider.setRange (0.1, 100.0, 0.1);
    lineTravelStepSlider.setSkewFactorFromMidPoint (5.0); // most of it for the slow end
    lineTravelStepSlider.setValue (player.getLineTravelStep() * 100.0, juce::dontSendNotification);
    lineTravelStepSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultLineTravelStep * 100.0);
    lineTravelStepSlider.textFromValueFunction = [] (double v) { return juce::String (v, v >= 10.0 ? 0 : 1) + "% path"; };
    lineTravelStepSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    lineTravelStepSlider.updateText();
    lineTravelStepSlider.setTooltip ("How much of its path the line goes each cycle, however long the path is. Right is faster; 100% is end to end in a cycle. Double-click for 10%.");
    lineTravelStepSlider.onValueChange = [this]
    {
        CalibrationSettings::setLineTravel (processor.parameters.state, player, player.isLineTravelOn(), player.getLineTravelPath(), (float) lineTravelStepSlider.getValue() / 100.0f);
    };
    symmetryLineHitsSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    symmetryLineHitsSlider.setRange (1.0, CalibrationPlayer::maxLineHits, 1.0);
    symmetryLineHitsSlider.setValue (player.getSymmetryLineHits(), juce::dontSendNotification);
    symmetryLineHitsSlider.setDoubleClickReturnValue (true, 1.0);
    symmetryLineHitsSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + ((int) v == 1 ? " line hit" : " line hits"); };
    symmetryLineHitsSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getIntValue(); };
    symmetryLineHitsSlider.updateText();
    symmetryLineHitsSlider.setTooltip ("How many times the line's dot hits each cycle, one after another, a step further each time. Double-click for 1.");
    symmetryLineHitsSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetryLineHits (processor.parameters.state, player, (int) symmetryLineHitsSlider.getValue());
    };
    symmetrySlowButton.setTooltip ("The dots, all but the line's, at a quarter of the speed: each takes four turns, and rings longer. The line's dot plays as it did.");
    symmetrySlowButton.setClickingTogglesState (false);
    symmetrySlowButton.onClick = [this]
    {
        CalibrationSettings::setSymmetrySlow (processor.parameters.state, player, ! player.isSymmetrySlow(), player.getSymmetrySlowRelease());
        refreshSpots();
        repaint();
    };
    symmetrySlowReleaseSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    symmetrySlowReleaseSlider.setRange (1.0, CalibrationPlayer::maxSlowRelease, 0.25);
    symmetrySlowReleaseSlider.setValue (player.getSymmetrySlowRelease(), juce::dontSendNotification);
    symmetrySlowReleaseSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultSlowRelease);
    symmetrySlowReleaseSlider.textFromValueFunction = [] (double v) { return juce::String (v, std::abs (v - std::round (v)) < 0.01 ? 0 : 2) + "x release"; };
    symmetrySlowReleaseSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    symmetrySlowReleaseSlider.updateText();
    symmetrySlowReleaseSlider.setTooltip ("How many times as long the slow dots' release is as Release sets. Double-click for 8.");
    symmetrySlowReleaseSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetrySlow (processor.parameters.state, player, player.isSymmetrySlow(), (float) symmetrySlowReleaseSlider.getValue());
    };
    symmetryRoundsButton.setTooltip ("Its dots louder for one round, then quieter for three, over and over, as if they came forward and went back. "
                                     "The line's dot plays and moves every round all the same.");
    symmetryRoundsButton.setClickingTogglesState (false);
    symmetryRoundsButton.onClick = [this]
    {
        CalibrationSettings::setSymmetryRounds (processor.parameters.state, player, ! player.isSymmetryRounds(), player.getSymmetryRoundsDb());
        refreshSpots();
        repaint();
    };
    symmetryRoundsDbSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    symmetryRoundsDbSlider.setRange (0.0, CalibrationPlayer::maxRoundsDb, 0.5);
    symmetryRoundsDbSlider.setValue (player.getSymmetryRoundsDb(), juce::dontSendNotification);
    symmetryRoundsDbSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultRoundsDb);
    symmetryRoundsDbSlider.textFromValueFunction = [] (double v) { return juce::String (v, std::abs (v - std::round (v)) < 0.01 ? 0 : 1) + " dB 3D"; };
    symmetryRoundsDbSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    symmetryRoundsDbSlider.updateText();
    symmetryRoundsDbSlider.setTooltip ("How much louder the louder round is, and how much quieter the three quieter ones. Double-click for 6 dB.");
    symmetryRoundsDbSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetryRounds (processor.parameters.state, player, player.isSymmetryRounds(), (float) symmetryRoundsDbSlider.getValue());
    };
    fiveSpreadSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    fiveSpreadSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 80, 20);
    fiveSpreadSlider.setRange (0.0, CalibrationPlayer::maxFiveSpreadDb, 0.5);
    fiveSpreadSlider.setValue (player.getFiveSpreadDb(), juce::dontSendNotification);
    fiveSpreadSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultFiveSpreadDb);
    fiveSpreadSlider.textFromValueFunction = [] (double v) { return juce::String (v, std::abs (v - std::round (v)) < 0.01 ? 0 : 1) + " dB spread"; };
    fiveSpreadSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    fiveSpreadSlider.updateText();
    fiveSpreadSlider.setTooltip ("How much louder the dot before the centre is, and how much quieter the one after, both on the centre's spot. Double-click for 6 dB.");
    fiveSpreadSlider.onValueChange = [this] { CalibrationSettings::setFiveSpreadDb (processor.parameters.state, player, (float) fiveSpreadSlider.getValue()); };
    addChildComponent (fiveSpreadSlider);
    symmetryLineOnlyButton.setTooltip ("Just a line: its two ends play, then a dot a step further along it each cycle, back and forth. "
                                       "Drag an end to move it, the line to move it all; Alt-drag an end to set how loud it is.");
    symmetryLineOnlyButton.setClickingTogglesState (false);
    symmetryLineOnlyButton.onClick = [this]
    {
        auto& state = processor.parameters.state;
        CalibrationSettings::setSymmetryGroups (state, player, 6);
        CalibrationSettings::setSymmetryLineZigzag (state, player, false);
        CalibrationSettings::setSymmetryLineCircle (state, player, false);
        CalibrationSettings::setSymmetryLineWave (state, player, false);
        CalibrationSettings::setSymmetryLineRect (state, player, false);
        CalibrationSettings::setSymmetryLineMirror (state, player, false);
        setSymmetryLine (true, player.getSymmetryLineLow(), player.getSymmetryLineHigh(), player.getSymmetryLineStep());
        refreshSpots();
        repaint();
    };
    addChildComponent (symmetryLineOnlyButton);
    boxPaddingSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    boxPaddingSlider.setRange (0.0, CalibrationPlayer::maxBoxPadding * 100.0, 1.0);
    boxPaddingSlider.setValue (player.getSymmetryBoxPadding() * 100.0, juce::dontSendNotification);
    boxPaddingSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultBoxPadding * 100.0);
    boxPaddingSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 84, 20);
    boxPaddingSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + "% padding"; };
    boxPaddingSlider.updateText();
    boxPaddingSlider.setTooltip ("How far inside the box its line stops, at each side, as a share of the box's width. Double-click for 20%.");
    boxPaddingSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetryBoxPadding (processor.parameters.state, player, (float) boxPaddingSlider.getValue() / 100.0f);
        fitBoxLine();
    };
    addChildComponent (boxPaddingSlider);
    symmetryShapeDbSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    symmetryShapeDbSlider.setRange (CalibrationPlayer::minShapeDb, CalibrationPlayer::maxShapeDb, 0.5);
    symmetryShapeDbSlider.setValue (player.getSymmetryShapeDb(), juce::dontSendNotification);
    symmetryShapeDbSlider.setDoubleClickReturnValue (true, 0.0);
    symmetryShapeDbSlider.textFromValueFunction = [this] (double v)
    {
        const bool whole = std::abs (v - std::round (v)) < 0.01;
        return (v > 0.0 ? "+" : "") + juce::String (v, whole ? 0 : 1) + (player.hasSymmetryBackBox() ? " dB front" : player.getSymmetryGroups() == 6 ? " dB ends" : player.getSymmetryGroups() >= 4 ? " dB corners" : " dB dots");
    };
    symmetryShapeDbSlider.valueFromTextFunction = [] (const juce::String& text) { return text.retainCharacters ("-+.0123456789").getDoubleValue(); };
    symmetryShapeDbSlider.updateText();
    symmetryShapeDbSlider.setTooltip ("How loud the shape's dots play next to the line's dot (and the centre). Double-click for the same level.");
    symmetryShapeDbSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetryShapeDb (processor.parameters.state, player, (float) symmetryShapeDbSlider.getValue());
    };
    addChildComponent (symmetryShapeDbSlider);
    for (auto* slider : { &symmetryLineDbSlider, &backBoxDbSlider })
    {
        slider->setSliderStyle (juce::Slider::LinearHorizontal);
        slider->setRange (CalibrationPlayer::minShapeDb, CalibrationPlayer::maxShapeDb, 0.5);
        slider->valueFromTextFunction = [] (const juce::String& text) { return text.retainCharacters ("-+.0123456789").getDoubleValue(); };
        addChildComponent (*slider);
    }
    symmetryLineDbSlider.setValue (player.getSymmetryLineDb(), juce::dontSendNotification);
    symmetryLineDbSlider.setDoubleClickReturnValue (true, 0.0);
    symmetryLineDbSlider.textFromValueFunction = [this] (double v)
    {
        const bool whole = std::abs (v - std::round (v)) < 0.01;
        return (v > 0.0 ? "+" : "") + juce::String (v, whole ? 0 : 1) + (player.getSymmetryGroups() == 7 ? " dB centre" : " dB line");
    };
    symmetryLineDbSlider.updateText();
    symmetryLineDbSlider.setTooltip ("How loud the line's dot plays, louder or quieter than it would be. Double-click for 0 dB.");
    symmetryLineDbSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetryLineDb (processor.parameters.state, player, (float) symmetryLineDbSlider.getValue());
    };
    backBoxDbSlider.setValue (player.getSymmetryBackBoxDb(), juce::dontSendNotification);
    backBoxDbSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultBackBoxDb);
    backBoxDbSlider.textFromValueFunction = [] (double v)
    {
        const bool whole = std::abs (v - std::round (v)) < 0.01;
        return (v > 0.0 ? "+" : "") + juce::String (v, whole ? 0 : 1) + " dB back";
    };
    backBoxDbSlider.updateText();
    backBoxDbSlider.setTooltip ("How loud the back box's corners play, next to the line's dot. Double-click for -6 dB.");
    backBoxDbSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetryBackBoxDb (processor.parameters.state, player, (float) backBoxDbSlider.getValue());
    };
    boxBackButton.setTooltip ("A second box of four corners, behind the first: drag its corners and inside it on their own. "
                              "The front's four play, then the back's, then the line's dot; the front louder than the line, the back quieter.");
    boxBackButton.setClickingTogglesState (false);
    boxBackButton.onClick = [this]
    {
        auto& state = processor.parameters.state;
        const bool on = ! player.isSymmetryBoxBackOn();
        CalibrationSettings::setSymmetryBoxBackOn (state, player, on);
        if (on)
        {
            // Inside the front one, if it isn't already
            const auto front = player.getSymmetryBox(), back = player.getSymmetryBackBox();
            const auto frontArea = juce::Rectangle<float> (front.x - 0.5f * front.width, front.y - 0.5f * front.height, front.width, front.height);
            const auto backArea = juce::Rectangle<float> (back.x - 0.5f * back.width, back.y - 0.5f * back.height, back.width, back.height);
            if (! frontArea.contains (backArea) || backArea == frontArea)
                CalibrationSettings::setSymmetryBackBox (state, player, front.x, front.y, 0.6f * front.width, 0.6f * front.height);
            // The front louder than the line, the back quieter
            const float line = player.getSymmetryLineDb();
            if (player.getSymmetryShapeDb() <= line)
                CalibrationSettings::setSymmetryShapeDb (state, player, line + 3.0f);
            if (player.getSymmetryBackBoxDb() >= line)
                CalibrationSettings::setSymmetryBackBoxDb (state, player, line + CalibrationPlayer::defaultBackBoxDb);
        }
        boxBackKeys = false;
        refreshSpots();
        repaint();
    };
    addChildComponent (boxBackButton);
    radialCountSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    radialCountSlider.setRange (CalibrationPlayer::minRadialCount, CalibrationPlayer::maxRadialCount, 1.0);
    radialCountSlider.setValue (player.getRadialCount(), juce::dontSendNotification);
    radialCountSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultRadialCount);
    radialCountSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
    radialCountSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " dots"; };
    radialCountSlider.updateText();
    radialCountSlider.setTooltip ("How many dots round the circle. Double-click for 6.");
    radialCountSlider.onValueChange = [this]
    {
        CalibrationSettings::setRadial (processor.parameters.state, player, (int) radialCountSlider.getValue(), player.getRadialRadius(), player.getRadialAngle());
        repaint();
    };
    addChildComponent (radialCountSlider);
    symmetryLineButton.setTooltip ("One more dot on the centre line, played once a cycle after the others, a step further up or down each time, "
                                   "back and forth between the line's ends. Drag the ends to set its range.");
    symmetryLineButton.setClickingTogglesState (false);
    symmetryLineButton.onClick = [this]
    {
        setSymmetryLine (! player.isSymmetryLineOn(), player.getSymmetryLineLow(), player.getSymmetryLineHigh(), player.getSymmetryLineStep());
        refreshSpots();
    };
    addChildComponent (symmetryLineButton);
    symmetryLineAcrossButton.setTooltip ("The line across the middle instead, its dot going left and right");
    symmetryLineAcrossButton.setClickingTogglesState (false);
    symmetryLineAcrossButton.onClick = [this]
    {
        CalibrationSettings::setSymmetryLineAcross (processor.parameters.state, player, ! player.isSymmetryLineAcross());
        refreshSpots();
        repaint();
    };
    addChildComponent (symmetryLineAcrossButton);
    symmetryLineCircleButton.setTooltip ("The line's shape: straight; a circle, its dot going clockwise round it, Step a share of a full turn each cycle; "
                                         "a zigzag, its dot going along its edges, each row of corners at its own level (Alt-drag a corner); "
                                         "or a square wave, its dot at the next corner each cycle, back and forth (Teeth and Swing under the field). "
                                         "Drag the circle's centre to move it and its edge to resize it.");
    symmetryLineCircleButton.setClickingTogglesState (false);
    symmetryLineCircleButton.onClick = [this]
    {
        // Straight, then a circle, a square wave, a rectangle, a zigzag, then straight again
        auto& state = processor.parameters.state;
        const int shape = player.isSymmetryLineCircle() ? 1 : player.isSymmetryLineWave() ? 2 : player.isSymmetryLineRect() ? 3 : player.isSymmetryLineZigzag() ? 4 : 0,
                  next = (shape + 1) % 5;
        CalibrationSettings::setSymmetryLineCircle (state, player, next == 1);
        CalibrationSettings::setSymmetryLineWave (state, player, next == 2);
        CalibrationSettings::setSymmetryLineRect (state, player, next == 3);
        CalibrationSettings::setSymmetryLineZigzag (state, player, next == 4);
        symmetryLineStepSlider.updateText();
        refreshSpots();
        repaint();
    };
    addChildComponent (symmetryLineCircleButton);
    symmetryLineWaveButton.setTooltip ("A square wave along the line instead: out to one side, along, across to the other, and so on between its ends. "
                                       "Its dot plays at the next corner each cycle, back and forth. Teeth and Swing (under the field) shape it.");
    symmetryLineWaveButton.setClickingTogglesState (false);
    symmetryLineWaveButton.onClick = [this]
    {
        CalibrationSettings::setSymmetryLineWave (processor.parameters.state, player, ! player.isSymmetryLineWave());
        if (player.isSymmetryLineWave())
            CalibrationSettings::setSymmetryLineCircle (processor.parameters.state, player, false);
        symmetryLineStepSlider.updateText();
        refreshSpots();
        repaint();
    };
    addChildComponent (symmetryLineWaveButton);
    for (auto* slider : { &edgeAcrossSlider, &edgeUpSlider })
    {
        slider->setSliderStyle (juce::Slider::LinearHorizontal);
        slider->setRange (CalibrationPlayer::minEdgeDots, CalibrationPlayer::maxEdgeDots, 1.0);
        slider->setDoubleClickReturnValue (true, CalibrationPlayer::defaultEdgeDots);
        slider->valueFromTextFunction = [] (const juce::String& text) { return text.getIntValue(); };
        slider->onValueChange = [this]
        {
            CalibrationSettings::setSymmetryEdgeDots (processor.parameters.state, player, (int) edgeAcrossSlider.getValue(), (int) edgeUpSlider.getValue());
            refreshSpots();
            repaint();
        };
        addChildComponent (*slider);
    }
    edgeAcrossSlider.setValue (player.getSymmetryAcrossDots(), juce::dontSendNotification);
    edgeAcrossSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " top"; };
    edgeAcrossSlider.updateText();
    edgeAcrossSlider.setTooltip ("How many dots along the top and along the bottom, the corners counted. Double-click for 2, just the corners.");
    edgeUpSlider.setValue (player.getSymmetryUpDots(), juce::dontSendNotification);
    edgeUpSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " side"; };
    edgeUpSlider.updateText();
    edgeUpSlider.setTooltip ("How many dots up each side, the corners counted. Double-click for 2, just the corners.");
    edgeNearestButton.setTooltip ("In the top and bottom rows, only the three dots nearest where the line's dot is across, following it as it moves. Needs the line on and more than 3 on top.");
    edgeParallelButton.setTooltip ("The dots along two lines either side of the line instead, as long as it and turning with it, each with as many as 'top'. "
                                   "Each cycle plays the three on one nearest the line's dot, the line's dot, then the three on the other. Off the field, a dot's silent. Needs a straight line.");
    edgeParallelButton.setClickingTogglesState (false);
    edgeParallelButton.onClick = [this]
    {
        CalibrationSettings::setSymmetryParallel (processor.parameters.state, player, ! player.isSymmetryParallel(), player.getSymmetryParallelGap());
        refreshSpots();
        repaint();
    };
    edgeParallelGapSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    edgeParallelGapSlider.setRange (CalibrationPlayer::minParallelGap * 100.0, CalibrationPlayer::maxParallelGap * 100.0, 0.5);
    edgeParallelGapSlider.setValue (player.getSymmetryParallelGap() * 100.0, juce::dontSendNotification);
    edgeParallelGapSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultParallelGap * 100.0);
    edgeParallelGapSlider.textFromValueFunction = [] (double v) { return juce::String (v, std::abs (v - std::round (v)) < 0.01 ? 0 : 1) + "% gap"; };
    edgeParallelGapSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    edgeParallelGapSlider.updateText();
    edgeParallelGapSlider.setTooltip ("How far each of the two lines is from the line, as a share of the field. Double-click for 15%.");
    edgeParallelGapSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetryParallel (processor.parameters.state, player, player.isSymmetryParallel(), (float) edgeParallelGapSlider.getValue() / 100.0f);
        repaint();
    };
    edgeNearestButton.setClickingTogglesState (false);
    edgeNearestButton.onClick = [this]
    {
        CalibrationSettings::setSymmetryEdgeNearest (processor.parameters.state, player, ! player.isSymmetryEdgeNearest());
        refreshSpots();
        repaint();
    };
    for (auto* slider : { &waveTeethSlider, &waveSwingSlider })
    {
        slider->setSliderStyle (juce::Slider::LinearHorizontal);
        slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
        addChildComponent (*slider);
    }
    waveTeethSlider.setRange (CalibrationPlayer::minWaveTeeth, CalibrationPlayer::maxWaveTeeth, 1.0);
    waveTeethSlider.setValue (player.getSymmetryWaveTeeth(), juce::dontSendNotification);
    waveTeethSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultWaveTeeth);
    waveTeethSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + ((int) v == 1 ? " tooth" : " teeth"); };
    waveTeethSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getIntValue(); };
    waveTeethSlider.updateText();
    waveTeethSlider.setTooltip ("How many teeth the wave has between the line's ends, each a full wave, four corners. Double-click for 3.");
    waveTeethSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetryWave (processor.parameters.state, player, (int) waveTeethSlider.getValue(), player.getSymmetryWaveSwing());
        repaint();
    };
    waveSwingSlider.setRange (CalibrationPlayer::minWaveSwing * 100.0, CalibrationPlayer::maxWaveSwing * 100.0, 0.5);
    waveSwingSlider.setValue (player.getSymmetryWaveSwing() * 100.0, juce::dontSendNotification);
    waveSwingSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultWaveSwing * 100.0);
    waveSwingSlider.textFromValueFunction = [] (double v) { return juce::String (v, std::abs (v - std::round (v)) < 0.01 ? 0 : 1) + "% swing"; };
    waveSwingSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    waveSwingSlider.updateText();
    waveSwingSlider.setTooltip ("How far the wave goes out either side of the line, as a share of the field. Double-click for 10%.");
    waveSwingSlider.onValueChange = [this]
    {
        CalibrationSettings::setSymmetryWave (processor.parameters.state, player, player.getSymmetryWaveTeeth(), (float) waveSwingSlider.getValue() / 100.0f);
        repaint();
    };
    symmetryCentreButton.setTooltip ("Which dots play: the shape's outside ones, those and its centre too (+ Centre), or just its centre. "
                                     "With two groups, each group's centre.");
    symmetryCentreButton.setClickingTogglesState (false);
    symmetryCentreButton.onClick = [this]
    {
        CalibrationSettings::setSymmetryCentre (processor.parameters.state, player, (player.getSymmetryCentre() + 1) % 3);
        refreshSpots();
        repaint();
    };
    addChildComponent (symmetryCentreButton);
    symmetryMirrorButton.setTooltip ("A second line (or circle), the first mirrored across the middle: its dot plays straight after the first's, "
                                     "at the same place on it. The first moves off the middle if it's on it.");
    symmetryMirrorButton.setClickingTogglesState (false);
    symmetryMirrorButton.onClick = [this]
    {
        const bool mirror = ! player.isSymmetryLineMirror();
        auto& state = processor.parameters.state;
        CalibrationSettings::setSymmetryLineMirror (state, player, mirror);
        if (mirror && ! player.isSymmetryLineAcross() && ! player.isSymmetryLineCircle() && std::abs (player.getSymmetryLineOffset() - 0.5f) < 0.02f)
            CalibrationSettings::setSymmetryLineOffset (state, player, 0.3f); // so the two aren't one on the other
        if (mirror && player.hasSymmetryLineRect() && player.getSymmetryRect().x - 0.5f * player.getSymmetryRect().width < 0.5f
            && player.getSymmetryRect().x + 0.5f * player.getSymmetryRect().width > 0.5f)
        {
            // Off the middle, so it and its twin don't overlap
            const auto rect = player.getSymmetryRect();
            const float width = std::min (rect.width, 0.3f);
            CalibrationSettings::setSymmetryRect (state, player, 0.45f - 0.5f * width, rect.y, width, rect.height);
        }
        if (mirror && player.isSymmetryLineCircle() && std::abs (player.getSymmetryCircleCentre().x - 0.5f) < 0.02f)
            CalibrationSettings::setSymmetryCircle (state, player, 0.3f, player.getSymmetryCircleCentre().y, std::min (player.getSymmetryCircleRadius(), 0.18f));
        refreshSpots();
        repaint();
    };
    addChildComponent (symmetryMirrorButton);
    symmetryLineStepSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    symmetryLineStepSlider.setRange (CalibrationPlayer::minLineStepShare * 100.0, CalibrationPlayer::maxLineStepShare * 100.0, 0.5);
    symmetryLineStepSlider.setValue (player.getSymmetryLineStep() * 100.0, juce::dontSendNotification);
    symmetryLineStepSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultLineStepShare * 100.0);
    symmetryLineStepSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 96, 20);
    symmetryLineStepSlider.textFromValueFunction = [this] (double v)
    {
        if (symmetryRowCrowded) // sharing the row with the levels: as short as it'll go
            return juce::String (v, v < 10.0 ? 1 : 0) + (player.isSymmetryLineCircle() ? "% turn" : player.hasSymmetryLineRect() ? "% round" : "% step");
        return juce::String (v, v < 10.0 ? 1 : 0) + (player.isSymmetryLineCircle() ? "% of a turn" : player.hasSymmetryLineRect() ? "% of the way round" : "% a cycle");
    };
    symmetryLineStepSlider.updateText();
    symmetryLineStepSlider.setTooltip ("How fast the line's dot crosses the line: the share of its length it goes each cycle (once round the dots), however long it is and however many times it hits. Right is faster; 100% crosses it in one cycle. Double-click for 5%.");
    symmetryLineStepSlider.onValueChange = [this]
    {
        setSymmetryLine (player.isSymmetryLineOn(), player.getSymmetryLineLow(), player.getSymmetryLineHigh(), (float) symmetryLineStepSlider.getValue() / 100.0f);
    };
    addChildComponent (symmetryLineStepSlider);
    addAndMakeVisible (symmetryModeButton);
    squareModeButton.setTooltip ("A square of dots you drag anywhere: across is from your left ear to your right, and up is a higher low cut");
    for (size_t i = 0; i < squareSizeButtons.size(); ++i)
    {
        const bool isLine = i == 3;
        const int size = isLine ? 3 : (int) i + 1;
        auto& button = squareSizeButtons[i];
        button.setButtonText (isLine ? juce::String ("3D") : juce::String (size) + " x " + juce::String (size));
        button.setTooltip (isLine ? juce::String ("A line of three dots, its ends and its middle, that you turn about in three dimensions: "
                                                  "drag the field around it to turn it. Turned toward you is louder, away quieter.")
                                  : size == 1 ? juce::String ("A single dot, at the middle of the square")
                                  : juce::String (size * size) + " dots, " + juce::String (size) + " along each side");
        button.onClick = [this, size, isLine]
        {
            auto square = player.getSquare();
            square.line = isLine;
            if (! isLine)
                square.size = size;
            setSquare (square);
        };
        addChildComponent (button);
    }
    squarePathButton.setTooltip ("The square travels back and forth along a line at a constant speed. While it's on, drag on the field to draw the line, "
                                 "or drag its ends. Turning it off leaves the square where it's got to.");
    squarePathButton.setClickingTogglesState (false);
    squarePathButton.onClick = [this] { setSquarePathOn (! player.isSquarePathOn()); };
    addChildComponent (squarePathButton);
    gridCellsButton.setTooltip ("Each position plays a 2 x 2, its four dots in turn; a repeat repeats all four. The outermost touch the field's edges, however big they are.");
    gridCellsButton.setClickingTogglesState (false);
    gridCellsButton.onClick = [this]
    {
        CalibrationSettings::setGridCellsOn (processor.parameters.state, player, ! player.isGridCellsOn());
        refreshSpots();
        resized();
        repaint();
    };
    addChildComponent (gridCellsButton);
    gridCellSizeSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    gridCellSizeSlider.setRange (CalibrationPlayer::minSquareSide, 1.0, 0.01);
    gridCellSizeSlider.setValue (player.getGridCellSize(), juce::dontSendNotification);
    gridCellSizeSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultGridCellSize);
    gridCellSizeSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
    gridCellSizeSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "% size"; };
    gridCellSizeSlider.updateText();
    gridCellSizeSlider.setTooltip ("How big each 2 x 2 is, as a share of the field. How many there are stays the same, and the outermost still touch the edges.");
    gridCellSizeSlider.onValueChange = [this]
    {
        CalibrationSettings::setGridCellSize (processor.parameters.state, player, (float) gridCellSizeSlider.getValue());
        repaint();
    };
    addChildComponent (gridCellSizeSlider);
    gridBackButton.setTooltip ("A second layer of the grid behind the first, quieter by its depth, played after it. Front and Back pick which one you see and select on.");
    gridBackButton.setClickingTogglesState (false);
    gridBackButton.onClick = [this]
    {
        CalibrationSettings::setGridBackOn (processor.parameters.state, player, ! player.isGridBackOn());
        viewedLayer = player.isGridBackOn() ? viewedLayer : 0;
        refreshSpots();
        resized();
        repaint();
    };
    addChildComponent (gridBackButton);
    gridRotationSlider.setSliderStyle (juce::Slider::LinearBar);
    gridRotationSlider.setRange (-180.0, 180.0, 1.0);
    gridRotationSlider.setValue (player.getGridRotation(), juce::dontSendNotification);
    gridRotationSlider.setDoubleClickReturnValue (true, 0.0);
    gridRotationSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0"); };
    gridRotationSlider.updateText();
    gridRotationSlider.setTooltip ("Turns the grid's dots about the middle of the field, clockwise: each plays where it's turned to, its pan and its height both, "
                                   "the grid shrunk just enough to stay on the field. The marks show where. Double-click for 0. Not with 2 x 2 or Constant.");
    gridRotationSlider.onValueChange = [this]
    {
        CalibrationSettings::setGridRotation (processor.parameters.state, player, (float) gridRotationSlider.getValue());
        repaint();
    };
    addChildComponent (gridRotationSlider);
    for (size_t i = 0; i < gridLayerButtons.size(); ++i)
    {
        auto& button = gridLayerButtons[i];
        button.setButtonText (i == 0 ? "Front" : "Back");
        button.setTooltip (i == 0 ? "See and select on the front layer" : "See and select on the back layer");
        button.setClickingTogglesState (false);
        button.onClick = [this, i] { viewedLayer = (int) i; refreshSpots(); repaint(); };
        addChildComponent (button);
    }
    gridBackDbSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    gridBackDbSlider.setRange (CalibrationPlayer::minGridBackDb, 0.0, 1.0);
    gridBackDbSlider.setValue (player.getGridBackDb(), juce::dontSendNotification);
    gridBackDbSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultGridBackDb);
    gridBackDbSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 68, 20);
    gridBackDbSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + " dB back"; };
    gridBackDbSlider.updateText();
    gridBackDbSlider.setTooltip ("How much quieter the back layer is: how far behind the front it sits. Double-click for -12 dB.");
    gridBackDbSlider.onValueChange = [this] { CalibrationSettings::setGridBackDb (processor.parameters.state, player, (float) gridBackDbSlider.getValue()); };
    addChildComponent (gridBackDbSlider);
    squarePathSpeedSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    squarePathSpeedSlider.setRange (CalibrationPlayer::minSquarePathSpeed, CalibrationPlayer::maxSquarePathSpeed, 0.01);
    squarePathSpeedSlider.setSkewFactorFromMidPoint (CalibrationPlayer::defaultSquarePathSpeed);
    squarePathSpeedSlider.setValue (player.getSquarePathSpeed(), juce::dontSendNotification);
    squarePathSpeedSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultSquarePathSpeed);
    squarePathSpeedSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 96, 20);
    squarePathSpeedSlider.textFromValueFunction = [] (double v) { return juce::String (v, 2) + " widths/sec"; };
    squarePathSpeedSlider.updateText();
    squarePathSpeedSlider.setTooltip ("How fast the square travels, in the field's widths a second, so a longer line takes longer. Double-click for 0.25.");
    squarePathSpeedSlider.onValueChange = [this] { CalibrationSettings::setSquarePathSpeed (processor.parameters.state, player, (float) squarePathSpeedSlider.getValue()); };
    addChildComponent (squarePathSpeedSlider);
    for (auto& slider : squareLevelSliders)
    {
        slider.setSliderStyle (juce::Slider::LinearVertical);
        slider.setRange (CalibrationPlayer::minLineLevelDb, CalibrationPlayer::maxLineLevelDb, 0.1);
        slider.setDoubleClickReturnValue (true, 0.0);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setPopupDisplayEnabled (true, true, this);
        slider.textFromValueFunction = [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (v, 1) + " dB"; };
        slider.setTooltip ("How far forward (louder) or back (quieter) it is. Shift-drag on the field to push it too. Double-click for 0 dB.");
        slider.onValueChange = [this] { setSquareLevels ((float) squareLevelSliders[0].getValue(), (float) squareLevelSliders[1].getValue()); };
        addChildComponent (slider);
    }
    pointsModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::points); };
    pointsModeButton.setTooltip ("Three sounds at a time: a line's two ends and the point halfway along it, heard and not shown. "
                                 "Next goes on to the next line, across, up and in depth.");
    pointsModeButton.setClickingTogglesState (false);
    addAndMakeVisible (pointsModeButton);
    finderModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::finder); };
    finderModeButton.setTooltip ("A frequency finder: five sine tones round a centre frequency, evenly spaced in log frequency, all in the middle. "
                                 "It plays the top, the bottom, the one below the top, the one above the bottom, then the centre, round and round.");
    finderModeButton.setClickingTogglesState (false);
    addAndMakeVisible (finderModeButton);
    angleModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::angle); };
    angleModeButton.setTooltip ("A right angle on the field: two legs square to each other, as many points along each as you ask for, played from one end round the corner "
                                "to the other and back. Drag the corner to move it, a leg's end to turn it and set that leg's length.");
    angleModeButton.setClickingTogglesState (false);
    addAndMakeVisible (angleModeButton);
    triangleModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::triangle); };
    triangleModeButton.setTooltip ("A triangle on the field, played as six points clockwise: its corners and the middles of its edges. "
                                   "Drag inside it to move it, a corner to resize and turn it.");
    triangleModeButton.setClickingTogglesState (false);
    addAndMakeVisible (triangleModeButton);
    lineModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::line); };
    lineModeButton.setTooltip ("Draw a line on the field: a sine glides back and forth along it, always sounding, with noise bursts under it where it's got to. "
                               "Across is from your left ear to your right, and up is a higher frequency (Range sets the bottom's and the top's).");
    lineModeButton.setClickingTogglesState (false);
    addAndMakeVisible (lineModeButton);
    lineSweepSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    lineSweepSlider.setRange (CalibrationPlayer::minLineSweep, CalibrationPlayer::maxLineSweep, 0.05);
    lineSweepSlider.setSkewFactorFromMidPoint (4.0);
    lineSweepSlider.setValue (player.getLineSweep(), juce::dontSendNotification);
    lineSweepSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultLineSweep);
    lineSweepSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    // Shown as the whole cycle, there and back: twice a sweep
    lineSweepSlider.textFromValueFunction = [] (double v) { return juce::String (2.0 * v, v < 5.0 ? 2 : 1) + " s"; };
    lineSweepSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue() * 0.5; };
    lineSweepSlider.updateText();
    lineSweepSlider.setTooltip ("Cycle: how long the sine takes to go along the line and back again. Double-click for 8 s.");
    setUpLabel (lineSweepLabel, "Cycle");
    lineSweepSlider.onValueChange = [this] { CalibrationSettings::setLineSweep (processor.parameters.state, player, (float) lineSweepSlider.getValue()); };
    addChildComponent (lineSweepSlider);

    // Where the point is in its cycle, following it; dragged, it puts the point there. And Pause, which keeps it there
    linePhaseSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    linePhaseSlider.setRange (0.0, 100.0, 0.1);
    linePhaseSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    linePhaseSlider.setTextValueSuffix (" %");
    linePhaseSlider.setNumDecimalPlacesToDisplay (1);
    linePhaseSlider.setTooltip ("Where the point is in its cycle: 0 to 50% along the line, 50 to 100% back (or once round a shape). Drag to put it anywhere, paused or not.");
    setUpLabel (linePhaseLabel, "Position");
    linePhaseSlider.onValueChange = [this] { player.seekLine ((float) (linePhaseSlider.getValue() / 100.0)); repaint(); };
    addChildComponent (linePhaseSlider);
    linePauseButton.setClickingTogglesState (true);
    linePauseButton.setTooltip ("Pause: the point stops where it is and goes on sounding there. Drag Position to move it.");
    linePauseButton.onClick = [this] { player.setLinePaused (linePauseButton.getToggleState()); };
    addChildComponent (linePauseButton);

    // Line mode's shape: a line there and back, or a triangle or a square gone round
    player.setLineShape ((int) processor.parameters.state.getProperty (idLineShape, 0));
    for (size_t i = 0; i < lineShapeButtons.size(); ++i)
    {
        auto& button = lineShapeButtons[i];
        button.setButtonText (i == 0 ? "Line" : i == 1 ? "Tri" : i == 2 ? "Square" : "Circle");
        button.setTooltip (i == 0 ? "A line: the point goes along it and back"
                                  : juce::String (i == 1 ? "A triangle" : i == 2 ? "A square" : "A circle") + ": the point goes round it, once a cycle. Its centre is where the line's middle was; "
                                    "drag its marked point to turn and resize it about its centre (Shift for upright), drag inside it to move it.");
        button.setClickingTogglesState (false);
        button.onClick = [this, i]
        {
            player.setLineShape ((int) i);
            processor.parameters.state.setProperty (idLineShape, (int) i, nullptr);
            refreshSpots();
            repaint();
        };
        addChildComponent (button);
    }

    // Line mode's point gliding along, or stepping from position to position
    for (size_t i = 0; i < lineStyleButtons.size(); ++i)
    {
        const bool stepped = i == 1;
        auto& button = lineStyleButtons[i];
        button.setButtonText (stepped ? "Steps" : "Glide");
        button.setTooltip (stepped ? "The line divided into positions, its ends among them, played one at a time there and back. "
                                     "Repeats sets how many times each plays (with On each on Dot) before the next."
                                   : "A point gliding back and forth along the line, the bursts playing wherever it's got to");
        button.setClickingTogglesState (false);
        button.onClick = [this, stepped] { setLineStepped (stepped); };
        addChildComponent (button);
    }
    lineStepsSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    lineStepsSlider.setRange (CalibrationPlayer::minLineSteps, CalibrationPlayer::maxLineSteps, 1.0);
    lineStepsSlider.setValue (player.getLineSteps(), juce::dontSendNotification);
    lineStepsSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultLineSteps);
    lineStepsSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 96, 20);
    lineStepsSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " positions"; };
    lineStepsSlider.updateText();
    lineStepsSlider.setTooltip ("How many positions the line's divided into, both its ends among them. Double-click for "
                                + juce::String (CalibrationPlayer::defaultLineSteps) + ".");
    lineStepsSlider.onValueChange = [this]
    {
        CalibrationSettings::setLineSteps (processor.parameters.state, player, (int) lineStepsSlider.getValue());
        repaint (gridArea.expanded (16));
    };
    addChildComponent (lineStepsSlider);

    // How loud each end of the line is, faded evenly between
    for (size_t i = 0; i < lineLevelSliders.size(); ++i)
    {
        auto& slider = lineLevelSliders[i];
        slider.setSliderStyle (juce::Slider::LinearVertical);
        slider.setRange (CalibrationPlayer::minLineLevelDb, CalibrationPlayer::maxLineLevelDb, 0.1);
        slider.setValue (i == 0 ? player.getLineStartDb() : player.getLineEndDb(), juce::dontSendNotification);
        slider.setDoubleClickReturnValue (true, 0.0);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setPopupDisplayEnabled (true, true, this);
        slider.textFromValueFunction = [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (v, 1) + " dB"; };
        slider.setTooltip (juce::String (i == 0 ? "How loud the line's start is" : "How loud the line's end is")
                           + ", faded evenly to the other along it. Shift-drag an end on the field to push it forward or back too. Double-click for 0 dB.");
        slider.onValueChange = [this] { setLineLevels ((float) lineLevelSliders[0].getValue(), (float) lineLevelSliders[1].getValue()); };
        addChildComponent (slider);
    }
    gridModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::grid); };
    rangeModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::range); };
    rangeModeButton.setTooltip ("A range you choose, split into a bottom, a middle and a top, each sharply band-passed, played top to bottom");
    rangeModeButton.setClickingTogglesState (false);
    addAndMakeVisible (rangeModeButton);

    rangeSlider.setSliderStyle (juce::Slider::TwoValueHorizontal);
    rangeSlider.setRange (20.0, 20000.0, 1.0);
    rangeSlider.setSkewFactorFromMidPoint (632.0);
    rangeSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    rangeSlider.setMinAndMaxValues (player.getRangeLow(), player.getRangeHigh(), juce::dontSendNotification);
    rangeSlider.setTooltip ("The range: everything plays inside it, as a bottom, a middle and a top, each a sharp band");
    rangeSlider.onValueChange = [this] { applyRange(); };
    addChildComponent (rangeSlider);
    middleSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    middleSlider.setRange (CalibrationPlayer::minRangeMiddle * 100.0, CalibrationPlayer::maxRangeMiddle * 100.0, 1.0);
    middleSlider.setValue (player.getRangeMiddle() * 100.0, juce::dontSendNotification);
    middleSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultRangeMiddle * 100.0);
    middleSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    middleSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + "%"; };
    middleSlider.updateText();
    middleSlider.setTooltip ("How much of the range (in octaves) the middle takes, in the middle of it; the top and bottom share the rest. Double-click for 50%.");
    middleSlider.onValueChange = [this] { applyRange(); };
    addChildComponent (middleSlider);
    for (auto [label, text] : { std::pair { &rangeLabel, "Range" }, std::pair { &middleLabel, "Middle" } })
    {
        label->setText (text, juce::dontSendNotification);
        label->setFont (Theme::font (12.0f));
        label->setColour (juce::Label::textColourId, Theme::textDim);
        addChildComponent (*label);
    }
    spotsModeButton.onClick = [this] { setMode (CalibrationPlayer::Mode::spots); };
    spotsModeButton.setTooltip ("Play 2 to 4 spots that you place on the EQ graph, for lining up with bands exactly");

    for (int count = 2; count <= CalibrationPlayer::maxSpots; ++count)
    {
        auto& button = spotCountButtons[(size_t) (count - 2)];
        button.setButtonText (juce::String (count) + " spots");
        button.onClick = [this, count] { CalibrationSettings::setSpotCount (processor.parameters.state, player, count); refreshSpots(); };
        addChildComponent (button);
    }

    // The pan range the spots play across (two thumbs), and in how many steps
    spotsPan.setSliderStyle (juce::Slider::TwoValueHorizontal);
    spotsPan.setRange (-1.0, 1.0, 0.01);
    spotsPan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    spotsPan.setTooltip ("The range the spots play across, from your left ear to your right. With more than one pan step, they sweep across it.");
    spotsPan.onValueChange = [this]
    {
        CalibrationSettings::setPanRange (processor.parameters.state, player, (float) spotsPan.getMinValue(), (float) spotsPan.getMaxValue());
        repaint();
    };
    addChildComponent (spotsPan);

    panStepsSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    panStepsSlider.setRange (1, CalibrationPlayer::maxPanSteps, 1);
    panStepsSlider.setValue (CalibrationSettings::getPanSteps (processor.parameters.state), juce::dontSendNotification);
    panStepsSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    panStepsSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + ((int) v == 1 ? " step" : " steps"); };
    panStepsSlider.updateText();
    panStepsSlider.setTooltip ("Plays each spot at this many positions across the pan range, left to right, before the next spot");
    panStepsSlider.onValueChange = [this] { CalibrationSettings::setPanSteps (processor.parameters.state, player, (int) panStepsSlider.getValue()); };
    addChildComponent (panStepsSlider);
    panStepsLabel.setText ("Pan steps", juce::dontSendNotification);
    panStepsLabel.setFont (Theme::font (12.0f));
    panStepsLabel.setColour (juce::Label::textColourId, Theme::textDim);
    addChildComponent (panStepsLabel);

    // Symmetry's column up the left scrolls, its buttons and sliders inside it
    symmetryColumn.setViewedComponent (&symmetryColumnContent, false);
    symmetryColumn.setScrollBarsShown (true, false);
    symmetryColumn.setScrollBarThickness (6);
    for (auto* child : std::initializer_list<juce::Component*> { &symmetrySquareButton, &symmetryLineOnlyButton, &symmetryFiveButton, &symmetryCentreButton, &symmetryLineButton,
                                                                 &symmetryLineCircleButton, &symmetryLineWaveButton, &symmetryLineAcrossButton, &symmetryMirrorButton,
                                                                 &boxBackButton, &backBoxDbSlider, &edgeAcrossSlider, &edgeUpSlider, &edgeNearestButton,
                                                                 &edgeParallelButton, &edgeParallelGapSlider, &symmetryRoundsButton, &symmetryRoundsDbSlider,
                                                                 &symmetrySlowButton, &symmetrySlowReleaseSlider, &symmetryLineHitsSlider, &symmetryLinePerDotButton,
                                                                 &lineTravelButton, &lineTravelStepSlider, &symmetryCircleOnlyButton, &lineCornersButton })
        symmetryColumnContent.addChildComponent (child);
    for (auto& button : symmetryGroupButtons)
        symmetryColumnContent.addChildComponent (button);
    addChildComponent (symmetryColumn);

    CalibrationSettings::apply (processor.parameters.state, player);

    setWantsKeyboardFocus (true);
    applySettings();
    refreshSpots();
    updateSineControls(); // now the mode's known: Line mode has only its own controls
    updateButtons();
    startTimerHz (30);
}

CalibrationPanel::~CalibrationPanel()
{
    stop();
}

void CalibrationPanel::stop()
{
    guidedView.leave();
    player.setPlaying (false);
    playButton.setToggleState (false, juce::dontSendNotification);
    updateButtons();
}

CalibrationPlayer::Mode CalibrationPanel::mode() const
{
    return CalibrationSettings::getMode (processor.parameters.state);
}

bool CalibrationPanel::isShowingSpots() const
{
    return mode() == CalibrationPlayer::Mode::spots;
}

//==============================================================================
// Drag mode. The field is the grid's area: (0, 0) is its bottom left, (1, 1) its top right.
juce::Point<float> CalibrationPanel::toPanel (juce::Point<float> onField) const
{
    return { (float) gridArea.getX() + onField.x * (float) gridArea.getWidth(),
             (float) gridArea.getBottom() - onField.y * (float) gridArea.getHeight() };
}

juce::Point<float> CalibrationPanel::toField (juce::Point<float> onPanel) const
{
    return { (onPanel.x - (float) gridArea.getX()) / (float) std::max (1, gridArea.getWidth()),
             ((float) gridArea.getBottom() - onPanel.y) / (float) std::max (1, gridArea.getHeight()) };
}

juce::Rectangle<float> CalibrationPanel::squareOutline() const
{
    const auto square = player.getMovingSquare();
    const auto topLeft = toPanel ({ square.x - square.width * 0.5f, square.y + square.height * 0.5f });
    const auto bottomRight = toPanel ({ square.x + square.width * 0.5f, square.y - square.height * 0.5f });
    return juce::Rectangle<float> (topLeft, bottomRight).expanded (15.0f);
}

juce::Rectangle<float> CalibrationPanel::squareHandle() const
{
    return juce::Rectangle<float> (16.0f, 16.0f).withCentre (squareOutline().getBottomRight().translated (-2.0f, -2.0f));
}

CalibrationPanel::SquareDrag CalibrationPanel::squareHitAt (juce::Point<float> onPanel) const
{
    const auto square = player.getSquare();
    if (player.isSquareTravelling())
    {
        // Its line's ends, and anywhere else on the field starts a new line
        const auto path = player.getKeptSquarePath();
        if (onPanel.getDistanceFrom (toPanel (path.end())) <= 10.0f)
            return SquareDrag::pathEnd;
        if (onPanel.getDistanceFrom (toPanel (path.start())) <= 10.0f)
            return SquareDrag::pathStart;
        return gridArea.toFloat().expanded (6.0f).contains (onPanel) ? SquareDrag::pathNew : SquareDrag::none;
    }
    if (! square.line)
        return squareHandle().contains (onPanel) ? SquareDrag::resize : squareOutline().contains (onPanel) ? SquareDrag::move : SquareDrag::none;

    // A line: its ends, then the line, then the field around it, which turns it
    const auto first = toPanel (square.dot (0)), last = toPanel (square.dot (2));
    if (onPanel.getDistanceFrom (last) <= 10.0f)
        return SquareDrag::lastEnd;
    if (onPanel.getDistanceFrom (first) <= 10.0f)
        return SquareDrag::firstEnd;
    juce::Point<float> nearest;
    if (juce::Line<float> (first, last).getDistanceFromPoint (onPanel, nearest) <= 9.0f)
        return SquareDrag::move;
    return gridArea.toFloat().expanded (6.0f).contains (onPanel) ? SquareDrag::turn : SquareDrag::none;
}

CalibrationPlayer::Square CalibrationPanel::turned (CalibrationPlayer::Square square, float right, float up)
{
    // About the axis across the way it's dragged, so its near side follows the mouse, by how far it's dragged
    const float angle = std::sqrt (right * right + up * up);
    if (angle < 1.0e-6f)
        return square;
    const float ax = -up / angle, ay = right / angle; // and no z: the axis is in the field's plane
    const float c = std::cos (angle), sn = std::sin (angle);
    const float vx = square.dirX, vy = square.dirY, vz = square.dirZ;
    const float dot = ax * vx + ay * vy;
    // Rodrigues: v cos + (a x v) sin + a (a . v)(1 - cos)
    const float crossX = ay * vz, crossY = -ax * vz, crossZ = ax * vy - ay * vx;
    square.dirX = vx * c + crossX * sn + ax * dot * (1.0f - c);
    square.dirY = vy * c + crossY * sn + ay * dot * (1.0f - c);
    square.dirZ = vz * c + crossZ * sn;
    return square;
}

void CalibrationPanel::setSquarePathOn (bool shouldTravel)
{
    auto& state = processor.parameters.state;
    if (shouldTravel)
    {
        // The first time, a line from where the square is toward the far side of the field, as loud as it is
        if (! state.hasProperty (CalibrationSettings::idSquarePathX1))
        {
            const auto square = player.getSquare();
            const float farSide = square.x <= 0.5f ? 1.0f - square.width * 0.5f : square.width * 0.5f;
            CalibrationSettings::setSquarePath (state, player, { square.x, square.y, farSide, square.y });
        }
        if (! state.hasProperty (CalibrationSettings::idSquarePathStartDb))
            CalibrationSettings::setSquarePathLevels (state, player, player.getSquareLevel(), player.getSquareLevel());
    }
    else
    {
        // It stays where it's got to, and as loud as it had got
        const auto moved = player.getMovingSquare();
        const float level = player.getMovingSquareLevel();
        CalibrationSettings::setSquarePathOn (state, player, false);
        CalibrationSettings::setSquareLevel (state, player, level);
        setSquare (moved);
        return;
    }
    CalibrationSettings::setSquarePathOn (state, player, true);
    refreshSpots();
    repaint();
}

void CalibrationPanel::setSquare (CalibrationPlayer::Square square)
{
    CalibrationSettings::setSquare (processor.parameters.state, player, square);
    refreshSpots();
    repaint();
}

void CalibrationPanel::setSquareLevels (float startDb, float endDb)
{
    auto& state = processor.parameters.state;
    if (player.isSquareTravelling())
        CalibrationSettings::setSquarePathLevels (state, player, startDb, endDb);
    else
        CalibrationSettings::setSquareLevel (state, player, startDb);
    const bool travelling = player.isSquareTravelling();
    squareLevelSliders[0].setValue (travelling ? player.getSquarePathStartDb() : player.getSquareLevel(), juce::dontSendNotification);
    squareLevelSliders[1].setValue (player.getSquarePathEndDb(), juce::dontSendNotification);
    repaint();
}

void CalibrationPanel::layoutSquareLevels()
{
    // Under Path: one slider, or side by side for the two ends of its line
    const int top = squarePathButton.getBottom() + 6;
    auto strip = juce::Rectangle<int> (squarePathButton.getX(), top, squarePathButton.getWidth(), std::max (0, gridArea.getBottom() + 4 - top));
    if (player.isSquareTravelling())
    {
        squareLevelSliders[0].setBounds (strip.removeFromLeft (strip.getWidth() / 2));
        squareLevelSliders[1].setBounds (strip);
    }
    else
    {
        squareLevelSliders[0].setBounds (strip);
    }
}

void CalibrationPanel::startPlaying()
{
    if (! player.isPlaying())
    {
        player.setPlaying (true);
        playButton.setToggleState (true, juce::dontSendNotification);
    }
    updateButtons();
}

void CalibrationPanel::paintField (juce::Graphics& g, const juce::String& hint)
{
    const auto field = gridArea.toFloat();
    g.setFont (Theme::font (10.5f));
    g.setColour (Theme::textFaint);
    g.drawText ("Left", gridArea.getX(), gridArea.getBottom() + 4, 60, 14, juce::Justification::centredLeft);
    g.drawText ("Right", gridArea.getRight() - 60, gridArea.getBottom() + 4, 60, 14, juce::Justification::centredRight);
    if (lineLevelSliders[0].isVisible())
    {
        // Under the ends' levels
        g.setFont (Theme::font (9.5f));
        auto caption = lineLevelSliders[0].getBounds().getUnion (lineLevelSliders[1].getBounds()).withY (gridArea.getBottom() + 8).withHeight (14);
        g.drawText ("Start", caption.removeFromLeft (caption.getWidth() / 2), juce::Justification::centred);
        g.drawText ("End", caption, juce::Justification::centred);
        g.setFont (Theme::font (10.5f));
    }
    if (squareLevelSliders[0].isVisible())
    {
        g.setFont (Theme::font (9.5f));
        auto caption = squareLevelSliders[0].getBounds().withY (gridArea.getBottom() + 8).withHeight (14);
        if (squareLevelSliders[1].isVisible())
        {
            g.drawText ("Start", caption, juce::Justification::centred);
            g.drawText ("End", squareLevelSliders[1].getBounds().withY (caption.getY()).withHeight (14), juce::Justification::centred);
        }
        else
        {
            g.drawText ("Level", caption, juce::Justification::centred);
        }
        g.setFont (Theme::font (10.5f));
    }
    if (lineSweepSlider.isVisible() || lineStepsSlider.isVisible() || squarePathSpeedSlider.isVisible() || radialCountSlider.isVisible() || symmetryLineStepSlider.isVisible()
        || waveTeethSlider.isVisible())
        g.drawText (boxPaddingSlider.isVisible() ? "Box" : radialCountSlider.isVisible() ? "Radial" : waveTeethSlider.isVisible() ? "Wave" : symmetryLineStepSlider.isVisible() ? "Line" : squarePathSpeedSlider.isVisible() ? "Travel" : lineStepsSlider.isVisible() ? "Positions" : "Sweep", columnsCaption, juce::Justification::centredRight); // its slider's where the columns are
    else if (hint.isNotEmpty())
        g.drawText (hint, gridArea.getX(), gridArea.getBottom() + 22, gridArea.getWidth(), 28, juce::Justification::centredLeft, true);

    g.setColour (Theme::panel);
    g.fillRoundedRectangle (field.expanded (6.0f), Theme::cornerRadius);

    // Up the side: the low cut at that height, at whichever frequencies are well apart with this spacing
    using Ticks = std::array<std::pair<float, const char*>, 4>;
    const auto heights = player.getHeights();
    const auto spacing = heights.spacing;
    auto ticks = spacing == CalibrationPlayer::HeightSpacing::hertz ? Ticks { { { 20.0f, "20" }, { 5000.0f, "5k" }, { 10000.0f, "10k" }, { 15000.0f, "15k" } } }
               : spacing == CalibrationPlayer::HeightSpacing::mels  ? Ticks { { { 20.0f, "20" }, { 1000.0f, "1k" }, { 3000.0f, "3k" }, { 10000.0f, "10k" } } }
                                                                    : Ticks { { { 20.0f, "20" }, { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } } };
    // Pinned, the field's between your own two frequencies: those, and two evenly between
    std::array<juce::String, 4> pinnedLabels;
    if (heights.pinned)
        for (size_t i = 0; i < ticks.size(); ++i)
        {
            ticks[i].first = (float) CalibrationPlayer::frequencyAtHeight ((double) i / 3.0, heights);
            pinnedLabels[i] = Format::frequencyShort (ticks[i].first);
            ticks[i].second = pinnedLabels[i].toRawUTF8();
        }
    for (auto [frequency, label] : ticks)
    {
        const float y = toPanel ({ 0.0f, (float) CalibrationPlayer::heightOfFrequency (frequency, heights) }).y;
        g.setColour (Theme::textFaint);
        g.drawText (label, gridArea.getX() - 46, (int) y - 7, 38, 14, juce::Justification::centredRight);
        if (frequency > ticks[0].first)
        {
            g.setColour (Theme::border.withAlpha (0.6f));
            g.drawHorizontalLine ((int) y, field.getX(), field.getRight());
        }
    }
}

void CalibrationPanel::paintSquarePath (juce::Graphics& g)
{
    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.5f));
    g.drawText ("Drag to draw its line, or drag the ends. Shift-drag an end up or down: louder or quieter.",
                gridArea.reduced (8, 4).removeFromTop (16), juce::Justification::centredLeft, true);

    const auto path = player.getKeptSquarePath();
    const auto start = toPanel (path.start()), end = toPanel (path.end());
    const auto hover = squareDrag != SquareDrag::none ? squareDrag : squareHitAt (getMouseXYRelative().toFloat());
    g.setColour (Theme::accent.withAlpha (0.55f));
    g.drawLine ({ start, end }, 2.0f);
    for (auto [point, which, levelDrag, db] : { std::tuple { start, SquareDrag::pathStart, SquareDrag::startLevel, player.getSquarePathStartDb() },
                                                std::tuple { end, SquareDrag::pathEnd, SquareDrag::endLevel, player.getSquarePathEndDb() } })
    {
        // Bigger the louder (pushed toward you), smaller the quieter
        const bool isHot = hover == which || hover == levelDrag || hover == SquareDrag::bothLevels;
        const float radius = juce::jlimit (2.5f, 10.0f, 5.0f + 0.2f * db) + (isHot ? 1.5f : 0.0f);
        const auto handle = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (point);
        g.setColour (Theme::raisedHover.brighter (0.25f));
        g.fillEllipse (handle);
        g.setColour (Theme::accent.withAlpha (0.8f));
        g.drawEllipse (handle, 1.2f);
        if (std::abs (db) >= 0.05f)
        {
            g.setColour (Theme::textFaint);
            g.setFont (Theme::font (10.0f));
            g.drawText ((db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB", juce::Rectangle<float> (60.0f, 14.0f).withPosition (point.x + radius + 4.0f, point.y - radius - 12.0f),
                        juce::Justification::centredLeft, false);
        }
    }
}

void CalibrationPanel::layoutSymmetrySliders()
{
    // The radial count (or the box's padding) and the line's step share the row under the field when both are there.
    // The shape's level and the line's: the box's under + Centre, where the line's buttons would be, their values
    // underneath; otherwise in that row too, everything in it as short as it'll go
    const bool box = player.getSymmetryGroups() == 4;
    for (auto* slider : { &symmetryShapeDbSlider, &symmetryLineDbSlider }) // the box's go in the column, otherwise under the field
        if (auto* parent = box ? &symmetryColumnContent : (juce::Component*) this; slider->getParentComponent() != parent)
            parent->addChildComponent (slider);
    if (box)
    {
        // 3D, then the front's (or the corners') level, the back's, and the line's
        boxBackButton.setBounds (symmetryLineButton.getBounds());
        auto column = symmetryLineButton.getBounds().withY (symmetryLineButton.getBottom() + 4).withHeight (28).expanded (8, 0);
        for (auto* slider : { &symmetryShapeDbSlider, &backBoxDbSlider, &symmetryLineDbSlider })
        {
            slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, column.getWidth(), 14);
            slider->setBounds (column);
            if (slider->isVisible())
                column.translate (0, 30);
        }
    }
    {
        // One group's dots along its edges: in the column, under its lowest button
        auto under = symmetryLineButton.getBounds();
        for (auto* button : { (juce::Component*) &symmetryLineCircleButton, (juce::Component*) &symmetryLineAcrossButton, (juce::Component*) &symmetryMirrorButton })
            if (button->isVisible())
                under = button->getBounds();
        auto column = under.withY (under.getBottom() + 6).withHeight (28).expanded (8, 0);
        // Top, side, Nearest, Parallel and its gap: whichever show, one under another
        const auto place = [&] (juce::Component& item, bool isSlider)
        {
            if (auto* slider = dynamic_cast<juce::Slider*> (&item))
                slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, column.getWidth(), 14);
            item.setBounds (isSlider ? column : under.withY (column.getY() + 2));
            if (item.isVisible())
                column.translate (0, isSlider ? 30 : 32);
        };
        place (edgeAcrossSlider, true);
        place (edgeUpSlider, true);
        place (edgeNearestButton, false);
        place (edgeParallelButton, false);
        place (edgeParallelGapSlider, true);
        place (symmetryRoundsButton, false);
        place (symmetryRoundsDbSlider, true);
        place (lineCornersButton, false);
        place (lineTravelButton, false);
        place (lineTravelStepSlider, true);

        // Slow and its release, in every group: under whatever's lowest in the column
        int lowest = 0;
        for (auto* child : symmetryColumnContent.getChildren())
            if (child->isVisible() && child != &symmetrySlowButton && child != &symmetrySlowReleaseSlider && child != &symmetryLineHitsSlider && child != &symmetryLinePerDotButton)
                lowest = std::max (lowest, child->getBottom());
        symmetrySlowButton.setBounds (under.withY (lowest + 8));
        symmetrySlowReleaseSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, column.getWidth(), 14);
        symmetrySlowReleaseSlider.setBounds (column.withY (symmetrySlowButton.getBottom() + 4));
        symmetryLineHitsSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, column.getWidth(), 14);
        symmetryLineHitsSlider.setBounds (column.withY (symmetrySlowButton.getBottom() + (symmetrySlowReleaseSlider.isVisible() ? 36 : 4)));
        symmetryLinePerDotButton.setBounds (under.withY (symmetryLineHitsSlider.getBottom() + 4));
    }
    auto strip = symmetryBottom;
    juce::Array<juce::Slider*> shown;
    for (auto* slider : { &radialCountSlider, &boxPaddingSlider, &symmetryLineStepSlider, &waveTeethSlider, &waveSwingSlider, &symmetryShapeDbSlider, &symmetryLineDbSlider, &fiveSpreadSlider })
    {
        if ((slider == &symmetryShapeDbSlider || slider == &symmetryLineDbSlider) && box)
            continue;
        slider->setBounds (strip);
        if (slider->isVisible())
            shown.add (slider);
    }
    const int width = strip.getWidth();
    for (int i = 0; i < shown.size(); ++i)
    {
        const int left = strip.getX() + width * i / shown.size(), right = strip.getX() + width * (i + 1) / shown.size();
        shown[i]->setBounds (juce::Rectangle<int> (left, strip.getY(), right - left, strip.getHeight()).withTrimmedRight (i + 1 < shown.size() ? 8 : 0));
    }
    const bool crowded = shown.size() >= 3, packed = shown.size() >= 4; // the text shorter, then its box narrower too
    if (! box)
        for (auto* slider : { &symmetryShapeDbSlider, &symmetryLineDbSlider })
            slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, packed ? 56 : crowded ? 62 : 80, 20);
    symmetryLineStepSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, packed ? 56 : crowded ? 62 : 96, 20);
    radialCountSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, packed ? 42 : crowded ? 48 : 70, 20);
    waveTeethSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, packed ? 44 : crowded ? 52 : 70, 20);
    waveSwingSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, packed ? 56 : crowded ? 62 : 80, 20);
    if (crowded != symmetryRowCrowded)
    {
        symmetryRowCrowded = crowded;
        symmetryLineStepSlider.updateText();
    }
    fitSymmetryColumn();
}

void CalibrationPanel::fitSymmetryColumn()
{
    // As tall as what's showing in it reaches, scrolling if that's more than there's room for
    int bottom = 0;
    for (auto* child : symmetryColumnContent.getChildren())
        if (child->isVisible())
            bottom = std::max (bottom, child->getBottom());
    symmetryColumn.setBounds (symmetryColumnArea);
    const bool scrolls = bottom + 4 > symmetryColumnArea.getHeight();
    symmetryColumnContent.setSize (symmetryColumnArea.getWidth() - (scrolls ? symmetryColumn.getScrollBarThickness() : 0),
                                   std::max (symmetryColumnArea.getHeight(), bottom + 4));
}

void CalibrationPanel::fitBoxLine()
{
    if (player.getSymmetryGroups() != 4)
        return;
    // Level, through its middle, inside its sides by the padding
    auto& state = processor.parameters.state;
    const auto box = player.getSymmetryBox();
    const float inset = box.width * player.getSymmetryBoxPadding();
    CalibrationSettings::setSymmetryLineAcross (state, player, true);
    CalibrationSettings::setSymmetryLineCircle (state, player, false);
    CalibrationSettings::setSymmetryLineWave (state, player, false);
    CalibrationSettings::setSymmetryLineRect (state, player, false);
    CalibrationSettings::setSymmetryLineZigzag (state, player, false);
    CalibrationSettings::setSymmetryLineMirror (state, player, false);
    CalibrationSettings::setSymmetryLineTilt (state, player, 0.0f);
    CalibrationSettings::setSymmetryLineOffset (state, player, box.y);
    setSymmetryLine (true, box.x - 0.5f * box.width + inset, box.x + 0.5f * box.width - inset, player.getSymmetryLineStep());
}

void CalibrationPanel::setSymmetryLine (bool on, float low, float high, float step)
{
    CalibrationSettings::setSymmetryLine (processor.parameters.state, player, on, low, high, step);
    repaint();
}

void CalibrationPanel::fitSymmetryLine (juce::Point<float> middle)
{
    // Half of it, either way from its middle, as it's tilted: the middle can go as near each edge as that leaves room for
    const float length = player.getSymmetryLineHigh() - player.getSymmetryLineLow();
    const auto direction = player.symmetryLineDirection();
    const float halfAcross = 0.5f * length * std::abs (direction.x), halfUp = 0.5f * length * std::abs (direction.y);
    auto fit = [] (float value, float half) { return half >= 0.5f ? 0.5f : juce::jlimit (half, 1.0f - half, value); };
    middle = { fit (middle.x, halfAcross), fit (middle.y, halfUp) };
    const bool across = player.isSymmetryLineAcross();
    const float along = across ? middle.x : middle.y;
    CalibrationSettings::setSymmetryLineOffset (processor.parameters.state, player, across ? middle.y : middle.x);
    setSymmetryLine (player.isSymmetryLineOn(), along - 0.5f * length, along + 0.5f * length, player.getSymmetryLineStep());
}

int CalibrationPanel::symmetryLineEndAt (juce::Point<float> onPanel) const
{
    if (! player.isSymmetryLineOn() || player.getSymmetryGroups() == 4 || symmetryDotAt (onPanel, 9.0f) >= 0) // a dot on an end is its own to drag; the box's line follows the box
        return 0;
    if (player.isLineTravelActive())
    {
        // Its path's ends (15, 16), before the line itself
        const auto path = player.getLineTravelPath();
        if (onPanel.getDistanceFrom (toPanel (path.start())) <= 11.0f)
            return 15;
        if (onPanel.getDistanceFrom (toPanel (path.end())) <= 11.0f)
            return 16;
    }
    if (player.isSymmetryLineCircle())
    {
        // Its centre (5) moves it, its edge (6) resizes it
        const auto centre = toPanel (player.getSymmetryCircleCentre());
        if (onPanel.getDistanceFrom (centre) <= 10.0f)
            return 5;
        const float radius = player.getSymmetryCircleRadius();
        // As it looks, tilted: narrower the further it's turned about its upright, shorter about its level
        const float across = radius * (float) gridArea.getWidth() * std::max (0.2f, std::cos (player.getSymmetryCircleTiltY())),
                    up = radius * (float) gridArea.getHeight() * std::max (0.2f, std::cos (player.getSymmetryCircleTiltX()));
        const float dx = (onPanel.x - centre.x) / across, dy = (onPanel.y - centre.y) / up, out = std::sqrt (dx * dx + dy * dy);
        if (std::abs (out - 1.0f) * std::min (across, up) <= 7.0f)
            return 6;
        return out < 1.0f ? 5 : 0; // anywhere inside it moves it too
    }
    if (player.hasSymmetryLineRect())
    {
        // A corner (12) resizes it from the opposite one; inside it (11) moves it
        const auto rect = player.getSymmetryRect();
        for (int corner = 0; corner < 4; ++corner)
            if (onPanel.getDistanceFrom (toPanel (rect.dot (corner))) <= 10.0f)
                return 12;
        return juce::Rectangle<float> (toPanel (rect.dot (0)), toPanel (rect.dot (3))).expanded (6.0f).contains (onPanel) ? 11 : 0;
    }
    if (player.hasLineCorners())
        for (int corner = 0; corner < 4; ++corner)
            if (onPanel.getDistanceFrom (toPanel (player.lineCorner (corner))) <= 10.0f)
                return 17; // a corner round the line: how far they are from it
    if (onPanel.getDistanceFrom (toPanel (player.symmetryLinePoint (player.getSymmetryLineHigh()))) <= 10.0f)
        return 2;
    if (onPanel.getDistanceFrom (toPanel (player.symmetryLinePoint (player.getSymmetryLineLow()))) <= 10.0f)
        return 1;
    juce::Point<float> nearest;
    const juce::Line<float> line (toPanel (player.symmetryLinePoint (player.getSymmetryLineLow())), toPanel (player.symmetryLinePoint (player.getSymmetryLineHigh())));
    if (line.getDistanceFromPoint (onPanel, nearest) <= 6.0f)
        return 3; // the line itself, to move side to side
    return 0;
}

int CalibrationPanel::symmetryDotAt (juce::Point<float> onPanel, float within) const
{
    if (player.getSymmetryGroups() >= 5)
        return -1; // its corners (or ends) are the rectangle's (or the line's), dragged as the line's
    int nearest = -1;
    float best = within;
    for (int dot = 0; dot < player.getSymmetryShapeCount(); ++dot) // the shape's: its centres follow it
        if (const float distance = onPanel.getDistanceFrom (toPanel (player.symmetryShapeDot (dot))); distance <= best)
            best = distance, nearest = dot;
    return nearest;
}

void CalibrationPanel::paintSymmetryMode (juce::Graphics& g)
{
    paintField (g, player.getSymmetryGroups() == 2 ? "Drag inside a group to move it, or a corner to resize it: the other follows, mirrored. Arrows move it."
                   : player.getSymmetryGroups() == 5 || player.getSymmetryGroups() == 7 ? "" // the rectangle says how, itself
                   : player.getSymmetryGroups() == 8 ? "Drag the circle's edge to resize it, the dashed path's ends to say where it travels." 
                   : player.hasLineCorners() ? "Drag an end to move it, the line to move it all, a corner for how far they are from it; Alt-drag an end for its level and its corners'."
                   : player.getSymmetryGroups() == 6 ? "Drag an end to move it, the line to move it all, with Shift to tilt it; Alt-drag an end up or down for its level." 
                   : player.getSymmetryGroups() == 1 ? "Drag inside the rectangle to move it, a corner (or outside it) to resize it. Arrows widen it or make it taller."
                                                   : "Drag any dot: the others follow, mirrored about the middle. Arrows widen it or make it taller.");
    const auto field = gridArea.toFloat();
    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (field.expanded (6.0f).toNearestInt());

    // The middle, that it's mirrored about
    const auto middle = toPanel ({ 0.5f, 0.5f });
    const bool pair = player.getSymmetryGroups() == 2;
    g.setColour (pair ? Theme::accent.withAlpha (0.35f) : Theme::border.withAlpha (0.9f));
    g.drawVerticalLine (juce::roundToInt (middle.x), field.getY(), field.getBottom());
    if (! pair)
        g.drawHorizontalLine (juce::roundToInt (middle.y), field.getX(), field.getRight());

    if (player.getSymmetryGroups() >= 5)
    {
        // Just the rectangle, or the line, drawn as the line's
    }
    else if (player.getSymmetryGroups() == 3)
    {
        // The circle they're round, as far across as up, on the field
        const float radius = player.getRadialRadius();
        const auto ring = juce::Rectangle<float> (toPanel ({ 0.5f - radius, 0.5f + radius }), toPanel ({ 0.5f + radius, 0.5f - radius }));
        g.setColour (Theme::accent.withAlpha (symmetryDragging ? 0.8f : 0.45f));
        g.drawEllipse (ring, 1.2f);
        g.setColour (Theme::accent.withAlpha (0.25f));
        for (int dot = 0; dot < player.getRadialCount(); ++dot)
            g.drawLine ({ middle, toPanel (player.symmetryShapeDot (dot)) }, 1.0f);
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (10.5f));
        g.drawText ("Drag any dot to turn the ring or resize it; arrows turn it and resize it.", gridArea.reduced (8, 4).removeFromTop (16), juce::Justification::centredLeft, true);
        g.drawText ("Radius " + juce::String (juce::roundToInt (radius * 100.0f)) + "%", gridArea.reduced (8, 4).removeFromTop (16), juce::Justification::centredRight, false);
    }
    else if (player.getSymmetryGroups() == 4)
    {
        // The box, and behind it, the back one, joined corner to corner
        const auto box = player.getSymmetryBox();
        const auto corners = juce::Rectangle<float> (toPanel (box.dot (0)), toPanel (box.dot (3)));
        if (player.isSymmetryBoxBackOn())
        {
            const auto back = player.getSymmetryBackBox();
            const auto backCorners = juce::Rectangle<float> (toPanel (back.dot (0)), toPanel (back.dot (3)));
            g.setColour (Theme::accent.withAlpha (0.2f));
            for (int corner = 0; corner < 4; ++corner)
                g.drawLine ({ toPanel (box.dot (corner)), toPanel (back.dot (corner)) }, 1.0f);
            g.setColour (Theme::accent.withAlpha (0.04f));
            g.fillRect (backCorners);
            g.setColour (Theme::accent.withAlpha (boxDrag >= 3 ? 0.7f : 0.3f));
            const float dashes[] = { 4.0f, 3.0f };
            for (auto [from, to] : { std::pair { backCorners.getTopLeft(), backCorners.getTopRight() }, std::pair { backCorners.getTopRight(), backCorners.getBottomRight() },
                                     std::pair { backCorners.getBottomRight(), backCorners.getBottomLeft() }, std::pair { backCorners.getBottomLeft(), backCorners.getTopLeft() } })
                g.drawDashedLine ({ from, to }, dashes, 2, 1.2f);
        }
        g.setColour (Theme::accent.withAlpha (0.07f));
        g.fillRect (corners);
        g.setColour (Theme::accent.withAlpha (boxDrag != 0 ? 0.8f : 0.45f));
        g.drawRect (corners, 1.2f);
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (10.5f));
        g.drawText (player.isSymmetryBoxBackOn() ? "Drag a corner to resize a box, or inside one to move it."
                                                 : "Drag a corner to resize the box, or inside it to move it; arrows move it.",
                    gridArea.reduced (8, 4).removeFromTop (16), juce::Justification::centredLeft, true);
        g.drawText ("Width " + juce::String (juce::roundToInt (box.width * 100.0f)) + "%, height " + juce::String (juce::roundToInt (box.height * 100.0f)) + "%",
                    gridArea.reduced (8, 4).removeFromTop (16), juce::Justification::centredRight, false);
    }
    else if (pair)
    {
        // The left group and its mirror image
        const auto left = player.getSymmetryPairSquare();
        for (int side = 0; side < 2; ++side)
        {
            auto corners = juce::Rectangle<float> (toPanel (left.dot (0)), toPanel (left.dot (3)));
            if (side == 1)
                corners = corners.withX (2.0f * middle.x - corners.getRight());
            g.setColour (Theme::accent.withAlpha (0.07f));
            g.fillRect (corners);
            g.setColour (Theme::accent.withAlpha (symmetryPairDrag != 0 ? 0.8f : 0.45f));
            g.drawRect (corners, 1.2f);
        }
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (10.5f));
        g.drawText ("Each group: width " + juce::String (juce::roundToInt (left.width * 100.0f)) + "%, height " + juce::String (juce::roundToInt (left.height * 100.0f)) + "%",
                    gridArea.reduced (8, 4).removeFromTop (16), juce::Justification::centredRight, false);
    }
    else if (player.isSymmetryParallelActive())
    {
        // The two lines either side of the line, end to end
        const int across = player.getSymmetryAcrossDots();
        g.setColour (Theme::accent.withAlpha (0.45f));
        for (int row = 0; row < 2; ++row)
            g.drawLine ({ toPanel (player.symmetryParallelDot (row * across)), toPanel (player.symmetryParallelDot (row * across + across - 1)) }, 1.2f);
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (10.5f));
        g.drawText ("Parallel, " + juce::String (juce::roundToInt (player.getSymmetryParallelGap() * 100.0f)) + "% from the line",
                    gridArea.reduced (8, 4).removeFromTop (16), juce::Justification::centredRight, false);
    }
    else
    {
    const auto square = player.getSymmetrySquare();
    const auto outline = juce::Rectangle<float> (toPanel (square.dot (0)), toPanel (square.dot (3)));
    g.setColour (Theme::accent.withAlpha (0.07f));
    g.fillRect (outline);
    g.setColour (Theme::accent.withAlpha (symmetryDragging ? 0.8f : 0.45f));
    g.drawRect (outline, 1.2f);

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.5f));
    g.drawText ("Width " + juce::String (juce::roundToInt (square.width * 100.0f)) + "%, height " + juce::String (juce::roundToInt (square.height * 100.0f)) + "%",
                gridArea.reduced (8, 4).removeFromTop (16), juce::Justification::centredRight, false);
    }

    if (player.isSymmetryLineOn() && player.hasSymmetryLineRect())
    {
        // The rectangle, and mirrored, its twin; its corners, lit as they play
        const auto rect = player.getSymmetryRect();
        const int hot = symmetryLineDrag != 0 ? symmetryLineDrag : symmetryLineEndAt (getMouseXYRelative().toFloat());
        const float mirrorAbout = toPanel ({ 0.5f, 0.5f }).x;
        for (int side = 0; side < (player.isSymmetryLineMirror() ? 2 : 1); ++side)
        {
            auto outline = juce::Rectangle<float> (toPanel (rect.dot (0)), toPanel (rect.dot (3)));
            if (side == 1)
                outline = outline.withX (2.0f * mirrorAbout - outline.getRight());
            g.setColour (Theme::accentBright.withAlpha (side == 1 ? 0.3f : hot == 11 || hot == 12 ? 0.85f : 0.55f));
            g.drawRect (outline, side == 1 ? 1.8f : 2.2f);
            for (int corner = 0; corner < 4; ++corner)
            {
                auto at = toPanel (rect.dot (corner));
                if (side == 1)
                    at.x = 2.0f * mirrorAbout - at.x;
                const bool sounding = isSounding (player.getSymmetryCount() + 2 + corner + 4 * side);
                auto dot = juce::Rectangle<float> (10.0f, 10.0f).withCentre (at);
                if (sounding)
                {
                    g.setColour (Theme::accent.withAlpha (0.3f));
                    g.fillEllipse (dot.expanded (6.0f));
                }
                g.setColour (sounding ? Theme::accentBright : Theme::accentBright.withAlpha (side == 1 ? 0.35f : 0.6f));
                g.fillEllipse (dot);
            }
        }
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (10.5f));
        g.drawText (juce::String (player.getSymmetryGroups() == 7 ? "5 dots" : "Square") + ": drag inside it to move it, a corner to resize it", gridArea.reduced (8, 4).removeFromBottom (16), juce::Justification::centredLeft, true);
    }
    else if (player.isSymmetryLineOn() && player.isSymmetryLineCircle())
    {
        // The circle, its centre to drag it by, and its edge to resize it
        const auto centre = toPanel (player.getSymmetryCircleCentre());
        const float radius = player.getSymmetryCircleRadius();
        const int hot = symmetryLineDrag != 0 ? symmetryLineDrag : symmetryLineEndAt (getMouseXYRelative().toFloat());
        juce::ignoreUnused (radius);
        // As it looks tilted, its near side brighter and thicker than its far side
        constexpr int pieces = 72;
        for (int piece = 0; piece < pieces; ++piece)
        {
            const float a0 = juce::MathConstants<float>::twoPi * (float) piece / (float) pieces, a1 = juce::MathConstants<float>::twoPi * (float) (piece + 1) / (float) pieces;
            const float nearness = juce::jlimit (-1.0f, 1.0f, player.symmetryCircleDepth (0.5f * (a0 + a1)) / std::max (0.02f, player.getSymmetryCircleRadius()));
            g.setColour (Theme::accentBright.withAlpha ((hot == 6 || hot == 10 ? 0.85f : 0.55f) * (0.65f + 0.35f * nearness)));
            g.drawLine ({ toPanel (player.symmetryCirclePoint (a0)), toPanel (player.symmetryCirclePoint (a1)) }, (hot == 6 ? 3.5f : 2.5f) * (0.8f + 0.3f * nearness));
            if (player.isSymmetryLineMirror())
            {
                // Its mirror image, fainter: it follows, it isn't dragged
                auto mirrored = [&] (float angle) { auto p = player.symmetryCirclePoint (angle); return toPanel ({ 1.0f - p.x, p.y }); };
                g.setColour (Theme::accentBright.withAlpha (0.3f * (0.65f + 0.35f * nearness)));
                g.drawLine ({ mirrored (a0), mirrored (a1) }, 2.0f * (0.8f + 0.3f * nearness));
            }
        }
        const float tiltX = player.getSymmetryCircleTiltX(), tiltY = player.getSymmetryCircleTiltY();
        if (std::abs (tiltX) > 0.001f || std::abs (tiltY) > 0.001f)
        {
            g.setColour (Theme::textFaint);
            g.setFont (Theme::font (10.5f));
            g.drawText ("Tilted " + juce::String (juce::roundToInt (juce::radiansToDegrees (tiltX))) + " and " + juce::String (juce::roundToInt (juce::radiansToDegrees (tiltY)))
                            + " degrees; double-click it to lay it flat",
                        gridArea.reduced (8, 4).removeFromBottom (16), juce::Justification::centredLeft, true);
        }
        g.setColour (Theme::accentBright.withAlpha (hot == 5 ? 1.0f : 0.7f));
        const float arm = hot == 5 ? 8.0f : 6.0f;
        g.drawLine (centre.x - arm, centre.y, centre.x + arm, centre.y, 2.0f);
        g.drawLine (centre.x, centre.y - arm, centre.x, centre.y + arm, 2.0f);
    }
    else if (player.isSymmetryLineOn())
    {
        // The line's range, its two ends to drag, and its dot where it'll play next
        const auto low = toPanel (player.symmetryLinePoint (player.getSymmetryLineLow())), high = toPanel (player.symmetryLinePoint (player.getSymmetryLineHigh()));
        const bool across = player.isSymmetryLineAcross();
        const bool lineHot = symmetryLineDrag == 3 || symmetryLineEndAt (getMouseXYRelative().toFloat()) == 3;
        const float mirrorAbout = toPanel ({ 0.5f, 0.5f }).x;
        const bool zigzag = player.hasSymmetryLineZigzag();
        if (player.isSymmetryLineWave() || zigzag)
        {
            // The straight line faintly, to drag, and the wave (or zigzag) along it, its corners marked; mirrored, its twin
            g.setColour (Theme::accentBright.withAlpha (lineHot ? 0.45f : 0.2f));
            g.drawLine ({ low, high }, lineHot ? 2.0f : 1.2f);
            for (int side = 0; side < (player.isSymmetryLineMirror() ? 2 : 1); ++side)
            {
                juce::Path wavePath;
                for (int corner = 0; corner < (zigzag ? player.getSymmetryZigzagCornerCount() : player.getSymmetryWaveCornerCount()); ++corner)
                {
                    auto at = toPanel (zigzag ? player.symmetryZigzagCorner (corner) : player.symmetryWaveCorner (corner));
                    if (side == 1)
                        at.x = 2.0f * mirrorAbout - at.x;
                    if (corner == 0)
                        wavePath.startNewSubPath (at);
                    else
                        wavePath.lineTo (at);
                    g.setColour (Theme::accentBright.withAlpha (side == 0 ? 0.5f : 0.25f));
                    g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (at));
                }
                g.setColour (Theme::accentBright.withAlpha (side == 0 ? (lineHot ? 0.85f : 0.6f) : 0.3f));
                g.strokePath (wavePath, juce::PathStrokeType (side == 0 ? 2.2f : 1.8f));
            }
            if (zigzag)
            {
                // Each row's level, by its first corner: Alt-drag a corner to set it
                g.setFont (Theme::font (10.0f));
                for (int row = 0; row < 2; ++row)
                {
                    const float db = row == 0 ? player.getSymmetryZigzagFirstDb() : player.getSymmetryZigzagSecondDb();
                    const auto at = toPanel (player.symmetryZigzagCorner (row));
                    g.setColour (symmetryLineDrag == 13 + row ? Theme::accentBright : Theme::textDim);
                    g.drawText ((db > 0.0f ? "+" : "") + juce::String (db, std::abs (db - std::round (db)) < 0.01f ? 0 : 1) + " dB",
                                juce::Rectangle<float> (60.0f, 14.0f).withPosition (at.x + 8.0f, at.y - 16.0f), juce::Justification::centredLeft, false);
                }
                g.setColour (Theme::textFaint);
                g.drawText ("Zigzag: Alt-drag a corner up or down for its row's level", gridArea.reduced (8, 4).removeFromBottom (16), juce::Justification::centredLeft, true);
            }
        }
        else
        {
            g.setColour (Theme::accentBright.withAlpha (lineHot ? 0.85f : 0.55f));
            g.drawLine ({ low, high }, lineHot ? 3.5f : 2.5f);
            if (player.isSymmetryLineMirror())
            {
                // Its mirror image, fainter: it follows, it isn't dragged
                g.setColour (Theme::accentBright.withAlpha (0.3f));
                g.drawLine ({ { 2.0f * mirrorAbout - low.x, low.y }, { 2.0f * mirrorAbout - high.x, high.y } }, 2.0f);
            }
        }
        for (auto [end, which] : { std::pair { low, 1 }, std::pair { high, 2 } })
        {
            if (player.getSymmetryGroups() == 4)
                break; // the box's line has no ends of its own to drag
            const bool isHot = symmetryLineDrag == which || symmetryLineEndAt (getMouseXYRelative().toFloat()) == which;
            g.setColour (Theme::accentBright.withAlpha (isHot ? 1.0f : 0.7f));
            const float length = isHot ? 20.0f : 16.0f;
            g.fillRoundedRectangle ((across ? juce::Rectangle<float> (4.0f, length) : juce::Rectangle<float> (length, 4.0f)).withCentre (end), 2.0f);

            // How far forward or back it's pushed
            const float db = which == 1 ? player.getSymmetryLineLowDb() : player.getSymmetryLineHighDb();
            if (std::abs (db) >= 0.05f)
            {
                g.setColour (Theme::textDim);
                g.setFont (Theme::font (10.0f));
                g.drawText ((db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB", juce::Rectangle<float> (60.0f, 14.0f).withPosition (end.x + 12.0f, end.y - 16.0f),
                            juce::Justification::centredLeft, false);
            }
        }
    }

    if (player.hasLineCorners())
    {
        // The shape its corners make round the line
        juce::Path shape;
        shape.startNewSubPath (toPanel (player.lineCorner (0)));
        for (int corner : { 1, 3, 2 })
            shape.lineTo (toPanel (player.lineCorner (corner)));
        shape.closeSubPath();
        g.setColour (Theme::accent.withAlpha (0.35f));
        g.strokePath (shape, juce::PathStrokeType (1.2f));
    }
    const bool centreOnly = player.getSymmetryCentre() == 2;
    for (int dot = 0; dot < player.getSymmetryShapeCount(); ++dot)
    {
        // With just the centres playing, the shape's dots are there to shape it, faint
        const bool isCurrent = ! centreOnly && isSounding (dot), isHot = dot == symmetryHover || (symmetryDragging && ! pair);
        const bool resting = ! player.symmetryPositionPlays (dot); // Nearest: too far from the line to play now
        if (player.isSymmetryDotOffField (dot) || player.getSymmetryGroups() == 8)
            continue; // off the field (or Circle only's place holder): silent, and not drawn
        const float radius = isHot ? 7.5f : 6.5f;
        auto circle = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (toPanel (player.symmetryShapeDot (dot)));
        if (isCurrent)
        {
            g.setColour (Theme::accent.withAlpha (0.3f));
            g.fillEllipse (circle.expanded (radius * 0.9f));
        }
        g.setColour (isCurrent ? Theme::accentBright : isHot ? Theme::textDim : Theme::raisedHover.brighter (0.15f).withAlpha (centreOnly || resting ? 0.4f : 1.0f));
        g.fillEllipse (circle);
    }
    if (player.getSymmetryCentre() != 0)
    {
        // The centres, played after the shape's dots (or instead of them)
        for (int index = 0; index < player.getSymmetryCentreCount(); ++index)
        {
            const bool isCurrent = isSounding (player.getSymmetryCentreStart() + index);
            auto circle = juce::Rectangle<float> (13.0f, 13.0f).withCentre (toPanel (player.symmetryCentreDot (index)));
            if (isCurrent)
            {
                g.setColour (Theme::accent.withAlpha (0.3f));
                g.fillEllipse (circle.expanded (6.0f));
            }
            g.setColour (isCurrent ? Theme::accentBright : Theme::raisedHover.brighter (0.3f));
            g.fillEllipse (circle);
            g.setColour (Theme::accent.withAlpha (0.8f));
            g.drawEllipse (circle, 1.2f);
        }
    }

    if (player.isLineTravelActive())
    {
        // The path the line travels along, dashed, a handle at each end
        const auto path = player.getLineTravelPath();
        const juce::Line<float> across (toPanel (path.start()), toPanel (path.end()));
        const int hot = symmetryLineDrag != 0 ? symmetryLineDrag : symmetryLineEndAt (getMouseXYRelative().toFloat());
        const float dashes[] = { 5.0f, 4.0f };
        g.setColour (Theme::accent.withAlpha (0.6f));
        g.drawDashedLine (across, dashes, 2, 1.4f);
        for (int end = 0; end < 2; ++end)
        {
            const auto handle = juce::Rectangle<float> (12.0f, 12.0f).withCentre (end == 0 ? across.getStart() : across.getEnd());
            g.setColour (Theme::accent.withAlpha (hot == 15 + end ? 1.0f : 0.7f));
            g.drawRect (handle, hot == 15 + end ? 2.2f : 1.5f);
        }
    }

    if (player.isSymmetryLineOn() && player.getSymmetryGroups() != 7) // 5 dots has its centre instead
    {
        // The line's dot, on top, ringed so it shows even over another
        const bool isCurrent = isSounding (player.getSymmetryCount());
        auto circle = juce::Rectangle<float> (12.0f, 12.0f).withCentre (toPanel (player.getSymmetryExtraDot()));
        if (isCurrent)
        {
            g.setColour (Theme::accent.withAlpha (0.3f));
            g.fillEllipse (circle.expanded (6.0f));
        }
        g.setColour (isCurrent ? Theme::accentBright : Theme::text.withAlpha (0.8f));
        g.fillEllipse (circle);
        g.setColour (Theme::accentBright);
        g.drawEllipse (circle.expanded (3.0f), 1.5f);

        if (player.isSymmetryLineMirror())
        {
            // Its twin on the mirrored one
            const auto at = player.getSymmetryExtraDot();
            const bool twinPlaying = isSounding (player.getSymmetryCount() + 1);
            auto twin = juce::Rectangle<float> (12.0f, 12.0f).withCentre (toPanel ({ 1.0f - at.x, at.y }));
            if (twinPlaying)
            {
                g.setColour (Theme::accent.withAlpha (0.3f));
                g.fillEllipse (twin.expanded (6.0f));
            }
            g.setColour (twinPlaying ? Theme::accentBright : Theme::text.withAlpha (0.6f));
            g.fillEllipse (twin);
            g.setColour (Theme::accentBright.withAlpha (0.7f));
            g.drawEllipse (twin.expanded (3.0f), 1.5f);
        }
    }
}

void CalibrationPanel::paintSquareMode (juce::Graphics& g)
{
    if (player.isSymmetryOn())
    {
        paintSymmetryMode (g);
        return;
    }
    const auto square = player.getMovingSquare();
    const bool travelling = player.isSquareTravelling();
    paintField (g, square.line ? "Drag the line or its ends to move them, and the field to turn it. Shift-drag up or down: louder or quieter."
                               : "Drag the square to move it, and its corner to resize it. Shift-drag up or down: louder or quieter.");
    const auto field = gridArea.toFloat();
    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (field.expanded (6.0f).toNearestInt());

    if (square.line)
    {
        paintSquareLine (g);
        return;
    }

    if (travelling)
        paintSquarePath (g);

    // The square, its corner, and its dots
    const auto outline = squareOutline();
    const bool isHot = ! travelling && (squareDrag != SquareDrag::none || outline.contains (getMouseXYRelative().toFloat()));
    g.setColour (Theme::accent.withAlpha (isHot ? 0.10f : 0.06f));
    g.fillRoundedRectangle (outline, 8.0f);
    g.setColour (Theme::accent.withAlpha (isHot ? 0.8f : 0.45f));
    g.drawRoundedRectangle (outline, 8.0f, 1.2f);

    const auto corner = outline.getBottomRight();
    juce::Path grip;
    for (float inset : { 5.0f, 9.0f })
    {
        grip.startNewSubPath (corner.x - inset - 3.0f, corner.y - 3.0f);
        grip.lineTo (corner.x - 3.0f, corner.y - inset - 3.0f);
    }
    if (! travelling)
        g.strokePath (grip, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Bigger the nearer you it's pushed, with how far along its top, between the dots
    const float levelDb = player.getMovingSquareLevel();
    if (std::abs (levelDb) >= 0.05f)
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (10.0f));
        g.drawText ((levelDb > 0.0f ? "+" : "") + juce::String (levelDb, 1) + " dB", outline.reduced (6.0f, 3.0f).removeFromTop (14.0f), juce::Justification::centred, false);
    }
    const float radius = juce::jlimit (3.0f, 10.0f, 6.0f + 0.2f * levelDb);
    for (int position = 0; position < square.count(); ++position)
    {
        auto dot = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (toPanel (square.dot (position)));
        const bool isCurrent = isSounding (position);
        if (isCurrent)
        {
            g.setColour (Theme::accent.withAlpha (0.3f));
            g.fillEllipse (dot.expanded (radius * 0.9f));
        }
        g.setColour (isCurrent ? Theme::accentBright : Theme::raisedHover.brighter (0.15f));
        g.fillEllipse (dot);
    }
}

void CalibrationPanel::paintSquareLine (juce::Graphics& g)
{
    const auto square = player.getSquare();
    const auto first = toPanel (square.dot (0)), last = toPanel (square.dot (2));
    const auto hover = squareDrag != SquareDrag::none ? squareDrag : squareHitAt (getMouseXYRelative().toFloat());

    // Its far end fainter than its near one
    const float nearness = juce::jlimit (-1.0f, 1.0f, 2.0f * square.depth (2)); // its last end's, -1 (far away) to 1
    const float lineAlpha = hover == SquareDrag::move ? 0.9f : 0.6f;
    g.setGradientFill (juce::ColourGradient (Theme::accent.withAlpha (lineAlpha * (0.6f - 0.4f * nearness)), first,
                                             Theme::accent.withAlpha (lineAlpha * (0.6f + 0.4f * nearness)), last, false));
    g.drawLine ({ first, last }, hover == SquareDrag::move ? 2.5f : 2.0f);

    // Its dots, the farthest first so the nearer go over them: bigger the nearer you they are
    std::array<int, 3> order { 0, 1, 2 };
    std::sort (order.begin(), order.end(), [&square] (int a, int b) { return square.depth (a) < square.depth (b); });
    for (int position : order)
    {
        const float depth = square.depth (position);
        const bool isEnd = position != 1;
        const bool isHot = (position == 0 && hover == SquareDrag::firstEnd) || (position == 2 && hover == SquareDrag::lastEnd);
        const float radius = juce::jlimit (3.0f, 11.0f, 6.0f * (1.0f + 1.4f * depth)) + (isHot ? 1.5f : 0.0f);
        const auto centre = toPanel (square.dot (position));
        auto dot = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);
        const bool isCurrent = isSounding (position);
        if (isCurrent)
        {
            g.setColour (Theme::accent.withAlpha (0.3f));
            g.fillEllipse (dot.expanded (radius * 0.9f));
        }
        g.setColour (isCurrent ? Theme::accentBright : Theme::raisedHover.brighter (0.15f + 0.25f * juce::jlimit (0.0f, 1.0f, 2.0f * depth + 0.5f)));
        g.fillEllipse (dot);
        if (isEnd)
        {
            g.setColour (Theme::accent.withAlpha (isHot ? 0.95f : 0.7f));
            g.drawEllipse (dot, 1.2f);

            // How much louder (or quieter) it is for being turned toward you (or away)
            const float db = player.getSquareLevel() + CalibrationPlayer::depthDbPerField * depth;
            if (std::abs (db) >= 0.5f)
            {
                g.setColour (Theme::textFaint);
                g.setFont (Theme::font (10.0f));
                g.drawText ((db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB", juce::Rectangle<float> (60.0f, 14.0f).withPosition (centre.x + radius + 4.0f, centre.y - radius - 12.0f),
                            juce::Justification::centredLeft, false);
            }
        }
    }
}

void CalibrationPanel::setLine (CalibrationPlayer::Line line)
{
    CalibrationSettings::setLine (processor.parameters.state, player, line);
    repaint();
}

void CalibrationPanel::setLineLevels (float startDb, float endDb)
{
    CalibrationSettings::setLineLevels (processor.parameters.state, player, startDb, endDb);
    lineLevelSliders[0].setValue (player.getLineStartDb(), juce::dontSendNotification);
    lineLevelSliders[1].setValue (player.getLineEndDb(), juce::dontSendNotification);
    repaint();
}

CalibrationPanel::LineDrag CalibrationPanel::lineHitAt (juce::Point<float> onPanel) const
{
    const auto line = player.getLine();
    const auto start = toPanel (line.start()), end = toPanel (line.end());
    if (onPanel.getDistanceFrom (end) <= 10.0f)
        return LineDrag::end; // the end first, so a line drawn from a click can be dragged out of it
    if (const int corners = player.getLineShapeCorners(); corners > 0)
    {
        // A shape: its marked corner turns and resizes it; its edges and its inside move it
        juce::Path shape;
        for (int corner = 0; corner < corners; ++corner)
        {
            const auto at = toPanel (player.lineShapeCorner (corner));
            if (corner == 0) shape.startNewSubPath (at); else shape.lineTo (at);
        }
        shape.closeSubPath();
        juce::Point<float> nearest;
        return shape.contains (onPanel) || shape.getBounds().expanded (7.0f).contains (onPanel) && shape.getNearestPoint (onPanel, nearest) <= 7.0f ? LineDrag::move : LineDrag::none;
    }
    if (onPanel.getDistanceFrom (start) <= 10.0f)
        return LineDrag::start;
    juce::Point<float> nearest;
    if (juce::Line<float> (start, end).getDistanceFromPoint (onPanel, nearest) <= 7.0f)
        return LineDrag::move;
    return LineDrag::none;
}

std::pair<int, int> CalibrationPanel::checkerCellAt (juce::Point<float> onPanel) const
{
    if (! gridArea.toFloat().contains (onPanel))
        return { -1, -1 };
    const auto at = toField (onPanel);
    const int boardRows = player.getCheckerRows(), boardColumns = player.getCheckerColumns();
    return { juce::jlimit (0, boardRows - 1, (int) (at.y * (float) boardRows)), juce::jlimit (0, boardColumns - 1, (int) (at.x * (float) boardColumns)) };
}

void CalibrationPanel::resetCheckerCells()
{
    // A checkerboard, its bottom left square on
    for (int row = 0; row < CalibrationPlayer::maxCheckerSize; ++row)
        for (int column = 0; column < CalibrationPlayer::maxCheckerSize; ++column)
            player.setCheckerCell (row, column, (row + column) % 2 == 0);
}

void CalibrationPanel::saveCheckerCells()
{
    juce::String cells;
    for (int row = 0; row < player.getCheckerRows(); ++row)
        for (int column = 0; column < player.getCheckerColumns(); ++column)
            cells << (player.isCheckerCell (row, column) ? "1" : "0");
    processor.parameters.state.setProperty (idCheckerCells, cells, nullptr); // not undoable, like the rest
}

bool CalibrationPanel::bandsCellAt (juce::Point<float> point, int& row, int& column) const
{
    const auto field = gridArea.toFloat();
    if (! field.contains (point))
        return false;
    const double at = 20.0 * std::pow (1000.0, (double) ((field.getBottom() - point.y) / field.getHeight()));
    const double low = player.getBandsLow(), high = player.getBandsHigh();
    if (at <= low || at >= high)
        return false;
    row = juce::jlimit (0, player.getBands() - 1, (int) (std::log (at / low) / std::log (high / low) * (double) player.getBands()));
    column = juce::jlimit (0, player.getBandsColumns() - 1, (int) ((point.x - field.getX()) / field.getWidth() * (float) player.getBandsColumns()));
    return true;
}

void CalibrationPanel::saveBandsAreas()
{
    juce::StringArray cells;
    for (int area = 0; area < CalibrationPlayer::maxBandsAreas; ++area)
        for (int row = 0; row < CalibrationPlayer::maxBands; ++row)
            cells.add (juce::String::toHexString ((int) player.getBandsRowCells (area, row)));
    processor.parameters.state.setProperty (idBandsAreas, cells.joinIntoString (","), nullptr);
}

void CalibrationPanel::paintBandsMode (juce::Graphics& g)
{
    // The field's the spectrum, 20 Hz at the bottom to 20 kHz at the top: the bands stacked in their range, the one that
    // last played lit, and what's outside the range, the context, hatched
    const auto field = gridArea.toFloat();
    const int count = player.getBands(), turn = player.getBandsTurn();
    auto yOf = [&] (double frequency) { return field.getBottom() - field.getHeight() * (float) (std::log (juce::jlimit (20.0, 20000.0, frequency) / 20.0) / std::log (1000.0)); };
    const float rangeTop = yOf (player.getBandsHigh()), rangeBottom = yOf (player.getBandsLow());
    g.setColour (Theme::textFaint.withAlpha (0.18f));
    g.fillRect (juce::Rectangle<float> (field.getX(), field.getY(), field.getWidth(), std::max (0.0f, rangeTop - field.getY())));
    g.fillRect (juce::Rectangle<float> (field.getX(), rangeBottom, field.getWidth(), std::max (0.0f, field.getBottom() - rangeBottom)));
    const float bandHeight = (rangeBottom - rangeTop) / (float) count;
    const int labelEvery = std::max (1, (int) std::ceil (14.0f / std::max (1.0f, bandHeight)));
    g.setFont (Theme::font (10.5f));
    for (int band = 0; band < count; ++band)
    {
        const float bottom = yOf (player.bandsEdge (band, count)), top = yOf (player.bandsEdge (band + 1, count));
        g.setColour (band == turn ? Theme::accent.withAlpha (0.85f) : Theme::accent.withAlpha (band % 2 == 0 ? 0.16f : 0.26f));
        g.fillRect (juce::Rectangle<float> (field.getX(), top, field.getWidth(), bottom - top).reduced (0.0f, std::min (1.0f, (bottom - top) * 0.1f)));
        // The area's cells
        g.setColour (Theme::accent.withAlpha (0.85f));
        const float cellWidth = field.getWidth() / (float) player.getBandsColumns();
        for (int column = 0; column < player.getBandsColumns(); ++column)
            if (player.getBandsCell (player.getBandsArea(), band, column))
                g.fillRect (juce::Rectangle<float> (field.getX() + cellWidth * (float) column, top, cellWidth, bottom - top).reduced (1.0f, std::min (1.0f, (bottom - top) * 0.1f)));
        if (band % labelEvery == 0)
        {
            g.setColour (Theme::textFaint);
            g.drawText (Format::frequencyShort ((float) player.bandsEdge (band, count)), gridArea.getX() - 50, juce::roundToInt (bottom) - 7, 44, 14, juce::Justification::centredRight, false);
        }
    }
    g.setColour (Theme::textFaint.withAlpha (0.5f));
    for (int column = 1; column < player.getBandsColumns(); ++column) // its columns, left to right
        g.fillRect (juce::Rectangle<float> (field.getX() + field.getWidth() * (float) column / (float) player.getBandsColumns() - 0.5f, rangeTop, 1.0f, rangeBottom - rangeTop));
    g.setColour (Theme::textFaint);
    g.drawText (Format::frequencyShort (player.getBandsHigh()), gridArea.getX() - 50, juce::roundToInt (rangeTop) - 7, 44, 14, juce::Justification::centredRight, false);
    if (rangeTop - field.getY() > 16.0f)
        g.drawText ("context", field.withBottom (rangeTop).toNearestInt(), juce::Justification::centred, false);
    if (field.getBottom() - rangeBottom > 16.0f)
        g.drawText ("context", field.withTop (rangeBottom).toNearestInt(), juce::Justification::centred, false);
    g.drawText ("Drag to draw an area: all of it plays every turn. None drawn, each band in its turn from the top down. Shift-drag moves the range.", gridArea.getX(), gridArea.getBottom() + 4, gridArea.getWidth(), 14,
                juce::Justification::centred, true);
}

void CalibrationPanel::paintCheckerMode (juce::Graphics& g)
{
    const auto field = gridArea.toFloat();
    const int boardRows = player.getCheckerRows(), boardColumns = player.getCheckerColumns(), pans = player.getCheckerPans();
    const float cellWidth = field.getWidth() / (float) boardColumns, cellHeight = field.getHeight() / (float) boardRows;
    const int pass = player.getCheckerPass();
    const auto turn = player.getCheckerTurn();

    g.setFont (Theme::font (10.5f));
    g.setColour (Theme::textFaint);
    g.drawText ("Left", gridArea.getX(), gridArea.getBottom() + 4, 60, 14, juce::Justification::centredLeft);
    g.drawText ("Right", gridArea.getRight() - 60, gridArea.getBottom() + 4, 60, 14, juce::Justification::centredRight);
    g.drawText ("Click a square to turn it on or off; drag to turn on or off the ones you cross.", gridArea.getX() + 70, gridArea.getBottom() + 4, gridArea.getWidth() - 140, 14,
                juce::Justification::centred, true);
    // The rows' edges, up the side; fewer of them when they're close
    const int labelEvery = std::max (1, (int) std::ceil (14.0f / std::max (1.0f, cellHeight)));
    for (int row = 0; row <= boardRows; row += labelEvery)
        g.drawText (Format::frequencyShort (CalibrationPlayer::checkerEdge (row, boardRows)), gridArea.getX() - 50, juce::roundToInt (field.getBottom() - cellHeight * (float) row) - 7, 44, 14,
                    juce::Justification::centredRight);

    for (int row = 0; row < boardRows; ++row)
        for (int column = 0; column < boardColumns; ++column)
        {
            const auto cell = juce::Rectangle<float> (field.getX() + cellWidth * (float) column, field.getBottom() - cellHeight * (float) (row + 1), cellWidth, cellHeight).reduced (1.0f);
            const bool on = player.isCheckerSounding (row, column);
            // On, brighter while the board's sounding; off, just its place. The noise before it lights the whole columns faintly.
            // In turn, the one whose turn it is: outlined for the noise before it, bright as it plays
            const bool inTurn = player.isCheckerInTurn(), isTurn = on && (player.isCheckerByRow() ? turn.first == row : turn.second == column && (turn.first == row || player.isCheckerByColumn()));
            g.setColour (on ? Theme::accent.withAlpha (inTurn ? (isTurn && pass == 2 ? 0.95f : 0.4f) : pass == 2 ? 0.85f : 0.45f) : Theme::raisedHover.withAlpha (0.35f));
            g.fillRect (cell);
            if (inTurn && isTurn)
            {
                g.setColour (Theme::accentBright);
                g.drawRect (cell, 2.0f);
            }
        }

    // The pannings, as ticks along the bottom: lit where a column has something on
    for (int index = 0; index < pans; ++index)
    {
        const int column = juce::jlimit (0, boardColumns - 1, index * boardColumns / pans);
        bool any = false;
        for (int row = 0; row < boardRows; ++row)
            any |= player.isCheckerSounding (row, column);
        const float x = field.getX() + field.getWidth() * ((float) index + 0.5f) / (float) pans;
        any &= turn.second < 0 || player.isCheckerByRow() || turn.second == column;
        g.setColour (any ? (pass == 1 ? Theme::accentBright : Theme::accent.withAlpha (0.7f)) : Theme::textFaint.withAlpha (0.4f));
        g.fillRect (juce::Rectangle<float> (2.0f, 5.0f).withCentre ({ x, field.getBottom() + 1.0f }));
    }
}

void CalibrationPanel::paintLineMode (juce::Graphics& g)
{
    paintField (g, {});
    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (gridArea.expanded (12));
    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (10.5f));
    g.drawText ("Drag to draw a line; drag its ends or the line to move them. Shift: level or upright. Alt-drag up or down: louder or quieter. A sine glides along it, noise under it.", gridArea.reduced (8, 4).removeFromTop (16), juce::Justification::centredLeft, true);

    const auto line = player.getLine();
    const auto start = toPanel (line.start()), end = toPanel (line.end());
    const auto hover = lineDrag != LineDrag::none ? lineDrag : lineHitAt (getMouseXYRelative().toFloat());
    g.setColour (Theme::accent.withAlpha (hover == LineDrag::move ? 0.85f : 0.55f));
    const int shapeCorners = player.getLineShapeCorners();
    if (shapeCorners > 0)
    {
        juce::Path shape;
        for (int corner = 0; corner < shapeCorners; ++corner)
        {
            const auto at = toPanel (player.lineShapeCorner (corner));
            if (corner == 0) shape.startNewSubPath (at); else shape.lineTo (at);
        }
        shape.closeSubPath();
        g.strokePath (shape, juce::PathStrokeType (hover == LineDrag::move ? 2.5f : 2.0f));
    }
    else
    {
        g.drawLine ({ start, end }, hover == LineDrag::move ? 2.5f : 2.0f);
    }
    for (auto [point, which, db] : { std::tuple { start, LineDrag::start, player.getLineStartDb() }, std::tuple { end, LineDrag::end, player.getLineEndDb() } })
    {
        if (shapeCorners > 0 && which == LineDrag::start)
            continue; // a shape has the one handle, its first corner
        // Bigger the louder (pushed toward you), smaller the quieter
        const bool isHot = hover == which || (which == LineDrag::start ? hover == LineDrag::startLevel : hover == LineDrag::endLevel) || hover == LineDrag::bothLevels;
        const float radius = juce::jlimit (2.5f, 10.0f, 5.0f + 0.2f * db) + (isHot ? 1.5f : 0.0f);
        g.setColour (Theme::raisedHover.brighter (0.25f));
        g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (point));
        g.setColour (Theme::accent.withAlpha (0.8f));
        g.drawEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (point), 1.2f);
        if (std::abs (db) >= 0.05f)
        {
            g.setColour (Theme::textFaint);
            g.setFont (Theme::font (10.0f));
            g.drawText ((db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB", juce::Rectangle<float> (60.0f, 14.0f).withPosition (point.x + radius + 4.0f, point.y - radius - 12.0f),
                        juce::Justification::centredLeft, false);
        }
    }

    // In steps, its positions, lit as they play
    if (player.isLineStepped())
    {
        const int steps = player.getLineSteps();
        for (int position = 0; position < steps; ++position)
        {
            const auto centre = toPanel (line.at (player.lineStepAlong (position)));
            const bool isCurrent = isSounding (position);
            const float radius = isCurrent ? 6.0f : 3.5f;
            auto dot = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);
            if (isCurrent)
            {
                g.setColour (Theme::accent.withAlpha (0.3f));
                g.fillEllipse (dot.expanded (radius * 0.9f));
            }
            g.setColour (isCurrent ? Theme::accentBright : Theme::raisedHover.brighter (0.35f));
            g.fillEllipse (dot);
        }
    }

    // The point, where it's got to
    else if (player.isPlaying())
    {
        const auto point = toPanel (player.getLinePoint());
        const float radius = 7.0f;
        auto dot = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (point);
        g.setColour (Theme::accent.withAlpha (0.3f));
        g.fillEllipse (dot.expanded (radius * 0.9f));
        g.setColour (Theme::accentBright);
        g.fillEllipse (dot);
    }
}

void CalibrationPanel::setMode (CalibrationPlayer::Mode mode)
{
    // Leaving guided mode stops its search's playing, and drops whatever it was trying that hadn't been kept;
    // coming to it starts with nothing playing
    if (isGuidedMode() != (mode == CalibrationPlayer::Mode::sequence))
    {
        guidedView.leave();
        player.setPlaying (false);
        playButton.setToggleState (false, juce::dontSendNotification);
    }
    CalibrationSettings::setMode (processor.parameters.state, player, mode);
    if (mode == CalibrationPlayer::Mode::points)
        pointsView.apply(); // its line's sounds, from the first
    if (mode == CalibrationPlayer::Mode::triangle)
        triangleView.apply();
    if (mode == CalibrationPlayer::Mode::angle)
        angleView.apply();
    if (mode == CalibrationPlayer::Mode::finder)
        finderView.apply();
    refreshSpots();
    updateSineControls(); // Line mode has only its own
    repaint();
    if (onModeChanged)
        onModeChanged();
}

void CalibrationPanel::refreshSpots()
{
    const bool spots = isShowingSpots(), square = isSquareMode(), guided = isGuidedMode(), range = isRangeMode(), line = isLineMode(),
               points = isPointsMode(), checker = isCheckerMode() || isBandsMode(), grid = ! spots && ! square && ! guided && ! range && ! line && ! points && ! checker;
    checkerModeButton.setToggleState (isCheckerMode(), juce::dontSendNotification);
    bandsModeButton.setToggleState (isBandsMode(), juce::dontSendNotification);
    pointsModeButton.setToggleState (points && ! isTriangleMode() && ! isAngleMode() && ! isFinderMode(), juce::dontSendNotification);
    pointsView.setVisible (points && ! isTriangleMode() && ! isAngleMode() && ! isFinderMode());
    finderModeButton.setToggleState (isFinderMode(), juce::dontSendNotification);
    finderView.setVisible (isFinderMode());
    angleModeButton.setToggleState (isAngleMode(), juce::dontSendNotification);
    angleView.setVisible (isAngleMode());
    triangleModeButton.setToggleState (isTriangleMode(), juce::dontSendNotification);
    triangleView.setVisible (isTriangleMode());
    lineModeButton.setToggleState (line, juce::dontSendNotification);
    const bool stepped = player.isLineStepped();
    lineSweepSlider.setVisible (line);
    lineSweepLabel.setVisible (line);
    linePhaseSlider.setVisible (line);
    linePhaseLabel.setVisible (line);
    linePauseButton.setVisible (line);
    lineStepsSlider.setVisible (false); // no steps any more
    for (auto& slider : lineLevelSliders)
        slider.setVisible (line);
    lineLevelSliders[0].setValue (player.getLineStartDb(), juce::dontSendNotification);
    lineLevelSliders[1].setValue (player.getLineEndDb(), juce::dontSendNotification);
    lineStepsSlider.setValue (player.getLineSteps(), juce::dontSendNotification);
    for (size_t i = 0; i < lineShapeButtons.size(); ++i)
    {
        lineShapeButtons[i].setVisible (line);
        lineShapeButtons[i].setToggleState (player.getLineShape() == (int) i, juce::dontSendNotification);
    }
    for (size_t i = 0; i < lineStyleButtons.size(); ++i)
    {
        lineStyleButtons[i].setVisible (false);
        lineStyleButtons[i].setToggleState ((i == 1) == stepped, juce::dontSendNotification);
    }
    rangeModeButton.setToggleState (range, juce::dontSendNotification);
    for (auto* component : std::initializer_list<juce::Component*> { &rangeSlider, &middleSlider, &rangeLabel, &middleLabel })
        component->setVisible (range);
    guidedModeButton.setToggleState (guided, juce::dontSendNotification);
    guidedView.setVisible (guided);
    updateDepthControls();
    const int count = CalibrationSettings::getSpotCount (processor.parameters.state);

    gridModeButton.setToggleState (grid, juce::dontSendNotification);
    gridCellsButton.setVisible (grid);
    gridCellsButton.setToggleState (player.isGridCellsOn(), juce::dontSendNotification);
    gridCellSizeSlider.setVisible (grid && player.isGridCellsOn());
    gridCellSizeSlider.setValue (player.getGridCellSize(), juce::dontSendNotification);
    gridBackButton.setVisible (grid);
    gridRotationSlider.setVisible (grid);
    gridRotationSlider.setValue (player.getGridRotation(), juce::dontSendNotification);
    gridBackButton.setToggleState (player.isGridBackOn(), juce::dontSendNotification);
    for (size_t i = 0; i < gridLayerButtons.size(); ++i)
    {
        gridLayerButtons[i].setVisible (grid && player.isGridBackOn());
        gridLayerButtons[i].setToggleState ((int) i == viewedLayer, juce::dontSendNotification);
    }
    gridBackDbSlider.setVisible (grid && player.isGridBackOn());
    gridBackDbSlider.setValue (player.getGridBackDb(), juce::dontSendNotification);
    spotsModeButton.setToggleState (spots, juce::dontSendNotification);
    const bool symmetry = square && player.isSymmetryOn();
    squareModeButton.setToggleState (square && ! symmetry, juce::dontSendNotification);
    symmetryModeButton.setToggleState (symmetry, juce::dontSendNotification);
    for (size_t i = 0; i < symmetryGroupButtons.size(); ++i)
    {
        symmetryGroupButtons[i].setVisible (symmetry);
        symmetryGroupButtons[i].setToggleState (player.getSymmetryGroups() == (int) i + 1, juce::dontSendNotification);
    }
    symmetrySquareButton.setVisible (symmetry);
    symmetryColumn.setVisible (symmetry);
    symmetrySquareButton.setToggleState (player.getSymmetryGroups() == 5, juce::dontSendNotification);
    symmetryLineOnlyButton.setVisible (symmetry);
    symmetryFiveButton.setVisible (symmetry);
    symmetryFiveButton.setToggleState (player.getSymmetryGroups() == 7, juce::dontSendNotification);
    const bool five = symmetry && player.getSymmetryGroups() == 7;
    const bool zigzag = symmetry && player.isSymmetryLineOn() && player.hasSymmetryLineZigzag() && player.getSymmetryGroups() < 4;
    symmetryLineOnlyButton.setToggleState (player.getSymmetryGroups() == 6, juce::dontSendNotification);
    // The rectangle or the line is all there is: the line always on, its shape fixed
    const bool squareOnly = symmetry && player.getSymmetryGroups() >= 5;
    radialCountSlider.setVisible (symmetry && player.getSymmetryGroups() == 3);
    const bool box = symmetry && player.getSymmetryGroups() == 4;
    boxPaddingSlider.setVisible (box);
    boxPaddingSlider.setValue (player.getSymmetryBoxPadding() * 100.0, juce::dontSendNotification);
    symmetryLineButton.setVisible (symmetry && ! box && ! squareOnly); // the box has its own line
    symmetryCentreButton.setVisible (symmetry && ! five); // 5 dots has its own centre
    symmetryCentreButton.setButtonText (player.getSymmetryCentre() == 0 ? "Outside" : player.getSymmetryCentre() == 1 ? "+ Centre" : "Centre");
    symmetryCentreButton.setToggleState (player.getSymmetryCentre() != 0, juce::dontSendNotification);
    symmetryLineButton.setToggleState (player.isSymmetryLineOn(), juce::dontSendNotification);
    symmetryLineAcrossButton.setVisible (symmetry && ! box && player.isSymmetryLineOn() && ! player.isSymmetryLineCircle() && ! player.hasSymmetryLineRect());
    symmetryMirrorButton.setVisible (symmetry && ! box && ! squareOnly && player.isSymmetryLineOn());
    symmetryMirrorButton.setToggleState (player.isSymmetryLineMirror(), juce::dontSendNotification);
    symmetryLineCircleButton.setVisible (symmetry && ! box && ! squareOnly && player.isSymmetryLineOn());
    symmetryLineCircleButton.setToggleState (player.isSymmetryLineCircle() || player.isSymmetryLineWave(), juce::dontSendNotification);
    symmetryLineCircleButton.setToggleState (player.isSymmetryLineCircle() || player.isSymmetryLineWave() || player.isSymmetryLineRect() || player.isSymmetryLineZigzag(),
                                             juce::dontSendNotification);
    symmetryLineCircleButton.setButtonText (player.isSymmetryLineCircle() ? "Circle" : player.isSymmetryLineWave() ? "Wave" : player.isSymmetryLineRect() ? "Square"
                                            : player.isSymmetryLineZigzag() ? "Zigzag" : "Straight");
    symmetryLineWaveButton.setVisible (false); // the shape button goes round to it
    symmetryLineWaveButton.setToggleState (player.isSymmetryLineWave(), juce::dontSendNotification);
    const bool wave = symmetry && ! box && player.isSymmetryLineOn() && player.isSymmetryLineWave() && ! player.isSymmetryLineCircle();
    waveTeethSlider.setVisible (wave || zigzag); // the zigzag's shaped as the wave is
    waveTeethSlider.setValue (player.getSymmetryWaveTeeth(), juce::dontSendNotification);
    waveSwingSlider.setVisible (wave || zigzag);
    waveSwingSlider.setValue (player.getSymmetryWaveSwing() * 100.0, juce::dontSendNotification);
    symmetryLineStepSlider.updateText();
    symmetryLineAcrossButton.setToggleState (player.isSymmetryLineAcross(), juce::dontSendNotification);
    symmetryLineStepSlider.setVisible (symmetry && player.isSymmetryLineOn() && ! wave && ! five); // the wave goes corner to corner
    symmetryShapeDbSlider.setVisible (symmetry && player.isSymmetryLineOn() && player.getSymmetryCentre() != 2); // when there's a shape and a line to set it against
    symmetryShapeDbSlider.setValue (player.getSymmetryShapeDb(), juce::dontSendNotification);
    symmetryShapeDbSlider.updateText();
    boxBackButton.setVisible (box);
    boxBackButton.setToggleState (player.isSymmetryBoxBackOn(), juce::dontSendNotification);
    backBoxDbSlider.setVisible (box && player.isSymmetryBoxBackOn() && player.getSymmetryCentre() != 2);
    backBoxDbSlider.setValue (player.getSymmetryBackBoxDb(), juce::dontSendNotification);
    symmetryLineDbSlider.setVisible (symmetry && player.isSymmetryLineOn());
    symmetryLineDbSlider.updateText(); // 5 dots: its centre's
    symmetryRoundsButton.setVisible (symmetry && player.getSymmetryGroups() == 1);
    symmetryRoundsButton.setToggleState (player.isSymmetryRounds(), juce::dontSendNotification);
    symmetryRoundsDbSlider.setVisible (symmetry && player.getSymmetryGroups() == 1 && player.isSymmetryRounds());
    symmetryRoundsDbSlider.setValue (player.getSymmetryRoundsDb(), juce::dontSendNotification);
    symmetrySlowButton.setVisible (symmetry);
    symmetrySlowButton.setToggleState (player.isSymmetrySlow(), juce::dontSendNotification);
    symmetrySlowReleaseSlider.setVisible (symmetry && player.isSymmetrySlow());
    symmetrySlowReleaseSlider.setValue (player.getSymmetrySlowRelease(), juce::dontSendNotification);
    const bool circleOnly = symmetry && player.getSymmetryGroups() == 8;
    symmetryCircleOnlyButton.setVisible (symmetry);
    symmetryCircleOnlyButton.setToggleState (circleOnly, juce::dontSendNotification);
    const bool squareAlone = symmetry && player.getSymmetryGroups() == 5;
    const bool travels = circleOnly ? player.isCircleTravelOn() : squareAlone ? player.isSquareTravelOn() : player.isLineTravelOn();
    lineTravelButton.setVisible (symmetry && (player.getSymmetryGroups() == 6 || circleOnly || squareAlone));
    lineCornersButton.setVisible (symmetry && player.getSymmetryGroups() == 6);
    lineCornersButton.setToggleState (player.isLineCornersOn(), juce::dontSendNotification);
    lineTravelButton.setToggleState (travels, juce::dontSendNotification);
    lineTravelStepSlider.setVisible (symmetry && (player.getSymmetryGroups() == 6 || circleOnly || squareAlone) && travels);
    if (circleOnly)
    {
        symmetryCentreButton.setVisible (false); // nothing but its dot
        symmetryShapeDbSlider.setVisible (false);
    }
    lineTravelStepSlider.setValue (player.getLineTravelStep() * 100.0, juce::dontSendNotification);
    symmetryLineHitsSlider.setVisible (symmetry && player.isSymmetryLineOn() && ! five && ! circleOnly);
    symmetryLinePerDotButton.setVisible (symmetry && player.isSymmetryLineOn() && ! five && ! circleOnly);
    symmetryLinePerDotButton.setToggleState (player.isSymmetryLinePerDot(), juce::dontSendNotification);
    symmetryLineHitsSlider.setValue (player.getSymmetryLineHits(), juce::dontSendNotification);
    fiveSpreadSlider.setVisible (five);
    fiveSpreadSlider.setValue (player.getFiveSpreadDb(), juce::dontSendNotification);
    symmetryLineDbSlider.setValue (player.getSymmetryLineDb(), juce::dontSendNotification);
    symmetryLineStepSlider.setValue (player.getSymmetryLineStep() * 100.0, juce::dontSendNotification);
    edgeAcrossSlider.setVisible (symmetry && player.getSymmetryGroups() == 1);
    edgeAcrossSlider.setValue (player.getSymmetryAcrossDots(), juce::dontSendNotification);
    const bool parallel = symmetry && player.isSymmetryParallelActive();
    edgeUpSlider.setVisible (symmetry && player.getSymmetryGroups() == 1 && ! parallel); // the two lines have no sides
    edgeUpSlider.setValue (player.getSymmetryUpDots(), juce::dontSendNotification);
    edgeNearestButton.setVisible (symmetry && player.getSymmetryGroups() == 1 && ! parallel); // they always play their nearest
    edgeParallelButton.setVisible (symmetry && player.getSymmetryGroups() == 1);
    edgeParallelButton.setToggleState (player.isSymmetryParallel(), juce::dontSendNotification);
    edgeParallelGapSlider.setVisible (symmetry && player.getSymmetryGroups() == 1 && player.isSymmetryParallel());
    edgeParallelGapSlider.setValue (player.getSymmetryParallelGap() * 100.0, juce::dontSendNotification);
    edgeNearestButton.setToggleState (player.isSymmetryEdgeNearest(), juce::dontSendNotification);
    layoutSymmetrySliders();
    radialCountSlider.setValue (player.getRadialCount(), juce::dontSendNotification);
    for (size_t i = 0; i < squareSizeButtons.size(); ++i)
    {
        const bool square = isSquareMode() && ! symmetry; // Drag's own controls, not Symmetry's
        squareSizeButtons[i].setVisible (square);
        const auto shape = player.getSquare();
        squarePathButton.setVisible (square && ! shape.line);
        squarePathButton.setToggleState (player.isSquarePathOn(), juce::dontSendNotification);
        squarePathSpeedSlider.setVisible (square && ! shape.line && player.isSquarePathOn());
        squarePathSpeedSlider.setValue (player.getSquarePathSpeed(), juce::dontSendNotification);
        const bool travelling = square && player.isSquareTravelling();
        squareLevelSliders[0].setVisible (square);
        squareLevelSliders[1].setVisible (travelling);
        squareLevelSliders[0].setValue (player.isSquareTravelling() ? player.getSquarePathStartDb() : player.getSquareLevel(), juce::dontSendNotification);
        squareLevelSliders[1].setValue (player.getSquarePathEndDb(), juce::dontSendNotification);
        layoutSquareLevels();
        squareSizeButtons[i].setToggleState (i == 3 ? shape.line : ! shape.line && shape.size == (int) i + 1, juce::dontSendNotification);
    }
    for (int i = 0; i < (int) spotCountButtons.size(); ++i)
    {
        spotCountButtons[(size_t) i].setToggleState (count == i + 2, juce::dontSendNotification);
        spotCountButtons[(size_t) i].setVisible (spots);
    }

    for (auto* component : std::initializer_list<juce::Component*> { &rowsSlider, &columnsSlider })
        component->setVisible (grid);
    for (auto* component : std::initializer_list<juce::Component*> { &spotsPan, &panStepsSlider, &panStepsLabel })
        component->setVisible (spots || range);

    // On the graph you put the spots where you like, so there's nothing to space
    const auto spacing = (int) player.getHeightSpacing();
    for (size_t i = 0; i < spacingButtons.size(); ++i)
    {
        spacingButtons[i].setToggleState ((int) i == spacing, juce::dontSendNotification);
        spacingButtons[i].setEnabled (! spots && ! range); // the range's bands are their own
    }
    pinButton.setEnabled (! spots && ! range);
    pinButton.setToggleState (player.getHeights().pinned, juce::dontSendNotification);
    panButton.setToggleState (player.getPanSpacing() != CalibrationPlayer::PanSpacing::even || player.getPanLaw() != CalibrationPlayer::PanLaw::power,
                              juce::dontSendNotification); // lit when it's not the usual
    spacingLabel.setEnabled (! spots && ! range);

    // The range's bands have tops of their own
    for (auto* component : std::initializer_list<juce::Component*> { &topEdgeButtons[0], &topEdgeButtons[1], &topEdgeButtons[2], &topEdgeButtons[3], &topEdgeButtons[4], &topEdgeButtons[5], &topEdgeLabel })
        component->setEnabled (! range);
    const auto edgeNow = player.getTopEdge();
    const bool hasWidth = ! range && (edgeNow == CalibrationPlayer::TopEdge::octaves || edgeNow == CalibrationPlayer::TopEdge::mels || edgeNow == CalibrationPlayer::TopEdge::tilt
                                      || edgeNow == CalibrationPlayer::TopEdge::window);
    lowPassSlider.setEnabled (hasWidth);
    lowPassLabel.setEnabled (hasWidth);
    lowPassSlider.updateText(); // its octaves follow the heights

    const auto pan = CalibrationSettings::getPanRange (processor.parameters.state);
    if (! spotsPan.isMouseButtonDown())
    {
        spotsPan.setMinAndMaxValues (pan.getStart(), pan.getEnd(), juce::dontSendNotification);
    }
    updateButtons();
}

void CalibrationPanel::applyRange()
{
    CalibrationSettings::setRange (processor.parameters.state, player, (float) rangeSlider.getMinValue(), (float) rangeSlider.getMaxValue(),
                                   (float) middleSlider.getValue() / 100.0f);
    repaint();
}

void CalibrationPanel::paintRangeMode (juce::Graphics& g)
{
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (12.0f));
    g.drawText (Format::frequencyShort (player.getRangeLow()) + " - " + Format::frequencyShort (player.getRangeHigh()) + " Hz",
                rangeSlider.getBounds().translated (rangeSlider.getWidth() + 8, 0).withWidth (110), juce::Justification::centredLeft);
    g.drawText ("Pan", spotsPan.getBounds().translated (-60, 0).withWidth (56), juce::Justification::centredLeft);
    g.drawText (CalibrationSettings::describePanRange (CalibrationSettings::getPanRange (processor.parameters.state)),
                spotsPan.getBounds().translated (spotsPan.getWidth() + 8, 0).withWidth (110), juce::Justification::centredLeft);

    // The three bands, top first, each as tall as its share of the range, with the one that's playing lit
    if (rangeBars.isEmpty())
        return;
    const auto edges = CalibrationPlayer::rangeEdges (player.getRangeLow(), player.getRangeHigh(), player.getRangeMiddle());
    const double octaves = std::log2 (edges[3] / edges[0]);
    auto bar = rangeBars.toFloat();
    const char* names[] { "Top", "Middle", "Bottom" };
    for (int row = 0; row < 3; ++row)
    {
        const size_t below = (size_t) (2 - row);
        const float share = (float) (std::log2 (edges[below + 1] / edges[below]) / octaves);
        auto band = bar.removeFromTop (rangeBars.getHeight() * share);
        const bool lit = isSounding (row);
        g.setColour (lit ? Theme::accent.withAlpha (0.55f) : Theme::raisedHover.withAlpha (0.7f));
        g.fillRoundedRectangle (band.withWidth (44.0f).reduced (0.0f, 1.0f), 4.0f);
        g.setColour (lit ? Theme::text : Theme::textDim);
        g.setFont (Theme::font (11.5f, lit));
        g.drawText (juce::String (names[row]) + "  " + Format::frequencyShort (edges[below]) + " - " + Format::frequencyShort (edges[below + 1]),
                    band.withTrimmedLeft (54.0f).toNearestInt(), juce::Justification::centredLeft);
    }
}

void CalibrationPanel::setHeightSpacing (CalibrationPlayer::HeightSpacing spacing)
{
    CalibrationSettings::setHeightSpacing (processor.parameters.state, player, spacing); // not undoable, like the rest
    refreshSpots();
    repaint();
}

void CalibrationPanel::setHeightPins (bool shouldPin, float low, float high)
{
    CalibrationSettings::setHeightPins (processor.parameters.state, player, shouldPin, low, high); // not undoable either
    refreshSpots();
    repaint();
}

void CalibrationPanel::showPanOptions()
{
    auto content = std::make_unique<PanOptionsPopup> (processor, [safeThis = juce::Component::SafePointer<CalibrationPanel> (this)]
    {
        if (safeThis != nullptr)
            safeThis->refreshSpots();
    });
    content->setLookAndFeel (&getLookAndFeel());
    auto& box = juce::CallOutBox::launchAsynchronously (std::move (content), panButton.getScreenBounds(), nullptr);
    box.setLookAndFeel (&getLookAndFeel());
}

void CalibrationPanel::showHeightPins()
{
    auto content = std::make_unique<HeightPinsPopup> (player.getHeights(), [safeThis = juce::Component::SafePointer<CalibrationPanel> (this)] (bool pin, float low, float high)
    {
        if (safeThis != nullptr)
            safeThis->setHeightPins (pin, low, high);
    });
    content->setLookAndFeel (&getLookAndFeel());
    auto& box = juce::CallOutBox::launchAsynchronously (std::move (content), pinButton.getScreenBounds(), nullptr);
    box.setLookAndFeel (&getLookAndFeel());
}

void CalibrationPanel::setTopEdge (CalibrationPlayer::TopEdge edge)
{
    player.setTopEdge (edge);
    processor.parameters.state.setProperty (idTopEdge, (int) edge, nullptr);
    const int buttonFor[] { 1, 2, 3, 4, 0, 5 }; // which button each edge is: Slide is first
    for (size_t i = 0; i < topEdgeButtons.size(); ++i)
        topEdgeButtons[i].setToggleState ((int) i == buttonFor[(size_t) edge], juce::dontSendNotification);

    // The slider under it is the band's width, in octaves or mels, each with its own value kept. Fixed has no band.
    using Edge = CalibrationPlayer::TopEdge;
    const bool hasWidth = (edge == Edge::octaves || edge == Edge::mels || edge == Edge::tilt || edge == Edge::window) && ! isRangeMode();
    lowPassSlider.setEnabled (hasWidth);
    lowPassLabel.setEnabled (hasWidth);
    if (edge == Edge::window)
    {
        lowPassSlider.setRange (CalibrationPlayer::minWindowWidth * 100.0, CalibrationPlayer::maxWindowWidth * 100.0, 1.0);
        lowPassSlider.setSkewFactorFromMidPoint (100.0);
        lowPassSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultWindowWidth * 100.0);
        lowPassSlider.textFromValueFunction = [this] (double v)
        {
            // As a share of the range, and in octaves when the heights are
            const auto heights = player.getHeights();
            const double octaves = std::log2 (heights.top() / heights.bottom()) * v / 100.0;
            return juce::String (juce::roundToInt (v)) + "%" + (heights.spacing == CalibrationPlayer::HeightSpacing::octaves ? "  " + juce::String (octaves, 1) + " oct" : juce::String());
        };
        lowPassSlider.valueFromTextFunction = [] (const juce::String& text) { return text.retainCharacters ("0123456789.").getDoubleValue(); };
        lowPassSlider.setValue (player.getWindowWidth() * 100.0, juce::dontSendNotification);
        lowPassSlider.setTooltip ("How wide each burst's window is, as a share of the whole range of heights (100% is all of it): it slides up and down "
                                  "with the height. Narrower, the middle is a band round the middle and the ends are smaller slivers; wider, more of "
                                  "each end plays. Double-click for 100%.");
        lowPassLabel.setText ("Width", juce::dontSendNotification);
    }
    else if (edge == Edge::fixed || edge == Edge::segments)
    {
        lowPassSlider.textFromValueFunction = [] (double) { return juce::String ("-"); };
        lowPassSlider.setTooltip (edge == Edge::fixed ? "Cut: each burst runs from its height up to the top. Choose Oct or Mel to make each a band, and set how wide here."
                                                      : "Auto: the grid's rows set the bands' widths themselves, one band each");
    }
    else if (edge == Edge::tilt)
    {
        lowPassSlider.setRange (CalibrationPlayer::minTilt, CalibrationPlayer::maxTiltDbPerOctave, 0.1);
        lowPassSlider.setSkewFactor (1.0);
        lowPassSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultTilt);
        lowPassSlider.textFromValueFunction = [] (double v) { return "+/-" + juce::String (v, 1) + " dB/oct"; };
        lowPassSlider.valueFromTextFunction = [] (const juce::String& text) { return std::abs (text.retainCharacters ("0123456789.").getDoubleValue()); };
        lowPassSlider.setValue (player.getTiltRange(), juce::dontSendNotification);
        lowPassSlider.setTooltip ("How far the slope tilts at the lowest and highest heights, in dB an octave on top of the noise's own. Double-click for 6.");
        lowPassLabel.setText ("Tilt", juce::dontSendNotification);
    }
    else if (edge == Edge::octaves)
    {
        lowPassSlider.setRange (CalibrationPlayer::minBandOctaves, CalibrationPlayer::maxBandOctaves, 0.05);
        lowPassSlider.setSkewFactorFromMidPoint (3.0);
        lowPassSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultBandOctaves);
        lowPassSlider.textFromValueFunction = [] (double v) { return juce::String (v, 2) + " oct"; };
        lowPassSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
        lowPassSlider.setValue (player.getBandOctaves(), juce::dontSendNotification);
        lowPassSlider.setTooltip ("How wide each burst's band is, in octaves, centred on its height (48 dB an octave at both edges). Wide, the lowest "
                                  "bursts' low cuts are under 20 Hz, so their tops come down with them, and the highest bursts' tops are past 20 kHz.");
        lowPassLabel.setText ("Width", juce::dontSendNotification);
    }
    else
    {
        lowPassSlider.setRange (CalibrationPlayer::minBandMels, CalibrationPlayer::maxBandMels, 10.0);
        lowPassSlider.setSkewFactorFromMidPoint (800.0);
        lowPassSlider.setDoubleClickReturnValue (true, CalibrationPlayer::defaultBandMels);
        lowPassSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + " mel"; };
        lowPassSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
        lowPassSlider.setValue (player.getBandMels(), juce::dontSendNotification);
        lowPassSlider.setTooltip ("How wide each burst's band is, in mels (1000 mels is about 1 kHz): the same width to the ear wherever it is, "
                                  "centred on its height, so it's narrow in octaves up high and wide down low. Wide, the lowest bursts' low cuts are under 20 Hz and the highest bursts' tops past 20 kHz.");
        lowPassLabel.setText ("Width", juce::dontSendNotification);
    }
    lowPassSlider.updateText();
}

void CalibrationPanel::updateSineControls()
{
    // Sine: the band pass is the sines' range, bottom to top; the noise's own options (its slope, the top line,
    // where its top is and how wide) aren't there
    // Line mode is a sine gliding with noise under it: just the volume, the sine's level, its second sine, the noise's
    // timing and the range
    // Checker: the volume, its board's size, its pannings and their delay, and the bursts' timing
    const bool bands = isBandsMode();
    const bool checker = isCheckerMode() || bands; // Bands: just the volume, how many, and the bursts' timing with its own release
    const bool line = isLineMode() || checker;
    const bool sine = player.isSine() || line;
    for (auto* component : std::initializer_list<juce::Component*> { &sineDbSlider, &sineDbLabel, &sineLoudnessButton, &glideGapSlider, &glideGapLabel,
                                                                    &bandPassSlider, &bandPassLabel, &bandPassText })
        component->setVisible (! checker);
    gridInverseButton.setVisible (mode() == CalibrationPlayer::Mode::grid);
    sineReleaseSlider.setVisible (! line); // Line's sine and the checker's bands have no release of their own
    sineReleaseLabel.setVisible (! line);
    // Line mode's noise: its band's width, where the second sine's gap would be
    const bool lineNoise = isLineMode() && player.isGlideNoise();
    glideNoiseButton.setVisible (isLineMode());
    glideNoiseButton.setButtonText (player.isGlideNoise() ? "Noise" : "Sine"); // what glides now; a click for the other
    glideNoiseWidthSlider.setVisible (lineNoise);
    glideNoiseWidthLabel.setVisible (lineNoise);
    glideGapSlider.setVisible (! checker && ! lineNoise);
    glideGapLabel.setVisible (! checker && ! lineNoise);
    for (auto* component : std::initializer_list<juce::Component*> { &checkerRowsSlider, &checkerRowsLabel, &checkerColumnsSlider, &checkerColumnsLabel,
                                                                    &checkerPansSlider, &checkerPansLabel, &checkerDelaySlider, &checkerDelayLabel, &checkerFlipSlider, &checkerFlipLabel, &checkerColumnButton, &checkerRowButton, &checkerTogetherLabel, &checkerSidesButton, &checkerAlternateButton, &checkerNullButton, &checkerContextSlider, &checkerContextLabel })
        component->setVisible (isCheckerMode());
    for (auto* component : std::initializer_list<juce::Component*> { &bandsCountSlider, &bandsCountLabel, &bandsReleaseSlider, &bandsReleaseLabel, &bandsRangeSlider, &bandsRangeLabel, &bandsContextSlider, &bandsContextLabel, &bandsPanSlider, &bandsPanLabel, &bandsGainSlider, &bandsGainLabel, &bandsColumnsSlider, &bandsColumnsLabel, &bandsAreaSlider, &bandsAreaLabel, &bandsClearButton })
        component->setVisible (bands);
    releaseLabel.setText (bands ? "Ctx rel" : "Release", juce::dontSendNotification); // Bands: the context's; the bands have their own
    for (auto* component : std::initializer_list<juce::Component*> { &sineButton, &noiseFirstButton, &noiseOnceButton, &sineRepeatButton, &sineChordButton, &sineHeldButton,
                                                                    &comparePanSlider, &comparePanLabel, &sineReferenceButton, &sidePanSlider, &sidePanLabel, &noiseSidesButton,
                                                                    &sideGapSlider, &sideGapLabel, &noiseFiveButton, &glideSlider, &glideLabel, &glideButton,
                                                                    &repeatsSlider, &repeatsLabel, &depthUnitLabel,
                                                                    &depthUnitButtons[0], &depthUnitButtons[1], &depthUnitButtons[2], &depthUnitButtons[3], &depthUnitButtons[4], &depthUnitButtons[5] })
        component->setVisible (! line);
    for (auto* component : std::initializer_list<juce::Component*> { &depthSlider, &depthLabel, &depthReverseButton, &floorSlider, &floorLabel })
        component->setVisible (! line || isCheckerMode() || isBandsMode()); // Checker's and Bands' depth is a level a cycle
    for (auto* component : std::initializer_list<juce::Component*> { &slopeSlider, &slopeLabel, &topLineSlider, &topLineLabel, &lowPassSlider, &lowPassLabel,
                                                                    &topEdgeButtons[0], &topEdgeButtons[1], &topEdgeButtons[2], &topEdgeButtons[3], &topEdgeButtons[4], &topEdgeButtons[5] })
        component->setVisible (! sine);
    bandPassLabel.setText (sine ? "Range" : "Band pass", juce::dontSendNotification);
    bandPassSlider.setTooltip (sine ? "The sine waves' range: the left thumb is the frequency at the bottom of the field, the right the one at the top, the heights spaced between them"
                                    : "A band pass on top of whatever the calibration's playing, 48 dB an octave at each end: the left thumb is its low cut, "
                                      "the right its low-pass. All the way out at either end is off.");
    updateBandPassText();
    resized();
}

void CalibrationPanel::updateBandPassText()
{
    const bool sines = player.isSine() || isLineMode();
    const bool high = player.isHighPassing() || sines, low = player.isLowPassing() || sines;
    bandPassText.setText (! high && ! low ? juce::String ("Off")
                          : (high ? Format::frequencyShort (player.getHighPass()) : juce::String ("20")) + " - "
                                + (low ? Format::frequencyShort (player.getLowPass()) : juce::String ("20k")),
                          juce::dontSendNotification);
}

void CalibrationPanel::setLineStepped (bool stepped)
{
    CalibrationSettings::setLineStepped (processor.parameters.state, player, stepped);
    if (stepped)
        setDepthUnit (CalibrationPlayer::DepthUnit::dot); // so the repeats play each position that many times before the next
    refreshSpots();
    resized();
    repaint();
}

void CalibrationPanel::setDepthUnit (CalibrationPlayer::DepthUnit unit)
{
    player.setDepthUnit (unit);
    processor.parameters.state.setProperty (idDepthUnit, (int) unit, nullptr); // not undoable, like the rest
    for (size_t i = 0; i < depthUnitButtons.size(); ++i)
        depthUnitButtons[i].setToggleState (depthUnitShown[i] == unit, juce::dontSendNotification);
}

void CalibrationPanel::updateDepthControls()
{
    // Guided mode plays its own arrangements, at levels from the floor up: depth and repeats aren't its.
    // Constant holds everything at full level, with no envelope, so none of the timing or levels mean anything.
    const bool guided = isGuidedMode(), constant = constantButton.getToggleState() && ! guided;
    constantButton.setEnabled (! guided);
    for (auto* component : std::initializer_list<juce::Component*> { &depthSlider, &depthLabel, &depthReverseButton, &repeatsSlider, &repeatsLabel, &depthUnitLabel,
                                                                    &depthUnitButtons[0], &depthUnitButtons[1], &depthUnitButtons[2], &depthUnitButtons[3], &depthUnitButtons[4], &depthUnitButtons[5] })
        component->setEnabled (! guided && ! constant);
    for (auto* component : std::initializer_list<juce::Component*> { &speedSlider, &speedLabel, &attackSlider, &attackLabel, &releaseSlider, &releaseLabel, &sineReleaseSlider, &sineReleaseLabel })
        component->setEnabled (! constant);

    // Otherwise the floor is the quietest level, so it means nothing with a depth of one
    const bool hasRange = ! constant && (guided || depthSlider.getValue() > 1.0);
    floorSlider.setEnabled (hasRange);
    floorLabel.setEnabled (hasRange);
    floorSlider.setTooltip (guided ? "The quietest of the three levels a guided frame plays at, as dB below the volume. The middle one is halfway."
                            : hasRange ? "The quietest level a row plays at, as dB below the volume. Each level after it is a step louder, up to the volume."
                                       : "Turn the depth up to play each row at several levels; this sets the quietest of them");
}

void CalibrationPanel::applySettings()
{
    player.setGrid (rows(), columns());
    player.setLevelDb ((float) volumeSlider.getValue());
    player.setDepth ((int) depthSlider.getValue());
    player.setFloorDb ((float) floorSlider.getValue());
    player.setSineDb ((float) sineDbSlider.getValue());
    player.setComparePan ((float) comparePanSlider.getValue());
    player.setGlideSeconds ((float) glideSlider.getValue());
    player.setGlideGap ((float) glideGapSlider.getValue());
    player.setGlideNoiseWidth ((float) glideNoiseWidthSlider.getValue());
    if (player.getCheckerRows() != (int) checkerRowsSlider.getValue() || player.getCheckerColumns() != (int) checkerColumnsSlider.getValue())
    {
        player.setChecker ((int) checkerRowsSlider.getValue(), (int) checkerColumnsSlider.getValue());
        resetCheckerCells(); // a new board: the checker pattern
        saveCheckerCells();
        repaint();
    }
    player.setCheckerPans ((int) checkerPansSlider.getValue());
    player.setCheckerDelayMs ((float) checkerDelaySlider.getValue());
    player.setCheckerFlipEvery ((int) checkerFlipSlider.getValue());
    player.setSidePan ((float) sidePanSlider.getValue());
    player.setSideGapMs ((float) sideGapSlider.getValue());
    player.setDepthRepeats ((int) repeatsSlider.getValue());
    updateDepthControls();
    player.setRate ((float) speedSlider.getValue());
    player.setReleaseMs ((float) releaseSlider.getValue());
    player.setSineRelease ((float) sineReleaseSlider.getValue());
    player.setAttackMs ((float) attackSlider.getValue());
    player.setSlope (player.isSineFlat() ? 0.0f : (float) slopeSlider.getValue()); // 0: white noise
    const auto edge = player.getTopEdge();
    const float topValue = (float) lowPassSlider.getValue();
    if (edge == CalibrationPlayer::TopEdge::octaves)   player.setBandOctaves (topValue);
    else if (edge == CalibrationPlayer::TopEdge::mels) player.setBandMels (topValue);
    else if (edge == CalibrationPlayer::TopEdge::tilt) player.setTiltRange (topValue);
    else if (edge == CalibrationPlayer::TopEdge::window) player.setWindowWidth (topValue / 100.0f);
    player.setHighPass ((float) bandPassSlider.getMinValue());
    player.setLowPass ((float) bandPassSlider.getMaxValue());
    updateBandPassText();
    player.setTopLine (player.isSineFlat() ? 0.0f : (float) topLineSlider.getValue());
    slopeModeButton.setButtonText (player.isSineFlat() ? juce::String ("0") : "-" + juce::String (topLineSlider.getValue(), 1));

    // Forget selected positions that aren't on the grid any more
    auto selection = player.getSelection();
    for (auto it = selection.begin(); it != selection.end();)
        it = *it >= rows() * columns() * player.getGridLayers() ? selection.erase (it) : std::next (it);
    player.setSelection (selection);

    // Not undoable: it's how you like to calibrate, not part of the EQ
    auto& state = processor.parameters.state;
    state.setProperty (idRows, rows(), nullptr);
    state.setProperty (idColumns, columns(), nullptr);
    state.setProperty (idLevel, volumeSlider.getValue(), nullptr);
    state.setProperty (idDepth, (int) depthSlider.getValue(), nullptr);
    state.setProperty (idFloor, floorSlider.getValue(), nullptr);
    state.setProperty (idSineDb, sineDbSlider.getValue(), nullptr);
    state.setProperty (idComparePan, comparePanSlider.getValue(), nullptr);
    state.setProperty (idGlideSeconds, glideSlider.getValue(), nullptr);
    state.setProperty (idGlideGap, glideGapSlider.getValue(), nullptr);
    state.setProperty (idGlideNoiseWidth, glideNoiseWidthSlider.getValue(), nullptr);
    state.setProperty (idCheckerRows, (int) checkerRowsSlider.getValue(), nullptr);
    state.setProperty (idCheckerColumns, (int) checkerColumnsSlider.getValue(), nullptr);
    state.setProperty (idCheckerPans, (int) checkerPansSlider.getValue(), nullptr);
    state.setProperty (idCheckerDelay, checkerDelaySlider.getValue(), nullptr);
    state.setProperty (idCheckerFlip, (int) checkerFlipSlider.getValue(), nullptr);
    state.setProperty (idSidePan, sidePanSlider.getValue(), nullptr);
    state.setProperty (idSideGap, sideGapSlider.getValue(), nullptr);
    state.setProperty (idRepeats, (int) repeatsSlider.getValue(), nullptr);
    state.setProperty (idSpeed, speedSlider.getValue(), nullptr);
    state.setProperty (idRelease, releaseSlider.getValue(), nullptr);
    state.setProperty (idSineRelease, sineReleaseSlider.getValue(), nullptr);
    state.setProperty (idAttack, attackSlider.getValue(), nullptr);
    state.setProperty (idSlope, slopeSlider.getValue(), nullptr);
    state.setProperty (idLowPass, player.getLowPass(), nullptr);
    state.setProperty (idHighPass, player.getHighPass(), nullptr);
    state.setProperty (idBandOctaves, player.getBandOctaves(), nullptr);
    state.setProperty (idBandMels, player.getBandMels(), nullptr);
    state.setProperty (idTiltRange, player.getTiltRange(), nullptr);
    state.setProperty (idWindowWidth, player.getWindowWidth(), nullptr);
    state.setProperty (idTopLine, topLineSlider.getValue(), nullptr);

    updateButtons();
    repaint();
}

void CalibrationPanel::updateButtons()
{
    playButton.setButtonText (player.isPlaying() ? "Stop" : "Play");
    const bool showAll = mode() == CalibrationPlayer::Mode::grid && ! player.getSelection().empty();
    if (showAll != allButton.isVisible())
    {
        allButton.setVisible (showAll);
        resized(); // the header's options have its room when it's not there
    }
    repaint();
}

void CalibrationPanel::timerCallback()
{
    const int current = player.getCurrentPosition();
    if (current != shownPosition)
    {
        shownPosition = current;
        repaint();
    }

    // Constant lights everything it's holding
    std::array<bool, CalibrationPlayer::maxGridPositions> held {};
    if (player.isHolding())
        for (size_t i = 0; i < held.size(); ++i)
            held[i] = player.isHeld ((int) i);
    if (held != shownHeld)
    {
        shownHeld = held;
        repaint();
    }

    if (isBandsMode() && player.getBandsTurn() != shownBandsTurn)
    {
        shownBandsTurn = player.getBandsTurn();
        repaint();
    }
    if (linePhaseSlider.isVisible() && ! linePhaseSlider.isMouseButtonDown())
        linePhaseSlider.setValue (100.0 * (double) player.getLineCycle(), juce::dontSendNotification);
    if (isCheckerMode() && (player.getCheckerPass() != shownCheckerPass || player.isCheckerFlipped() != shownCheckerFlipped || player.getCheckerTurn().first * 100 + player.getCheckerTurn().second != shownCheckerTurn))
    {
        shownCheckerTurn = player.getCheckerTurn().first * 100 + player.getCheckerTurn().second;
        shownCheckerPass = player.getCheckerPass();
        shownCheckerFlipped = player.isCheckerFlipped();
        repaint (gridArea.expanded (16));
    }
    if (isShowingSpots())
        refreshSpots(); // pick up drags on the graph
    if ((isLineMode() || isShowingGridCells() || (isSquareMode() && player.isSquareTravelling())) && player.isPlaying())
        repaint (gridArea.expanded (16)); // the point going along the line
}

//==============================================================================
juce::Point<float> CalibrationPanel::centreOf (int position) const
{
    position %= std::max (1, rows() * columns()); // the same place on either layer
    if (isShowingGridCells())
        return toPanel (player.gridCellCentre (position)); // where its 2 x 2 really is
    const int row = position / columns(), column = position % columns();
    const float cellWidth = (float) gridArea.getWidth() / (float) columns();
    const float cellHeight = (float) gridArea.getHeight() / (float) rows();
    return { (float) gridArea.getX() + cellWidth * ((float) column + 0.5f),
             (float) gridArea.getY() + cellHeight * ((float) row + 0.5f) };
}

int CalibrationPanel::positionAt (juce::Point<float> point) const
{
    if (! gridArea.toFloat().contains (point))
        return -1;
    if (isShowingGridCells())
    {
        // The nearest dot, as they're inset by the padding
        const auto at = toField (point);
        const float size = player.getGridCellSize(), span = std::max (1.0e-3f, 1.0f - size);
        const int nearColumn = juce::jlimit (0, columns() - 1, juce::roundToInt ((at.x - 0.5f * size) / span * (float) (columns() - 1)));
        const int nearRow = juce::jlimit (0, rows() - 1, juce::roundToInt ((1.0f - 0.5f * size - at.y) / span * (float) (rows() - 1)));
        return layerOffset() + nearRow * columns() + nearColumn;
    }
    const int column = juce::jlimit (0, columns() - 1, (int) ((point.x - (float) gridArea.getX()) / (float) gridArea.getWidth() * (float) columns()));
    const int row = juce::jlimit (0, rows() - 1, (int) ((point.y - (float) gridArea.getY()) / (float) gridArea.getHeight() * (float) rows()));
    return layerOffset() + row * columns() + column;
}

void CalibrationPanel::mouseDown (const juce::MouseEvent& event)
{
    bandsDragging = false;
    if (isBandsMode() && gridArea.toFloat().contains (event.position))
    {
        // In the range: drag it up and down, both its ends together
        const auto field = gridArea.toFloat();
        const double at = 20.0 * std::pow (1000.0, (double) ((field.getBottom() - event.position.y) / field.getHeight()));
        bandsDragging = event.mods.isShiftDown() && at > player.getBandsLow() && at < player.getBandsHigh(); // Shift: the range, whole
        bandsDragLow = player.getBandsLow();
        bandsDragHigh = player.getBandsHigh();
        int row = 0, column = 0;
        bandsPainting = ! bandsDragging && bandsCellAt (event.position, row, column);
        if (bandsPainting)
        {
            // Draw the area: this cell turned on or off, and the ones the drag crosses the same way
            bandsPaintOn = ! player.getBandsCell (player.getBandsArea(), row, column);
            player.setBandsCell (player.getBandsArea(), row, column, bandsPaintOn);
            saveBandsAreas();
            repaint();
        }
    }
    else
        bandsPainting = false;
    if (isShowingSpots() || isGuidedMode() || isRangeMode() || isPointsMode() || isBandsMode())
        return;

    if (isCheckerMode())
    {
        // A square goes on or off; dragging on turns the others it crosses the same way
        const auto [row, column] = checkerCellAt (event.position);
        if (row >= 0)
        {
            checkerPainting = true;
            checkerPaintOn = ! player.isCheckerSounding (row, column); // as it's shown, flipped or not
            player.setCheckerCell (row, column, checkerPaintOn != player.isCheckerFlipped());
            saveCheckerCells();
            startPlaying();
            repaint();
        }
        return;
    }

    if (isLineMode())
    {
        // An end moves that end, the line moves all of it, and anywhere else on the field starts a new one there
        lineDrag = lineHitAt (event.position);
        grabbedLine = player.getLine();
        lineGrab = toField (event.position);
        grabbedStartDb = player.getLineStartDb();
        grabbedEndDb = player.getLineEndDb();
        if (event.mods.isAltDown())
        {
            // Alt pushes an end (or the line, both of them) forward or back, instead of moving it
            lineDrag = lineDrag == LineDrag::start ? LineDrag::startLevel : lineDrag == LineDrag::end ? LineDrag::endLevel
                     : lineDrag == LineDrag::move ? LineDrag::bothLevels : LineDrag::none;
            if (lineDrag != LineDrag::none)
                startPlaying();
            return;
        }
        if (lineDrag == LineDrag::none && gridArea.toFloat().expanded (6.0f).contains (event.position))
        {
            setLine ({ lineGrab.x, lineGrab.y, lineGrab.x, lineGrab.y });
            grabbedLine = player.getLine(); // a new shape grows out from here, its centre
            lineDrag = LineDrag::end;
        }
        if (lineDrag != LineDrag::none)
        {
            grabKeyboardFocus();
            startPlaying();
        }
        return;
    }

    if (isSymmetryMode() && event.mods.isAltDown() && player.isSymmetryLineOn() && player.hasSymmetryLineZigzag() && player.getSymmetryGroups() < 4)
    {
        // Alt on a zigzag's corner sets its row's level: 13 the first row, 14 the second
        for (int corner = 0; corner < player.getSymmetryZigzagCornerCount(); ++corner)
            if (event.position.getDistanceFrom (toPanel (player.symmetryZigzagCorner (corner))) <= 10.0f)
            {
                symmetryLineDrag = corner % 2 == 0 ? 13 : 14;
                grabbedRowDb = corner % 2 == 0 ? player.getSymmetryZigzagFirstDb() : player.getSymmetryZigzagSecondDb();
                grabKeyboardFocus();
                startPlaying();
                repaint();
                return;
            }
    }

    if (isSymmetryMode() && (symmetryLineDrag = symmetryLineEndAt (event.position)) != 0)
    {
        if (event.mods.isAltDown() && player.isSymmetryLineCircle())
        {
            // Alt turns the circle in depth
            symmetryLineDrag = 10;
            circleTiltFromX = player.getSymmetryCircleTiltX();
            circleTiltFromY = player.getSymmetryCircleTiltY();
        }
        else if (symmetryLineDrag == 17) {}
        else if (event.mods.isAltDown() && ! player.isSymmetryLineCircle() && symmetryLineDrag <= 3)
        {
            // Alt pushes an end (or the line, both) forward or back
            symmetryLineDrag += 6;
            grabbedStartDb = player.getSymmetryLineLowDb();
            grabbedEndDb = player.getSymmetryLineHighDb();
        }
        else if (event.mods.isShiftDown() && ! player.isSymmetryLineCircle() && symmetryLineDrag <= 3)
        {
            // Shift turns it about its middle
            const auto from = toField (event.position) - player.symmetryLinePivot();
            tiltFromAngle = std::atan2 (from.y, from.x);
            tiltFrom = player.getSymmetryLineTilt();
            symmetryLineDrag = 4;
        }
        circleGrab = toField (event.position) - player.getSymmetryCircleCentre(); // so it doesn't jump to the mouse
        if (symmetryLineDrag == 11 || symmetryLineDrag == 12)
        {
            // The rectangle: the corner opposite the one pressed stays, or it moves without jumping
            const auto rect = player.getSymmetryRect();
            int nearest = 0;
            for (int corner = 1; corner < 4; ++corner)
                if (event.position.getDistanceFrom (toPanel (rect.dot (corner))) < event.position.getDistanceFrom (toPanel (rect.dot (nearest))))
                    nearest = corner;
            rectFixed = rect.dot (3 - nearest);
            circleGrab = toField (event.position) - juce::Point<float> (rect.x, rect.y);
        }
        symmetryLineGrab = toField (event.position);
        grabbedLineLow = player.getSymmetryLineLow();
        grabbedLineHigh = player.getSymmetryLineHigh();
        grabbedLineOffset = player.getSymmetryLineOffset();
        grabKeyboardFocus();
        startPlaying();
        repaint();
        return; // an end of the line, to drag up or down
    }

    if (isSymmetryMode() && player.getSymmetryGroups() >= 5)
        return; // just the rectangle: nothing else to drag

    if (isSymmetryMode() && player.getSymmetryGroups() == 4)
    {
        // A corner resizes it from the opposite one; inside moves it
        // (the back one's the same, and inside it moves it rather than the front, as it's inside the front)
        const auto box = player.getSymmetryBox(), back = player.getSymmetryBackBox();
        const bool hasBack = player.isSymmetryBoxBackOn();
        const int corner = symmetryDotAt (event.position, 14.0f);
        boxDrag = 0;
        if (corner >= 0 && corner < 4)
        {
            boxDrag = 1;
            boxFixed = box.dot (3 - corner);
        }
        else if (hasBack && corner >= 4 && corner < 8)
        {
            boxDrag = 3;
            boxFixed = back.dot (3 - (corner - 4));
        }
        else if (hasBack && juce::Rectangle<float> (toPanel (back.dot (0)), toPanel (back.dot (3))).expanded (4.0f).contains (event.position))
        {
            boxDrag = 4;
            boxGrab = toField (event.position) - juce::Point<float> (back.x, back.y);
        }
        else if (juce::Rectangle<float> (toPanel (box.dot (0)), toPanel (box.dot (3))).expanded (10.0f).contains (event.position))
        {
            boxDrag = 2;
            boxGrab = toField (event.position) - juce::Point<float> (box.x, box.y);
        }
        if (boxDrag != 0)
            boxBackKeys = boxDrag >= 3;
        if (boxDrag != 0)
        {
            grabKeyboardFocus();
            startPlaying();
            repaint();
        }
        return;
    }

    if (isSymmetryMode() && player.getSymmetryGroups() == 3)
    {
        // The nearest dot, wherever you press, without it jumping to the mouse
        if (gridArea.toFloat().expanded (6.0f).contains (event.position))
        {
            radialGrabbed = symmetryDotAt (event.position, 1.0e6f);
            radialGrab = toField (event.position) - player.symmetryShapeDot (radialGrabbed);
            symmetryDragging = true;
            grabKeyboardFocus();
            startPlaying();
            repaint();
        }
        return;
    }

    if (isSymmetryMode() && player.getSymmetryGroups() == 2)
    {
        // A corner resizes its group, from the opposite corner; inside a group moves it. Either side: the right is the left mirrored.
        const auto left = player.getSymmetryPairSquare();
        auto at = toField (event.position);
        const int dot = symmetryDotAt (event.position, 14.0f);
        const auto leftBox = juce::Rectangle<float> (toPanel (left.dot (0)), toPanel (left.dot (3))).expanded (10.0f);
        const auto rightBox = leftBox.withX (2.0f * toPanel ({ 0.5f, 0.5f }).x - leftBox.getRight());
        symmetryPairDrag = 0;
        if (dot >= 0)
        {
            symmetryPairDrag = 1;
            symmetryPairMirrored = (dot % 2) != 0;
            symmetryFixed = left.dot (3 - dot / 2);
        }
        else if (leftBox.contains (event.position) || rightBox.contains (event.position))
        {
            symmetryPairDrag = 2;
            symmetryPairMirrored = ! leftBox.contains (event.position);
            if (symmetryPairMirrored)
                at.x = 1.0f - at.x;
            symmetryGrab = at - juce::Point<float> (left.x, left.y);
        }
        if (symmetryPairDrag != 0)
        {
            grabKeyboardFocus();
            startPlaying();
            repaint();
        }
        return;
    }

    if (isSymmetryMode())
    {
        // The nearest dot, wherever you press, without it jumping to the mouse
        if (gridArea.toFloat().expanded (6.0f).contains (event.position) && ! player.isSymmetryParallelActive()) // the two lines go where the line does
        {
            // Held by the corner on its side, whichever dot's nearest, so a dot partway along an edge doesn't flatten it
            // Inside it, away from its corners, moves it; a corner, or outside it, resizes it about its middle
            const auto at = toField (event.position);
            const auto square = player.getSymmetrySquare();
            const juce::Point<float> corner (square.x + (at.x < square.x ? -0.5f : 0.5f) * square.width, square.y + (at.y < square.y ? -0.5f : 0.5f) * square.height);
            const auto outline = juce::Rectangle<float> (toPanel (square.dot (0)), toPanel (square.dot (3)));
            symmetryMoving = player.getSymmetryGroups() == 1 && outline.contains (event.position) && toPanel (corner).getDistanceFrom (event.position) > 14.0f;
            symmetryGrab = at - (symmetryMoving ? juce::Point<float> (square.x, square.y) : corner);
            symmetryDragging = true;
            grabKeyboardFocus();
            startPlaying();
            repaint();
        }
        return;
    }

    if (isSquareMode())
    {
        // Shift pushes it forward or back instead of moving it: an end of its path that end, anywhere else all of it
        grabbedSquare = player.getSquare();
        if (event.mods.isShiftDown())
        {
            squareDrag = SquareDrag::none;
            if (gridArea.toFloat().expanded (6.0f).contains (event.position))
            {
                const bool travelling = player.isSquareTravelling();
                const auto hit = squareHitAt (event.position);
                squareDrag = ! travelling ? SquareDrag::level : hit == SquareDrag::pathStart ? SquareDrag::startLevel
                           : hit == SquareDrag::pathEnd ? SquareDrag::endLevel : SquareDrag::bothLevels;
                grabbedStartDb = travelling ? player.getSquarePathStartDb() : player.getSquareLevel();
                grabbedEndDb = player.getSquarePathEndDb();
                grabKeyboardFocus();
                startPlaying();
            }
            return;
        }

        // A line: its ends move them, the line all of it, and the field around it turns it
        if (grabbedSquare.line)
        {
            squareDrag = squareHitAt (event.position);
            squareGrab = toField (event.position) - juce::Point<float> (grabbedSquare.x, grabbedSquare.y);
            turnFrom = event.position;
            if (squareDrag != SquareDrag::none)
            {
                grabKeyboardFocus();
                startPlaying();
            }
            return;
        }

        // Travelling: an end moves that end, and anywhere else on the field starts a new line there
        if (player.isSquareTravelling())
        {
            squareDrag = squareHitAt (event.position);
            if (squareDrag == SquareDrag::pathNew)
            {
                const auto at = toField (event.position);
                CalibrationSettings::setSquarePath (processor.parameters.state, player, { at.x, at.y, at.x, at.y });
                player.restartSquarePath();
                squareDrag = SquareDrag::pathEnd;
            }
            if (squareDrag != SquareDrag::none)
            {
                grabKeyboardFocus();
                startPlaying();
                repaint();
            }
            return;
        }

        // The corner resizes it; anywhere else on the field moves it, bringing it to the mouse first if it's elsewhere
        squareDrag = SquareDrag::none;
        if (squareHandle().contains (event.position))
        {
            // From the mouse to the bottom right dot, so the corner doesn't jump to the mouse
            const auto square = player.getSquare();
            squareDrag = SquareDrag::resize;
            squareGrab = event.position - toPanel ({ square.x + square.width * 0.5f, square.y - square.height * 0.5f });
        }
        else if (gridArea.toFloat().expanded (6.0f).contains (event.position))
        {
            auto square = player.getSquare();
            if (! squareOutline().contains (event.position))
            {
                const auto at = toField (event.position);
                square.x = at.x;
                square.y = at.y;
                setSquare (square);
                square = player.getSquare();
            }
            squareDrag = SquareDrag::move;
            squareGrab = toField (event.position) - juce::Point<float> (square.x, square.y);
        }
        if (squareDrag != SquareDrag::none)
        {
            grabKeyboardFocus();
            startPlaying();
        }
        return;
    }
    const int position = positionAt (event.position);
    if (position < 0)
        return;

    grabKeyboardFocus(); // so the arrow keys move the selection
    cursor = position;

    // Shift: dragged up or down, this dot's own level, 6 dB at a time; just clicked, it's a sine rather than noise
    // (or, with Sine on, noise rather than a sine), and back
    sineClicking = event.mods.isShiftDown();
    if (sineClicking)
    {
        shiftPosition = position;
        shiftStartSteps = player.getDotSteps (position);
        shiftStartY = event.position.y;
        shiftDragged = false;
        return;
    }

    // Picked: each click adds this dot to the end of the order, as many times as it's clicked; a right-click
    // (or Ctrl-click) takes it out entirely
    pickOrdering = player.getDepthUnit() == CalibrationPlayer::DepthUnit::picked;
    if (pickOrdering)
    {
        auto order = player.getPickOrder();
        if (event.mods.isPopupMenu())
        {
            order.erase (std::remove (order.begin(), order.end(), position), order.end()); // out of it entirely
        }
        else
        {
            order.push_back (position);
        }
        player.setPickOrder (order);
        if (! player.isPlaying() && ! event.mods.isPopupMenu())
            startPlaying();
        updateButtons();
        repaint();
        return;
    }

    // A click turns this position on or off, and dragging on from it does the same to each one it crosses.
    // With none on, they all play.
    auto selection = player.getSelection();
    dragAdds = selection.count (position) == 0;
    if (dragAdds)
        selection.insert (position);
    else
        selection.erase (position);
    player.setSelection (selection);

    if (! player.isPlaying())
    {
        player.setPlaying (true);
        playButton.setToggleState (true, juce::dontSendNotification);
    }
    updateButtons();
}

void CalibrationPanel::mouseDrag (const juce::MouseEvent& event)
{
    if (isBandsMode() && bandsDragging)
    {
        const double by = juce::jlimit (20.0 / (double) bandsDragLow, 20000.0 / (double) bandsDragHigh,
                                        std::pow (1000.0, (double) -event.getDistanceFromDragStartY() / (double) std::max (1, gridArea.getHeight())));
        bandsRangeSlider.setMinAndMaxValues ((double) bandsDragLow * by, (double) bandsDragHigh * by, juce::sendNotificationSync);
        repaint();
    }
    int bandsRow = 0, bandsColumn = 0;
    if (isBandsMode() && bandsPainting && bandsCellAt (event.position, bandsRow, bandsColumn)
        && player.getBandsCell (player.getBandsArea(), bandsRow, bandsColumn) != bandsPaintOn)
    {
        player.setBandsCell (player.getBandsArea(), bandsRow, bandsColumn, bandsPaintOn);
        saveBandsAreas();
        repaint();
    }
    if (isShowingSpots() || isGuidedMode() || isRangeMode() || isPointsMode() || isBandsMode())
        return;

    if (isCheckerMode())
    {
        const auto [row, column] = checkerCellAt (event.position);
        if (checkerPainting && row >= 0 && player.isCheckerSounding (row, column) != checkerPaintOn)
        {
            player.setCheckerCell (row, column, checkerPaintOn != player.isCheckerFlipped());
            saveCheckerCells();
            repaint();
        }
        return;
    }

    if (isLineMode())
    {
        const auto at = toField (event.position);
        if (lineDrag == LineDrag::startLevel || lineDrag == LineDrag::endLevel || lineDrag == LineDrag::bothLevels)
        {
            // Up pushes it toward you, louder: 1 dB every 8 pixels
            const float db = -(float) event.getDistanceFromDragStartY() / 8.0f;
            setLineLevels (lineDrag != LineDrag::endLevel ? grabbedStartDb + db : grabbedStartDb,
                           lineDrag != LineDrag::startLevel ? grabbedEndDb + db : grabbedEndDb);
            return;
        }
        auto line = player.getLine();
        // Shift: level or upright, whichever the line's nearer, as it's seen; moving all of it, only across or only up and down
        const bool snapping = event.mods.isShiftDown();
        auto snapped = [&] (juce::Point<float> other)
        {
            const auto seen = toPanel (at) - toPanel (other);
            return ! snapping ? at : std::abs (seen.x) >= std::abs (seen.y) ? juce::Point<float> (at.x, other.y) : juce::Point<float> (other.x, at.y);
        };
        if (lineDrag == LineDrag::start)
        {
            const auto to = snapped ({ line.x2, line.y2 });
            line.x1 = to.x;
            line.y1 = to.y;
        }
        else if (lineDrag == LineDrag::end && player.getLineShapeCorners() > 0)
        {
            // A shape's corner goes round its centre, which stays: turning it and resizing it, as far as keeps the line on the field
            const auto centre = (grabbedLine.start() + grabbedLine.end()) * 0.5f;
            auto to = snapped (centre);
            to.x = juce::jlimit (std::max (0.0f, 2.0f * centre.x - 1.0f), std::min (1.0f, 2.0f * centre.x), to.x);
            to.y = juce::jlimit (std::max (0.0f, 2.0f * centre.y - 1.0f), std::min (1.0f, 2.0f * centre.y), to.y);
            line = { 2.0f * centre.x - to.x, 2.0f * centre.y - to.y, to.x, to.y };
        }
        else if (lineDrag == LineDrag::end)
        {
            const auto to = snapped ({ line.x1, line.y1 });
            line.x2 = to.x;
            line.y2 = to.y;
        }
        else if (lineDrag == LineDrag::move)
        {
            // All of it, as far as it goes and still stays on the field
            auto offset = snapped (lineGrab) - lineGrab;
            const auto& from = grabbedLine;
            offset.x = juce::jlimit (-std::min (from.x1, from.x2), 1.0f - std::max (from.x1, from.x2), offset.x);
            offset.y = juce::jlimit (-std::min (from.y1, from.y2), 1.0f - std::max (from.y1, from.y2), offset.y);
            line = { from.x1 + offset.x, from.y1 + offset.y, from.x2 + offset.x, from.y2 + offset.y };
        }
        else
        {
            return;
        }
        setLine (line);
        return;
    }

    if (isSymmetryMode() && symmetryLineDrag != 0)
    {
        const auto at = toField (event.position);
        if (symmetryLineDrag == 10)
        {
            // Up turns its top toward you, right its right: a quarter turn for 190 pixels, snapping gently to flat
            auto snapped = [] (float tilt) { return std::abs (tilt) < juce::degreesToRadians (4.0f) ? 0.0f : tilt; };
            CalibrationSettings::setSymmetryCircleTilt (processor.parameters.state, player,
                                                        snapped (circleTiltFromX - (float) event.getDistanceFromDragStartY() / 120.0f),
                                                        snapped (circleTiltFromY + (float) event.getDistanceFromDragStartX() / 120.0f));
            repaint();
            return;
        }
        if (symmetryLineDrag >= 7 && symmetryLineDrag <= 9) // Alt on the line's ends or itself, not the rectangle
        {
            // Up pushes it toward you, louder: 1 dB every 8 pixels
            const float db = -(float) event.getDistanceFromDragStartY() / 8.0f;
            CalibrationSettings::setSymmetryLineLevels (processor.parameters.state, player, symmetryLineDrag != 8 ? grabbedStartDb + db : grabbedStartDb,
                                                        symmetryLineDrag != 7 ? grabbedEndDb + db : grabbedEndDb);
            repaint();
            return;
        }
        if (symmetryLineDrag == 13 || symmetryLineDrag == 14)
        {
            // Up makes that row louder: 1 dB every 8 pixels
            const float db = grabbedRowDb - (float) event.getDistanceFromDragStartY() / 8.0f;
            CalibrationSettings::setSymmetryZigzagLevels (processor.parameters.state, player, symmetryLineDrag == 13 ? db : player.getSymmetryZigzagFirstDb(),
                                                          symmetryLineDrag == 14 ? db : player.getSymmetryZigzagSecondDb());
            repaint();
            return;
        }
        if (symmetryLineDrag == 17)
        {
            // A corner round the line: as far above or below the nearer end as the mouse is
            const auto first = player.symmetryLinePoint (player.getSymmetryLineLow()), second = player.symmetryLinePoint (player.getSymmetryLineHigh());
            const auto end = std::abs (at.x - first.x) <= std::abs (at.x - second.x) ? first : second;
            CalibrationSettings::setLineCorners (processor.parameters.state, player, true, std::abs (at.y - end.y));
            repaint();
            return;
        }
        if (symmetryLineDrag == 15 || symmetryLineDrag == 16)
        {
            // An end of the path the line travels along, to the mouse
            auto path = player.getLineTravelPath();
            const float x = juce::jlimit (0.0f, 1.0f, at.x), y = juce::jlimit (0.0f, 1.0f, at.y);
            if (symmetryLineDrag == 15) { path.x1 = x; path.y1 = y; } else { path.x2 = x; path.y2 = y; }
            CalibrationSettings::setLineTravel (processor.parameters.state, player, player.isLineTravelOn(), path, player.getLineTravelStep());
            repaint();
            return;
        }
        if (symmetryLineDrag == 11 || symmetryLineDrag == 12)
        {
            auto& state = processor.parameters.state;
            const auto rect = player.getSymmetryRect();
            if (symmetryLineDrag == 11)
                CalibrationSettings::setSymmetryRect (state, player, at.x - circleGrab.x, at.y - circleGrab.y, rect.width, rect.height);
            else
            {
                const float x = juce::jlimit (0.0f, 1.0f, at.x), y = juce::jlimit (0.0f, 1.0f, at.y);
                CalibrationSettings::setSymmetryRect (state, player, 0.5f * (rectFixed.x + x), 0.5f * (rectFixed.y + y), std::abs (x - rectFixed.x), std::abs (y - rectFixed.y));
            }
            repaint();
            return;
        }
        if (symmetryLineDrag == 5 || symmetryLineDrag == 6)
        {
            // The circle: its centre to the mouse, or its edge, as far out as the mouse is
            const auto centre = player.getSymmetryCircleCentre();
            if (symmetryLineDrag == 5)
                CalibrationSettings::setSymmetryCircle (processor.parameters.state, player, at.x - circleGrab.x, at.y - circleGrab.y, player.getSymmetryCircleRadius());
            else
            {
                // As far out as the mouse is, undoing how it's squashed by its tilt
                const auto from = at - centre;
                const float x = from.x / std::max (0.2f, std::cos (player.getSymmetryCircleTiltY())), y = from.y / std::max (0.2f, std::cos (player.getSymmetryCircleTiltX()));
                CalibrationSettings::setSymmetryCircle (processor.parameters.state, player, centre.x, centre.y, std::sqrt (x * x + y * y));
            }
            repaint();
            return;
        }
        if (symmetryLineDrag == 4)
        {
            // As far round as the mouse has gone about its middle, snapping gently to upright or level
            const auto from = at - player.symmetryLinePivot();
            if (from.getDistanceFromOrigin() < 0.01f)
                return;
            float tilt = tiltFrom + std::remainder (std::atan2 (from.y, from.x) - tiltFromAngle, juce::MathConstants<float>::twoPi);
            tilt = std::remainder (tilt, juce::MathConstants<float>::pi); // a line's the same turned half way round
            const float quarter = juce::MathConstants<float>::halfPi, snap = juce::degreesToRadians (4.0f);
            if (std::abs (tilt) < snap)
                tilt = 0.0f;
            else if (std::abs (std::abs (tilt) - quarter) < snap)
                tilt = tilt > 0.0f ? quarter : -quarter;
            CalibrationSettings::setSymmetryLineTilt (processor.parameters.state, player, tilt);
            fitSymmetryLine (player.symmetryLinePivot()); // back onto the field if turning it took an end off
            repaint();
            return;
        }
        if (symmetryLineDrag == 3)
        {
            // Anywhere, keeping its length and tilt, as far as both its ends stay on the field
            const float grabbedAlong = 0.5f * (grabbedLineLow + grabbedLineHigh);
            const auto grabbedMiddle = player.isSymmetryLineAcross() ? juce::Point<float> (grabbedAlong, grabbedLineOffset) : juce::Point<float> (grabbedLineOffset, grabbedAlong);
            fitSymmetryLine (grabbedMiddle + (at - symmetryLineGrab));
            repaint();
            return;
        }
        // That end to the mouse, anywhere, and the other where it is: the line lengthened, shortened or turned about it
        const auto other = player.symmetryLinePoint (symmetryLineDrag == 1 ? player.getSymmetryLineHigh() : player.getSymmetryLineLow());
        const juce::Point<float> dragged (juce::jlimit (0.0f, 1.0f, at.x), juce::jlimit (0.0f, 1.0f, at.y));
        auto lowEnd = symmetryLineDrag == 1 ? dragged : other, highEnd = symmetryLineDrag == 1 ? other : dragged;
        const bool across = player.isSymmetryLineAcross();
        auto tiltOf = [across] (juce::Point<float> d) { return across ? std::atan2 (d.y, d.x) : std::atan2 (-d.x, d.y); }; // from its low end to its high
        float tilt = tiltOf (highEnd - lowEnd);
        if (std::abs (tilt) > juce::MathConstants<float>::halfPi)
        {
            // Turned past a quarter: its ends swap, so it's still within a quarter turn, and each keeps its depth
            std::swap (lowEnd, highEnd);
            tilt = tiltOf (highEnd - lowEnd);
            symmetryLineDrag = 3 - symmetryLineDrag;
            CalibrationSettings::setSymmetryLineLevels (processor.parameters.state, player, player.getSymmetryLineHighDb(), player.getSymmetryLineLowDb());
        }
        const float quarter = juce::MathConstants<float>::halfPi, snap = juce::degreesToRadians (4.0f);
        if (std::abs (tilt) < snap)
            tilt = 0.0f; // gently upright (or level)
        else if (std::abs (std::abs (tilt) - quarter) < snap)
            tilt = tilt > 0.0f ? quarter : -quarter;
        const auto middle = (lowEnd + highEnd) * 0.5f;
        const float length = lowEnd.getDistanceFrom (highEnd), along = across ? middle.x : middle.y;
        CalibrationSettings::setSymmetryLineTilt (processor.parameters.state, player, tilt);
        setSymmetryLine (true, along - 0.5f * length, along + 0.5f * length, player.getSymmetryLineStep());
        fitSymmetryLine (middle); // snapping it may have turned an end off the field
        return;
    }

    if (isSymmetryMode() && player.getSymmetryGroups() >= 5)
        return; // just the rectangle: nothing else to drag

    if (isSymmetryMode() && player.getSymmetryGroups() == 4)
    {
        const auto at = toField (event.position);
        const auto box = player.getSymmetryBox();
        if (boxDrag == 1)
            CalibrationSettings::setSymmetryBox (processor.parameters.state, player, 0.5f * (boxFixed.x + juce::jlimit (0.0f, 1.0f, at.x)), 0.5f * (boxFixed.y + juce::jlimit (0.0f, 1.0f, at.y)),
                                                 std::abs (juce::jlimit (0.0f, 1.0f, at.x) - boxFixed.x), std::abs (juce::jlimit (0.0f, 1.0f, at.y) - boxFixed.y));
        else if (boxDrag == 2)
            CalibrationSettings::setSymmetryBox (processor.parameters.state, player, at.x - boxGrab.x, at.y - boxGrab.y, box.width, box.height);
        else if (boxDrag == 3)
            CalibrationSettings::setSymmetryBackBox (processor.parameters.state, player, 0.5f * (boxFixed.x + juce::jlimit (0.0f, 1.0f, at.x)), 0.5f * (boxFixed.y + juce::jlimit (0.0f, 1.0f, at.y)),
                                                     std::abs (juce::jlimit (0.0f, 1.0f, at.x) - boxFixed.x), std::abs (juce::jlimit (0.0f, 1.0f, at.y) - boxFixed.y));
        else if (boxDrag == 4)
        {
            const auto back = player.getSymmetryBackBox();
            CalibrationSettings::setSymmetryBackBox (processor.parameters.state, player, at.x - boxGrab.x, at.y - boxGrab.y, back.width, back.height);
        }
        fitBoxLine();
        repaint();
        return;
    }

    if (isSymmetryMode() && player.getSymmetryGroups() == 3)
    {
        // That dot to the mouse: the ring as far out as it is, turned so it's there
        if (symmetryDragging && radialGrabbed >= 0)
        {
            const auto at = toField (event.position) - radialGrab - juce::Point<float> (0.5f, 0.5f);
            const int count = player.getRadialCount();
            const float angle = std::atan2 (at.y, at.x) + juce::MathConstants<float>::twoPi * (float) radialGrabbed / (float) count;
            CalibrationSettings::setRadial (processor.parameters.state, player, count, std::hypot (at.x, at.y), angle);
            repaint();
        }
        return;
    }

    if (isSymmetryMode() && player.getSymmetryGroups() == 2)
    {
        auto at = toField (event.position);
        if (symmetryPairMirrored)
            at.x = 1.0f - at.x; // onto the left group
        const auto left = player.getSymmetryPairSquare();
        if (symmetryPairDrag == 1)
            CalibrationSettings::setSymmetryPair (processor.parameters.state, player, 0.5f * (symmetryFixed.x + at.x), 0.5f * (symmetryFixed.y + at.y),
                                                  std::abs (at.x - symmetryFixed.x), std::abs (at.y - symmetryFixed.y));
        else if (symmetryPairDrag == 2)
            CalibrationSettings::setSymmetryPair (processor.parameters.state, player, at.x - symmetryGrab.x, at.y - symmetryGrab.y, left.width, left.height);
        repaint();
        return;
    }

    if (isSymmetryMode())
    {
        // That dot to the mouse: the rectangle, centred on the middle, as wide and tall as it needs to be
        if (symmetryDragging)
        {
            const auto corner = toField (event.position) - symmetryGrab;
            const auto square = player.getSymmetrySquare();
            if (symmetryMoving)
                CalibrationSettings::setSymmetryPosition (processor.parameters.state, player, corner.x, corner.y); // its middle, there
            else
                CalibrationSettings::setSymmetry (processor.parameters.state, player, 2.0f * std::abs (corner.x - square.x), 2.0f * std::abs (corner.y - square.y));
            repaint();
        }
        return;
    }

    if (isSquareMode())
    {
        if (squareDrag == SquareDrag::level || squareDrag == SquareDrag::startLevel || squareDrag == SquareDrag::endLevel || squareDrag == SquareDrag::bothLevels)
        {
            // Up pushes it toward you, louder: 1 dB every 8 pixels
            const float db = -(float) event.getDistanceFromDragStartY() / 8.0f;
            setSquareLevels (squareDrag != SquareDrag::endLevel ? grabbedStartDb + db : grabbedStartDb,
                             squareDrag == SquareDrag::endLevel || squareDrag == SquareDrag::bothLevels ? grabbedEndDb + db : grabbedEndDb);
            return;
        }
        auto square = player.getSquare();
        const auto at = toField (event.position);
        if (squareDrag == SquareDrag::pathStart || squareDrag == SquareDrag::pathEnd)
        {
            auto path = player.getKeptSquarePath();
            (squareDrag == SquareDrag::pathStart ? path.x1 : path.x2) = at.x;
            (squareDrag == SquareDrag::pathStart ? path.y1 : path.y2) = at.y;
            CalibrationSettings::setSquarePath (processor.parameters.state, player, path);
            repaint();
            return;
        }
        if (square.line)
        {
            // From how it was when it was grabbed, so nothing it lost to the field's edges along the way stays lost
            square = grabbedSquare;
            if (squareDrag == SquareDrag::move)
            {
                square.x = at.x - squareGrab.x;
                square.y = at.y - squareGrab.y;
            }
            else if (squareDrag == SquareDrag::firstEnd || squareDrag == SquareDrag::lastEnd)
            {
                // That end to the mouse, and the other the same way round its middle, still as near you as it was
                const float sign = squareDrag == SquareDrag::lastEnd ? 1.0f : -1.0f;
                const float toX = sign * (at.x - square.x), toY = sign * (at.y - square.y), toZ = 0.5f * square.length * square.dirZ;
                const float half = std::sqrt (toX * toX + toY * toY + toZ * toZ);
                if (half > 1.0e-4f)
                {
                    square.length = 2.0f * half;
                    square.dirX = toX / half;
                    square.dirY = toY / half;
                    square.dirZ = toZ / half;
                }
            }
            else if (squareDrag == SquareDrag::turn)
            {
                // Half a turn for dragging as far as the field is wide (or high, if it's less)
                const float across = (float) std::max (1, std::min (gridArea.getWidth(), gridArea.getHeight()));
                const auto moved = event.position - turnFrom;
                square = turned (square, juce::MathConstants<float>::pi * moved.x / across, -juce::MathConstants<float>::pi * moved.y / across);
            }
            else
            {
                return;
            }
            setSquare (square);
            return;
        }
        if (squareDrag == SquareDrag::move)
        {
            square.x = at.x - squareGrab.x;
            square.y = at.y - squareGrab.y;
        }
        else if (squareDrag == SquareDrag::resize)
        {
            // About its centre, which stays put: the bottom right dot follows the mouse
            const auto centre = toPanel ({ square.x, square.y });
            const auto corner = event.position - squareGrab;
            square.width = 2.0f * (corner.x - centre.x) / (float) std::max (1, gridArea.getWidth());
            square.height = 2.0f * (corner.y - centre.y) / (float) std::max (1, gridArea.getHeight());
            // No wider or taller than still fits where it is
            square.width = std::min (square.width, 2.0f * std::min (square.x, 1.0f - square.x));
            square.height = std::min (square.height, 2.0f * std::min (square.y, 1.0f - square.y));
        }
        else
        {
            return;
        }
        setSquare (square);
        return;
    }
    const int position = positionAt (event.position);
    if (position < 0)
        return;

    if (sineClicking)
    {
        // A step for every 16 pixels up or down
        const int steps = juce::jlimit (CalibrationPlayer::minDotSteps, CalibrationPlayer::maxDotSteps, shiftStartSteps + juce::roundToInt ((shiftStartY - event.position.y) / 16.0f));
        if (std::abs (event.position.y - shiftStartY) > 6.0f)
            shiftDragged = true;
        if (shiftPosition >= 0 && steps != player.getDotSteps (shiftPosition))
        {
            player.setDotSteps (shiftPosition, steps);
            saveDotSteps();
            repaint();
        }
        return;
    }
    if (pickOrdering)
        return; // an order's clicked in, one dot at a time
    cursor = position;
    auto selection = player.getSelection();
    const bool changed = dragAdds ? selection.insert (position).second : selection.erase (position) > 0;
    if (changed)
    {
        player.setSelection (selection);
        updateButtons();
    }
}

bool CalibrationPanel::keyPressed (const juce::KeyPress& key)
{
    // Delete clears the grid's picked dots (and their order) entirely
    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) && mode() == CalibrationPlayer::Mode::grid)
    {
        player.setPickOrder ({});
        updateButtons();
        return true;
    }
    if (isShowingSpots() || isGuidedMode() || isRangeMode() || isPointsMode())
        return false;

    if (isLineMode())
    {
        // Arrows move the line, as long as it stays on the field; with Shift, a small step
        const float step = key.getModifiers().isShiftDown() ? 0.005f : 0.025f;
        juce::Point<float> offset;
        if (key.getKeyCode() == juce::KeyPress::upKey)         offset.y = step;
        else if (key.getKeyCode() == juce::KeyPress::downKey)  offset.y = -step;
        else if (key.getKeyCode() == juce::KeyPress::leftKey)  offset.x = -step;
        else if (key.getKeyCode() == juce::KeyPress::rightKey) offset.x = step;
        else return false;
        auto line = player.getLine();
        offset.x = juce::jlimit (-std::min (line.x1, line.x2), 1.0f - std::max (line.x1, line.x2), offset.x);
        offset.y = juce::jlimit (-std::min (line.y1, line.y2), 1.0f - std::max (line.y1, line.y2), offset.y);
        setLine ({ line.x1 + offset.x, line.y1 + offset.y, line.x2 + offset.x, line.y2 + offset.y });
        return true;
    }

    if (isSymmetryMode() && player.getSymmetryGroups() >= 5)
        return false; // just the rectangle: nothing else to drag

    if (isSymmetryMode() && player.getSymmetryGroups() == 4)
    {
        // Arrows move the box; with Shift, a small step
        const float step = key.getModifiers().isShiftDown() ? 0.005f : 0.025f;
        const bool back = boxBackKeys && player.isSymmetryBoxBackOn(); // or the back one, if it was the last dragged
        const auto box = back ? player.getSymmetryBackBox() : player.getSymmetryBox();
        float x = box.x, y = box.y;
        if (key.getKeyCode() == juce::KeyPress::rightKey)      x += step;
        else if (key.getKeyCode() == juce::KeyPress::leftKey)  x -= step;
        else if (key.getKeyCode() == juce::KeyPress::upKey)    y += step;
        else if (key.getKeyCode() == juce::KeyPress::downKey)  y -= step;
        else return false;
        if (back)
            CalibrationSettings::setSymmetryBackBox (processor.parameters.state, player, x, y, box.width, box.height);
        else
            CalibrationSettings::setSymmetryBox (processor.parameters.state, player, x, y, box.width, box.height);
        fitBoxLine();
        startPlaying();
        repaint();
        return true;
    }

    if (isSymmetryMode() && player.getSymmetryGroups() == 3)
    {
        // Left and right turn the ring, up and down make it bigger and smaller; with Shift, a small step
        const bool fine = key.getModifiers().isShiftDown();
        float radius = player.getRadialRadius(), angle = player.getRadialAngle();
        const float turn = juce::degreesToRadians (fine ? 1.0f : 5.0f);
        if (key.getKeyCode() == juce::KeyPress::rightKey)      angle -= turn;
        else if (key.getKeyCode() == juce::KeyPress::leftKey)  angle += turn;
        else if (key.getKeyCode() == juce::KeyPress::upKey)    radius += fine ? 0.005f : 0.025f;
        else if (key.getKeyCode() == juce::KeyPress::downKey)  radius -= fine ? 0.005f : 0.025f;
        else return false;
        CalibrationSettings::setRadial (processor.parameters.state, player, player.getRadialCount(), radius, angle);
        startPlaying();
        repaint();
        return true;
    }

    if (isSymmetryMode() && player.getSymmetryGroups() == 2)
    {
        // Arrows move the left group (and so its mirror); with Shift, a small step
        const float step = key.getModifiers().isShiftDown() ? 0.005f : 0.025f;
        const auto left = player.getSymmetryPairSquare();
        float x = left.x, y = left.y;
        if (key.getKeyCode() == juce::KeyPress::rightKey)      x += step;
        else if (key.getKeyCode() == juce::KeyPress::leftKey)  x -= step;
        else if (key.getKeyCode() == juce::KeyPress::upKey)    y += step;
        else if (key.getKeyCode() == juce::KeyPress::downKey)  y -= step;
        else return false;
        CalibrationSettings::setSymmetryPair (processor.parameters.state, player, x, y, left.width, left.height);
        startPlaying();
        repaint();
        return true;
    }

    if (isSymmetryMode())
    {
        // Right and left widen and narrow it, up and down make it taller and shorter; with Shift, a small step
        const float step = key.getModifiers().isShiftDown() ? 0.01f : 0.05f;
        const auto square = player.getSymmetrySquare();
        float width = square.width, height = square.height;
        if (key.getKeyCode() == juce::KeyPress::rightKey)      width += step;
        else if (key.getKeyCode() == juce::KeyPress::leftKey)  width -= step;
        else if (key.getKeyCode() == juce::KeyPress::upKey)    height += step;
        else if (key.getKeyCode() == juce::KeyPress::downKey)  height -= step;
        else return false;
        CalibrationSettings::setSymmetry (processor.parameters.state, player, width, height);
        startPlaying();
        repaint();
        return true;
    }

    if (isSquareMode())
    {
        // Arrows move the square; with Shift, a small step. With Alt, they turn a line
        const float step = key.getModifiers().isShiftDown() ? 0.005f : 0.025f;
        auto square = player.getSquare();
        if (player.isSquareTravelling())
        {
            // Its line instead, as long as the square still fits at both ends
            juce::Point<float> offset;
            if (key.getKeyCode() == juce::KeyPress::upKey)         offset.y = step;
            else if (key.getKeyCode() == juce::KeyPress::downKey)  offset.y = -step;
            else if (key.getKeyCode() == juce::KeyPress::leftKey)  offset.x = -step;
            else if (key.getKeyCode() == juce::KeyPress::rightKey) offset.x = step;
            else return false;
            const auto path = player.getKeptSquarePath();
            const float across = square.width * 0.5f, up = square.height * 0.5f;
            offset.x = juce::jlimit (across - std::min (path.x1, path.x2), 1.0f - across - std::max (path.x1, path.x2), offset.x);
            offset.y = juce::jlimit (up - std::min (path.y1, path.y2), 1.0f - up - std::max (path.y1, path.y2), offset.y);
            CalibrationSettings::setSquarePath (processor.parameters.state, player,
                                                { path.x1 + offset.x, path.y1 + offset.y, path.x2 + offset.x, path.y2 + offset.y });
            repaint();
            return true;
        }
        if (square.line && key.getModifiers().isAltDown())
        {
            const float angle = juce::degreesToRadians (key.getModifiers().isShiftDown() ? 1.0f : 5.0f);
            float right = 0.0f, up = 0.0f;
            if (key.getKeyCode() == juce::KeyPress::upKey)         up = angle;
            else if (key.getKeyCode() == juce::KeyPress::downKey)  up = -angle;
            else if (key.getKeyCode() == juce::KeyPress::leftKey)  right = -angle;
            else if (key.getKeyCode() == juce::KeyPress::rightKey) right = angle;
            else return false;
            setSquare (turned (square, right, up));
            return true;
        }
        if (key.getKeyCode() == juce::KeyPress::upKey)         square.y += step;
        else if (key.getKeyCode() == juce::KeyPress::downKey)  square.y -= step;
        else if (key.getKeyCode() == juce::KeyPress::leftKey)  square.x -= step;
        else if (key.getKeyCode() == juce::KeyPress::rightKey) square.x += step;
        else return false;
        setSquare (square);
        return true;
    }
    int rowStep = 0, columnStep = 0;
    if (key.getKeyCode() == juce::KeyPress::upKey)         rowStep = -1;
    else if (key.getKeyCode() == juce::KeyPress::downKey)  rowStep = 1;
    else if (key.getKeyCode() == juce::KeyPress::leftKey)  columnStep = -1;
    else if (key.getKeyCode() == juce::KeyPress::rightKey) columnStep = 1;
    else return false;

    auto selection = player.getSelection();
    // On the layer you're looking at
    const int offset = layerOffset(), onLayer = rows() * columns();
    auto isHere = [offset, onLayer] (int position) { return position >= offset && position < offset + onLayer; };
    if (! isHere (cursor))
    {
        cursor = offset;
        for (int position : selection)
            if (isHere (position)) { cursor = position; break; }
    }

    auto moved = [this, rowStep, columnStep, offset] (int position) -> int
    {
        const int row = (position - offset) / columns() + rowStep, column = (position - offset) % columns() + columnStep;
        return (row < 0 || row >= rows() || column < 0 || column >= columns()) ? -1 : offset + row * columns() + column;
    };

    if (selection.empty())
    {
        // Nothing selected yet: start where the cursor is
        selection = { cursor };
    }
    else if (key.getModifiers().isShiftDown())
    {
        // Shift+arrow grows the selection one position that way
        if (const int next = moved (cursor); next >= 0)
        {
            selection.insert (next);
            cursor = next;
        }
    }
    else
    {
        // Arrows move the whole selection, as long as all of it stays on the grid
        std::set<int> shifted;
        for (int position : selection)
        {
            if (! isHere (position))
            {
                shifted.insert (position); // the other layer's stay as they are
                continue;
            }
            const int next = moved (position);
            if (next < 0)
                return true;
            shifted.insert (next);
        }
        selection = shifted;
        cursor = moved (cursor) >= 0 ? moved (cursor) : cursor;
    }

    player.setSelection (selection);
    if (! player.isPlaying())
    {
        player.setPlaying (true);
        playButton.setToggleState (true, juce::dontSendNotification);
    }
    updateButtons();
    return true;
}

void CalibrationPanel::toggleSineSwapped (int position)
{
    auto swapped = player.getSineSwapped();
    if (swapped.erase (position) == 0)
        swapped.insert (position);
    player.setSineSwapped (swapped);
    juce::StringArray tokens;
    for (int each : swapped)
        tokens.add (juce::String (each));
    processor.parameters.state.setProperty (idSineSwapped, tokens.joinIntoString (","), nullptr);
}

void CalibrationPanel::saveDotSteps()
{
    juce::StringArray tokens;
    for (int position = 0; position < CalibrationPlayer::maxGridPositions; ++position)
        if (const int steps = player.getDotSteps (position); steps != 0)
            tokens.add (juce::String (position) + ":" + juce::String (steps));
    processor.parameters.state.setProperty (idDotSteps, tokens.joinIntoString (","), nullptr);
}

juce::Colour CalibrationPanel::dotStepColour (int steps)
{
    // A colour to each level: louder is orange then red; quieter goes green, teal, blue, violet, pink, on down
    static const float louder[] { 0.08f, 0.0f };
    static const float quieter[] { 0.17f, 0.33f, 0.47f, 0.58f, 0.68f, 0.77f, 0.86f, 0.94f };
    const float hue = steps > 0 ? louder[juce::jmin (steps, 2) - 1] : quieter[juce::jmin (-steps, 8) - 1];
    return juce::Colour::fromHSV (hue, 0.7f, 0.92f, 1.0f);
}

void CalibrationPanel::mouseUp (const juce::MouseEvent&)
{
    if (sineClicking && ! shiftDragged && shiftPosition >= 0)
        toggleSineSwapped (shiftPosition); // a Shift-click that wasn't a drag
    sineClicking = false;
    checkerPainting = false;
    shiftPosition = -1;
    symmetryDragging = false;
    symmetryPairDrag = 0;
    boxDrag = 0;
    radialGrabbed = -1;
    symmetryLineDrag = 0;
    squareDrag = SquareDrag::none;
    lineDrag = LineDrag::none;
    repaint();
}

void CalibrationPanel::mouseDoubleClick (const juce::MouseEvent& event)
{
    // Symmetry's line, straightened
    if (isSymmetryMode() && player.isSymmetryLineCircle() && symmetryLineEndAt (event.position) != 0)
    {
        CalibrationSettings::setSymmetryCircleTilt (processor.parameters.state, player, 0.0f, 0.0f); // laid flat again
        repaint();
        return;
    }
    if (isSymmetryMode() && ! player.isSymmetryLineCircle() && symmetryLineEndAt (event.position) != 0)
    {
        CalibrationSettings::setSymmetryLineTilt (processor.parameters.state, player, 0.0f);
        repaint();
        return;
    }

    // Drag mode's line, laid back flat across the field, as long as it was
    if (! isSquareMode() || isSymmetryMode() || ! player.getSquare().line || squareHitAt (event.position) == SquareDrag::none)
        return;
    auto square = player.getSquare();
    const float flat = std::sqrt (square.dirX * square.dirX + square.dirY * square.dirY);
    if (flat > 0.05f)
        square.dirX /= flat, square.dirY /= flat;
    else
        square.dirX = 1.0f, square.dirY = 0.0f;
    square.dirZ = 0.0f;
    setSquare (square);
}

void CalibrationPanel::mouseMove (const juce::MouseEvent& event)
{
    if (isGuidedMode() || isPointsMode())
        return;
    if (isLineMode())
    {
        const auto hit = lineHitAt (event.position);
        setMouseCursor (hit != LineDrag::none && event.mods.isAltDown() ? juce::MouseCursor::UpDownResizeCursor
                        : hit == LineDrag::move ? juce::MouseCursor::DraggingHandCursor
                        : hit != LineDrag::none ? juce::MouseCursor::PointingHandCursor
                        : gridArea.toFloat().contains (event.position) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
        repaint (gridArea.expanded (12));
        return;
    }
    if (isSymmetryMode() && symmetryLineEndAt (event.position) != 0)
    {
        if (event.mods.isAltDown() && ! player.isSymmetryLineCircle())
        {
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor); // forward or back
            return;
        }
        if (player.isSymmetryLineCircle())
        {
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            repaint (gridArea.expanded (12));
            return;
        }
        if (symmetryLineEndAt (event.position) == 3)
        {
            setMouseCursor (juce::MouseCursor::DraggingHandCursor); // the line moves any way
            repaint (gridArea.expanded (12));
            return;
        }
        setMouseCursor (player.isSymmetryLineAcross() ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor); // an end moves along it
        repaint (gridArea.expanded (12));
        return;
    }
    if (isSymmetryMode())
    {
        const int hover = symmetryDotAt (event.position, 14.0f);
        setMouseCursor (hover >= 0 ? juce::MouseCursor::DraggingHandCursor
                        : gridArea.toFloat().contains (event.position) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (hover != symmetryHover)
        {
            symmetryHover = hover;
            repaint (gridArea.expanded (12));
        }
        return;
    }
    if (isSquareMode())
    {
        const auto hit = squareHitAt (event.position);
        setMouseCursor (event.mods.isShiftDown() && gridArea.toFloat().expanded (6.0f).contains (event.position) ? juce::MouseCursor::UpDownResizeCursor
                        : hit == SquareDrag::pathNew ? juce::MouseCursor::CrosshairCursor
                        : hit == SquareDrag::pathStart || hit == SquareDrag::pathEnd ? juce::MouseCursor::PointingHandCursor
                        : hit == SquareDrag::resize ? juce::MouseCursor::BottomRightCornerResizeCursor
                        : hit == SquareDrag::move ? juce::MouseCursor::DraggingHandCursor
                        : hit == SquareDrag::firstEnd || hit == SquareDrag::lastEnd ? juce::MouseCursor::PointingHandCursor
                        : hit == SquareDrag::turn ? juce::MouseCursor::UpDownLeftRightResizeCursor
                        : gridArea.toFloat().contains (event.position) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint (gridArea.expanded (8));
        return;
    }

    const int position = positionAt (event.position);
    if (position != hoverPosition)
    {
        hoverPosition = position;
        setMouseCursor (position >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint (gridArea.expanded (8));
    }
}

void CalibrationPanel::mouseExit (const juce::MouseEvent&)
{
    hoverPosition = -1;
    repaint (gridArea.expanded (8));
}

//==============================================================================
void CalibrationPanel::paintOverChildren (juce::Graphics& g)
{
    // The grid, turned: where each of its dots plays, the one that's playing lit
    if (mode() != CalibrationPlayer::Mode::grid || isShowingSpots() || ! player.isGridRotated())
        return;
    for (int onLayer = 0; onLayer < rows() * columns(); ++onLayer)
    {
        const bool isCurrent = isSounding (layerOffset() + onLayer);
        const float size = isCurrent ? 12.0f : 7.0f;
        const auto mark = juce::Rectangle<float> (size, size).withCentre (toPanel (player.gridDotPlace (onLayer)));
        g.setColour (isCurrent ? Theme::accentBright : Theme::accent.withAlpha (0.75f));
        g.fillEllipse (mark);
        g.setColour (Theme::background.withAlpha (0.8f));
        g.drawEllipse (mark, 1.0f);
    }
}

void CalibrationPanel::paint (juce::Graphics& g)
{
    g.fillAll (Theme::sidebar);
    g.setColour (Theme::border);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());

    g.setColour (Theme::textFaint);
    g.setFont (Theme::font (11.0f, true));
    g.drawText ("CALIBRATION", getLocalBounds().reduced (16, 0).removeFromTop (36), juce::Justification::centredLeft);

    if (isShowingSpots())
    {
        // Which spot is playing, as a row of coloured dots
        const int count = CalibrationSettings::getSpotCount (processor.parameters.state);
        for (int i = 0; i < count; ++i)
        {
            auto chip = spotDots.withWidth (spotDots.getHeight()).translated (i * (spotDots.getHeight() + 10), 0).toFloat();
            const auto colour = CalibrationSettings::spotColour (i);
            const bool isPlaying = isSounding (i);
            if (isPlaying)
            {
                g.setColour (colour.withAlpha (0.3f));
                g.fillEllipse (chip.expanded (4.0f));
            }
            g.setColour (isPlaying ? colour : colour.withAlpha (0.45f));
            g.fillEllipse (chip);
            g.setColour (Theme::graph);
            g.setFont (Theme::font (12.0f, true));
            g.drawText (CalibrationSettings::spotName (i), chip, juce::Justification::centred);
        }

        g.setColour (Theme::textDim);
        g.setFont (Theme::font (12.0f));
        g.drawText ("Pan", spotsPan.getBounds().translated (-40, 0).withWidth (36), juce::Justification::centredRight);
        g.drawText (CalibrationSettings::describePanRange (CalibrationSettings::getPanRange (processor.parameters.state)),
                    spotsPan.getBounds().translated (spotsPan.getWidth() + 8, 0).withWidth (120), juce::Justification::centredLeft);

        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (11.5f));
        auto hint = spotsArea;
        g.drawText ("On the graph, drag the lowest or highest spot to resize them around the middle, and the middle to move them.",
                    hint.removeFromBottom (18), juce::Justification::centredLeft, true);
        return;
    }

    if (isGuidedMode() || isPointsMode())
        return; // its view draws itself

    if (isRangeMode())
    {
        paintRangeMode (g);
        return;
    }

    if (isSquareMode())
    {
        paintSquareMode (g);
        return;
    }

    if (isLineMode())
    {
        paintLineMode (g);
        return;
    }

    if (isBandsMode())
    {
        paintBandsMode (g);
        return;
    }
    if (isCheckerMode())
    {
        paintCheckerMode (g);
        return;
    }

    // Which way is which, and what the axis sliders are
    g.setFont (Theme::font (10.5f));
    g.drawText ("Left", gridArea.getX(), gridArea.getBottom() + 4, 60, 14, juce::Justification::centredLeft);
    g.drawText ("Right", gridArea.getRight() - 60, gridArea.getBottom() + 4, 60, 14, juce::Justification::centredRight);
    g.drawText (juce::String (rows()) + (rows() == 1 ? " row" : " rows"), rowsCaption, juce::Justification::centred);
    g.drawText (juce::String (columns()) + (columns() == 1 ? " column" : " columns"), columnsCaption, juce::Justification::centredRight);
    // Each row's low cut
    for (int row = 0; row < rows(); ++row)
    {
        // Each row's low cut: with Auto, where its segment starts
        const double cutoff = isShowingGridCells() ? CalibrationPlayer::Square::cutoffAt (player.gridCellCentre (row * columns()).y, player.getHeights())
                            : player.getTopEdge() == CalibrationPlayer::TopEdge::segments
                                  ? std::max (20.0, CalibrationPlayer::rowSegment (row, rows(), player.getHeights()).low)
                                  : CalibrationPlayer::cutoffForRow (row, rows(), player.getHeights());
        const auto text = cutoff >= 10000.0 ? juce::String (juce::roundToInt (cutoff / 1000.0)) + "k"
                        : cutoff >= 1000.0 ? juce::String (cutoff / 1000.0, 1) + "k"
                                           : juce::String (juce::roundToInt (cutoff));
        g.drawText (text, gridArea.getX() - 46, (int) centreOf (row * columns()).y - 7, 38, 14, juce::Justification::centredRight);
    }

    g.setColour (Theme::panel);
    g.fillRoundedRectangle (gridArea.toFloat().expanded (6.0f), Theme::cornerRadius);

    if (isShowingGridCells())
    {
        // The padding: the band round the edge that the dots stay out of, half a 2 x 2 wide, so the corners reach the edge
        const float half = 0.5f * player.getGridCellSize();
        const auto inner = juce::Rectangle<float> (toPanel ({ half, 1.0f - half }), toPanel ({ 1.0f - half, half }));
        juce::Path padding;
        padding.setUsingNonZeroWinding (false);
        padding.addRectangle (gridArea.toFloat());
        padding.addRectangle (inner);
        g.setColour (Theme::accent.withAlpha (0.07f));
        g.fillPath (padding);
        juce::Path edge;
        edge.addRectangle (inner);
        juce::Path dashed;
        const float dashes[] { 4.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, edge, dashes, 2);
        g.setColour (Theme::accent.withAlpha (0.4f));
        g.fillPath (dashed);
    }

    const int count = rows() * columns(), first = layerOffset(), other = player.isGridBackOn() ? (viewedLayer == 0 ? count : -count) : 0;
    if (player.isGridBackOn())
    {
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (10.5f));
        g.drawText (viewedLayer == 0 ? "Front layer" : "Back layer, " + juce::String (player.getGridBackDb(), 1) + " dB",
                    gridArea.reduced (8, 2).removeFromTop (14), juce::Justification::topRight, false);
    }
    const float radius = juce::jlimit (4.0f, 9.0f, std::min ((float) gridArea.getWidth() / (float) columns(), (float) gridArea.getHeight() / (float) rows()) * 0.22f);

    for (int position = first; position < first + count; ++position)
    {
        const auto centre = centreOf (position);
        auto dot = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);
        const bool isCurrent = isSounding (position);

        if (isCurrent)
        {
            g.setColour (Theme::accent.withAlpha (0.3f));
            g.fillEllipse (dot.expanded (radius * 0.9f));
        }

        // Its own level, if it has one: a colour for each, brighter as it sounds, and how many dB over it
        const int steps = player.getDotSteps (position);
        g.setColour (steps != 0 ? dotStepColour (steps).withMultipliedBrightness (isCurrent ? 1.0f : position == hoverPosition ? 0.85f : 0.7f)
                     : isCurrent ? Theme::accentBright : position == hoverPosition ? Theme::textDim : Theme::raisedHover);
        g.fillEllipse (dot);
        if (steps != 0)
        {
            g.setColour (dotStepColour (steps));
            g.setFont (Theme::font (9.5f));
            g.drawText ((steps > 0 ? "+" : "") + juce::String (steps * 6), juce::Rectangle<float> (40.0f, 11.0f).withCentre ({ centre.x, centre.y - radius - 8.0f }), juce::Justification::centred, false);
        }

        // The other layer's, playing here, as a faint ring
        if (other != 0 && ! isCurrent && isSounding (position + other))
        {
            g.setColour (Theme::accent.withAlpha (0.55f));
            g.drawEllipse (dot.expanded (1.5f), 1.2f);
        }

        if (player.isSelected (position))
        {
            g.setColour (Theme::text);
            g.drawEllipse (dot.expanded (3.0f), 1.5f);
        }

        // One that's the other way about: a wave across it if it's a sine among noise, a bar if it's noise among sines
        if (player.isSineSwapped (position))
        {
            g.setColour (Theme::sidebar);
            if (player.isSine())
            {
                g.fillRect (juce::Rectangle<float> (radius * 1.2f, 2.0f).withCentre (centre));
            }
            else
            {
                juce::Path wave;
                for (int i = 0; i <= 12; ++i)
                {
                    const float along = (float) i / 12.0f;
                    const juce::Point<float> at { centre.x + radius * 1.3f * (along - 0.5f), centre.y - radius * 0.45f * std::sin (juce::MathConstants<float>::twoPi * along) };
                    if (i == 0) wave.startNewSubPath (at); else wave.lineTo (at);
                }
                g.strokePath (wave, juce::PathStrokeType (1.5f));
            }
        }

        // Picked: where it comes in the order, each time it does
        if (player.getDepthUnit() == CalibrationPlayer::DepthUnit::picked)
        {
            const auto order = player.getPickOrder();
            juce::StringArray places;
            for (size_t i = 0; i < order.size(); ++i)
                if (order[i] == position)
                    places.add (juce::String ((int) i + 1));
            if (! places.isEmpty())
            {
                g.setColour (Theme::text);
                g.setFont (Theme::font (10.0f));
                g.drawText (places.joinIntoString (" "), juce::Rectangle<float> (90.0f, 12.0f).withCentre ({ centre.x, centre.y + radius + 11.0f }),
                            juce::Justification::centred, false);
            }
        }
    }

    // The 2 x 2 of whatever's playing: its outline and four corners, the one sounding now lit (all of them, held)
    if (isShowingGridCells() && player.isPlaying())
    {
        for (int position = first; position < first + count; ++position)
        {
            if (! isSounding (position))
                continue;
            const auto outline = juce::Rectangle<float> (toPanel (player.gridCellDot (position, 0)), toPanel (player.gridCellDot (position, 3)));
            g.setColour (Theme::accent.withAlpha (0.1f));
            g.fillRoundedRectangle (outline, 3.0f);
            g.setColour (Theme::accent.withAlpha (0.7f));
            g.drawRoundedRectangle (outline, 3.0f, 1.0f);
            for (int corner = 0; corner < 4; ++corner)
            {
                const bool isLit = player.isHolding() || player.getCurrentGridDot() == corner;
                const float cornerRadius = isLit ? 5.0f : 3.5f;
                const auto mark = juce::Rectangle<float> (cornerRadius * 2.0f, cornerRadius * 2.0f).withCentre (toPanel (player.gridCellDot (position, corner)));
                if (isLit)
                {
                    g.setColour (Theme::accent.withAlpha (0.3f));
                    g.fillEllipse (mark.expanded (4.0f));
                }
                g.setColour (isLit ? Theme::accentBright : Theme::textDim);
                g.fillEllipse (mark);
            }
        }
    }
}

void CalibrationPanel::resized()
{
    auto area = getLocalBounds().reduced (16, 0);
    auto header = area.removeFromTop (36);
    closeButton.setBounds (header.removeFromRight (60).withSizeKeepingCentre (60, 26));
    header.removeFromRight (8);
    playButton.setBounds (header.removeFromRight (62).withSizeKeepingCentre (62, 26));
    header.removeFromRight (6);
    constantButton.setBounds (header.removeFromRight (50).withSizeKeepingCentre (50, 26));
    header.removeFromRight (6);
    if (allButton.isVisible())
        allButton.setBounds (header.removeFromRight (78).withSizeKeepingCentre (78, 26));

    header.removeFromLeft (96); // the title
    {
        // The modes, a little narrower when it's tight, so the spacing and Pan still fit after them
        const std::pair<juce::TextButton*, int> modes[] { { &spotsModeButton, 70 }, { &gridModeButton, 46 }, { &squareModeButton, 48 }, { &symmetryModeButton, 72 },
                                                          { &lineModeButton, 44 }, { &checkerModeButton, 62 }, { &bandsModeButton, 50 }, { &rangeModeButton, 54 }, { &guidedModeButton, 58 }, { &pointsModeButton, 62 }, { &triangleModeButton, 62 }, { &angleModeButton, 48 }, { &finderModeButton, 52 } };
        int wanted = 0;
        for (auto [button, width] : modes)
            wanted += width + 3;
        const int afterModes = 8 + 3 * 32 + 36 + 46;
        const float squeeze = juce::jlimit (0.78f, 1.0f, (float) (header.getWidth() - afterModes) / (float) wanted);
        for (auto [button, width] : modes)
        {
            const int squeezed = juce::roundToInt ((float) width * squeeze);
            button->setBounds (header.removeFromLeft (squeezed).withSizeKeepingCentre (squeezed, 26));
            header.removeFromLeft (squeeze < 1.0f ? 2 : 3);
        }
    }

    // How the heights are spaced, if there's room for it: its label goes first when there isn't much
    header.removeFromLeft (8);
    const int spacingWidth = 3 * 32, labelWidth = 48, pinWidth = 36, panWidth = 46;
    const bool fitsButtons = header.getWidth() >= spacingWidth + pinWidth + panWidth,
               fitsLabel = header.getWidth() >= spacingWidth + pinWidth + panWidth + labelWidth;
    spacingLabel.setBounds (fitsLabel ? header.removeFromLeft (labelWidth).withSizeKeepingCentre (labelWidth, 26) : juce::Rectangle<int>());
    auto spacingRow = fitsButtons ? header.removeFromLeft (spacingWidth).withSizeKeepingCentre (spacingWidth, 24) : juce::Rectangle<int>();
    for (auto& button : spacingButtons)
        button.setBounds (fitsButtons ? spacingRow.removeFromLeft (32) : juce::Rectangle<int>());
    pinButton.setBounds (fitsButtons ? header.removeFromLeft (pinWidth).withTrimmedLeft (4).withSizeKeepingCentre (pinWidth - 4, 24) : juce::Rectangle<int>());
    panButton.setBounds (fitsButtons ? header.removeFromLeft (panWidth).withTrimmedLeft (10).withSizeKeepingCentre (panWidth - 10, 24) : juce::Rectangle<int>());

    area.removeFromBottom (10);
    auto controls = area.removeFromRight (std::min (300, area.getWidth() / 3));
    controls.removeFromLeft (20);
    const std::vector<std::pair<juce::Slider*, juce::Label*>> rows { { &volumeSlider, &volumeLabel }, { &sineDbSlider, &sineDbLabel }, { &comparePanSlider, &comparePanLabel }, { &sidePanSlider, &sidePanLabel }, { &sideGapSlider, &sideGapLabel }, { &glideSlider, &glideLabel }, { &lineSweepSlider, &lineSweepLabel }, { &linePhaseSlider, &linePhaseLabel }, { &glideNoiseWidthSlider, &glideNoiseWidthLabel }, { &bandsCountSlider, &bandsCountLabel }, { &bandsRangeSlider, &bandsRangeLabel }, { &bandsContextSlider, &bandsContextLabel }, { &bandsPanSlider, &bandsPanLabel }, { &bandsGainSlider, &bandsGainLabel }, { &bandsColumnsSlider, &bandsColumnsLabel }, { &bandsAreaSlider, &bandsAreaLabel }, { &checkerRowsSlider, &checkerRowsLabel }, { &checkerColumnsSlider, &checkerColumnsLabel }, { &checkerPansSlider, &checkerPansLabel }, { &checkerDelaySlider, &checkerDelayLabel }, { &checkerContextSlider, &checkerContextLabel }, { &checkerFlipSlider, &checkerFlipLabel }, { &glideGapSlider, &glideGapLabel }, { &speedSlider, &speedLabel }, { &attackSlider, &attackLabel },
                                                                    { &releaseSlider, &releaseLabel }, { &bandsReleaseSlider, &bandsReleaseLabel }, { &sineReleaseSlider, &sineReleaseLabel }, { &depthSlider, &depthLabel }, { &repeatsSlider, &repeatsLabel },
                                                                    { &floorSlider, &floorLabel }, { &slopeSlider, &slopeLabel }, { &topLineSlider, &topLineLabel },
                                                                    { &lowPassSlider, &lowPassLabel }, { &bandPassSlider, &bandPassLabel } };
    // Only the rows this mode shows take room, so a mode with few of them has them full size
    int shownRows = (depthUnitLabel.isVisible() ? 1 : 0) + (sineButton.isVisible() ? 1 : 0) + (checkerColumnButton.isVisible() ? 1 : 0);
    for (auto [slider, label] : rows)
        if (slider->isVisible())
            shownRows += slider == &lowPassSlider && topEdgeButtons[0].isVisible() ? 2 : 1;
    const int rowHeight = std::min (30, controls.getHeight() / std::max (1, shownRows));
    for (auto [slider, label] : rows)
    {
        if (slider == &floorSlider && depthUnitLabel.isVisible())
        {
            // Dot | Row | Col | Cycle, between the repeats and the floor
            auto row = controls.removeFromTop (rowHeight);
            depthUnitLabel.setBounds (row.removeFromLeft (64));
            row = row.withSizeKeepingCentre (row.getWidth(), std::min (24, rowHeight - 2)).withTrimmedRight (2);
            const int each = row.getWidth() / (int) depthUnitButtons.size();
            for (auto& button : depthUnitButtons)
                button.setBounds (row.removeFromLeft (each));
        }

        if (! slider->isVisible())
            continue; // Sine has no slope, top line or width; Line mode only its own

        if (slider == &lowPassSlider && topEdgeButtons[0].isVisible())
        {
            // Fixed | Oct | Mel, over the slider it sets the meaning of
            auto row = controls.removeFromTop (rowHeight);
            topEdgeLabel.setBounds (row.removeFromLeft (64));
            row = row.withSizeKeepingCentre (row.getWidth(), std::min (24, rowHeight - 2)).withTrimmedRight (2);
            const int each = row.getWidth() / (int) topEdgeButtons.size();
            for (auto& button : topEdgeButtons)
                button.setBounds (row.removeFromLeft (each));
        }

        auto row = controls.removeFromTop (rowHeight);
        label->setBounds (row.removeFromLeft (64));
        if (slider == &bandPassSlider)
            bandPassText.setBounds (row.removeFromRight (76));
        if (slider == &sideGapSlider)
            noiseFiveButton.setBounds (row.removeFromRight (36).withTrimmedLeft (4).withSizeKeepingCentre (32, std::min (24, rowHeight - 2)));
        if (slider == &linePhaseSlider)
            linePauseButton.setBounds (row.removeFromRight (54).withTrimmedLeft (4).withSizeKeepingCentre (50, std::min (24, rowHeight - 2)));
        if (slider == &bandsAreaSlider)
            bandsClearButton.setBounds (row.removeFromRight (54).withTrimmedLeft (4).withSizeKeepingCentre (50, std::min (24, rowHeight - 2)));
        if (slider == &checkerContextSlider)
            checkerNullButton.setBounds (row.removeFromRight (44).withTrimmedLeft (4).withSizeKeepingCentre (40, std::min (24, rowHeight - 2)));
        if (slider == &checkerFlipSlider)
            checkerAlternateButton.setBounds (row.removeFromRight (40).withTrimmedLeft (4).withSizeKeepingCentre (36, std::min (24, rowHeight - 2)));
        if (slider == &checkerDelaySlider)
            checkerSidesButton.setBounds (row.removeFromRight (40).withTrimmedLeft (4).withSizeKeepingCentre (36, std::min (24, rowHeight - 2)));
        if (slider == &glideSlider)
            glideButton.setBounds (row.removeFromRight (36).withTrimmedLeft (4).withSizeKeepingCentre (32, std::min (24, rowHeight - 2)));
        if (slider == &volumeSlider)
            slopeModeButton.setBounds (row.removeFromRight (40).withTrimmedLeft (4).withSizeKeepingCentre (36, std::min (24, rowHeight - 2)));
        if (slider == &sineDbSlider)
            sineLoudnessButton.setBounds (row.removeFromRight (36).withTrimmedLeft (4).withSizeKeepingCentre (32, std::min (24, rowHeight - 2)));
        if (slider == &comparePanSlider)
            sineReferenceButton.setBounds (row.removeFromRight (36).withTrimmedLeft (4).withSizeKeepingCentre (32, std::min (24, rowHeight - 2)));
        if (slider == &sidePanSlider)
            noiseSidesButton.setBounds (row.removeFromRight (36).withTrimmedLeft (4).withSizeKeepingCentre (32, std::min (24, rowHeight - 2)));
        if (slider == &speedSlider && gridInverseButton.isVisible())
            gridInverseButton.setBounds (row.removeFromRight (40).withTrimmedLeft (4).withSizeKeepingCentre (36, std::min (24, rowHeight - 2)));
        if (slider == &depthSlider)
            depthReverseButton.setBounds (row.removeFromRight (40).withTrimmedLeft (4).withSizeKeepingCentre (36, std::min (24, rowHeight - 2)));
        slider->setBounds (row.withSizeKeepingCentre (row.getWidth(), std::min (28, rowHeight)));
        if (slider == &volumeSlider && sineButton.isVisible())
        {
            // Sine | Noise | Once | x8, a row of their own under the volume
            auto sineRow = controls.removeFromTop (rowHeight);
            sineRow.removeFromLeft (64);
            sineRow = sineRow.withSizeKeepingCentre (sineRow.getWidth(), std::min (24, rowHeight - 2)).withTrimmedRight (2);
            const int each = sineRow.getWidth() / 6;
            for (auto* button : { &sineButton, &noiseFirstButton, &noiseOnceButton, &sineRepeatButton, &sineChordButton, &sineHeldButton })
                button->setBounds (sineRow.removeFromLeft (each).reduced (1, 0));
        }
    }

    if (checkerColumnButton.isVisible())
    {
        // Checker's Col and Row, a row of their own at the bottom
        auto row = controls.removeFromTop (rowHeight);
        checkerTogetherLabel.setBounds (row.removeFromLeft (64));
        row = row.withSizeKeepingCentre (row.getWidth(), std::min (24, rowHeight - 2)).withTrimmedRight (2);
        checkerColumnButton.setBounds (row.removeFromLeft (row.getWidth() / 2).reduced (1, 0));
        checkerRowButton.setBounds (row.reduced (1, 0));
    }

    // Spots mode: how many, the pan range, and which one's playing
    spotsArea = area;
    guidedView.setBounds (area.withTrimmedRight (10).withTrimmedBottom (2));
    pointsView.setBounds (guidedView.getBounds());
    triangleView.setBounds (guidedView.getBounds());
    angleView.setBounds (guidedView.getBounds());
    finderView.setBounds (guidedView.getBounds());
    {
        auto spots = area.withTrimmedRight (10);
        auto countRow = spots.removeFromTop (30);
        for (auto& button : spotCountButtons)
        {
            button.setBounds (countRow.removeFromLeft (72).withSizeKeepingCentre (72, 26));
            countRow.removeFromLeft (4);
        }
        spots.removeFromTop (12);

        // Range mode has its range and its middle where the spot counts are
        auto ranged = area.withTrimmedRight (10);
        auto slidersWidth = [] (juce::Rectangle<int> row) { return std::min (row.getWidth() - 130, 320); };
        for (auto [slider, label] : { std::pair { &rangeSlider, &rangeLabel }, std::pair { &middleSlider, &middleLabel } })
        {
            auto row = ranged.removeFromTop (30);
            label->setBounds (row.removeFromLeft (60));
            slider->setBounds (row.withWidth (slidersWidth (row) + (slider == &middleSlider ? 60 : 0)).withSizeKeepingCentre (slidersWidth (row) + (slider == &middleSlider ? 60 : 0), 28));
        }
        if (isRangeMode())
            spots = ranged;

        auto panRow = spots.removeFromTop (30).withTrimmedLeft (isRangeMode() ? 60 : 40);
        spotsPan.setBounds (panRow.withWidth (slidersWidth (panRow)).withSizeKeepingCentre (slidersWidth (panRow), 28));
        auto stepsRow = spots.removeFromTop (30);
        panStepsLabel.setBounds (stepsRow.removeFromLeft (60));
        panStepsSlider.setBounds (stepsRow.withWidth (slidersWidth (stepsRow) + 60).withSizeKeepingCentre (slidersWidth (stepsRow) + 60, 28));
        spots.removeFromTop (10);
        spotDots = spots.removeFromTop (22).withTrimmedLeft (2);
        rangeBars = ranged.withTrimmedTop (74).withTrimmedBottom (6).withWidth (260); // under the pan rows
    }

    // Rows slider up the left, then the rows' cutoffs, then the grid, with columns along the bottom
    auto rowsStrip = area.removeFromLeft (56);
    auto columnsStrip = area.removeFromBottom (28);
    area.removeFromBottom (20); // Left / Right
    area.removeFromLeft (46);   // the cutoff labels
    gridArea = area.reduced (6);

    {
        // On the grid, 3D (and Front and Back, with it on) above the rows slider
        const int top = gridArea.getY() - 4;
        gridBackButton.setBounds (rowsStrip.getX(), top, rowsStrip.getWidth() - 2, 26);
        for (size_t i = 0; i < gridLayerButtons.size(); ++i)
            gridLayerButtons[i].setBounds (rowsStrip.getX(), top + 30 * ((int) i + 1), rowsStrip.getWidth() - 2, 26);
        const int sliderTop = top + (player.isGridBackOn() ? 92 : 32);
        rowsSlider.setBounds (juce::Rectangle<int> (rowsStrip.getCentreX() - 14, sliderTop, 28, gridArea.getBottom() + 6 - sliderTop));
        if (gridArea.getHeight() > 0 && gridArea.getWidth() > 0)
            if (const float aspect = (float) gridArea.getWidth() / (float) gridArea.getHeight(); std::abs (aspect - player.getGridAspect()) > 0.01f)
                CalibrationSettings::setGridAspect (processor.parameters.state, player, aspect); // so the grid turns as it's seen
        if (mode() == CalibrationPlayer::Mode::grid && ! isShowingSpots())
        {
            // The grid's turn, under its rows
            rowsSlider.setBounds (rowsSlider.getBounds().withTrimmedBottom (28));
            gridRotationSlider.setBounds (rowsStrip.getX(), gridArea.getBottom() - 18, rowsStrip.getWidth() - 2, 22);
        }
    }

    // Drag mode has its square's size where the rows slider is
    for (size_t i = 0; i < squareSizeButtons.size(); ++i)
        squareSizeButtons[i].setBounds (rowsStrip.getX(), gridArea.getY() - 4 + (int) i * 30, rowsStrip.getWidth() - 2, 26);
    for (size_t i = 0; i < symmetryGroupButtons.size(); ++i)
        symmetryGroupButtons[i].setBounds (squareSizeButtons[0].getBounds().translated (0, 27 * ((int) i + 4))); // under Square, Line only, Circle only and 5 dots
    symmetryCircleOnlyButton.setBounds (squareSizeButtons[0].getBounds().translated (0, 54));
    symmetryFiveButton.setBounds (squareSizeButtons[0].getBounds().translated (0, 81));
    symmetrySquareButton.setBounds (squareSizeButtons[0].getBounds());
    symmetryLineOnlyButton.setBounds (squareSizeButtons[0].getBounds().translated (0, 27));
    columnsSlider.setBounds (juce::Rectangle<int> (gridArea.getX() - 6, columnsStrip.getY(), gridArea.getWidth() + 12, 28));
    lineStepsSlider.setBounds (columnsSlider.getBounds());
    squarePathSpeedSlider.setBounds (columnsSlider.getBounds());
    symmetryBottom = columnsSlider.getBounds();
    symmetryCentreButton.setBounds (symmetryGroupButtons[3].getBounds().translated (0, 30)); // under Square, Line only, 1 group, 2 groups, Radial and Box
    symmetryLineButton.setBounds (symmetryCentreButton.getBounds().translated (0, 34));
    symmetryLineCircleButton.setBounds (symmetryLineButton.getBounds().translated (0, 30));
    symmetryLineAcrossButton.setBounds (symmetryLineButton.getBounds().translated (0, 60));
    symmetryMirrorButton.setBounds (symmetryLineButton.getBounds().translated (0, 90));
    {
        // They're in the scrolling column: from the panel's coordinates to its
        symmetryColumnArea = juce::Rectangle<int>::leftTopRightBottom (std::max (0, rowsStrip.getX() - 8), gridArea.getY() - 4,
                                                                      rowsStrip.getRight() + 16, columnsStrip.getBottom());
        const auto origin = symmetryColumnArea.getPosition();
        for (auto* child : std::initializer_list<juce::Component*> { &symmetrySquareButton, &symmetryLineOnlyButton, &symmetryCircleOnlyButton, &symmetryFiveButton, &symmetryCentreButton, &symmetryLineButton,
                                                                     &symmetryLineCircleButton, &symmetryLineAcrossButton, &symmetryMirrorButton })
            child->setBounds (child->getBounds() - origin);
        for (auto& button : symmetryGroupButtons)
            button.setBounds (button.getBounds() - origin);
    }
    layoutSymmetrySliders();
    {
        // On the grid, the columns share their row with 2 x 2 and its size
        auto strip = columnsSlider.getBounds();
        // The columns get what's left when there's nothing else, otherwise a share; the rest split what remains
        auto columnsPart = strip.removeFromLeft (player.isGridCellsOn() || player.isGridBackOn() ? std::max (120, strip.getWidth() / 4) : strip.getWidth() - 58);
        columnsSlider.setBounds (columnsPart.withTrimmedRight (8));
        gridCellsButton.setBounds (strip.removeFromLeft (58).reduced (0, 1));
        strip.removeFromLeft (8);
        const int extras = (player.isGridCellsOn() ? 1 : 0) + (player.isGridBackOn() ? 1 : 0);
        const int share = extras > 0 ? strip.getWidth() / extras : 0;
        if (player.isGridCellsOn())
            gridCellSizeSlider.setBounds (strip.removeFromLeft (share).withTrimmedRight (6));
        if (player.isGridBackOn())
            gridBackDbSlider.setBounds (strip);
    }
    squarePathButton.setBounds (squareSizeButtons[3].getBounds().translated (0, 36)); // under the shapes
    layoutSquareLevels();
    {
        // The ends' levels, side by side under the shapes, captioned under the field
        glideNoiseButton.setBounds (rowsStrip.getX(), gridArea.getY() - 4 + 4 * 30 + 6, rowsStrip.getWidth() - 2, 48); // big, under the shapes: sine or noise
        const int top = glideNoiseButton.getBottom() + 8;
        auto strip = juce::Rectangle<int> (rowsStrip.getX(), top, rowsStrip.getWidth() - 2, gridArea.getBottom() - top + 4);
        lineLevelSliders[0].setBounds (strip.removeFromLeft (strip.getWidth() / 2));
        lineLevelSliders[1].setBounds (strip);
    }
    for (size_t i = 0; i < lineShapeButtons.size(); ++i) // Line, Tri, Square and Circle where the square's sizes are
        lineShapeButtons[i].setBounds (squareSizeButtons[i].getBounds());
    for (size_t i = 0; i < lineStyleButtons.size(); ++i)
        lineStyleButtons[i].setBounds (squareSizeButtons[i].getBounds());

    // Captions in the corner the two sliders leave free
    rowsCaption = juce::Rectangle<int> (rowsStrip.getX(), gridArea.getBottom() + 4, rowsStrip.getWidth(), 14);
    columnsCaption = juce::Rectangle<int> (rowsStrip.getX(), columnsStrip.getY(), gridArea.getX() - 12 - rowsStrip.getX(), 28);
}
