/*
  ==============================================================================

    CalibrationPanel.h

    A grid of positions that play pink noise bursts in reading order, to check the
    EQ by ear. Columns go from your left ear to your right, rows from high (top)
    to low: each row up cuts off more of the lows. Click positions to turn them on
    or off and play just those (drag to do several), and move them with the
    arrow keys (Shift+arrow to add the next one). It has its own volume, and a
    depth that plays each position several times, getting louder.

    "On graph", the default, plays 2 to 4 spots instead, each from its base frequency
    (a sharp low cut) up to 20 kHz. You shape them on the EQ graph. They share a pan
    range, and pan steps (which stack with depth) sweep them across it. They show on the EQ graph, where you can drag
    them, so you can line them up with the bands exactly.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CabinEqAudioProcessor.h"
#include "ValueField.h"
#include "GuidedCalibrationView.h"
#include "ThreePointView.h"
#include "TriangleView.h"
#include "RightAngleView.h"
#include "FinderView.h"

class CalibrationPanel : public juce::Component,
                         private juce::Timer
{
public:
    explicit CalibrationPanel (CabinEqAudioProcessor& processor);
    ~CalibrationPanel() override;

    std::function<void()> onCloseClicked;
    std::function<void()> onModeChanged; // the graph shows the spots in "On graph" mode
    void stop();
    bool isShowingSpots() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override; // arrows move the selection, Shift+arrows grow it
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override; // turns Drag mode's line back flat
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr int preferredHeight = 364;
    juce::Rectangle<int> getFieldArea() const { return gridArea; } // where the grid, or Drag mode's field, is

private:
    void timerCallback() override;
    void applySettings();
    void setMode (CalibrationPlayer::Mode mode);
    void refreshSpots();
    void updateButtons();
    int positionAt (juce::Point<float> point) const;
    juce::Point<float> centreOf (int position) const;
    int rows() const { return (int) rowsSlider.getValue(); }
    int columns() const { return (int) columnsSlider.getValue(); }

    CabinEqAudioProcessor& processor;
    CalibrationPlayer& player;

    juce::TextButton playButton { "Play" }, allButton { "Play all" }, closeButton { "Hide" };
    juce::TextButton depthReverseButton { "Rev" }; // the depth's levels loudest first
    juce::TextButton sineRepeatButton { "x8" }; // each sine repeated through its turn
    juce::Slider sineReleaseSlider; // the sines' release, as many times the noise's
    juce::Label sineReleaseLabel;
    juce::TextButton gridInverseButton { "Inv" }; // after each band, everything but it
    juce::TextButton sineHeldButton { "Held" }; // the grid's sine steady, only the noise hit under it
    juce::TextButton sineChordButton { "Chord" }; // a column's picked sines all at once
    juce::TextButton noiseSidesButton { "x3" }; // the noise before a sine as three hits: to its left, on it, to its right
    juce::Slider sidePanSlider, sideGapSlider;
    juce::Label sidePanLabel, sideGapLabel;
    juce::TextButton noiseFiveButton { "x5" }; // the noise before a sine as five bursts at once, evenly across the field
    juce::TextButton glideButton { "On" }; // one sine that never stops, sliding between two picked dots, noise under it at each turn
    juce::Slider glideSlider, glideGapSlider;
    juce::Label glideLabel, glideGapLabel, lineSweepLabel, glideNoiseWidthLabel;
    juce::Slider glideNoiseWidthSlider; // Line mode's noise: how wide its band is
    juce::TextButton glideNoiseButton { "Noise" }; // a band of noise gliding along the line, not a sine
    // Checker: a board of squares of noise, any of them on, all at once after noise across the spectrum
    juce::TextButton checkerModeButton { "Checker" };
    juce::TextButton bandsModeButton { "Bands" };
    juce::Slider bandsCountSlider, bandsReleaseSlider, bandsContextSlider, bandsPanSlider, bandsGainSlider, bandsColumnsSlider, bandsAreaSlider;
    juce::TextButton bandsClearButton { "Clear" };
    bool bandsPainting = false, bandsPaintOn = true;
    bool bandsCellAt (juce::Point<float>, int& row, int& column) const;
    void saveBandsAreas();
    /// Two thumbs, and between them the range itself, dragged to move both
    struct RangeSlider : juce::Slider
    {
        void mouseDown (const juce::MouseEvent& event) override
        {
            const float low = getPositionOfValue (getMinValue()), high = getPositionOfValue (getMaxValue());
            moving = event.position.x > low + 8.0f && event.position.x < high - 8.0f;
            if (! moving) { juce::Slider::mouseDown (event); return; }
            startLow = valueToProportionOfLength (getMinValue());
            startHigh = valueToProportionOfLength (getMaxValue());
        }
        void mouseDrag (const juce::MouseEvent& event) override
        {
            if (! moving) { juce::Slider::mouseDrag (event); return; }
            const double length = std::max (1.0f, getPositionOfValue (getMaximum()) - getPositionOfValue (getMinimum()));
            const double by = juce::jlimit (-startLow, 1.0 - startHigh, (double) event.getDistanceFromDragStartX() / length);
            setMinAndMaxValues (proportionOfLengthToValue (startLow + by), proportionOfLengthToValue (startHigh + by), juce::sendNotificationSync);
        }
        void mouseUp (const juce::MouseEvent& event) override
        {
            if (! moving) juce::Slider::mouseUp (event);
            moving = false;
        }
        bool moving = false;
        double startLow = 0.0, startHigh = 1.0;
    };
    RangeSlider bandsRangeSlider;
    bool bandsDragging = false;
    float bandsDragLow = 20.0f, bandsDragHigh = 20000.0f;
    juce::Label bandsCountLabel, bandsReleaseLabel, bandsRangeLabel, bandsContextLabel, bandsPanLabel, bandsGainLabel, bandsColumnsLabel, bandsAreaLabel;
    int shownBandsTurn = -1;
    bool isBandsMode() const { return mode() == CalibrationPlayer::Mode::bands; }
    void paintBandsMode (juce::Graphics&);
    juce::Slider checkerRowsSlider, checkerColumnsSlider, checkerPansSlider, checkerDelaySlider, checkerFlipSlider;
    juce::Label checkerRowsLabel, checkerColumnsLabel, checkerPansLabel, checkerDelayLabel, checkerFlipLabel;
    bool isCheckerMode() const { return mode() == CalibrationPlayer::Mode::checker; }
    bool checkerPainting = false, checkerPaintOn = false; // dragging across squares turns them all the way the first went
    int shownCheckerPass = 0;
    bool shownCheckerFlipped = false;
    int shownCheckerTurn = -1;
    juce::TextButton checkerNullButton { "Null" }; // the context is what the squares leave, in its own time
    juce::Slider checkerContextSlider;
    juce::Label checkerContextLabel;
    juce::TextButton checkerAlternateButton { "Alt" }; // the whole board, its squares then the others, turn about
    juce::TextButton checkerSidesButton { "+2" }; // the noise before a square at the panning either side of it too
    juce::TextButton checkerColumnButton { "Col" }, checkerRowButton { "Row" }; // the squares of a column or of a row together; both, the whole board; neither, one at a time
    juce::Label checkerTogetherLabel;
    std::pair<int, int> checkerCellAt (juce::Point<float> onPanel) const; // row from the bottom, column; -1s off the board
    void resetCheckerCells();
    void saveCheckerCells();
    void paintCheckerMode (juce::Graphics&);
    juce::TextButton sineReferenceButton { "1k" }; // dragging a band on the graph plays 1000 Hz, noise, its own tone, noise
    juce::Slider comparePanSlider;
    juce::Label comparePanLabel;
    juce::TextButton slopeModeButton { "-4.5" }; // the slope and the top line, both -4.5 or both -3 dB an octave
    juce::TextButton sineLoudnessButton { "Ear" }; // the sines turned by the equal-loudness contour upside down
    juce::TextButton noiseOnceButton { "Once" }; // that noise only before the first sine of each cycle
    juce::TextButton noiseFirstButton { "Noise" }; // before each sine, noise across the band pass
    juce::TextButton sineButton { "Sine" }; // sine waves rather than noise
    juce::TextButton constantButton { "Hold" }; // everything at once, held, rather than bursts in turn
    std::array<bool, CalibrationPlayer::maxGridPositions> shownHeld {};
    /// Whether a position's lit: the one playing, or with Constant, any it's holding
    bool isSounding (int position) const
    {
        return player.isPlaying() && (player.isHolding() ? player.isHeld (position) : position == shownPosition);
    }
    juce::Slider repeatsSlider; // how many times a row plays at each depth level
    juce::Label repeatsLabel;
    std::array<juce::TextButton, 6> depthUnitButtons; // what the depth works on: each dot, each row, each column, or the whole cycle
    static constexpr std::array<CalibrationPlayer::DepthUnit, 6> depthUnitShown { CalibrationPlayer::DepthUnit::dot, CalibrationPlayer::DepthUnit::row,
                                                                                  CalibrationPlayer::DepthUnit::column, CalibrationPlayer::DepthUnit::cycle,
                                                                                  CalibrationPlayer::DepthUnit::path, CalibrationPlayer::DepthUnit::picked };
    juce::Label depthUnitLabel;
    void setDepthUnit (CalibrationPlayer::DepthUnit unit);
    void updateDepthControls(); // which of depth, repeats and the floor mean anything in this mode
    juce::Slider gridRotationSlider; // the grid's dots turned about the middle
    void paintOverChildren (juce::Graphics&) override;
    juce::Slider rowsSlider, columnsSlider, volumeSlider, depthSlider, speedSlider, attackSlider, releaseSlider, floorSlider;
    juce::Slider sineDbSlider; // the sines' peaks against the noise's
    juce::Label sineDbLabel;
    juce::Label volumeLabel, depthLabel, speedLabel, attackLabel, releaseLabel, floorLabel;
    juce::Slider slopeSlider, topLineSlider; // the noise: how fast a burst falls away, and how fast their bottom edges do
    juce::Label slopeLabel, topLineLabel;
    juce::Slider lowPassSlider; // how wide each burst's band is, in octaves or mels
    juce::Label lowPassLabel;
    juce::Slider bandPassSlider; // a band pass on top of everything: its low cut and its low-pass, two thumbs
    juce::Label bandPassLabel, bandPassText;
    void updateBandPassText();
    void updateSineControls();
    std::array<juce::TextButton, 6> topEdgeButtons; // where the bursts' tops are: fixed, a band in octaves or mels, or the grid's segments
    juce::Label topEdgeLabel;
    void setTopEdge (CalibrationPlayer::TopEdge edge);
    juce::Rectangle<int> rowsCaption, columnsCaption;

    juce::TextButton gridModeButton { "Grid" }, spotsModeButton { "On graph" }, squareModeButton { "Drag" }, guidedModeButton { "Guided" }, pointsModeButton { "3 points" }, triangleModeButton { "Triangle" }, angleModeButton { "Angle" }, finderModeButton { "Finder" }, rangeModeButton { "Range" }, lineModeButton { "Line" };

    // Line mode: a line you draw on the field, with a point going back and forth along it
    juce::Slider linePhaseSlider; // where the point is in its cycle; drag to put it anywhere
    juce::Label linePhaseLabel;
    juce::TextButton linePauseButton { "Pause" }; // the point stays where it is, still sounding
    juce::Slider lineSweepSlider; // how long the point takes from one end to the other
    // Or in steps: the line divided into positions, played one at a time there and back
    std::array<juce::TextButton, 2> lineStyleButtons; // Glide and Steps
    std::array<juce::TextButton, 4> lineShapeButtons; // Line, Triangle, Square, Circle: what the point goes along or round
    juce::Point<float> lineCentreGrab; // a shape's centre, staying put while its corner's dragged round it
    juce::Slider lineStepsSlider; // how many positions
    void setLineStepped (bool stepped);
    enum class LineDrag { none, start, end, move, startLevel, endLevel, bothLevels }; // with Shift, pushing them forward or back
    std::array<juce::Slider, 2> lineLevelSliders; // how loud its start and its end are
    float grabbedStartDb = 0.0f, grabbedEndDb = 0.0f;
    void setLineLevels (float startDb, float endDb);
    LineDrag lineDrag = LineDrag::none;
    juce::Point<float> lineGrab; // where on the field the line was grabbed, when moving all of it
    CalibrationPlayer::Line grabbedLine;
    bool isLineMode() const { return mode() == CalibrationPlayer::Mode::line; }
    LineDrag lineHitAt (juce::Point<float> onPanel) const; // which bit of the line is there, if any
    void setLine (CalibrationPlayer::Line line);
    void paintLineMode (juce::Graphics&);
    void paintField (juce::Graphics&, const juce::String& hint); // Drag mode's and Line mode's field, with the heights up its side

    // Range mode: a range you choose, as a bottom, a middle and a top, played top to bottom
    juce::Slider rangeSlider;  // the range, two thumbs
    juce::Slider middleSlider; // the middle's share of it
    juce::Label rangeLabel, middleLabel;
    juce::Rectangle<int> rangeBars; // the three bands, drawn with the one playing lit
    bool isRangeMode() const { return mode() == CalibrationPlayer::Mode::range; }
    void applyRange();
    void paintRangeMode (juce::Graphics&);

    // How the low cuts are spaced up the grid, Drag mode's field and the guided arrangements: in octaves, mels or Hz
    std::array<juce::TextButton, 3> spacingButtons;
    juce::Label spacingLabel;
    void setHeightSpacing (CalibrationPlayer::HeightSpacing spacing);
    juce::TextButton pinButton { "Pin" }; // pins the bottom and top heights to frequencies of your own
    void showHeightPins();
    juce::TextButton panButton { "Pan" }; // how positions across are spaced, and the pan law
    void showPanOptions();
    void setHeightPins (bool shouldPin, float low, float high);

    // Guided mode (experimental): a search that gives you one change at a time to try. It plays its own arrangements.
    GuidedCalibrationView guidedView;
    bool isGuidedMode() const { return mode() == CalibrationPlayer::Mode::sequence; }
    // 3 points: a line's ends and its halfway point, heard and not shown, one line after another
    ThreePointView pointsView { player, processor.parameters.state };
    bool isPointsMode() const { return mode() == CalibrationPlayer::Mode::points || isTriangleMode() || isAngleMode() || isFinderMode(); } // or the triangle: a view of its own too
    // Triangle: its corners and its edges' middles, clockwise; moved, resized and turned by dragging
    TriangleView triangleView { player, processor.parameters.state };
    bool isTriangleMode() const { return mode() == CalibrationPlayer::Mode::triangle; }
    // Right angle: two legs square to each other, many points along each
    RightAngleView angleView { player, processor.parameters.state };
    bool isAngleMode() const { return mode() == CalibrationPlayer::Mode::angle; }
    FinderView finderView { player, processor.parameters.state };
    bool isFinderMode() const { return mode() == CalibrationPlayer::Mode::finder; }

    // Drag mode: a square of dots you put anywhere on the field (the grid's area). Across is pan; up is the low cut.
    // Or a line of three dots that turns about in three dimensions: dragging the field away from it turns it
    std::array<juce::TextButton, 4> squareSizeButtons; // 1 x 1, 2 x 2, 3 x 3, and the 3D line
    enum class SquareDrag { none, move, resize, firstEnd, lastEnd, turn, pathStart, pathEnd, pathNew, level, startLevel, endLevel, bothLevels };
    // How far forward or back it is: one level, or one for each end of its path
    std::array<juce::Slider, 2> squareLevelSliders;
    void setSquareLevels (float startDb, float endDb);
    void layoutSquareLevels();
    // Grid mode's positions each a 2 x 2, and how big
    juce::TextButton gridCellsButton { "2 x 2" };
    juce::Slider gridCellSizeSlider;
    // The grid's second layer, behind: whether it's there, which one you're looking at and picking on, and how far back
    juce::TextButton gridBackButton { "3D" };
    std::array<juce::TextButton, 2> gridLayerButtons;
    juce::Slider gridBackDbSlider;
    int viewedLayer = 0;
    int layerOffset() const { return player.isGridBackOn() ? viewedLayer * rows() * columns() : 0; }
    bool isShowingGridCells() const { return mode() == CalibrationPlayer::Mode::grid && player.isGridCellsOn(); }
    // Or the square travelling back and forth along a line you draw, at a constant speed
    juce::TextButton squarePathButton { "Path" };
    juce::Slider squarePathSpeedSlider;
    void setSquarePathOn (bool shouldTravel);
    void paintSquarePath (juce::Graphics&);
    SquareDrag squareDrag = SquareDrag::none;
    juce::Point<float> squareGrab; // from the square's centre to where it was grabbed, on the field
    juce::Point<float> turnFrom;   // where a turn started, on the panel
    CalibrationPlayer::Square grabbedSquare; // as it was when it was grabbed
    SquareDrag squareHitAt (juce::Point<float> onPanel) const;
    static CalibrationPlayer::Square turned (CalibrationPlayer::Square square, float right, float up); // turned by this far, in radians
    CalibrationPlayer::Mode mode() const;
    bool isSquareMode() const { return mode() == CalibrationPlayer::Mode::square; }
    // Symmetry: Drag mode's field, four dots mirrored about the middle, any of them dragged
    juce::TextButton symmetryModeButton { "Symmetry" };
    bool isSymmetryMode() const { return isSquareMode() && player.isSymmetryOn(); }
    bool symmetryDragging = false;
    bool symmetryMoving = false;       // one group's rectangle, dragged by its inside to move it
    std::array<juce::TextButton, 4> symmetryGroupButtons; // one group, two mirrored across the middle, radial, or a box with a line
    juce::TextButton symmetrySquareButton { "Square" };   // or just a rectangle, its corners and a dot round its edge (group 5)
    juce::TextButton symmetryCircleOnlyButton { "Circle only" }; // or just a circle, a dot going round it (group 8)
    juce::TextButton symmetryFiveButton { "5 dots" };       // or a rectangle anywhere with a dot at its centre (group 7)
    juce::TextButton symmetryLineOnlyButton { "Line only" }; // or just a line, its ends and a dot along it (group 6)
    juce::Slider boxPaddingSlider;     // how far inside the box its line stops
    juce::Slider symmetryShapeDbSlider; // the shape's dots, louder or quieter than the line
    juce::Slider symmetryLineDbSlider;  // the box's line's dot, louder or quieter
    juce::Slider backBoxDbSlider;       // the back box's corners
    juce::Slider edgeAcrossSlider, edgeUpSlider; // one group's dots along its top and bottom, and along its sides, corners counted
    juce::TextButton edgeParallelButton { "Parallel" }; // its dots along two lines either side of the line, not round the rectangle
    juce::TextButton symmetryRoundsButton { "3D" };        // one group: a round louder, then three quieter
    juce::Slider symmetryRoundsDbSlider;                 // by how much
    juce::TextButton symmetrySlowButton { "Slow" };       // the dots (not the line's) at half speed, ringing longer
    juce::Slider symmetrySlowReleaseSlider;              // how many times as long their release is
    juce::TextButton symmetryLinePerDotButton { "Per dot" }; // the line's hits after every dot, not once a cycle
    juce::Slider symmetryLineHitsSlider;                 // how many times the line's dot hits each cycle
    juce::TextButton lineCornersButton { "Corners" };     // Line only: four dots round the line, above and below its ends
    juce::TextButton lineTravelButton { "Travel" };       // Line only: the whole line moving along a path
    juce::Slider lineTravelStepSlider;                   // how much of the path each cycle
    juce::Slider fiveSpreadSlider;                       // 5 dots: how much louder and quieter the two dots either side of its centre are
    juce::Slider edgeParallelGapSlider;                  // how far from the line they are
    juce::TextButton edgeNearestButton { "Nearest" }; // only the top and bottom's three columns nearest the line
    juce::TextButton boxBackButton { "3D" }; // a second box, behind the first
    int boxDrag = 0;                   // the box: 1 resizing from a corner, 2 moving; the back box: 3 resizing, 4 moving
    bool symmetryRowCrowded = false;   // three or more sliders in the row under the field: their text short
    bool boxBackKeys = false;          // the arrows move the back box, the last one dragged
    juce::Point<float> boxFixed, boxGrab;
    void fitBoxLine();                 // its line, level through its middle, inside it by its padding
    juce::Slider radialCountSlider;    // how many round the circle
    juce::TextButton symmetryLineButton { "Line" }; // one more dot on the centre line, a step further each cycle
    juce::TextButton symmetryLineAcrossButton { "Across" }; // on the horizontal centre line instead, going left and right
    juce::TextButton symmetryLineCircleButton { "Circle" }; // or round a circle instead of along a line
    juce::TextButton symmetryLineWaveButton { "Wave" };     // or a square wave along it, its corners in turn
    juce::Slider waveTeethSlider, waveSwingSlider;          // how many teeth the wave has, and how far it swings
    juce::TextButton symmetryCentreButton { "Outside" };    // the shape's dots, with its centre too, or just its centre
    juce::TextButton symmetryMirrorButton { "Mirror" };     // a second line (or circle), mirrored across the middle
    juce::Point<float> circleGrab;                          // from the circle's centre to the mouse, moving it
    float grabbedRowDb = 0.0f;                              // Alt-dragging a zigzag's corner: its row's level when pressed
    juce::Point<float> rectFixed;                           // the line's rectangle's corner that stays, resizing it from the opposite one
    juce::Point<float> symmetryLineGrab;                    // where the line was grabbed, on the field, moving it
    float grabbedLineLow = 0.0f, grabbedLineHigh = 1.0f, grabbedLineOffset = 0.5f; // and where it was then
    float circleTiltFromX = 0.0f, circleTiltFromY = 0.0f;   // its tilt when Alt-dragging began (drag 10)
    juce::Slider symmetryLineStepSlider;
    juce::Rectangle<int> symmetryBottom; // where Symmetry's sliders go, under the field
    juce::Component symmetryColumnContent;   // Symmetry's buttons and sliders up the left,
    juce::Viewport symmetryColumn;           // scrolled when they don't all fit
    juce::Rectangle<int> symmetryColumnArea; // where it is
    void fitSymmetryColumn();
    void layoutSymmetrySliders();
    int symmetryLineDrag = 0;          // dragging the line's bottom end (1), its top (2), the line (3), or, with Shift, tilting it (4);
                                       // the circle's centre (5) or edge (6); with Alt, pushing the line's bottom (7), top (8) or both (9) back
    float tiltFromAngle = 0.0f, tiltFrom = 0.0f; // the mouse's angle about the line's middle, and its tilt, when Shift-dragging began
    int symmetryLineEndAt (juce::Point<float> onPanel) const;
    void setSymmetryLine (bool on, float low, float high, float step);
    /// The line, as long and tilted as it is, with its middle here, or as near as keeps both its ends on the field
    void fitSymmetryLine (juce::Point<float> middle);
    int radialGrabbed = -1;            // radial: the dot being dragged
    juce::Point<float> radialGrab;     // from it to the mouse, on the field
    int symmetryPairDrag = 0;          // two groups: 1 resizing from a corner, 2 moving
    bool symmetryPairMirrored = false; // grabbed on the right group, so the mouse is mirrored onto the left
    juce::Point<float> symmetryFixed;  // the corner that stays put while resizing, on the left group
    juce::Point<float> symmetryGrab; // from the dot grabbed to the mouse, on the field
    int symmetryHover = -1;
    void paintSymmetryMode (juce::Graphics& g);
    int symmetryDotAt (juce::Point<float> onPanel, float within) const;
    juce::Point<float> toPanel (juce::Point<float> onField) const;
    juce::Point<float> toField (juce::Point<float> onPanel) const;
    juce::Rectangle<float> squareOutline() const; // around its dots
    juce::Rectangle<float> squareHandle() const;  // the corner that resizes it
    void setSquare (CalibrationPlayer::Square square);
    void paintSquareMode (juce::Graphics&);
    void paintSquareLine (juce::Graphics&); // the 3D line, its dots bigger the nearer you they are
    void startPlaying();
    std::array<juce::TextButton, CalibrationPlayer::maxSpots - 1> spotCountButtons; // 2, 3 and 4 spots
    juce::Slider spotsPan;       // the pan range they all share, with two thumbs
    juce::Slider panStepsSlider; // how many positions across it
    juce::Label panStepsLabel;
    juce::Rectangle<int> spotsArea, spotDots;

    juce::Rectangle<int> gridArea;
    int hoverPosition = -1, shownPosition = -1;
    int cursor = -1; // where the arrow keys move from: the last position clicked or moved to
    bool dragAdds = true; // whether dragging across positions selects them or unselects them
    int shiftPosition = -1, shiftStartSteps = 0; // the dot a Shift-drag's setting the level of, and where it started
    float shiftStartY = 0.0f;
    bool shiftDragged = false;
    void toggleSineSwapped (int position);
    void saveDotSteps();
    static juce::Colour dotStepColour (int steps);
    bool sineClicking = false; // a Shift-click, turning a dot from noise to a sine or back: not a drag
    bool pickOrdering = false; // Picked: clicks add to the order rather than turn dots on and off

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CalibrationPanel)
};
