/*
  ==============================================================================

    CalibrationSettings.h

    The calibration spots (for playing on the EQ graph rather than the grid), kept
    as properties of the plugin's state so the graph and the calibration panel can
    both change them. Not undoable: they're how you listen, not part of the EQ.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CalibrationPlayer.h"

namespace CalibrationSettings
{
    inline const juce::Identifier idMode { "calibrationMode" };
    inline const juce::Identifier idSpotCount { "calibrationSpots" };
    inline const juce::Identifier idPanLow { "calibrationPanLow" };
    inline const juce::Identifier idPanHigh { "calibrationPanHigh" };
    inline const juce::Identifier idPanSteps { "calibrationPanSteps" };
    inline const juce::Identifier idHeightSpacing { "calibrationHeightSpacing" };
    inline const juce::Identifier idRangeLow { "calibrationRangeLow" }, idRangeHigh { "calibrationRangeHigh" }, idRangeMiddle { "calibrationRangeMiddle" };
    inline const juce::Identifier idPanSpacing { "calibrationPanSpacing" }, idPanLaw { "calibrationPanLaw" };
    inline const juce::Identifier idHeightsPinned { "calibrationHeightsPinned" }, idHeightLow { "calibrationHeightLow" }, idHeightHigh { "calibrationHeightHigh" };
    inline const juce::Identifier idSquareSize { "calibrationSquareSize" }, idSquareX { "calibrationSquareX" }, idSquareY { "calibrationSquareY" },
                                  idSquareWidth { "calibrationSquareWidth" }, idSquareHeight { "calibrationSquareHeight" },
                                  idSquareLine { "calibrationSquareLine" }, idSquareLength { "calibrationSquareLength" },
                                  idSquareDirX { "calibrationSquareDirX" }, idSquareDirY { "calibrationSquareDirY" }, idSquareDirZ { "calibrationSquareDirZ" };
    inline const juce::Identifier idLineX1 { "calibrationLineX1" }, idLineY1 { "calibrationLineY1" }, idLineX2 { "calibrationLineX2" }, idLineY2 { "calibrationLineY2" },
                                  idLineSweep { "calibrationLineSweep" }, idLineStepped { "calibrationLineStepped" }, idLineSteps { "calibrationLineSteps" },
                                  idLineStartDb { "calibrationLineStartDb" }, idLineEndDb { "calibrationLineEndDb" },
                                  idSquarePathOn { "calibrationSquarePathOn" }, idSquarePathX1 { "calibrationSquarePathX1" }, idSquarePathY1 { "calibrationSquarePathY1" },
                                  idSquarePathX2 { "calibrationSquarePathX2" }, idSquarePathY2 { "calibrationSquarePathY2" }, idSquarePathSpeed { "calibrationSquarePathSpeed" },
                                  idSquareLevelDb { "calibrationSquareLevelDb" }, idSquarePathStartDb { "calibrationSquarePathStartDb" },
                                  idSquarePathEndDb { "calibrationSquarePathEndDb" },
                                  idGridCellsOn { "calibrationGridCellsOn" }, idGridCellSize { "calibrationGridCellSize" },
                                  idGridBackOn { "calibrationGridBackOn" }, idGridBackDb { "calibrationGridBackDb" }, idGridRotation { "calibrationGridRotation" }, idGridAspect { "calibrationGridAspect" },
                                  idSymmetryOn { "calibrationSymmetryOn" }, idSymmetryWidth { "calibrationSymmetryWidth" },
                                  idSymmetryHeight { "calibrationSymmetryHeight" }, idSymmetryGroups { "calibrationSymmetryGroups" },
                                  idSymmetryAcrossDots { "calibrationSymmetryAcrossDots" }, idSymmetryUpDots { "calibrationSymmetryUpDots" },
                                  idSymmetryX { "calibrationSymmetryX" }, idSymmetryY { "calibrationSymmetryY" },
                                  idSymmetryEdgeNearest { "calibrationSymmetryEdgeNearest" }, idFiveSpreadDb { "calibrationSymmetryFiveSpreadDb" }, idSymmetryLineHits { "calibrationSymmetryLineHits2" }, idLineTravelOn { "calibrationLineTravelOn" }, idLineCornersOn { "calibrationLineCornersOn" }, idStreamsOn { "calibrationStreamsOn" }, idStreamOverlap { "calibrationStreamOverlap" },
                                  idStreamFlutter { "calibrationStreamFlutter" }, idStreamFrozen { "calibrationStreamFrozen" }, idLineCornersGap { "calibrationLineCornersGap" }, idCircleTravelOn { "calibrationCircleTravelOn" }, idSquareTravelOn { "calibrationSquareTravelOn" },
                                  idLineTravelX1 { "calibrationLineTravelX1" }, idLineTravelY1 { "calibrationLineTravelY1" },
                                  idLineTravelX2 { "calibrationLineTravelX2" }, idLineTravelY2 { "calibrationLineTravelY2" },
                                  idLineTravelStep { "calibrationLineTravelStep" }, idSymmetryLinePerDot { "calibrationSymmetryLinePerDot2" },
                                  idSymmetrySlow { "calibrationSymmetrySlow" }, idSymmetrySlowRelease { "calibrationSymmetrySlowRelease2" },
                                  idSymmetryRounds { "calibrationSymmetryRounds" }, idSymmetryRoundsDb { "calibrationSymmetryRoundsDb" },
                                  idSymmetryParallel { "calibrationSymmetryParallel" }, idSymmetryParallelGap { "calibrationSymmetryParallelGap" },
                                  idPairX { "calibrationSymmetryPairX" }, idPairY { "calibrationSymmetryPairY" },
                                  idPairWidth { "calibrationSymmetryPairWidth" }, idPairHeight { "calibrationSymmetryPairHeight" },
                                  idRadialCount { "calibrationRadialCount" }, idRadialRadius { "calibrationRadialRadius" },
                                  idRadialAngle { "calibrationRadialAngle" }, idSymmetryLineOn { "calibrationSymmetryLineOn" },
                                  idSymmetryLineLow { "calibrationSymmetryLineLow" }, idSymmetryLineHigh { "calibrationSymmetryLineHigh" },
                                  idSymmetryLineStep { "calibrationSymmetryLineStep" }, idSymmetryLineAcross { "calibrationSymmetryLineAcross" },
                                  idSymmetryLineOffset { "calibrationSymmetryLineOffset" }, idSymmetryLineTilt { "calibrationSymmetryLineTilt" },
                                  idSymmetryLineCircle { "calibrationSymmetryLineCircle" }, idCircleX { "calibrationSymmetryCircleX" },
                                  idCircleY { "calibrationSymmetryCircleY" }, idCircleRadius { "calibrationSymmetryCircleRadius" },
                                  idSymmetryCentre { "calibrationSymmetryCentre" }, idSymmetryLineLowDb { "calibrationSymmetryLineLowDb" },
                                  idSymmetryLineHighDb { "calibrationSymmetryLineHighDb" }, idCircleTiltX { "calibrationSymmetryCircleTiltX" },
                                  idCircleTiltY { "calibrationSymmetryCircleTiltY" }, idSymmetryLineMirror { "calibrationSymmetryLineMirror" },
                                  idBoxX { "calibrationSymmetryBoxX" }, idBoxY { "calibrationSymmetryBoxY" }, idBoxWidth { "calibrationSymmetryBoxWidth" },
                                  idBoxHeight { "calibrationSymmetryBoxHeight" }, idBoxPadding { "calibrationSymmetryBoxPadding" },
                                  idSymmetryShapeDb { "calibrationSymmetryShapeDb" }, idSymmetryLineDb { "calibrationSymmetryLineDb" },
                                  idBoxBackOn { "calibrationSymmetryBoxBackOn" }, idBackBoxX { "calibrationSymmetryBackBoxX" },
                                  idBackBoxY { "calibrationSymmetryBackBoxY" }, idBackBoxWidth { "calibrationSymmetryBackBoxWidth" },
                                  idBackBoxHeight { "calibrationSymmetryBackBoxHeight" }, idBackBoxDb { "calibrationSymmetryBackBoxDb" },
                                  idSymmetryLineWave { "calibrationSymmetryLineWave" }, idWaveTeeth { "calibrationSymmetryWaveTeeth" },
                                  idWaveSwing { "calibrationSymmetryWaveSwing" }, idSymmetryLineRect { "calibrationSymmetryLineRect" },
                                  idRectX { "calibrationSymmetryRectX" }, idRectY { "calibrationSymmetryRectY" },
                                  idRectWidth { "calibrationSymmetryRectWidth" }, idRectHeight { "calibrationSymmetryRectHeight" },
                                  idZigzagFirstDb { "calibrationSymmetryZigzagFirstDb" }, idZigzagSecondDb { "calibrationSymmetryZigzagSecondDb" },
                                  idSymmetryLineZigzag { "calibrationSymmetryLineZigzag" };

    constexpr float minFrequency = 20.0f, maxFrequency = 16000.0f;

    inline juce::Identifier frequencyId (int index) { return "calibrationSpot" + juce::String (index) + "Frequency"; }
    inline juce::String spotName (int index) { return juce::String::charToString ((juce::juce_wchar) ('A' + index)); }

    inline juce::Colour spotColour (int index)
    {
        static const juce::Colour colours[] { juce::Colour (0xff4fd1c5), juce::Colour (0xfff28bd6), juce::Colour (0xffffb454), juce::Colour (0xff5ab0ff) };
        return colours[(size_t) juce::jlimit (0, CalibrationPlayer::maxSpots - 1, index)];
    }

    /// "On graph" unless you've picked the grid
    inline CalibrationPlayer::Mode getMode (const juce::ValueTree& state)
    {
        return (CalibrationPlayer::Mode) juce::jlimit (0, 10, (int) state.getProperty (idMode, 0));
    }

    inline int getSpotCount (const juce::ValueTree& state)
    {
        return juce::jlimit (2, CalibrationPlayer::maxSpots, (int) state.getProperty (idSpotCount, 3));
    }

    inline float getSpotFrequency (const juce::ValueTree& state, int index)
    {
        static const float defaults[] { 200.0f, 1000.0f, 5000.0f, 12000.0f };
        return juce::jlimit (minFrequency, maxFrequency,
                             (float) state.getProperty (frequencyId (index), defaults[(size_t) juce::jlimit (0, 3, index)]));
    }

    /// The pan range, -1 (left) to 1 (right). Older versions kept a pan for each spot; start from the first one's.
    inline juce::Range<float> getPanRange (const juce::ValueTree& state)
    {
        const float old = state.getProperty ("calibrationSpot0Pan", 0.0f);
        const float low = state.getProperty (idPanLow, old), high = state.getProperty (idPanHigh, old);
        return { juce::jlimit (-1.0f, 1.0f, std::min (low, high)), juce::jlimit (-1.0f, 1.0f, std::max (low, high)) };
    }

    inline int getPanSteps (const juce::ValueTree& state)
    {
        return juce::jlimit (1, CalibrationPlayer::maxPanSteps, (int) state.getProperty (idPanSteps, 1));
    }

    /// How the low cuts are spaced up the grid, Drag mode's field and the guided arrangements: octaves unless you've picked another
    inline CalibrationPlayer::HeightSpacing getHeightSpacing (const juce::ValueTree& state)
    {
        return (CalibrationPlayer::HeightSpacing) juce::jlimit (0, 2, (int) state.getProperty (idHeightSpacing, 0));
    }

    /// The square you drag about, in square mode
    inline CalibrationPlayer::Square getSquare (const juce::ValueTree& state)
    {
        CalibrationPlayer::Square square;
        square.size = state.getProperty (idSquareSize, square.size);
        square.x = state.getProperty (idSquareX, square.x);
        square.y = state.getProperty (idSquareY, square.y);
        square.width = state.getProperty (idSquareWidth, square.width);
        square.height = state.getProperty (idSquareHeight, square.height);
        square.line = state.getProperty (idSquareLine, square.line);
        square.length = state.getProperty (idSquareLength, square.length);
        square.dirX = state.getProperty (idSquareDirX, square.dirX);
        square.dirY = state.getProperty (idSquareDirY, square.dirY);
        square.dirZ = state.getProperty (idSquareDirZ, square.dirZ);
        return square;
    }

    /// Line mode's line
    inline CalibrationPlayer::Line getLine (const juce::ValueTree& state)
    {
        CalibrationPlayer::Line line;
        line.x1 = state.getProperty (idLineX1, line.x1);
        line.y1 = state.getProperty (idLineY1, line.y1);
        line.x2 = state.getProperty (idLineX2, line.x2);
        line.y2 = state.getProperty (idLineY2, line.y2);
        return line;
    }

    /// Saves the line as the player has it, kept on the field
    inline void setLine (juce::ValueTree state, CalibrationPlayer& player, CalibrationPlayer::Line line)
    {
        player.setLine (line);
        line = player.getLine();
        state.setProperty (idLineX1, line.x1, nullptr);
        state.setProperty (idLineY1, line.y1, nullptr);
        state.setProperty (idLineX2, line.x2, nullptr);
        state.setProperty (idLineY2, line.y2, nullptr);
    }

    inline void setLineSweep (juce::ValueTree state, CalibrationPlayer& player, float seconds)
    {
        player.setLineSweep (seconds);
        state.setProperty (idLineSweep, player.getLineSweep(), nullptr);
    }

    /// Line mode in steps (or gliding), and how many
    inline void setLineStepped (juce::ValueTree state, CalibrationPlayer& player, bool stepped)
    {
        player.setLineStepped (stepped);
        state.setProperty (idLineStepped, stepped, nullptr);
    }
    inline void setLineSteps (juce::ValueTree state, CalibrationPlayer& player, int steps)
    {
        player.setLineSteps (steps);
        state.setProperty (idLineSteps, player.getLineSteps(), nullptr);
    }

    /// How loud the line's two ends are
    inline void setLineLevels (juce::ValueTree state, CalibrationPlayer& player, float startDb, float endDb)
    {
        player.setLineLevels (startDb, endDb);
        state.setProperty (idLineStartDb, player.getLineStartDb(), nullptr);
        state.setProperty (idLineEndDb, player.getLineEndDb(), nullptr);
    }

    /// Drag mode's square travelling along a line of its own
    inline void setSquarePathOn (juce::ValueTree state, CalibrationPlayer& player, bool shouldTravel)
    {
        player.setSquarePathOn (shouldTravel);
        state.setProperty (idSquarePathOn, shouldTravel, nullptr);
    }
    inline void setSquarePath (juce::ValueTree state, CalibrationPlayer& player, CalibrationPlayer::Line path)
    {
        player.setSquarePath (path);
        path = player.getSquarePath();
        state.setProperty (idSquarePathX1, path.x1, nullptr);
        state.setProperty (idSquarePathY1, path.y1, nullptr);
        state.setProperty (idSquarePathX2, path.x2, nullptr);
        state.setProperty (idSquarePathY2, path.y2, nullptr);
    }
    inline void setSquarePathSpeed (juce::ValueTree state, CalibrationPlayer& player, float speed)
    {
        player.setSquarePathSpeed (speed);
        state.setProperty (idSquarePathSpeed, player.getSquarePathSpeed(), nullptr);
    }

    /// How far forward or back Drag mode's shape is, and each end of its path
    inline void setSquareLevel (juce::ValueTree state, CalibrationPlayer& player, float db)
    {
        player.setSquareLevel (db);
        state.setProperty (idSquareLevelDb, player.getSquareLevel(), nullptr);
    }
    inline void setSquarePathLevels (juce::ValueTree state, CalibrationPlayer& player, float startDb, float endDb)
    {
        player.setSquarePathLevels (startDb, endDb);
        state.setProperty (idSquarePathStartDb, player.getSquarePathStartDb(), nullptr);
        state.setProperty (idSquarePathEndDb, player.getSquarePathEndDb(), nullptr);
    }

    /// The grid's positions each a 2 x 2, and how big
    inline void setGridCellsOn (juce::ValueTree state, CalibrationPlayer& player, bool shouldUse)
    {
        player.setGridCellsOn (shouldUse);
        state.setProperty (idGridCellsOn, shouldUse, nullptr);
    }
    inline void setGridCellSize (juce::ValueTree state, CalibrationPlayer& player, float size)
    {
        player.setGridCellSize (size);
        state.setProperty (idGridCellSize, player.getGridCellSize(), nullptr);
    }

    /// The grid's second layer, behind it, and how far
    inline void setGridBackOn (juce::ValueTree state, CalibrationPlayer& player, bool shouldUse)
    {
        player.setGridBackOn (shouldUse);
        state.setProperty (idGridBackOn, shouldUse, nullptr);
    }
    inline void setGridRotation (juce::ValueTree state, CalibrationPlayer& player, float degrees)
    {
        player.setGridRotation (degrees);
        state.setProperty (idGridRotation, player.getGridRotation(), nullptr);
    }
    inline void setGridAspect (juce::ValueTree state, CalibrationPlayer& player, float widthOverHeight)
    {
        player.setGridAspect (widthOverHeight);
        state.setProperty (idGridAspect, player.getGridAspect(), nullptr);
    }
    inline void setGridBackDb (juce::ValueTree state, CalibrationPlayer& player, float db)
    {
        player.setGridBackDb (db);
        state.setProperty (idGridBackDb, player.getGridBackDb(), nullptr);
    }

    /// Symmetry, Drag mode's field with a rectangle of four dots mirrored about the middle, and its size
    inline void setSymmetryOn (juce::ValueTree state, CalibrationPlayer& player, bool shouldUse)
    {
        player.setSymmetryOn (shouldUse);
        state.setProperty (idSymmetryOn, shouldUse, nullptr);
    }
    inline void setSymmetry (juce::ValueTree state, CalibrationPlayer& player, float width, float height)
    {
        player.setSymmetry (width, height);
        const auto square = player.getSymmetrySquare();
        state.setProperty (idSymmetryWidth, square.width, nullptr);
        state.setProperty (idSymmetryHeight, square.height, nullptr);
    }
    inline void setSymmetryParallel (juce::ValueTree state, CalibrationPlayer& player, bool parallel, float gap)
    {
        player.setSymmetryParallel (parallel);
        player.setSymmetryParallelGap (gap);
        state.setProperty (idSymmetryParallel, parallel, nullptr);
        state.setProperty (idSymmetryParallelGap, player.getSymmetryParallelGap(), nullptr);
    }
    inline void setSymmetryRounds (juce::ValueTree state, CalibrationPlayer& player, bool on, float db)
    {
        player.setSymmetryRounds (on);
        player.setSymmetryRoundsDb (db);
        state.setProperty (idSymmetryRounds, on, nullptr);
        state.setProperty (idSymmetryRoundsDb, player.getSymmetryRoundsDb(), nullptr);
    }
    inline void setSymmetrySlow (juce::ValueTree state, CalibrationPlayer& player, bool slow, float release)
    {
        player.setSymmetrySlow (slow);
        player.setSymmetrySlowRelease (release);
        state.setProperty (idSymmetrySlow, slow, nullptr);
        state.setProperty (idSymmetrySlowRelease, player.getSymmetrySlowRelease(), nullptr);
    }
    inline void setSymmetryLineHits (juce::ValueTree state, CalibrationPlayer& player, int hits)
    {
        player.setSymmetryLineHits (hits);
        state.setProperty (idSymmetryLineHits, player.getSymmetryLineHits(), nullptr);
    }
    inline void setSymmetryLinePerDot (juce::ValueTree state, CalibrationPlayer& player, bool perDot)
    {
        player.setSymmetryLinePerDot (perDot);
        state.setProperty (idSymmetryLinePerDot, perDot, nullptr);
    }
    inline void setStreams (juce::ValueTree state, CalibrationPlayer& player, bool on, float overlap, bool flutter, bool frozen)
    {
        player.setStreamsOn (on);
        player.setStreamOverlap (overlap);
        player.setStreamFlutter (flutter);
        player.setStreamFrozen (frozen);
        state.setProperty (idStreamsOn, on, nullptr);
        state.setProperty (idStreamOverlap, player.getStreamOverlap(), nullptr);
        state.setProperty (idStreamFlutter, flutter, nullptr);
        state.setProperty (idStreamFrozen, frozen, nullptr);
    }
    inline void setLineCorners (juce::ValueTree state, CalibrationPlayer& player, bool on, float gap)
    {
        player.setLineCorners (on, gap);
        state.setProperty (idLineCornersOn, on, nullptr);
        state.setProperty (idLineCornersGap, player.getLineCornersGap(), nullptr);
    }
    inline void setLineTravel (juce::ValueTree state, CalibrationPlayer& player, bool on, CalibrationPlayer::Line path, float step)
    {
        player.setLineTravelOn (on);
        player.setLineTravelPath (path);
        player.setLineTravelStep (step);
        const auto kept = player.getLineTravelPath();
        state.setProperty (idLineTravelOn, on, nullptr);
        state.setProperty (idLineTravelX1, kept.x1, nullptr);
        state.setProperty (idLineTravelY1, kept.y1, nullptr);
        state.setProperty (idLineTravelX2, kept.x2, nullptr);
        state.setProperty (idLineTravelY2, kept.y2, nullptr);
        state.setProperty (idLineTravelStep, player.getLineTravelStep(), nullptr);
    }
    inline void setSquareTravelOn (juce::ValueTree state, CalibrationPlayer& player, bool on)
    {
        player.setSquareTravelOn (on);
        state.setProperty (idSquareTravelOn, on, nullptr);
    }
    inline void setCircleTravelOn (juce::ValueTree state, CalibrationPlayer& player, bool on)
    {
        player.setCircleTravelOn (on);
        state.setProperty (idCircleTravelOn, on, nullptr);
    }
    inline void setFiveSpreadDb (juce::ValueTree state, CalibrationPlayer& player, float db)
    {
        player.setFiveSpreadDb (db);
        state.setProperty (idFiveSpreadDb, player.getFiveSpreadDb(), nullptr);
    }
    inline void setSymmetryEdgeNearest (juce::ValueTree state, CalibrationPlayer& player, bool nearest)
    {
        player.setSymmetryEdgeNearest (nearest);
        state.setProperty (idSymmetryEdgeNearest, nearest, nullptr);
    }
    inline void setSymmetryPosition (juce::ValueTree state, CalibrationPlayer& player, float x, float y)
    {
        player.setSymmetryPosition (x, y);
        const auto square = player.getSymmetrySquare();
        player.setSymmetryPosition (square.x, square.y); // where it's kept to
        state.setProperty (idSymmetryX, square.x, nullptr);
        state.setProperty (idSymmetryY, square.y, nullptr);
    }
    inline void setSymmetryEdgeDots (juce::ValueTree state, CalibrationPlayer& player, int across, int up)
    {
        player.setSymmetryEdgeDots (across, up);
        state.setProperty (idSymmetryAcrossDots, player.getSymmetryAcrossDots(), nullptr);
        state.setProperty (idSymmetryUpDots, player.getSymmetryUpDots(), nullptr);
    }

    inline void setSymmetryGroups (juce::ValueTree state, CalibrationPlayer& player, int groups)
    {
        player.setSymmetryGroups (groups);
        state.setProperty (idSymmetryGroups, player.getSymmetryGroups(), nullptr);
    }
    inline void setSymmetryPair (juce::ValueTree state, CalibrationPlayer& player, float x, float y, float width, float height)
    {
        player.setSymmetryPair (x, y, width, height);
        const auto square = player.getSymmetryPairSquare();
        state.setProperty (idPairX, square.x, nullptr);
        state.setProperty (idPairY, square.y, nullptr);
        state.setProperty (idPairWidth, square.width, nullptr);
        state.setProperty (idPairHeight, square.height, nullptr);
    }

    inline void setRadial (juce::ValueTree state, CalibrationPlayer& player, int count, float radius, float angle)
    {
        player.setRadial (count, radius, angle);
        state.setProperty (idRadialCount, player.getRadialCount(), nullptr);
        state.setProperty (idRadialRadius, player.getRadialRadius(), nullptr);
        state.setProperty (idRadialAngle, player.getRadialAngle(), nullptr);
    }

    inline void setSymmetryLine (juce::ValueTree state, CalibrationPlayer& player, bool on, float low, float high, float step)
    {
        player.setSymmetryLineOn (on);
        player.setSymmetryLineRange (low, high);
        player.setSymmetryLineStep (step);
        state.setProperty (idSymmetryLineOn, on, nullptr);
        state.setProperty (idSymmetryLineLow, player.getSymmetryLineLow(), nullptr);
        state.setProperty (idSymmetryLineHigh, player.getSymmetryLineHigh(), nullptr);
        state.setProperty (idSymmetryLineStep, player.getSymmetryLineStep(), nullptr);
    }

    inline void setSymmetryLineAcross (juce::ValueTree state, CalibrationPlayer& player, bool across)
    {
        player.setSymmetryLineAcross (across);
        state.setProperty (idSymmetryLineAcross, across, nullptr);
    }

    inline void setSymmetryLineOffset (juce::ValueTree state, CalibrationPlayer& player, float offset)
    {
        player.setSymmetryLineOffset (offset);
        state.setProperty (idSymmetryLineOffset, player.getSymmetryLineOffset(), nullptr);
    }

    inline void setSymmetryLineTilt (juce::ValueTree state, CalibrationPlayer& player, float tilt)
    {
        player.setSymmetryLineTilt (tilt);
        state.setProperty (idSymmetryLineTilt, player.getSymmetryLineTilt(), nullptr);
    }

    inline void setSymmetryLineCircle (juce::ValueTree state, CalibrationPlayer& player, bool circle)
    {
        player.setSymmetryLineCircle (circle);
        state.setProperty (idSymmetryLineCircle, circle, nullptr);
    }
    inline void setSymmetryCircle (juce::ValueTree state, CalibrationPlayer& player, float x, float y, float radius)
    {
        player.setSymmetryCircle (x, y, radius);
        state.setProperty (idCircleX, player.getSymmetryCircleCentre().x, nullptr);
        state.setProperty (idCircleY, player.getSymmetryCircleCentre().y, nullptr);
        state.setProperty (idCircleRadius, player.getSymmetryCircleRadius(), nullptr);
    }

    inline void setSymmetryCentre (juce::ValueTree state, CalibrationPlayer& player, int mode)
    {
        player.setSymmetryCentre (mode);
        state.setProperty (idSymmetryCentre, player.getSymmetryCentre(), nullptr);
    }

    inline void setSymmetryLineLevels (juce::ValueTree state, CalibrationPlayer& player, float lowDb, float highDb)
    {
        player.setSymmetryLineLevels (lowDb, highDb);
        state.setProperty (idSymmetryLineLowDb, player.getSymmetryLineLowDb(), nullptr);
        state.setProperty (idSymmetryLineHighDb, player.getSymmetryLineHighDb(), nullptr);
    }

    inline void setSymmetryCircleTilt (juce::ValueTree state, CalibrationPlayer& player, float aboutLevel, float aboutUpright)
    {
        player.setSymmetryCircleTilt (aboutLevel, aboutUpright);
        state.setProperty (idCircleTiltX, player.getSymmetryCircleTiltX(), nullptr);
        state.setProperty (idCircleTiltY, player.getSymmetryCircleTiltY(), nullptr);
    }

    inline void setSymmetryLineMirror (juce::ValueTree state, CalibrationPlayer& player, bool mirror)
    {
        player.setSymmetryLineMirror (mirror);
        state.setProperty (idSymmetryLineMirror, mirror, nullptr);
    }

    inline void setSymmetryBox (juce::ValueTree state, CalibrationPlayer& player, float x, float y, float width, float height)
    {
        player.setSymmetryBox (x, y, width, height);
        const auto box = player.getSymmetryBox();
        state.setProperty (idBoxX, box.x, nullptr);
        state.setProperty (idBoxY, box.y, nullptr);
        state.setProperty (idBoxWidth, box.width, nullptr);
        state.setProperty (idBoxHeight, box.height, nullptr);
    }
    inline void setSymmetryBoxPadding (juce::ValueTree state, CalibrationPlayer& player, float share)
    {
        player.setSymmetryBoxPadding (share);
        state.setProperty (idBoxPadding, player.getSymmetryBoxPadding(), nullptr);
    }

    inline void setSymmetryShapeDb (juce::ValueTree state, CalibrationPlayer& player, float db)
    {
        player.setSymmetryShapeDb (db);
        state.setProperty (idSymmetryShapeDb, player.getSymmetryShapeDb(), nullptr);
    }

    inline void setSymmetryLineDb (juce::ValueTree state, CalibrationPlayer& player, float db)
    {
        player.setSymmetryLineDb (db);
        state.setProperty (idSymmetryLineDb, player.getSymmetryLineDb(), nullptr);
    }
    inline void setSymmetryBoxBackOn (juce::ValueTree state, CalibrationPlayer& player, bool on)
    {
        player.setSymmetryBoxBackOn (on);
        state.setProperty (idBoxBackOn, on, nullptr);
    }
    inline void setSymmetryBackBox (juce::ValueTree state, CalibrationPlayer& player, float x, float y, float width, float height)
    {
        player.setSymmetryBackBox (x, y, width, height);
        const auto box = player.getSymmetryBackBox();
        state.setProperty (idBackBoxX, box.x, nullptr);
        state.setProperty (idBackBoxY, box.y, nullptr);
        state.setProperty (idBackBoxWidth, box.width, nullptr);
        state.setProperty (idBackBoxHeight, box.height, nullptr);
    }
    inline void setSymmetryBackBoxDb (juce::ValueTree state, CalibrationPlayer& player, float db)
    {
        player.setSymmetryBackBoxDb (db);
        state.setProperty (idBackBoxDb, player.getSymmetryBackBoxDb(), nullptr);
    }

    inline void setSymmetryLineWave (juce::ValueTree state, CalibrationPlayer& player, bool wave)
    {
        player.setSymmetryLineWave (wave);
        state.setProperty (idSymmetryLineWave, wave, nullptr);
    }
    inline void setSymmetryWave (juce::ValueTree state, CalibrationPlayer& player, int teeth, float swing)
    {
        player.setSymmetryWaveTeeth (teeth);
        player.setSymmetryWaveSwing (swing);
        state.setProperty (idWaveTeeth, player.getSymmetryWaveTeeth(), nullptr);
        state.setProperty (idWaveSwing, player.getSymmetryWaveSwing(), nullptr);
    }

    inline void setSymmetryLineRect (juce::ValueTree state, CalibrationPlayer& player, bool rect)
    {
        player.setSymmetryLineRect (rect);
        state.setProperty (idSymmetryLineRect, rect, nullptr);
    }
    inline void setSymmetryRect (juce::ValueTree state, CalibrationPlayer& player, float x, float y, float width, float height)
    {
        player.setSymmetryRect (x, y, width, height);
        const auto rect = player.getSymmetryRect();
        state.setProperty (idRectX, rect.x, nullptr);
        state.setProperty (idRectY, rect.y, nullptr);
        state.setProperty (idRectWidth, rect.width, nullptr);
        state.setProperty (idRectHeight, rect.height, nullptr);
    }

    inline void setSymmetryLineZigzag (juce::ValueTree state, CalibrationPlayer& player, bool zigzag)
    {
        player.setSymmetryLineZigzag (zigzag);
        state.setProperty (idSymmetryLineZigzag, zigzag, nullptr);
    }
    inline void setSymmetryZigzagLevels (juce::ValueTree state, CalibrationPlayer& player, float firstDb, float secondDb)
    {
        player.setSymmetryZigzagLevels (firstDb, secondDb);
        state.setProperty (idZigzagFirstDb, player.getSymmetryZigzagFirstDb(), nullptr);
        state.setProperty (idZigzagSecondDb, player.getSymmetryZigzagSecondDb(), nullptr);
    }

    /// Hands everything in the state to the player
    inline void apply (const juce::ValueTree& state, CalibrationPlayer& player)
    {
        player.setMode (getMode (state));
        player.setSpotCount (getSpotCount (state));
        for (int i = 0; i < CalibrationPlayer::maxSpots; ++i)
            player.setSpot (i, getSpotFrequency (state, i));
        const auto pan = getPanRange (state);
        player.setPanRange (pan.getStart(), pan.getEnd());
        player.setPanSteps (getPanSteps (state));
        player.setSquare (getSquare (state));
        player.setLine (getLine (state));
        player.setLineSweep (state.getProperty (idLineSweep, CalibrationPlayer::defaultLineSweep));
        player.setLineStepped (state.getProperty (idLineStepped, false));
        player.setLineSteps (state.getProperty (idLineSteps, CalibrationPlayer::defaultLineSteps));
        player.setLineLevels (state.getProperty (idLineStartDb, 0.0f), state.getProperty (idLineEndDb, 0.0f));
        const auto squarePath = player.getSquarePath();
        player.setSquarePath ({ state.getProperty (idSquarePathX1, squarePath.x1), state.getProperty (idSquarePathY1, squarePath.y1),
                                state.getProperty (idSquarePathX2, squarePath.x2), state.getProperty (idSquarePathY2, squarePath.y2) });
        player.setSquarePathSpeed (state.getProperty (idSquarePathSpeed, CalibrationPlayer::defaultSquarePathSpeed));
        player.setSquareLevel (state.getProperty (idSquareLevelDb, 0.0f));
        player.setGridCellsOn (state.getProperty (idGridCellsOn, false));
        player.setGridBackOn (state.getProperty (idGridBackOn, false));
        player.setSymmetryOn (state.getProperty (idSymmetryOn, false));
        player.setSymmetryGroups (state.getProperty (idSymmetryGroups, 1));
        player.setSymmetryCentre (state.getProperty (idSymmetryCentre, 0));
        player.setSymmetryBox (state.getProperty (idBoxX, 0.5f), state.getProperty (idBoxY, 0.5f), state.getProperty (idBoxWidth, 0.6f), state.getProperty (idBoxHeight, 0.4f));
        player.setSymmetryBoxPadding (state.getProperty (idBoxPadding, CalibrationPlayer::defaultBoxPadding));
        player.setSymmetryShapeDb (state.getProperty (idSymmetryShapeDb, 0.0f));
        player.setSymmetryLineDb (state.getProperty (idSymmetryLineDb, 0.0f));
        player.setSymmetryBoxBackOn (state.getProperty (idBoxBackOn, false));
        player.setSymmetryBackBox (state.getProperty (idBackBoxX, 0.5f), state.getProperty (idBackBoxY, 0.5f), state.getProperty (idBackBoxWidth, 0.36f), state.getProperty (idBackBoxHeight, 0.24f));
        player.setSymmetryBackBoxDb (state.getProperty (idBackBoxDb, CalibrationPlayer::defaultBackBoxDb));
        player.setSymmetryLineLevels (state.getProperty (idSymmetryLineLowDb, 0.0f), state.getProperty (idSymmetryLineHighDb, 0.0f));
        player.setSymmetryCircleTilt (state.getProperty (idCircleTiltX, 0.0f), state.getProperty (idCircleTiltY, 0.0f));
        player.setSymmetryLineMirror (state.getProperty (idSymmetryLineMirror, false));
        player.setSymmetryLineRange (state.getProperty (idSymmetryLineLow, 0.1f), state.getProperty (idSymmetryLineHigh, 0.9f));
        player.setSymmetryLineStep (state.getProperty (idSymmetryLineStep, CalibrationPlayer::defaultLineStepShare));
        player.setSymmetryLineOn (state.getProperty (idSymmetryLineOn, false));
        player.setSymmetryLineAcross (state.getProperty (idSymmetryLineAcross, false));
        player.setSymmetryLineOffset (state.getProperty (idSymmetryLineOffset, 0.5f));
        player.setSymmetryLineTilt (state.getProperty (idSymmetryLineTilt, 0.0f));
        player.setSymmetryLineCircle (state.getProperty (idSymmetryLineCircle, false));
        player.setSymmetryLineWave (state.getProperty (idSymmetryLineWave, false));
        player.setSymmetryLineRect (state.getProperty (idSymmetryLineRect, false));
        player.setSymmetryZigzagLevels (state.getProperty (idZigzagFirstDb, 0.0f), state.getProperty (idZigzagSecondDb, 0.0f));
        player.setSymmetryLineZigzag (state.getProperty (idSymmetryLineZigzag, false));
        player.setSymmetryRect (state.getProperty (idRectX, 0.5f), state.getProperty (idRectY, 0.5f), state.getProperty (idRectWidth, 0.3f), state.getProperty (idRectHeight, 0.3f));
        player.setSymmetryWaveTeeth (state.getProperty (idWaveTeeth, CalibrationPlayer::defaultWaveTeeth));
        player.setSymmetryWaveSwing (state.getProperty (idWaveSwing, CalibrationPlayer::defaultWaveSwing));
        player.setSymmetryCircle (state.getProperty (idCircleX, 0.5f), state.getProperty (idCircleY, 0.5f), state.getProperty (idCircleRadius, 0.25f));
        player.setRadial (state.getProperty (idRadialCount, CalibrationPlayer::defaultRadialCount), state.getProperty (idRadialRadius, CalibrationPlayer::defaultRadialRadius),
                          state.getProperty (idRadialAngle, CalibrationPlayer::defaultRadialAngle));
        player.setSymmetryPair (state.getProperty (idPairX, CalibrationPlayer::defaultPairX), state.getProperty (idPairY, CalibrationPlayer::defaultPairY),
                                state.getProperty (idPairWidth, CalibrationPlayer::defaultPairWidth), state.getProperty (idPairHeight, CalibrationPlayer::defaultPairHeight));
        player.setSymmetry (state.getProperty (idSymmetryWidth, CalibrationPlayer::defaultSymmetrySide),
                            state.getProperty (idSymmetryHeight, CalibrationPlayer::defaultSymmetrySide));
        player.setSymmetryEdgeDots (state.getProperty (idSymmetryAcrossDots, CalibrationPlayer::defaultEdgeDots),
                                    state.getProperty (idSymmetryUpDots, CalibrationPlayer::defaultEdgeDots));
        player.setSymmetryEdgeNearest (state.getProperty (idSymmetryEdgeNearest, false));
        player.setSymmetryPosition (state.getProperty (idSymmetryX, 0.5f), state.getProperty (idSymmetryY, 0.5f));
        player.setSymmetryParallel (state.getProperty (idSymmetryParallel, false));
        player.setSymmetryRounds (state.getProperty (idSymmetryRounds, false));
        player.setSymmetryRoundsDb (state.getProperty (idSymmetryRoundsDb, CalibrationPlayer::defaultRoundsDb));
        player.setSymmetrySlow (state.getProperty (idSymmetrySlow, false));
        player.setSymmetrySlowRelease (state.getProperty (idSymmetrySlowRelease, CalibrationPlayer::defaultSlowRelease));
        player.setSymmetryLineHits (state.getProperty (idSymmetryLineHits, 1));
        player.setSymmetryLinePerDot (state.getProperty (idSymmetryLinePerDot, false));
        player.setLineTravelOn (state.getProperty (idLineTravelOn, false));
        player.setStreamsOn (state.getProperty (idStreamsOn, true));
        player.setStreamOverlap (state.getProperty (idStreamOverlap, CalibrationPlayer::defaultStreamOverlap));
        player.setStreamFlutter (state.getProperty (idStreamFlutter, false));
        player.setStreamFrozen (state.getProperty (idStreamFrozen, false));
        player.setLineCorners (state.getProperty (idLineCornersOn, false), state.getProperty (idLineCornersGap, CalibrationPlayer::defaultLineCornersGap));
        player.setCircleTravelOn (state.getProperty (idCircleTravelOn, true));
        player.setSquareTravelOn (state.getProperty (idSquareTravelOn, true));
        player.setLineTravelPath ({ state.getProperty (idLineTravelX1, 0.3f), state.getProperty (idLineTravelY1, 0.5f),
                                    state.getProperty (idLineTravelX2, 0.7f), state.getProperty (idLineTravelY2, 0.5f) });
        player.setLineTravelStep (state.getProperty (idLineTravelStep, CalibrationPlayer::defaultLineTravelStep));
        player.setFiveSpreadDb (state.getProperty (idFiveSpreadDb, CalibrationPlayer::defaultFiveSpreadDb));
        player.setSymmetryParallelGap (state.getProperty (idSymmetryParallelGap, CalibrationPlayer::defaultParallelGap));
        player.setGridBackDb (state.getProperty (idGridBackDb, CalibrationPlayer::defaultGridBackDb));
        player.setGridRotation (state.getProperty (idGridRotation, 0.0f));
        player.setGridAspect (state.getProperty (idGridAspect, 1.0f));
        player.setGridCellSize (state.getProperty (idGridCellSize, CalibrationPlayer::defaultGridCellSize));
        player.setSquarePathLevels (state.getProperty (idSquarePathStartDb, 0.0f), state.getProperty (idSquarePathEndDb, 0.0f));
        if ((bool) state.getProperty (idSquarePathOn, false) != player.isSquarePathOn())
            player.setSquarePathOn (state.getProperty (idSquarePathOn, false));
        player.setHeightSpacing (getHeightSpacing (state));
        player.setRange (state.getProperty (idRangeLow, CalibrationPlayer::defaultRangeLow), state.getProperty (idRangeHigh, CalibrationPlayer::defaultRangeHigh),
                         state.getProperty (idRangeMiddle, CalibrationPlayer::defaultRangeMiddle));
        player.setPanSpacing ((CalibrationPlayer::PanSpacing) juce::jlimit (0, 2, (int) state.getProperty (idPanSpacing, 0)));
        player.setPanLaw ((CalibrationPlayer::PanLaw) juce::jlimit (0, 2, (int) state.getProperty (idPanLaw, 0)));
        player.setHeightPins (state.getProperty (idHeightsPinned, false), state.getProperty (idHeightLow, CalibrationPlayer::defaultPinLow),
                              state.getProperty (idHeightHigh, CalibrationPlayer::defaultPinHigh));
    }

    /// Range mode's range, and the middle's share of it, saved as the player has them
    inline void setRange (juce::ValueTree state, CalibrationPlayer& player, float low, float high, float middle)
    {
        player.setRange (low, high, middle);
        state.setProperty (idRangeLow, player.getRangeLow(), nullptr);
        state.setProperty (idRangeHigh, player.getRangeHigh(), nullptr);
        state.setProperty (idRangeMiddle, player.getRangeMiddle(), nullptr);
    }

    inline void setPanSpacing (juce::ValueTree state, CalibrationPlayer& player, CalibrationPlayer::PanSpacing spacing)
    {
        state.setProperty (idPanSpacing, (int) spacing, nullptr);
        player.setPanSpacing (spacing);
    }

    inline void setPanLaw (juce::ValueTree state, CalibrationPlayer& player, CalibrationPlayer::PanLaw law)
    {
        state.setProperty (idPanLaw, (int) law, nullptr);
        player.setPanLaw (law);
    }

    /// Pins the bottom and top heights to these frequencies, or lets them go, and saves it as the player has it
    inline void setHeightPins (juce::ValueTree state, CalibrationPlayer& player, bool shouldPin, float low, float high)
    {
        player.setHeightPins (shouldPin, low, high);
        const auto heights = player.getHeights();
        state.setProperty (idHeightsPinned, heights.pinned, nullptr);
        state.setProperty (idHeightLow, heights.low, nullptr);
        state.setProperty (idHeightHigh, heights.high, nullptr);
    }

    inline void setHeightSpacing (juce::ValueTree state, CalibrationPlayer& player, CalibrationPlayer::HeightSpacing spacing)
    {
        state.setProperty (idHeightSpacing, (int) spacing, nullptr);
        player.setHeightSpacing (spacing);
    }

    /// Saves the square as the player has it, once it's kept it on the field
    inline void setSquare (juce::ValueTree state, CalibrationPlayer& player, CalibrationPlayer::Square square)
    {
        player.setSquare (square);
        square = player.getSquare();
        state.setProperty (idSquareSize, square.size, nullptr);
        state.setProperty (idSquareX, square.x, nullptr);
        state.setProperty (idSquareY, square.y, nullptr);
        state.setProperty (idSquareWidth, square.width, nullptr);
        state.setProperty (idSquareHeight, square.height, nullptr);
        state.setProperty (idSquareLine, square.line, nullptr);
        state.setProperty (idSquareLength, square.length, nullptr);
        state.setProperty (idSquareDirX, square.dirX, nullptr);
        state.setProperty (idSquareDirY, square.dirY, nullptr);
        state.setProperty (idSquareDirZ, square.dirZ, nullptr);
    }

    inline void setSpotFrequency (juce::ValueTree state, CalibrationPlayer& player, int index, float frequency)
    {
        frequency = juce::jlimit (minFrequency, maxFrequency, frequency);
        state.setProperty (frequencyId (index), frequency, nullptr);
        player.setSpot (index, frequency);
    }

    inline void setMode (juce::ValueTree state, CalibrationPlayer& player, CalibrationPlayer::Mode mode)
    {
        state.setProperty (idMode, (int) mode, nullptr);
        apply (state, player);
    }

    /// Changing how many spots spreads the new set evenly (in octaves) between the lowest and highest
    inline void setSpotCount (juce::ValueTree state, CalibrationPlayer& player, int count)
    {
        count = juce::jlimit (2, CalibrationPlayer::maxSpots, count);
        const int oldCount = getSpotCount (state);
        float low = maxFrequency, high = minFrequency;
        for (int i = 0; i < oldCount; ++i)
        {
            low = std::min (low, getSpotFrequency (state, i));
            high = std::max (high, getSpotFrequency (state, i));
        }
        if (high <= low * 1.01f)
            high = std::min (maxFrequency, low * 25.0f);

        state.setProperty (idSpotCount, count, nullptr);
        for (int i = 0; i < count; ++i)
            setSpotFrequency (state, player, i, low * std::pow (high / low, (float) i / (float) (count - 1)));
        apply (state, player);
    }

    inline void setPanRange (juce::ValueTree state, CalibrationPlayer& player, float low, float high)
    {
        state.setProperty (idPanLow, juce::jlimit (-1.0f, 1.0f, low), nullptr);
        state.setProperty (idPanHigh, juce::jlimit (-1.0f, 1.0f, high), nullptr);
        player.setPanRange (low, high);
    }

    inline void setPanSteps (juce::ValueTree state, CalibrationPlayer& player, int steps)
    {
        state.setProperty (idPanSteps, steps, nullptr);
        player.setPanSteps (steps);
    }

    inline juce::String describePan (float pan)
    {
        const int amount = juce::roundToInt (std::abs (pan) * 100.0f);
        if (amount == 0)
            return "Centre";
        return (pan < 0 ? "L " : "R ") + juce::String (amount);
    }

    inline juce::String describePanRange (juce::Range<float> range)
    {
        if (range.getLength() < 0.005f)
            return describePan (range.getStart());
        return describePan (range.getStart()) + " to " + describePan (range.getEnd());
    }
}
