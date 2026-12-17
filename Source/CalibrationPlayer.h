/*
  ==============================================================================

    CalibrationPlayer.h

    Plays pink noise bursts at each position of a grid, in reading order: left to
    right, top to bottom. Columns are where the sound is between the ears. Rows set
    where the sound starts: n rows draw n lines across 20 Hz to 20 kHz, evenly in
    octaves, cutting it into n + 1 sections, and each row's steep high-pass sits on
    one of those lines, the lowest line for the bottom row. So with 3 rows the cuts
    are at about 112 Hz, 632 Hz and 3.6 kHz. Each burst starts fast and dies away
    slowly, so its tail overlaps the next one.

    With a depth above 1, each row plays that many times before the next row does, a level louder
    each time, in even steps from the floor up to full level: depth 3 with a floor of -20 dB plays
    a row at -20, then at -10, then at 0 dB, and then the next row starts from -20. With repeats
    above 1, the row plays that many times at each of those levels before going up one. The depth
    can work on each dot, or on the whole cycle of them, instead of on each row.

    The noise falls 4.5 dB an octave (pink falls 3), and so do the bursts' bottom edges from one
    burst to the next: every burst is the same noise, cut off lower or higher.

    If some positions are selected, only those play.

    In spots mode it plays 2 to 4 spots instead of the grid, which you place on the EQ
    graph. Each spot plays from its own frequency (a sharp low cut) up to 20 kHz. They
    share a pan range: with more than one pan step, each spot plays at that many
    positions across it, left to right, before the next spot plays.

    In line mode a sine glides along a straight line you draw on the field (across is pan, up is its frequency):
    a point travels back and forth along it, end to end in the sweep time, the sine always sounding where it is,
    and each noise burst plays under it at its pan. Held, it's one noise gliding along the line.

    Constant plays everything that would play in turn all at once instead, as steady noise with no
    envelope: each position its own noise, held until it stops.

    The setters can be called from any thread; process() is for the audio thread.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <set>
#include "FilterDesign.h"

class CalibrationPlayer
{
public:
    static constexpr int maxRows = 24;
    static constexpr int maxColumns = 36;
    static constexpr int maxGridPositions = 2 * maxRows * maxColumns; // both layers
    static constexpr int defaultRows = 3;
    static constexpr int defaultColumns = 5;
    static constexpr int maxDepth = 5;
    static constexpr float minRate = 0.5f, maxRate = 128.0f, defaultRate = 2.5f; // bursts per second
    static constexpr float maxReleaseMs = 3000.0f, defaultReleaseMs = 1500.0f; // how long a burst takes to fade out (by 60 dB)
    static constexpr float maxAttackMs = 200.0f, defaultAttackMs = 4.0f; // how long a burst takes to reach full level
    static constexpr int maxSpots = 4;
    static constexpr int maxPanSteps = 5;

    enum class Mode { grid = 0, spots = 1, square = 2, sequence = 3, range = 4, line = 5, points = 6, triangle = 7, angle = 8, finder = 9, checker = 10, bands = 11 }; // points: a sequence too, 3 points' own

    /// Range mode: a range you choose, split into a bottom, a middle and a top, each a sharp band (48 dB an
    /// octave at both edges), played top to bottom, round and round, so everything it plays is inside the range.
    /// The middle takes this share of the range, in octaves, in the middle of it; the top and the bottom split
    /// what's left. It shares the spots' pan range and pan steps: each band plays at that many positions across
    /// it, left to right, before the next.
    static constexpr float defaultRangeLow = 100.0f, defaultRangeHigh = 10000.0f, defaultRangeMiddle = 0.5f;
    static constexpr float minRangeMiddle = 0.05f, maxRangeMiddle = 0.95f;
    void setRange (float low, float high, float middle)
    {
        low = juce::jlimit (20.0f, 20000.0f, low);
        high = juce::jlimit (20.0f, 20000.0f, high);
        rangeLow = std::min (low, high);
        rangeHigh = std::max (std::max (low, high), std::min (low, high) * 1.01f);
        rangeMiddle = juce::jlimit (minRangeMiddle, maxRangeMiddle, middle);
    }
    float getRangeLow() const    { return rangeLow.load(); }
    float getRangeHigh() const   { return rangeHigh.load(); }
    float getRangeMiddle() const { return rangeMiddle.load(); }

    /// The three bands' edges, from the bottom up: the range's bottom, the middle's bottom, its top, the range's top
    static std::array<double, 4> rangeEdges (double low, double high, double middle)
    {
        const double outside = 0.5 * (1.0 - middle) * std::log2 (high / low); // each of the top and bottom, in octaves
        return { low, low * std::pow (2.0, outside), high * std::pow (2.0, -outside), high };
    }

    /// Sequence mode: a list of bursts to play in order, round and round, each wherever it's put. The guided
    /// calibration plays its arrangements this way.
    struct SequenceBurst
    {
        float pan = 0.5f;      // 0 left, 1 right
        double cutoff = 0.0;   // low cut in Hz: 20 or under is none
        float levelDb = 0.0f;  // under the volume
    };
    static constexpr int maxSequenceLength = 128;

    /// Message thread. It starts from the first burst, and the count of bursts played starts again.
    /// Not restarting, with as many bursts as before, it goes on from where it was, the bursts moved
    void setSequence (const std::vector<SequenceBurst>& bursts, bool restart = true)
    {
        const int length = std::min ((int) bursts.size(), maxSequenceLength);
        if (! restart && length == sequenceLength.load())
        {
            for (int i = 0; i < length; ++i)
            {
                sequencePan[(size_t) i] = bursts[(size_t) i].pan;
                sequenceCutoff[(size_t) i] = bursts[(size_t) i].cutoff;
                sequenceLevelDb[(size_t) i] = bursts[(size_t) i].levelDb;
            }
            return;
        }
        sequenceLength = 0; // nothing plays from a half-written list
        for (int i = 0; i < length; ++i)
        {
            sequencePan[(size_t) i] = bursts[(size_t) i].pan;
            sequenceCutoff[(size_t) i] = bursts[(size_t) i].cutoff;
            sequenceLevelDb[(size_t) i] = bursts[(size_t) i].levelDb;
        }
        ++sequenceGeneration;
        sequenceLength = length;
    }

    /// Streams (3 points and Triangle): each point has a noise and a filter of its own that never stop, so the filter's
    /// always settled, and the sequence only opens a smooth window on each in turn. Off, each hit is a new burst.
    static constexpr int maxStreams = 64;
    static constexpr float minStreamOverlap = 1.0f, maxStreamOverlap = 4.0f, defaultStreamOverlap = 2.0f;
    void setStreamsOn (bool on) { streamsOn = on; }
    bool isStreamsOn() const noexcept { return streamsOn.load(); }
    /// How long a point's window is, in turns: 1 ends as the next begins, 2 has each fading out as the next fades in
    void setStreamOverlap (float turns) { streamOverlap = juce::jlimit (minStreamOverlap, maxStreamOverlap, turns); }
    float getStreamOverlap() const noexcept { return streamOverlap.load(); }
    /// Flutter: every point sounds at once, each swelling and fading at a rate of its own, so they're heard apart
    void setStreamFlutter (bool on) { streamFlutter = on; }
    bool isStreamFlutter() const noexcept { return streamFlutter.load(); }
    /// Frozen: a point's noise is the same stretch of noise every time its window opens
    void setStreamFrozen (bool on) { streamFrozen = on; }
    bool isStreamFrozen() const noexcept { return streamFrozen.load(); }
    bool streamsPlay (Mode modeNow) const noexcept
    {
        return (modeNow == Mode::points || modeNow == Mode::triangle || modeNow == Mode::angle) && streamsOn.load() && sequenceLength.load() > 0 && sequenceLength.load() <= maxStreams;
    }

    /// How many bursts of the sequence set last have started
    int getSequenceBurstsPlayed() const
    {
        const auto progress = sequenceProgress.load();
        return (int) (progress >> 32) == sequenceGeneration.load() ? (int) (progress & 0xffffffff) : 0;
    }

    float getFloorDb() const { return floorDb.load(); }

    /// How positions across are spaced between your left ear and your right, in the grid, Drag mode and the
    /// guided arrangements (on the graph, the pan range is your own). Even is the usual; centre bunches them
    /// towards the middle, where hearing's sharpest, and sides bunches them out towards the ears.
    enum class PanSpacing { even = 0, centre = 1, sides = 2 };

    /// How a position becomes a level in each ear. Power keeps the two ears' power the same all the way across
    /// (the middle is 3 dB down in each). Linear is a straight crossfade, so the middle is 6 dB down and sounds
    /// quieter. Decibels makes every step across the same number of dB between the ears, up to maxPanDb at the
    /// ends, so even hard left is still faintly in the right ear.
    enum class PanLaw { power = 0, linear = 1, decibels = 2 };
    static constexpr float maxPanDb = 30.0f;

    void setPanSpacing (PanSpacing spacing) { panSpacing = juce::jlimit (0, 2, (int) spacing); }
    PanSpacing getPanSpacing() const        { return (PanSpacing) panSpacing.load(); }
    void setPanLaw (PanLaw law)             { panLaw = juce::jlimit (0, 2, (int) law); }
    PanLaw getPanLaw() const                { return (PanLaw) panLaw.load(); }

    /// Where an evenly spaced position (0 left, 1 right) goes with this spacing. The ends and the middle stay put.
    static float spacedPan (float pan, PanSpacing spacing)
    {
        const float across = juce::jlimit (-1.0f, 1.0f, 2.0f * pan - 1.0f);
        const float power = spacing == PanSpacing::centre ? 2.0f : spacing == PanSpacing::sides ? 0.5f : 1.0f;
        return 0.5f * (1.0f + std::copysign (std::pow (std::abs (across), power), across));
    }

    /// The left and right gains for a position (0 left, 1 right)
    static std::pair<float, float> panGains (float pan, PanLaw law)
    {
        pan = juce::jlimit (0.0f, 1.0f, pan);
        if (law == PanLaw::linear)
            return { 1.0f - pan, pan };
        if (law == PanLaw::decibels)
        {
            const float ratio = juce::Decibels::decibelsToGain ((2.0f * pan - 1.0f) * maxPanDb); // right over left
            const float left = 1.0f / std::sqrt (1.0f + ratio * ratio);
            return { left, ratio * left };
        }
        return { std::cos (pan * juce::MathConstants<float>::halfPi), std::sin (pan * juce::MathConstants<float>::halfPi) };
    }

    /// How the low cuts are spaced between 20 Hz and 20 kHz, wherever they're worked out from a height: the
    /// grid's rows, Drag mode's field and the guided arrangements. (On the graph, you put them where you like.)
    /// Octaves is the usual; hertz is each step the same number of Hz, so nearly everything's high; mels, roughly
    /// how pitch is heard, is between the two.
    enum class HeightSpacing { octaves = 0, mels = 1, hertz = 2 };

    static constexpr float defaultPinLow = 100.0f, defaultPinHigh = 10000.0f;

    /// A band pass on top of whatever's playing, in every mode: a sharp low cut and a sharp low-pass (8th-order
    /// Butterworth each, like a burst's own cuts) on all the calibration sounds together. At minHighPass the low
    /// cut is off, and at maxLowPass the low-pass is.
    static constexpr float minHighPass = 20.0f, minLowPass = 20.0f, maxLowPass = 20000.0f;
    void setLowPass (float frequency)  { lowPass = juce::jlimit (minLowPass, maxLowPass, frequency); }
    float getLowPass() const           { return lowPass.load(); }
    bool isLowPassing() const          { return lowPass.load() < maxLowPass - 0.5f; }
    void setHighPass (float frequency) { highPass = juce::jlimit (minHighPass, maxLowPass, frequency); }
    float getHighPass() const          { return highPass.load(); }
    bool isHighPassing() const         { return highPass.load() > minHighPass + 0.05f; }

    /// Where each burst's top is. Fixed: the low pass above, the same for every burst (off, at 20 kHz), with the
    /// burst's height its low cut. Octaves and mels: each burst is a band that wide, centred on its height, so the
    /// whole band moves with it: the lowest ones' low cuts can be under 20 Hz (none at all), and their tops come
    /// down with them; the highest ones' tops can be over 20 kHz. A band so many mels wide is narrow in octaves
    /// up high and wide down low, as pitch is heard.
    /// Slide (the default): one window as wide as the whole range of heights, slid up and down it by the height,
    /// evenly in the heights' spacing. Halfway, it's everything; below, its top comes down and it's the low end
    /// of the spectrum, a sliver of it at the very bottom; above, its bottom goes up, so the highest is a sliver
    /// of the top. The low cut and the high cut are one sound moving up and down.
    ///
    /// Tilt: no cuts at all, but the slope. The middle height is the noise as it is (-4.5 dB an octave, full
    /// spectrum); lower, it falls faster, still as loud at 20 Hz, so it's darker and quieter; higher, it falls
    /// slower (or rises), still as loud at 20 kHz, so it's brighter and quieter. The ends of the heights are
    /// maxTilt dB an octave either way.
    enum class TopEdge { fixed = 0, octaves = 1, mels = 2, segments = 3, window = 4, tilt = 5 };
    static constexpr float minTilt = 0.5f, maxTiltDbPerOctave = 12.0f, defaultTilt = 6.0f;

    /// Slide's window, as a share of the range of heights: 1 is all of it. Narrower, the middle height is a band
    /// round the middle rather than everything, and the ends are smaller slivers; wider, more of each end plays.
    static constexpr float minWindowWidth = 0.05f, maxWindowWidth = 2.0f, defaultWindowWidth = 1.0f;
    void setWindowWidth (float share) { windowWidth = juce::jlimit (minWindowWidth, maxWindowWidth, share); }
    float getWindowWidth() const      { return windowWidth.load(); }
    void setTiltRange (float dbPerOctave) { tiltRange = juce::jlimit (minTilt, maxTiltDbPerOctave, dbPerOctave); }
    float getTiltRange() const            { return tiltRange.load(); }

    /// A tilt of the slope by this many dB an octave from 20 Hz to 20 kHz, as a cascade of one shelf an octave: a
    /// steeper fall (negative) keeps 20 Hz where it was, and a shallower one (positive) keeps 20 kHz.
    static constexpr int tiltSections = 10;
    static std::array<FilterDesign::Biquad, tiltSections> tiltFilter (double dbPerOctave, double sampleRate)
    {
        std::array<FilterDesign::Biquad, tiltSections> sections;
        const double octaves = std::log2 (1000.0), each = octaves / tiltSections;
        for (int k = 0; k < tiltSections; ++k)
        {
            const double frequency = std::min (20.0 * std::pow (2.0, each * (k + 0.5)), FilterDesign::maxFrequency (sampleRate) * 0.95);
            sections[(size_t) k] = dbPerOctave < 0.0 ? FilterDesign::design (Band::Shape::highShelf, frequency, dbPerOctave * each, 0.6, sampleRate)
                                                     : FilterDesign::design (Band::Shape::lowShelf, frequency, -dbPerOctave * each, 0.6, sampleRate);
        }

        // The shelves' edges leak a little onto the end that's held: put it back exactly where it was
        const double pivot = dbPerOctave < 0.0 ? 20.0 : std::min (20000.0, sampleRate * 0.45);
        double error = 0.0;
        for (const auto& section : sections)
            error += FilterDesign::magnitudeDb (section, pivot, sampleRate);
        const double correction = juce::Decibels::decibelsToGain (-error);
        sections[0].b0 *= correction;
        sections[0].b1 *= correction;
        sections[0].b2 *= correction;
        return sections;
    }
    struct BandEdges { double low = 0.0, top = 0.0; }; // a burst's low cut and top: 0 for either is none
    /// Up to the whole range: 10 octaves, or about 3800 mels, from 20 Hz is 20 kHz
    static constexpr float minBandOctaves = 0.25f, maxBandOctaves = 10.0f, defaultBandOctaves = 2.0f;
    static constexpr float minBandMels = 50.0f, maxBandMels = 3800.0f, defaultBandMels = 500.0f;
    void setTopEdge (TopEdge edge)          { topEdge = juce::jlimit (0, 5, (int) edge); }

    TopEdge getTopEdge() const              { return (TopEdge) topEdge.load(); }
    void setBandOctaves (float octaves)     { bandOctaves = juce::jlimit (minBandOctaves, maxBandOctaves, octaves); }
    float getBandOctaves() const            { return bandOctaves.load(); }
    void setBandMels (float mels)           { bandMels = juce::jlimit (minBandMels, maxBandMels, mels); }
    float getBandMels() const               { return bandMels.load(); }

    /// A burst's low cut and top for its height's frequency: 0 for either means it hasn't one (it's under 20 Hz,
    /// or over 20 kHz). Fixed is the height's frequency as the low cut, and no top of its own.
    ///
    /// As a band, the heights reach further than the bottom and top (`bottom` and `top`, the heights' own range)
    /// by half the band's width each way: the bottom of the range is where the band's top is the bottom
    /// frequency, so the lowest bursts are only their lowest frequencies, and the top of the range is where the
    /// band's low cut is the top frequency. A height between is the same way along, in octaves or mels.
    static BandEdges bandEdges (double frequency, TopEdge edge, float octaves, float mels, double bottom = 20.0, double top = 20000.0,
                                HeightSpacing spacing = HeightSpacing::octaves, float windowWidth = 1.0f)
    {
        if (edge == TopEdge::fixed || edge == TopEdge::segments || edge == TopEdge::tilt)
            return { frequency > 20.0 ? frequency : 0.0, 0.0 };

        // In octaves, mels or Hz: the band's own measure, or for a window, the heights'
        enum class Unit { octaves, mels, hertz };
        const auto unit = edge == TopEdge::octaves ? Unit::octaves : edge == TopEdge::mels ? Unit::mels
                        : spacing == HeightSpacing::mels ? Unit::mels : spacing == HeightSpacing::hertz ? Unit::hertz : Unit::octaves;
        auto toUnit = [unit] (double f) { return unit == Unit::octaves ? std::log2 (std::max (1.0e-6, f)) : unit == Unit::mels ? toMels (std::max (0.0, f)) : f; };
        auto fromUnit = [unit] (double u) { return unit == Unit::octaves ? std::pow (2.0, u) : unit == Unit::mels ? fromMels (u) : u; };

        const double low = toUnit (bottom), high = toUnit (std::max (top, bottom * 1.001));
        const double width = edge == TopEdge::window ? (high - low) * (double) windowWidth : edge == TopEdge::octaves ? (double) octaves : (double) mels;
        const double along = juce::jlimit (0.0, 1.0, (toUnit (juce::jlimit (bottom, top, frequency)) - low) / (high - low));
        const double centre = (low - 0.5 * width) + along * (high - low + width);

        BandEdges edges;
        edges.low = fromUnit (centre - 0.5 * width);
        edges.top = fromUnit (centre + 0.5 * width);
        if (edges.low <= 20.5) // (a hair over, from rounding, is still none)
            edges.low = 0.0;
        if (edges.top >= 19999.0)
            edges.top = 0.0;
        return edges;
    }

    /// A band of the width set, centred on a frequency (for spots, whose frequencies are where you put them)
    BandEdges bandEdgesAround (double frequency) const
    {
        const auto edge = getTopEdge();
        if (edge == TopEdge::fixed || edge == TopEdge::segments || edge == TopEdge::window || edge == TopEdge::tilt)
            return bandEdges (frequency, TopEdge::fixed, 0.0f, 0.0f); // a spot's just its own low cut
        const double centre = std::max (20.0, frequency);
        BandEdges edges;
        if (edge == TopEdge::octaves)
        {
            edges.low = centre * std::pow (2.0, -0.5 * (double) getBandOctaves());
            edges.top = centre * std::pow (2.0, 0.5 * (double) getBandOctaves());
        }
        else
        {
            edges.low = fromMels (toMels (centre) - 0.5 * (double) getBandMels());
            edges.top = fromMels (toMels (centre) + 0.5 * (double) getBandMels());
        }
        if (edges.low <= 20.0) edges.low = 0.0;
        if (edges.top >= 20000.0) edges.top = 0.0;
        return edges;
    }

    /// Everything about the heights: how they're spaced, and between what. Unpinned, they're between 20 Hz and
    /// 20 kHz with room left at both ends (three rows are a quarter, a half and three quarters of the way up).
    /// Pinned, the bottom is exactly `low` and the top exactly `high`, with the rest spaced between them.
    struct Heights
    {
        HeightSpacing spacing;
        bool pinned;
        float low, high;

        Heights (HeightSpacing spacingToUse = HeightSpacing::octaves) : spacing (spacingToUse), pinned (false), low (defaultPinLow), high (defaultPinHigh) {}
        Heights (HeightSpacing spacingToUse, float lowToUse, float highToUse) : spacing (spacingToUse), pinned (true), low (lowToUse), high (highToUse) {}

        bool operator== (const Heights& other) const { return spacing == other.spacing && pinned == other.pinned && low == other.low && high == other.high; }
        bool operator!= (const Heights& other) const { return ! (*this == other); }

        double bottom() const { return pinned ? (double) low : 20.0; }
        double top() const    { return pinned ? (double) high : 20000.0; }
    };

    void setHeightSpacing (HeightSpacing spacing) { heightSpacing = juce::jlimit (0, 2, (int) spacing); }
    HeightSpacing getHeightSpacing() const        { return (HeightSpacing) heightSpacing.load(); }

    /// Pins the bottom and top heights to these frequencies (the lower of the two is the bottom), or lets them go
    void setHeightPins (bool shouldPin, float low, float high)
    {
        low = juce::jlimit (20.0f, 20000.0f, low);
        high = juce::jlimit (20.0f, 20000.0f, high);
        pinLow = std::min (low, high);
        pinHigh = std::max (low, high);
        heightsPinned = shouldPin;
    }

    Heights getHeights() const
    {
        Heights heights (getHeightSpacing());
        heights.pinned = heightsPinned.load();
        heights.low = pinLow.load();
        heights.high = pinHigh.load();
        return heights;
    }

    static double toMels (double frequency) { return 2595.0 * std::log10 (1.0 + frequency / 700.0); }
    static double fromMels (double mels)    { return 700.0 * (std::pow (10.0, mels / 2595.0) - 1.0); }

    /// The frequency a fraction of the way up from the bottom to the top (20 Hz to 20 kHz unless they're pinned)
    static double frequencyAtHeight (double fraction, const Heights& heights = Heights())
    {
        fraction = juce::jlimit (0.0, 1.0, fraction);
        const double low = heights.bottom(), high = heights.top();
        if (heights.spacing == HeightSpacing::hertz)
            return low + (high - low) * fraction;
        if (heights.spacing == HeightSpacing::mels)
            return fromMels (toMels (low) + (toMels (high) - toMels (low)) * fraction);
        return low * std::pow (high / low, fraction);
    }

    /// And back: how far up from the bottom to the top a frequency is
    static double heightOfFrequency (double frequency, const Heights& heights = Heights())
    {
        const double low = heights.bottom(), high = heights.top();
        if (high <= low)
            return 0.0;
        frequency = juce::jlimit (low, high, frequency);
        if (heights.spacing == HeightSpacing::hertz)
            return (frequency - low) / (high - low);
        if (heights.spacing == HeightSpacing::mels)
            return (toMels (frequency) - toMels (low)) / (toMels (high) - toMels (low));
        return std::log (frequency / low) / std::log (high / low);
    }

    /// The low cut for a height from -1 (the grid's bottom row of three) to 1 (its top row), and anywhere between
    static double cutoffForHeight (float height, const Heights& heights = Heights())
    {
        return frequencyAtHeight (heights.pinned ? (1.0 + (double) height) / 2.0 : (2.0 + (double) height) / 4.0, heights);
    }

    /// Square mode: a square of 2 x 2 or 3 x 3 dots that you put anywhere on a field. Across the field is from
    /// your left ear to your right; up it is the low cut, from none at the bottom to 20 kHz at the top. All of
    /// these are fractions of the field: (0, 0) is its bottom left.
    ///
    /// Or, as a line, three dots on a straight line through its centre that you turn about in three dimensions:
    /// its two ends and its middle. Where they are on the field is where they play, and how near you they've
    /// turned is how loud: nearer is louder, farther quieter, and its middle is just as loud however it's turned.
    struct Square
    {
        int size = 3;                    // dots along each side
        float x = 0.5f, y = 0.5f;        // its centre
        float width = 0.5f, height = 0.5f;
        bool line = false;               // a line of three dots instead
        float length = 0.6f;             // the line's, end to end, in the field's own units
        float dirX = 1.0f, dirY = 0.0f, dirZ = 0.0f; // which way it points, from its first end to its last: z is toward you

        /// How many dots it has
        int count() const { return line ? 3 : size * size; }

        /// Where a dot is on the field, in reading order from the top left; on a line, its first end, its middle, then its last end
        juce::Point<float> dot (int position) const
        {
            if (line)
            {
                const float along = 0.5f * length * (float) (juce::jlimit (0, 2, position) - 1);
                return { x + dirX * along, y + dirY * along };
            }
            const int row = position / size, column = position % size;
            const float across = size > 1 ? (float) column / (float) (size - 1) - 0.5f : 0.0f;
            const float down = size > 1 ? (float) row / (float) (size - 1) - 0.5f : 0.0f;
            return { x + across * width, y - down * height };
        }

        /// How near you a dot is, in the field's units: 0 for its middle (and every dot of a square), up to half its length toward you
        float depth (int position) const { return line ? 0.5f * length * dirZ * (float) (juce::jlimit (0, 2, position) - 1) : 0.0f; }

        /// A dot's low cut, in Hz: 20 Hz at the bottom of the field, which is none at all, to 20 kHz at the top
        static double cutoffAt (float fieldY, const Heights& heights = Heights()) { return frequencyAtHeight ((double) fieldY, heights); }
    };
    static constexpr float minSquareSide = 0.08f;
    /// How much louder a line's dot is for each of the field's widths it's turned toward you (and quieter away)
    static constexpr float depthDbPerField = 18.0f;

    /// Line mode's line, on the field as Drag mode's square is: (0, 0) the bottom left, (1, 1) the top right
    struct Line
    {
        float x1 = 0.15f, y1 = 0.25f, x2 = 0.85f, y2 = 0.75f;
        juce::Point<float> start() const { return { x1, y1 }; }
        juce::Point<float> end() const   { return { x2, y2 }; }
        /// The point this far along it, 0 at its start and 1 at its end
        juce::Point<float> at (float along) const { return start() + (end() - start()) * along; }
        bool operator== (const Line& other) const { return x1 == other.x1 && y1 == other.y1 && x2 == other.x2 && y2 == other.y2; }
    };
    /// Kept on the field
    void setLine (Line line)
    {
        lineX1 = juce::jlimit (0.0f, 1.0f, line.x1);
        lineY1 = juce::jlimit (0.0f, 1.0f, line.y1);
        lineX2 = juce::jlimit (0.0f, 1.0f, line.x2);
        lineY2 = juce::jlimit (0.0f, 1.0f, line.y2);
    }
    Line getLine() const { return { lineX1.load(), lineY1.load(), lineX2.load(), lineY2.load() }; }

    /// Or a shape the point goes round instead: a triangle (1), a square (2) or a circle (3), regular as it's seen, its centre the
    /// line's middle and its first corner the line's end, so moving that end about the middle turns and resizes it
    void setLineShape (int shape)     { lineShape = juce::jlimit (0, 3, shape); }
    int getLineShape() const noexcept { return lineShape.load(); }
    int getLineShapeCorners() const noexcept { const int shape = lineShape.load(); return shape == 1 ? 3 : shape == 2 ? 4 : shape == 3 ? 96 : 0; } // a circle (3) as many short sides
    juce::Point<float> lineShapeCorner (int corner) const noexcept
    {
        const auto line = getLine();
        const int corners = std::max (1, getLineShapeCorners());
        const float aspect = std::max (0.01f, gridAspect.load()); // the field's width for its height, as it's shown
        const auto centre = (line.start() + line.end()) * 0.5f;
        const juce::Point<float> arm ((line.x2 - centre.x) * aspect, line.y2 - centre.y);
        const float angle = juce::MathConstants<float>::twoPi * (float) corner / (float) corners;
        const float c = std::cos (angle), s = std::sin (angle);
        return { juce::jlimit (0.0f, 1.0f, centre.x + (arm.x * c - arm.y * s) / aspect), juce::jlimit (0.0f, 1.0f, centre.y + arm.x * s + arm.y * c) };
    }
    /// Where the point is this far round the shape, 0 to 1, from its first corner
    juce::Point<float> lineShapePoint (float round) const noexcept
    {
        const int corners = std::max (1, getLineShapeCorners());
        const float along = (round - std::floor (round)) * (float) corners;
        const int side = juce::jlimit (0, corners - 1, (int) along);
        const auto from = lineShapeCorner (side), to = lineShapeCorner ((side + 1) % corners);
        return from + (to - from) * (along - (float) side);
    }
    /// How loud a place on the shape is: the ends' levels, by how far it is from the line's start toward its end
    float lineShapeLevel (juce::Point<float> point) const noexcept
    {
        const auto line = getLine();
        const auto axis = line.end() - line.start();
        const float length = axis.x * axis.x + axis.y * axis.y;
        return lineLevelAt (length > 1.0e-8f ? juce::jlimit (0.0f, 1.0f, ((point.x - line.x1) * axis.x + (point.y - line.y1) * axis.y) / length) : 0.5f);
    }
    /// Paused, the point stays where it is in its cycle, still sounding; and it can be put anywhere in the cycle, 0 to 1
    void setLinePaused (bool shouldPause) { linePaused = shouldPause; }
    bool isLinePaused() const noexcept    { return linePaused.load(); }
    void seekLine (float cycle)           { lineSeek = juce::jlimit (0.0f, 1.0f, cycle); }
    float getLineCycle() const noexcept   { return lineRound.load(); }
    /// Where the point is now, for showing
    juce::Point<float> getLinePoint() const noexcept
    {
        return lineShape.load() == 0 ? getLine().at (lineAlong.load()) : lineShapePoint (lineRound.load());
    }

    /// How long the point takes to go from one end of the line to the other
    static constexpr float minLineSweep = 0.25f, maxLineSweep = 30.0f, defaultLineSweep = 4.0f;
    void setLineSweep (float seconds) { lineSweep = juce::jlimit (minLineSweep, maxLineSweep, seconds); }
    float getLineSweep() const        { return lineSweep.load(); }

    /// How loud each end of the line is, in dB from the volume: pushed toward you or back. Between them it goes evenly, in dB.
    static constexpr float minLineLevelDb = -24.0f, maxLineLevelDb = 12.0f;
    void setLineLevels (float startDb, float endDb)
    {
        lineStartDb = juce::jlimit (minLineLevelDb, maxLineLevelDb, startDb);
        lineEndDb = juce::jlimit (minLineLevelDb, maxLineLevelDb, endDb);
    }
    float getLineStartDb() const { return lineStartDb.load(); }
    float getLineEndDb() const   { return lineEndDb.load(); }
    /// The level this far along it
    float lineLevelAt (float along) const { return lineStartDb.load() + (lineEndDb.load() - lineStartDb.load()) * along; }

    /// Or, in steps, the line divided into this many positions, both its ends among them, played one at a time there
    /// and back (the ends once each way): a row of dots, so the depth, repeats and On each work on them as on the grid
    static constexpr int minLineSteps = 2, maxLineSteps = 24, defaultLineSteps = 8;
    void setLineStepped (bool) { lineStepped = false; } // no steps any more: the line's a sine gliding along it
    bool isLineStepped() const         { return lineStepped.load(); }
    void setLineSteps (int steps)      { lineSteps = juce::jlimit (minLineSteps, maxLineSteps, steps); }
    int getLineSteps() const           { return lineSteps.load(); }
    /// Where a position is along the line, 0 at its start and 1 at its end
    float lineStepAlong (int position) const
    {
        const int steps = lineSteps.load();
        return (float) juce::jlimit (0, steps - 1, position) / (float) (steps - 1);
    }
    /// How far along the line the point is now, 0 to 1
    float getLineAlong() const        { return lineAlong.load(); }

    /// Keeps it a sensible size and wholly on the field
    void setSquare (Square square)
    {
        square.size = juce::jlimit (1, 3, square.size); // 1: a single dot, at its middle
        if (square.line)
        {
            // Pointing somewhere, and as long as still fits on the field however it points
            const float norm = std::sqrt (square.dirX * square.dirX + square.dirY * square.dirY + square.dirZ * square.dirZ);
            if (! (norm > 1.0e-6f))
                square.dirX = 1.0f, square.dirY = square.dirZ = 0.0f;
            else
                square.dirX /= norm, square.dirY /= norm, square.dirZ /= norm;
            square.length = juce::jlimit (minSquareSide, 1.0f, square.length);
            square.length = std::min ({ square.length, 1.0f / std::max (1.0e-6f, std::abs (square.dirX)), 1.0f / std::max (1.0e-6f, std::abs (square.dirY)) });
            const float across = 0.5f * square.length * std::abs (square.dirX), up = 0.5f * square.length * std::abs (square.dirY);
            square.x = juce::jlimit (across, 1.0f - across, square.x);
            square.y = juce::jlimit (up, 1.0f - up, square.y);
        }
        square.width = juce::jlimit (minSquareSide, 1.0f, square.width);
        square.height = juce::jlimit (minSquareSide, 1.0f, square.height);
        if (! square.line)
        {
            square.x = juce::jlimit (square.width * 0.5f, 1.0f - square.width * 0.5f, square.x);
            square.y = juce::jlimit (square.height * 0.5f, 1.0f - square.height * 0.5f, square.y);
        }
        squareSize = square.size;
        squareLine = square.line;
        squareLength = square.length;
        squareDirX = square.dirX;
        squareDirY = square.dirY;
        squareDirZ = square.dirZ;
        squareX = square.x;
        squareY = square.y;
        squareWidth = square.width;
        squareHeight = square.height;
    }
    Square getSquare() const
    {
        return { squareSize.load(), squareX.load(), squareY.load(), squareWidth.load(), squareHeight.load(),
                 squareLine.load(), squareLength.load(), squareDirX.load(), squareDirY.load(), squareDirZ.load() };
    }

    /// Drag mode's square can travel back and forth along a line of its own, at a constant speed: its centre goes from
    /// one end to the other, in the field's widths a second, so a longer line takes longer. Not for the 3D line.
    static constexpr float minSquarePathSpeed = 0.02f, maxSquarePathSpeed = 2.0f, defaultSquarePathSpeed = 0.25f;
    void setSquarePathOn (bool shouldTravel)
    {
        squarePathOn = shouldTravel;
        restartSquarePath();
    }
    bool isSquarePathOn() const { return squarePathOn.load(); }
    bool isSquareTravelling() const { return squarePathOn.load() && ! squareLine.load() && ! symmetryOn.load(); }

    /// Symmetry: Drag mode's field with four dots that stay a rectangle centred on the middle of the soundstage,
    /// mirrored left to right and top to bottom, played as a 2 x 2. Its width and height are the rectangle's.
    void setSymmetryOn (bool shouldUse) { symmetryOn = shouldUse; }
    bool isSymmetryOn() const noexcept  { return symmetryOn.load(); }
    static constexpr float minSymmetrySide = 0.02f, defaultSymmetrySide = 0.5f;
    void setSymmetry (float width, float height)
    {
        symmetryWidth = juce::jlimit (minSymmetrySide, 1.0f, width);
        symmetryHeight = juce::jlimit (minSymmetrySide, 1.0f, height);
    }
    Square getSymmetrySquare() const noexcept
    {
        // Where it's been put, kept on the field at its size now
        const float width = symmetryWidth.load(), height = symmetryHeight.load();
        return { 2, juce::jlimit (0.5f * width, std::max (0.5f * width, 1.0f - 0.5f * width), symmetryX.load()),
                 juce::jlimit (0.5f * height, std::max (0.5f * height, 1.0f - 0.5f * height), symmetryY.load()), width, height };
    }
    /// Its middle: the field's to start, or anywhere you drag it
    void setSymmetryPosition (float x, float y)
    {
        symmetryX = juce::jlimit (0.0f, 1.0f, x);
        symmetryY = juce::jlimit (0.0f, 1.0f, y);
    }
    /// One group's dots along its top and bottom edges, and along its sides, each counting the corners: 2 and 2 is just them
    static constexpr int minEdgeDots = 2, maxEdgeDots = 8, defaultEdgeDots = 2;
    void setSymmetryEdgeDots (int across, int up)
    {
        symmetryAcrossDots = juce::jlimit (minEdgeDots, maxEdgeDots, across);
        symmetryUpDots = juce::jlimit (minEdgeDots, maxEdgeDots, up);
    }
    int getSymmetryAcrossDots() const noexcept { return symmetryAcrossDots.load(); }
    int getSymmetryUpDots() const noexcept     { return symmetryUpDots.load(); }
    /// Which row and column one of one group's dots is in, in reading order: the top row, each row between with its two sides, then the bottom row
    void symmetryEdgeRowColumn (int position, int& row, int& column) const noexcept
    {
        const int across = symmetryAcrossDots.load(), up = getSymmetryEdgeRows();
        if (position < across)
            row = 0, column = position;
        else if (position < across + 2 * (up - 2))
            row = 1 + (position - across) / 2, column = (position - across) % 2 != 0 ? across - 1 : 0;
        else
            row = up - 1, column = juce::jlimit (0, across - 1, position - across - 2 * (up - 2));
    }
    /// Nearest: in the top and bottom rows, only the three columns nearest where the line's dot is across: where it
    /// played at the start of this cycle, so the top and bottom rows take the same two all through it
    void setSymmetryEdgeNearest (bool nearest) { symmetryEdgeNearest = nearest; }
    bool isSymmetryEdgeNearest() const noexcept { return symmetryEdgeNearest.load(); }
    bool isSymmetryEdgeNearestActive() const noexcept
    {
        return (symmetryEdgeNearest.load() || isSymmetryParallelActive()) && symmetryOn.load() && symmetryGroups.load() == 1 && symmetryLineOn.load();
    }
    /// How many times the line's dot hits each cycle, one after another, moving a step each time
    static constexpr int maxLineHits = 16;
    void setSymmetryLineHits (int hits) { symmetryLineHits = juce::jlimit (1, maxLineHits, hits); }
    int getSymmetryLineHits() const noexcept { return symmetryLineHits.load(); }
    int getSymmetryLineHitsNow() const noexcept { return symmetryGroups.load() == 8 ? 1 : symmetryLineHits.load(); } // Circle only: every hit is a cycle
    /// Line only, travelling: the whole line, keeping its length and tilt, with its middle going along a path, a share
    /// of the path further each cycle, back and forth between the path's ends
    static constexpr float defaultLineTravelStep = 0.1f;
    void setLineTravelOn (bool on) { lineTravelOn = on; }
    bool isLineTravelOn() const noexcept { return lineTravelOn.load(); }
    bool isLineTravelActive() const noexcept
    {
        const int groups = symmetryGroups.load();
        return symmetryOn.load() && symmetryLineOn.load()
            && ((groups == 6 && lineTravelOn.load()) || (groups == 8 && circleTravelOn.load()) || (groups == 5 && squareTravelOn.load()));
    }
    /// Line only's corners: four dots round the line, one above and one below each end, so its upright edges stay
    /// upright and the other two lean as the line does; each plays at its end's level
    static constexpr float minLineCornersGap = 0.02f, maxLineCornersGap = 0.5f, defaultLineCornersGap = 0.15f;
    void setLineCorners (bool on, float gap) { lineCornersOn = on; lineCornersGap = juce::jlimit (minLineCornersGap, maxLineCornersGap, gap); }
    bool isLineCornersOn() const noexcept { return lineCornersOn.load(); }
    float getLineCornersGap() const noexcept { return lineCornersGap.load(); }
    bool hasLineCorners() const noexcept { return symmetryGroups.load() == 6 && lineCornersOn.load(); }
    /// One of them: above the first end, above the second, below the first, below the second
    juce::Point<float> lineCorner (int corner) const noexcept
    {
        const auto end = symmetryLinePoint (corner % 2 == 0 ? symmetryLineLow.load() : symmetryLineHigh.load());
        return { end.x, juce::jlimit (0.0f, 1.0f, end.y + (corner < 2 ? -1.0f : 1.0f) * lineCornersGap.load()) };
    }
    /// Circle only's own switch for it, on to start
    void setSquareTravelOn (bool on) { squareTravelOn = on; } // and Square's, the same
    bool isSquareTravelOn() const noexcept { return squareTravelOn.load(); }
    void setCircleTravelOn (bool on) { circleTravelOn = on; }
    bool isCircleTravelOn() const noexcept { return circleTravelOn.load(); }
    void setLineTravelPath (Line path)
    {
        lineTravelX1 = juce::jlimit (0.0f, 1.0f, path.x1);
        lineTravelY1 = juce::jlimit (0.0f, 1.0f, path.y1);
        lineTravelX2 = juce::jlimit (0.0f, 1.0f, path.x2);
        lineTravelY2 = juce::jlimit (0.0f, 1.0f, path.y2);
    }
    Line getLineTravelPath() const noexcept { return { lineTravelX1.load(), lineTravelY1.load(), lineTravelX2.load(), lineTravelY2.load() }; }
    void setLineTravelStep (float share) { lineTravelStep = juce::jlimit (0.001f, 1.0f, share); }
    float getLineTravelStep() const noexcept { return lineTravelStep.load(); }
    float getLineTravelAlong() const noexcept { return lineTravelShown.load(); }
    /// Per dot: the line's dot hits on every turn, at a steady tempo, and one of the dots hits along with every so many of
    /// its hits (as many as the line's hits), at the same moment, not in a turn of its own
    void setSymmetryLinePerDot (bool perDot) { symmetryLinePerDot = perDot; }
    bool isSymmetryLinePerDot() const noexcept { return symmetryLinePerDot.load(); }
    /// Slow: Symmetry's dots, all but the line's, at a quarter of the speed (each takes four turns) and with a release this many times as long
    static constexpr float maxSlowRelease = 16.0f, defaultSlowRelease = 8.0f;
    static constexpr int slowTurns = 4; // how many turns each of Slow's dots takes
    void setSymmetrySlow (bool slow) { symmetrySlow = slow; }
    bool isSymmetrySlow() const noexcept { return symmetrySlow.load(); }
    void setSymmetrySlowRelease (float times) { symmetrySlowRelease = juce::jlimit (1.0f, maxSlowRelease, times); }
    float getSymmetrySlowRelease() const noexcept { return symmetrySlowRelease.load(); }
    /// One group in 3D: its dots louder for one round, then quieter for three, by this much either way; the line's dot
    /// plays and moves every round all the same
    static constexpr float maxRoundsDb = 24.0f, defaultRoundsDb = 6.0f;
    void setSymmetryRounds (bool on) { symmetryRounds = on; }
    bool isSymmetryRounds() const noexcept { return symmetryRounds.load(); }
    void setSymmetryRoundsDb (float db) { symmetryRoundsDb = juce::jlimit (0.0f, maxRoundsDb, db); }
    float getSymmetryRoundsDb() const noexcept { return symmetryRoundsDb.load(); }
    /// Which of the four rounds it's on, 0 the louder one
    int getSymmetryRound() const noexcept { return symmetryRoundShown.load(); }
    /// 5 dots: how much louder the dot before its centre is, and how much quieter the one after, both on the same spot
    static constexpr float maxFiveSpreadDb = 18.0f, defaultFiveSpreadDb = 6.0f;
    void setFiveSpreadDb (float db) { fiveSpreadDb = juce::jlimit (0.0f, maxFiveSpreadDb, db); }
    float getFiveSpreadDb() const noexcept { return fiveSpreadDb.load(); }
    /// Parallel: one group's dots, not round a rectangle, but along two lines either side of the straight line, each
    /// this far from it and as long, turning and moving with it. Each has as many dots as the top has, end to end,
    /// and plays its nearest three; a dot off the field is silent.
    static constexpr float minParallelGap = 0.01f, maxParallelGap = 0.5f, defaultParallelGap = 0.15f;
    void setSymmetryParallel (bool parallel) { symmetryParallel = parallel; }
    bool isSymmetryParallel() const noexcept { return symmetryParallel.load(); }
    void setSymmetryParallelGap (float gap) { symmetryParallelGap = juce::jlimit (minParallelGap, maxParallelGap, gap); }
    float getSymmetryParallelGap() const noexcept { return symmetryParallelGap.load(); }
    bool isSymmetryParallelActive() const noexcept
    {
        return symmetryParallel.load() && symmetryOn.load() && symmetryGroups.load() == 1 && symmetryLineOn.load()
            && ! symmetryLineCircle.load() && ! symmetryLineWave.load() && ! hasSymmetryLineRect() && ! hasSymmetryLineZigzag();
    }
    /// Its rows: the rectangle's, or the two lines
    int getSymmetryEdgeRows() const noexcept { return isSymmetryParallelActive() ? 2 : symmetryUpDots.load(); }
    /// Where one of the two lines' dots is, which may be off the field: the first line's, end to end, then the second's
    juce::Point<float> symmetryParallelDot (int position) const noexcept
    {
        const int across = symmetryAcrossDots.load();
        const float low = symmetryLineLow.load(), high = symmetryLineHigh.load();
        const float along = low + (high - low) * (float) (position % across) / (float) (across - 1) - 0.5f * (low + high);
        const auto pivot = symmetryLinePivot();
        const auto direction = symmetryLineDirection();
        const float out = (position < across ? 1.0f : -1.0f) * symmetryParallelGap.load(); // the first above it (or, upright, to its left)
        return { pivot.x + direction.x * along - direction.y * out, pivot.y + direction.y * along + direction.x * out };
    }
    /// Whether one of the shape's dots is off the field, and so silent
    bool isSymmetryDotOffField (int position) const noexcept
    {
        if (! isSymmetryParallelActive() || position >= getSymmetryShapeCount())
            return false;
        const auto at = symmetryParallelDot (position);
        return at.x < -1.0e-4f || at.x > 1.0001f || at.y < -1.0e-4f || at.y > 1.0001f;
    }
    /// Whether a played position plays now: all do, but with Nearest on, the top and bottom rows' far columns
    bool symmetryPositionPlays (int position) const noexcept
    {
        if (! isSymmetryEdgeNearestActive() || symmetryCentre.load() == 2 || position >= getSymmetryShapeCount())
            return true;
        int row, column;
        symmetryEdgeRowColumn (position, row, column);
        if (row != 0 && row != getSymmetryEdgeRows() - 1)
            return true; // the sides between: both are its nearest two
        const int across = symmetryAcrossDots.load();
        if (across <= 3)
            return true; // nothing to leave out
        const float width = symmetryWidth.load();
        // How far along the row the line's dot is: along the two lines, how far along its own line
        const float t = (isSymmetryParallelActive() ? juce::jlimit (0.0f, 1.0f, edgeNearestX.load())
                                                    : juce::jlimit (0.0f, 1.0f, (edgeNearestX.load() - (getSymmetrySquare().x - 0.5f * width)) / width)) * (float) (across - 1);
        // The nearest three: the nearest column and one either side, kept on the row at its ends; halfway between two, steadily the right one
        const int first = juce::jlimit (0, across - 3, (int) std::floor (t + 0.5f + 1.0e-3f) - 1);
        return column >= first && column <= first + 2;
    }
    /// Where one of one group's dots is
    juce::Point<float> symmetryEdgeDot (int position) const noexcept
    {
        if (isSymmetryParallelActive())
            return symmetryParallelDot (position);
        const int across = symmetryAcrossDots.load(), up = symmetryUpDots.load();
        int row, column;
        symmetryEdgeRowColumn (position, row, column);
        const float sideways = (float) column / (float) (across - 1) - 0.5f, down = (float) row / (float) (up - 1) - 0.5f;
        const auto square = getSymmetrySquare();
        return { square.x + sideways * square.width, square.y - down * square.height };
    }

    /// Or two groups of four: a rectangle you put anywhere on the left, and its mirror image on the right, played in
    /// mirrored pairs (a dot, then its twin). Its centre stays on the left half; it can be as wide as the field.
    void setSymmetryGroups (int groups) { symmetryGroups = juce::jlimit (1, 8, groups); } // 3: radial, 4: a box, 5: just the line's rectangle, 6: just the line, 7: the rectangle's corners and its centre, 8: just the circle

    /// The box: four corners anywhere, as wide and tall as you like, with a level line through its middle, inside it by its padding
    static constexpr float defaultBoxPadding = 0.2f, maxBoxPadding = 0.45f;
    void setSymmetryBox (float x, float y, float width, float height)
    {
        width = juce::jlimit (minSymmetrySide, 1.0f, width);
        height = juce::jlimit (minSymmetrySide, 1.0f, height);
        boxWidth = width;
        boxHeight = height;
        boxX = juce::jlimit (0.5f * width, 1.0f - 0.5f * width, x);
        boxY = juce::jlimit (0.5f * height, 1.0f - 0.5f * height, y);
    }
    Square getSymmetryBox() const noexcept { return { 2, boxX.load(), boxY.load(), boxWidth.load(), boxHeight.load() }; }
    void setSymmetryBoxPadding (float share) { boxPadding = juce::jlimit (0.0f, maxBoxPadding, share); }

    /// How loud the shape's dots (the box's corners, the rectangle's, the ring's) play next to the line's dot and the centre
    static constexpr float minShapeDb = -30.0f, maxShapeDb = 12.0f;
    void setSymmetryShapeDb (float db) { symmetryShapeDb = juce::jlimit (minShapeDb, maxShapeDb, db); }
    float getSymmetryShapeDb() const noexcept { return symmetryShapeDb.load(); }
    /// And the line's dot (and its mirrored twin), louder or quieter than it would be, on top of its ends' depth
    void setSymmetryLineDb (float db) { symmetryLineDb = juce::jlimit (minShapeDb, maxShapeDb, db); }
    float getSymmetryLineDb() const noexcept { return symmetryLineDb.load(); }

    /// The box in 3D: a second box of four corners, moved and resized on its own (inside the first to start), played
    /// after the first's four at its own level: the first (the front) louder than the line, this one (the back) quieter
    static constexpr float defaultBackBoxDb = -6.0f;
    void setSymmetryBoxBackOn (bool on) { boxBackOn = on; }
    bool isSymmetryBoxBackOn() const noexcept { return boxBackOn.load(); }
    void setSymmetryBackBox (float x, float y, float width, float height)
    {
        width = juce::jlimit (minSymmetrySide, 1.0f, width);
        height = juce::jlimit (minSymmetrySide, 1.0f, height);
        backBoxWidth = width;
        backBoxHeight = height;
        backBoxX = juce::jlimit (0.5f * width, 1.0f - 0.5f * width, x);
        backBoxY = juce::jlimit (0.5f * height, 1.0f - 0.5f * height, y);
    }
    Square getSymmetryBackBox() const noexcept { return { 2, backBoxX.load(), backBoxY.load(), backBoxWidth.load(), backBoxHeight.load() }; }
    void setSymmetryBackBoxDb (float db) { backBoxDb = juce::jlimit (minShapeDb, maxShapeDb, db); }
    float getSymmetryBackBoxDb() const noexcept { return backBoxDb.load(); }
    /// Whether the box has its back one now
    bool hasSymmetryBackBox() const noexcept { return symmetryGroups.load() == 4 && boxBackOn.load(); }
    float getSymmetryBoxPadding() const noexcept { return boxPadding.load(); }
    int getSymmetryGroups() const noexcept { return symmetryGroups.load(); }
    static constexpr float defaultPairX = 0.25f, defaultPairY = 0.5f, defaultPairWidth = 0.3f, defaultPairHeight = 0.4f;
    void setSymmetryPair (float x, float y, float width, float height)
    {
        width = juce::jlimit (minSymmetrySide, 1.0f, width);
        height = juce::jlimit (minSymmetrySide, 1.0f, height);
        pairWidth = width;
        pairHeight = height;
        pairX = juce::jlimit (0.5f * width, std::max (0.5f * width, 0.5f), x);
        pairY = juce::jlimit (0.5f * height, 1.0f - 0.5f * height, y);
    }
    /// The left group
    Square getSymmetryPairSquare() const noexcept { return { 2, pairX.load(), pairY.load(), pairWidth.load(), pairHeight.load() }; }
    /// The dots that make the shape: with one group, its four; with two, eight; radial, as many as it has
    int getSymmetryShapeCount() const noexcept
    {
        if (symmetryGroups.load() == 6)
            return hasLineCorners() ? 4 : 2; // just the line: its two ends, or the four corners round it
        if (symmetryGroups.load() == 8)
            return 1; // just the circle: one silent place, so there's a cycle for its dot to go round in
        if (symmetryGroups.load() == 7)
            return 7; // 5 dots: the top corners, the centre's louder dot, itself, its quieter dot, the bottom corners
        if (symmetryGroups.load() == 1)
            return 2 * symmetryAcrossDots.load() + 2 * (getSymmetryEdgeRows() - 2); // round its edges, or along the two lines
        return symmetryGroups.load() == 3 ? radialCount.load() : symmetryGroups.load() == 2 || hasSymmetryBackBox() ? 8 : 4;
    }
    /// Its centre dots, played as well (1) or instead (2): one in the middle, or with two groups, each group's middle
    void setSymmetryCentre (int mode) { symmetryCentre = juce::jlimit (0, 2, mode); }
    int getSymmetryCentre() const noexcept { return symmetryCentre.load(); }
    int getSymmetryCentreCount() const noexcept { return symmetryGroups.load() == 2 ? 2 : 1; }
    juce::Point<float> symmetryCentreDot (int index) const noexcept
    {
        if (symmetryGroups.load() == 4)
            return { boxX.load(), boxY.load() }; // the box's middle
        if (symmetryGroups.load() == 7)
            return { rectX.load(), rectY.load() }; // the rectangle's
        if (symmetryGroups.load() >= 6)
            return symmetryLinePoint (0.5f * (symmetryLineLow.load() + symmetryLineHigh.load())); // the line's middle
        if (symmetryGroups.load() != 2) // the middle, or with the circle on, the circle's
        {
            if (symmetryLineOn.load() && hasSymmetryLineRect())
                return symmetryRectCentre(); // the rectangle's
            if (symmetryLineOn.load() && symmetryLineCircle.load())
                return getSymmetryCircleCentre();
            return symmetryGroups.load() == 1 ? juce::Point<float> (getSymmetrySquare().x, getSymmetrySquare().y) : juce::Point<float> (0.5f, 0.5f); // one group's, wherever it is
        }
        const juce::Point<float> left (pairX.load(), pairY.load());
        return index % 2 != 0 ? juce::Point<float> (1.0f - left.x, left.y) : left;
    }
    /// How many play each cycle: the shape's, then its centres, or just its centres
    int getSymmetryCount() const noexcept
    {
        const int centre = symmetryCentre.load();
        return centre == 2 ? getSymmetryCentreCount() : getSymmetryShapeCount() + (centre == 1 ? getSymmetryCentreCount() : 0);
    }
    /// Where the first played dot of the centres is
    int getSymmetryCentreStart() const noexcept { return symmetryCentre.load() == 2 ? 0 : getSymmetryShapeCount(); }

    /// Or radial: this many dots evenly round a circle about the middle, its reach the same share of the field across
    /// and up. The angle is the first dot's, from straight right, anticlockwise; the rest follow clockwise from it.
    static constexpr int minRadialCount = 3, maxRadialCount = 8, defaultRadialCount = 6;
    static constexpr float defaultRadialRadius = 0.3f, defaultRadialAngle = juce::MathConstants<float>::halfPi; // the first at the top
    void setRadial (int count, float radius, float angle)
    {
        radialCount = juce::jlimit (minRadialCount, maxRadialCount, count);
        radialRadius = juce::jlimit (minSymmetrySide * 0.5f, 0.5f, radius);
        radialAngle = std::remainder (angle, juce::MathConstants<float>::twoPi);
    }
    int getRadialCount() const noexcept    { return radialCount.load(); }

    /// Symmetry's line: one more dot, on the centre line, played once a cycle after the others, that moves a step up or
    /// down each time, back and forth between the line's two ends. Its position, as the next one played, is getSymmetryCount().
    static constexpr float minLineStepShare = 0.01f, maxLineStepShare = 1.0f, defaultLineStepShare = 0.05f;
    void setSymmetryLineOn (bool shouldUse)
    {
        if (shouldUse && ! symmetryLineOn.load())
            symmetryLineRestart = true;
        symmetryLineOn = shouldUse;
    }
    bool isSymmetryLineOn() const noexcept { return symmetryLineOn.load(); }
    void setSymmetryLineRange (float low, float high)
    {
        // Tilted, its ends can be on the field with these past it, so they're only kept near it
        symmetryLineLow = juce::jlimit (-1.0f, 2.0f, std::min (low, high));
        symmetryLineHigh = juce::jlimit (-1.0f, 2.0f, std::max (low, high));
    }
    float getSymmetryLineLow() const noexcept  { return symmetryLineLow.load(); }
    float getSymmetryLineHigh() const noexcept { return symmetryLineHigh.load(); }
    void setSymmetryLineStep (float share) { symmetryLineStep = juce::jlimit (minLineStepShare, maxLineStepShare, share); }
    float getSymmetryLineStep() const noexcept { return symmetryLineStep.load(); }
    /// Where its dot is now, along the line: where it'll play next
    float getSymmetryLineY() const noexcept
    {
        // As far along as it's got, on the line as it is now, so it stays on it while the line's moved
        return symmetryLineLow.load() + (symmetryLineHigh.load() - symmetryLineLow.load()) * symmetryLineShownT.load();
    }
    /// Or across: the line's the horizontal centre line, and its dot goes left and right instead
    void setSymmetryLineAcross (bool across) { symmetryLineAcross = across; }
    bool isSymmetryLineAcross() const noexcept { return symmetryLineAcross.load(); }
    /// A place that far along the line (0 the bottom or the left, 1 the top or the right), on the field
    juce::Point<float> symmetryLinePoint (float along) const noexcept
    {
        // Tilted about the middle of its range, then kept on the field
        const auto pivot = symmetryLinePivot();
        const auto direction = symmetryLineDirection();
        const float from = along - 0.5f * (symmetryLineLow.load() + symmetryLineHigh.load());
        return { juce::jlimit (0.0f, 1.0f, pivot.x + direction.x * from), juce::jlimit (0.0f, 1.0f, pivot.y + direction.y * from) };
    }
    /// The middle of its range, which it tilts about
    juce::Point<float> symmetryLinePivot() const noexcept
    {
        if (isLineTravelActive())
            return getLineTravelPath().at (lineTravelShown.load()); // wherever it's got to along its path
        const float side = symmetryLineOffset.load(), middle = 0.5f * (symmetryLineLow.load() + symmetryLineHigh.load());
        return symmetryLineAcross.load() ? juce::Point<float> (middle, side) : juce::Point<float> (side, middle);
    }
    /// Which way along it is, on the field: up (or, across, right), turned anticlockwise by its tilt
    juce::Point<float> symmetryLineDirection() const noexcept
    {
        const float tilt = symmetryLineTilt.load() + (symmetryLineAcross.load() ? 0.0f : juce::MathConstants<float>::halfPi);
        return { std::cos (tilt), std::sin (tilt) };
    }
    /// How far it's tilted from upright (or, across, level), anticlockwise, in radians: a quarter turn either way
    void setSymmetryLineTilt (float tilt) { symmetryLineTilt = juce::jlimit (-juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, tilt); }
    float getSymmetryLineTilt() const noexcept { return symmetryLineTilt.load(); }
    /// How far forward or back each end of the line is, in dB: its dot fades between them as it goes
    void setSymmetryLineLevels (float lowDb, float highDb)
    {
        symmetryLineLowDb = juce::jlimit (minLineLevelDb, maxLineLevelDb, lowDb);
        symmetryLineHighDb = juce::jlimit (minLineLevelDb, maxLineLevelDb, highDb);
    }
    float getSymmetryLineLowDb() const noexcept  { return symmetryLineLowDb.load(); }
    /// How far forward or back its dot will be when it next plays, in dB
    float getSymmetryLineDbNow() const noexcept { return symmetryLineShownDb.load(); }
    float getSymmetryLineHighDb() const noexcept { return symmetryLineHighDb.load(); }
    float symmetryLineLevelAt (float along) const noexcept
    {
        const float low = symmetryLineLow.load(), high = symmetryLineHigh.load();
        const float share = high - low > 1.0e-4f ? juce::jlimit (0.0f, 1.0f, (along - low) / (high - low)) : 0.0f;
        return symmetryLineLowDb.load() + (symmetryLineHighDb.load() - symmetryLineLowDb.load()) * share;
    }

    /// Or a circle instead of the line: its dot goes clockwise round it, Step a share of a full turn each cycle,
    /// from the top. Its reach is the same share of the field across and up, as Radial's is.
    void setSymmetryLineCircle (bool circle)
    {
        if (circle != symmetryLineCircle.load())
            symmetryLineRestart = true;
        symmetryLineCircle = circle;
    }
    bool isSymmetryLineCircle() const noexcept { return symmetryLineCircle.load(); }

    /// Or a square wave along the line instead: out to one side, along, across to the other, along, and so on, between
    /// its ends, so many teeth (each a full wave) and swinging so far either side of it. Its dot visits the corners in
    /// turn, one a cycle, turning back at either end; Step isn't used.
    static constexpr int minWaveTeeth = 1, maxWaveTeeth = 8, defaultWaveTeeth = 3;
    static constexpr float minWaveSwing = 0.01f, maxWaveSwing = 0.4f, defaultWaveSwing = 0.1f;
    void setSymmetryLineWave (bool wave)
    {
        if (wave != symmetryLineWave.load())
            symmetryLineRestart = true;
        symmetryLineWave = wave;
    }
    bool isSymmetryLineWave() const noexcept { return symmetryLineWave.load(); }
    void setSymmetryWaveTeeth (int teeth) { waveTeeth = juce::jlimit (minWaveTeeth, maxWaveTeeth, teeth); }
    int getSymmetryWaveTeeth() const noexcept { return waveTeeth.load(); }
    void setSymmetryWaveSwing (float swing) { waveSwing = juce::jlimit (minWaveSwing, maxWaveSwing, swing); }
    float getSymmetryWaveSwing() const noexcept { return waveSwing.load(); }
    /// The wave's corners, from the line's low end to its high: four a tooth
    int getSymmetryWaveCornerCount() const noexcept { return 4 * waveTeeth.load(); }
    /// How far along the line a corner is, 0 at its low end and 1 at its high
    float symmetryWaveCornerShare (int corner) const noexcept
    {
        return (float) ((corner + 1) / 2) / (float) (2 * waveTeeth.load());
    }
    /// Where a corner is: on the line that far along, out to one side or the other by the swing
    juce::Point<float> symmetryWaveCorner (int corner) const noexcept
    {
        const float low = symmetryLineLow.load(), high = symmetryLineHigh.load();
        const auto onLine = symmetryLinePoint (low + (high - low) * symmetryWaveCornerShare (corner));
        const auto direction = symmetryLineDirection();
        const float side = ((corner / 2) % 2 == 0 ? 1.0f : -1.0f) * waveSwing.load(); // out one way, then the other
        return { juce::jlimit (0.0f, 1.0f, onLine.x - direction.y * side), juce::jlimit (0.0f, 1.0f, onLine.y + direction.x * side) };
    }
    /// Or a rectangle instead of the line, anywhere and any shape: each cycle its four corners play, in reading order,
    /// then its dot, which goes clockwise round its edge, Step a share of the way round each cycle, from the top's middle
    void setSymmetryLineRect (bool rect)
    {
        if (rect != symmetryLineRect.load())
            symmetryLineRestart = true;
        symmetryLineRect = rect;
    }
    bool isSymmetryLineRect() const noexcept { return symmetryLineRect.load(); }
    /// Whether it's the rectangle now (the circle comes first, if both are on)
    bool hasSymmetryLineRect() const noexcept { return symmetryLineRect.load() && ! symmetryLineCircle.load(); }
    void setSymmetryRect (float x, float y, float width, float height)
    {
        width = juce::jlimit (minSymmetrySide, 1.0f, width);
        height = juce::jlimit (minSymmetrySide, 1.0f, height);
        rectWidth = width;
        rectHeight = height;
        rectX = juce::jlimit (0.5f * width, 1.0f - 0.5f * width, x);
        rectY = juce::jlimit (0.5f * height, 1.0f - 0.5f * height, y);
    }
    Square getSymmetryRect() const noexcept { return { 2, symmetryRectCentre().x, symmetryRectCentre().y, rectWidth.load(), rectHeight.load() }; }
    /// Its middle: where it's been put, or, Square travelling, wherever it's got to along its path
    juce::Point<float> symmetryRectCentre() const noexcept
    {
        if (isLineTravelActive() && symmetryGroups.load() == 5)
            return getLineTravelPath().at (lineTravelShown.load());
        return { rectX.load(), rectY.load() };
    }
    /// A place that far round its edge, clockwise from its top left (0 to 1)
    juce::Point<float> symmetryRectPoint (float round) const noexcept
    {
        const auto centre = symmetryRectCentre();
        const float w = rectWidth.load(), h = rectHeight.load(), left = centre.x - 0.5f * w, top = centre.y + 0.5f * h;
        float d = (round - std::floor (round)) * 2.0f * (w + h);
        if (d < w) return { left + d, top };
        d -= w;
        if (d < h) return { left + w, top - d };
        d -= h;
        if (d < w) return { left + w - d, top - h };
        d -= w;
        return { left, top - h + std::min (d, h) };
    }
    /// The dot's place round it now, where it'll play next
    float getSymmetryRectRoundNow() const noexcept { return symmetryRectShownRound.load(); }

    /// Or a zigzag along the line: its corners in two rows, one either side of it, as many teeth and as wide as the
    /// wave's. Its dot goes along its edges, Step further each cycle, back and forth from end to end; each row has a
    /// level of its own, and along an edge it fades from the one to the other.
    void setSymmetryLineZigzag (bool zigzag)
    {
        if (zigzag != symmetryLineZigzag.load())
            symmetryLineRestart = true;
        symmetryLineZigzag = zigzag;
    }
    bool isSymmetryLineZigzag() const noexcept { return symmetryLineZigzag.load(); }
    /// Whether it's the zigzag now (the others come first, if more than one is on)
    bool hasSymmetryLineZigzag() const noexcept
    {
        return symmetryLineZigzag.load() && ! symmetryLineCircle.load() && ! symmetryLineRect.load() && ! symmetryLineWave.load();
    }
    int getSymmetryZigzagCornerCount() const noexcept { return 2 * waveTeeth.load() + 1; }
    /// A place that far along it, by the distance along its edges (0 one end, 1 the other)
    juce::Point<float> symmetryZigzagPoint (float along) const noexcept
    {
        const float edges = (float) (2 * waveTeeth.load()), at = juce::jlimit (0.0f, 1.0f, along) * edges;
        const int edge = juce::jmin ((int) at, (int) edges - 1);
        return symmetryZigzagCorner (edge) + (symmetryZigzagCorner (edge + 1) - symmetryZigzagCorner (edge)) * (at - (float) edge);
    }
    /// How loud it is that far along: between its rows' levels as the edge crosses from one to the other
    float symmetryZigzagRowDb (float along) const noexcept
    {
        const float at = juce::jlimit (0.0f, 1.0f, along) * (float) (2 * waveTeeth.load());
        const int edge = juce::jmin ((int) at, 2 * waveTeeth.load() - 1);
        const float from = edge % 2 == 0 ? zigzagFirstDb.load() : zigzagSecondDb.load(), to = edge % 2 == 0 ? zigzagSecondDb.load() : zigzagFirstDb.load();
        return from + (to - from) * (at - (float) edge);
    }
    /// How long it is along its edges, in field widths
    float symmetryZigzagLength() const noexcept
    {
        const float edges = (float) (2 * waveTeeth.load()), along = (symmetryLineHigh.load() - symmetryLineLow.load()) / edges, across = 2.0f * waveSwing.load();
        return edges * std::sqrt (along * along + across * across);
    }
    juce::Point<float> symmetryZigzagCorner (int corner) const noexcept
    {
        const float low = symmetryLineLow.load(), high = symmetryLineHigh.load();
        const auto onLine = symmetryLinePoint (low + (high - low) * (float) corner / (float) (2 * waveTeeth.load()));
        const auto direction = symmetryLineDirection();
        const float side = (corner % 2 == 0 ? 1.0f : -1.0f) * waveSwing.load(); // the first side (left, or across, the top), then the other
        return { juce::jlimit (0.0f, 1.0f, onLine.x - direction.y * side), juce::jlimit (0.0f, 1.0f, onLine.y + direction.x * side) };
    }
    static constexpr float minZigzagDb = -30.0f, maxZigzagDb = 12.0f;
    void setSymmetryZigzagLevels (float firstDb, float secondDb)
    {
        zigzagFirstDb = juce::jlimit (minZigzagDb, maxZigzagDb, firstDb);
        zigzagSecondDb = juce::jlimit (minZigzagDb, maxZigzagDb, secondDb);
    }
    float getSymmetryZigzagFirstDb() const noexcept  { return zigzagFirstDb.load(); }
    float getSymmetryZigzagSecondDb() const noexcept { return zigzagSecondDb.load(); }

    /// The corner its dot will play at next
    int getSymmetryWaveCornerNow() const noexcept { return std::min (symmetryWaveShownCorner.load(), getSymmetryWaveCornerCount() - 1); }
    void setSymmetryCircle (float x, float y, float radius)
    {
        circleX = juce::jlimit (0.0f, 1.0f, x);
        circleY = juce::jlimit (0.0f, 1.0f, y);
        circleRadius = juce::jlimit (0.02f, 0.5f, radius);
    }
    juce::Point<float> getSymmetryCircleCentre() const noexcept
    {
        if (isLineTravelActive() && symmetryGroups.load() == 8)
            return getLineTravelPath().at (lineTravelShown.load()); // Circle only, travelling: wherever it's got to along its path
        return { circleX.load(), circleY.load() };
    }
    float getSymmetryCircleRadius() const noexcept { return circleRadius.load(); }
    juce::Point<float> symmetryCirclePoint (float angle) const noexcept
    {
        const auto at = symmetryCircle3D (angle);
        const auto centre = getSymmetryCircleCentre();
        return { juce::jlimit (0.0f, 1.0f, centre.x + at.x), juce::jlimit (0.0f, 1.0f, centre.y + at.y) };
    }
    /// How near you a place round it is, in field widths, as it's tilted: toward you is louder
    float symmetryCircleDepth (float angle) const noexcept { return symmetryCircle3D (angle).z; }
    /// Tilted in depth: about its level axis (the top toward you, positive) and its upright one (the right toward you)
    static constexpr float maxCircleTilt = 1.3962634f; // 80 degrees
    void setSymmetryCircleTilt (float aboutLevel, float aboutUpright)
    {
        circleTiltX = juce::jlimit (-maxCircleTilt, maxCircleTilt, aboutLevel);
        circleTiltY = juce::jlimit (-maxCircleTilt, maxCircleTilt, aboutUpright);
    }
    float getSymmetryCircleTiltX() const noexcept { return circleTiltX.load(); }
    float getSymmetryCircleTiltY() const noexcept { return circleTiltY.load(); }
    /// A place round it from its centre, turned: across, up, and toward you
    struct Place3D { float x, y, z; };
    Place3D symmetryCircle3D (float angle) const noexcept
    {
        const float radius = circleRadius.load(), a = circleTiltX.load(), b = circleTiltY.load();
        const float x = radius * std::cos (angle), y0 = radius * std::sin (angle);
        const float y = y0 * std::cos (a), z0 = y0 * std::sin (a); // the top toward you
        return { x * std::cos (b) - z0 * std::sin (b), y, x * std::sin (b) + z0 * std::cos (b) }; // then the right toward you
    }
    /// Mirrored: a second line (or circle), the first's mirror image across the middle, its dot played straight after
    /// the first's, at the same place on it. Its position, as played, is one after the first's.
    void setSymmetryLineMirror (bool mirror) { symmetryLineMirror = mirror; }
    bool isSymmetryLineMirror() const noexcept { return symmetryLineMirror.load(); }

    /// The extra dot where it'll play next, on the line or round the circle
    juce::Point<float> getSymmetryExtraDot() const noexcept
    {
        if (hasSymmetryLineRect())
            return symmetryRectPoint (symmetryRectShownRound.load());
        if (hasSymmetryLineZigzag())
            return symmetryZigzagPoint (symmetryLineShownT.load());
        if (symmetryLineWave.load() && ! symmetryLineCircle.load())
            return symmetryWaveCorner (getSymmetryWaveCornerNow());
        return symmetryLineCircle.load() ? symmetryCirclePoint (symmetryCircleShownAngle.load()) : symmetryLinePoint (getSymmetryLineY());
    }
    /// Where the line is, side to side (or, across, up and down): the middle to start
    void setSymmetryLineOffset (float offset) { symmetryLineOffset = juce::jlimit (0.0f, 1.0f, offset); }
    float getSymmetryLineOffset() const noexcept { return symmetryLineOffset.load(); }
    float getRadialRadius() const noexcept { return radialRadius.load(); }
    float getRadialAngle() const noexcept  { return radialAngle.load(); }
    /// Where a dot is: with one group, its four in reading order; with two, the left group's in reading order, each followed by its twin on the right
    /// Where a played dot is: the shape's, then its centres
    juce::Point<float> symmetryDot (int position) const noexcept
    {
        if (symmetryCentre.load() != 0 && position >= getSymmetryCentreStart())
            return symmetryCentreDot (position - getSymmetryCentreStart());
        return symmetryShapeDot (position);
    }
    /// Where one of the shape's dots is
    juce::Point<float> symmetryShapeDot (int position) const noexcept
    {
        if (symmetryGroups.load() == 3)
        {
            const int count = radialCount.load();
            const float angle = radialAngle.load() - juce::MathConstants<float>::twoPi * (float) position / (float) count, radius = radialRadius.load();
            return { 0.5f + radius * std::cos (angle), 0.5f + radius * std::sin (angle) };
        }
        if (symmetryGroups.load() == 4)
            return position >= 4 ? getSymmetryBackBox().dot (position - 4) : getSymmetryBox().dot (position); // the front's four, then the back's
        if (symmetryGroups.load() == 5)
            return getSymmetryRect().dot (position); // just the rectangle: its corners are the shape
        if (hasLineCorners())
            return lineCorner (position);
        if (symmetryGroups.load() == 6)
            return symmetryLinePoint (position == 0 ? symmetryLineLow.load() : symmetryLineHigh.load()); // just the line: its ends
        if (symmetryGroups.load() == 8)
            return getSymmetryCircleCentre();
        if (symmetryGroups.load() == 7) // 5 dots: top left, top right, the centre's three (louder, itself, quieter), bottom left, bottom right
            return position < 2 ? getSymmetryRect().dot (position) : position < 5 ? juce::Point<float> (rectX.load(), rectY.load()) : getSymmetryRect().dot (position - 3);
        if (symmetryGroups.load() != 2)
            return symmetryEdgeDot (position);
        const auto left = getSymmetryPairSquare().dot (position / 2);
        return (position % 2) != 0 ? juce::Point<float> (1.0f - left.x, left.y) : left;
    }
    void setSquarePath (Line path)
    {
        squarePathX1 = juce::jlimit (0.0f, 1.0f, path.x1);
        squarePathY1 = juce::jlimit (0.0f, 1.0f, path.y1);
        squarePathX2 = juce::jlimit (0.0f, 1.0f, path.x2);
        squarePathY2 = juce::jlimit (0.0f, 1.0f, path.y2);
    }
    Line getSquarePath() const { return { squarePathX1.load(), squarePathY1.load(), squarePathX2.load(), squarePathY2.load() }; }
    /// Its line, with the ends kept where the whole square still fits on the field at its size now
    Line getKeptSquarePath() const
    {
        const float across = 0.5f * squareWidth.load(), up = 0.5f * squareHeight.load();
        const auto path = getSquarePath();
        return { juce::jlimit (across, 1.0f - across, path.x1), juce::jlimit (up, 1.0f - up, path.y1),
                 juce::jlimit (across, 1.0f - across, path.x2), juce::jlimit (up, 1.0f - up, path.y2) };
    }
    void setSquarePathSpeed (float speed) { squarePathSpeed = juce::jlimit (minSquarePathSpeed, maxSquarePathSpeed, speed); }
    float getSquarePathSpeed() const      { return squarePathSpeed.load(); }
    /// Back to the line's start
    void restartSquarePath()
    {
        squarePathRestart = true;
        squarePathAlong = 0.0f;
    }
    /// The square as it is now, wherever it's travelled to
    Square getMovingSquare() const { return squareAlong (squarePathAlong.load()); }

    /// How far forward or back Drag mode's shape is, in dB from the volume: one level where it sits, or, travelling,
    /// one for each end of its line, going evenly between them in dB
    void setSquareLevel (float db) { squareLevelDb = juce::jlimit (minLineLevelDb, maxLineLevelDb, db); }
    float getSquareLevel() const   { return squareLevelDb.load(); }
    void setSquarePathLevels (float startDb, float endDb)
    {
        squarePathStartDb = juce::jlimit (minLineLevelDb, maxLineLevelDb, startDb);
        squarePathEndDb = juce::jlimit (minLineLevelDb, maxLineLevelDb, endDb);
    }
    float getSquarePathStartDb() const { return squarePathStartDb.load(); }
    float getSquarePathEndDb() const   { return squarePathEndDb.load(); }
    float squareLevelAt (float along) const noexcept
    {
        if (symmetryOn.load())
            return 0.0f;
        return isSquareTravelling() ? squarePathStartDb.load() + (squarePathEndDb.load() - squarePathStartDb.load()) * along
                                    : squareLevelDb.load();
    }
    /// Its level now, wherever it's travelled to
    float getMovingSquareLevel() const { return squareLevelAt (squarePathAlong.load()); }
    /// How long its line is in three dimensions, in field widths: level is depth, at the 3D line's dB per field
    double getSquarePathLength() const noexcept
    {
        const auto path = getKeptSquarePath();
        const double across = path.x2 - path.x1, up = path.y2 - path.y1,
                     depth = (squarePathEndDb.load() - squarePathStartDb.load()) / depthDbPerField;
        return std::sqrt (across * across + up * up + depth * depth);
    }

    static constexpr float minFloorDb = -60.0f, defaultFloorDb = -20.0f; // the quietest time round, below the volume

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        {
            // Audio isn't running, so the tilted noise can go straight in
            const juce::ScopedLock build (buildLock);
            makePinkSpectrum();
            builtTilt = wantedTilt();
            tiltedNoise = makeTiltedNoise (builtTilt);
            const juce::SpinLock::ScopedLockType lock (pendingLock);
            pendingNoise.clear();
            hasPending = false;
        }
        for (size_t i = 0; i < voices.size(); ++i)
        {
            voices[i].active = false;
            voices[i].pink = PinkNoise { juce::Random ((juce::int64) (1000 + i)) }; // each its own, and the same each time
        }
        for (size_t i = 0; i < streams.size(); ++i)
        {
            streams[i] = {};
            streams[i].pink = PinkNoise { juce::Random ((juce::int64) (9000 + i)) };
            streams[i].noiseIndex = i * 7919 + 101; // each its own place in the tilted noise
            streams[i].flutterPhase = (float) i / (float) streams.size();
        }
        wasStreaming = false;
        for (size_t i = 0; i < held.size(); ++i)
        {
            held[i].active = false;
            held[i].pink = PinkNoise { juce::Random ((juce::int64) (5000 + i)) };
        }
        heldCount = 0;
        linePhase = 0.0;
        lineAlong = 0.0f;
        squarePathPhase = 0.0;
        squarePathAlong = 0.0f;
        samplesUntilNext = 0;
        seqRow = seqColumn = -1;
        depthLevel = depthRepeat = 0;
    }

    void setDepth (int newDepth)        { depth = juce::jlimit (1, maxDepth, newDepth); }
    /// Sine waves, each at its height's frequency, rather than noise
    void setSine (bool on)              { sineOn = on; }
    bool isSine() const                 { return sineOn.load(); }
    /// The sines' peaks, in dB up or down from where they'd be against the noise's
    static constexpr float maxSineDb = 24.0f;
    void setSineDb (float db)           { sineDb = juce::jlimit (-maxSineDb, maxSineDb, db); }
    float getSineDb() const             { return sineDb.load(); }
    static constexpr float sineLevel = 0.25f; // a sine's at 100 Hz, at full volume
    /// How loud a sine at this frequency is: falling away up the spectrum at the Top line's rate (-4.5 dB an octave, as it comes),
    /// as the noise's bursts do, from what it is at 100 Hz, and never past full scale
    float sineGain (double frequency, float burstDb = 0.0f) const noexcept
    {
        float gain = std::min (1.0f, sineLevel * juce::Decibels::decibelsToGain (-(sineFlat.load() ? 0.0f : getTopLine()) * (float) std::log2 (std::max (20.0, frequency) / 100.0)))
                   * juce::Decibels::decibelsToGain (sineDb.load());
        if (sineLoudness.load())
        {
            // How loud it's playing, as phons: full volume taken as 90, and a dB down a phon down
            const double phons = juce::jlimit (20.0, 90.0, 90.0 + (double) juce::Decibels::gainToDecibels (level.load(), -100.0f) + (double) sineDb.load() + (double) burstDb);
            gain *= juce::Decibels::decibelsToGain ((float) (phons - equalLoudnessDb (frequency, phons)));
        }
        return gain;
    }
    /// Loudness: the sines' levels turned by the equal-loudness contour (ISO 226) upside down, for how loud they're playing:
    /// what the ear hears less of, the bass most of all and more so the quieter it is, is turned down, as against 1000 Hz
    /// 0 dB an octave: every sine as loud as the next, whatever the top line
    void setSineFlat (bool on)          { sineFlat = on; }
    bool isSineFlat() const             { return sineFlat.load(); }
    void setSineLoudness (bool on)      { sineLoudness = on; }
    bool isSineLoudness() const         { return sineLoudness.load(); }
    /// ISO 226:2003: the sound pressure level, in dB, a tone at this frequency needs to be as loud as 1000 Hz at `phons` dB
    static double equalLoudnessDb (double frequency, double phons) noexcept
    {
        static constexpr int count = 29;
        static constexpr double hz[count] { 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500 };
        static constexpr double af[count] { 0.532, 0.506, 0.480, 0.455, 0.432, 0.409, 0.387, 0.367, 0.349, 0.330, 0.315, 0.301, 0.288, 0.276, 0.267, 0.259, 0.253, 0.250, 0.246, 0.244, 0.243, 0.243, 0.243, 0.242, 0.242, 0.245, 0.254, 0.271, 0.301 };
        static constexpr double lu[count] { -31.6, -27.2, -23.0, -19.1, -15.9, -13.0, -10.3, -8.1, -6.2, -4.5, -3.1, -2.0, -1.1, -0.4, 0.0, 0.3, 0.5, 0.0, -2.7, -4.1, -1.0, 1.7, 2.5, 1.2, -2.1, -7.1, -11.2, -10.7, -3.1 };
        static constexpr double tf[count] { 78.5, 68.7, 59.5, 51.1, 44.0, 37.5, 31.5, 26.5, 22.1, 17.9, 14.4, 11.4, 8.6, 6.2, 4.4, 3.0, 2.2, 2.4, 3.5, 1.7, -1.3, -4.2, -6.0, -5.4, -1.5, 6.0, 12.6, 13.9, 12.3 };
        auto at = [phons] (int i)
        {
            const double a = 4.47e-3 * (std::pow (10.0, 0.025 * phons) - 1.15) + std::pow (0.4 * std::pow (10.0, (tf[i] + lu[i]) / 10.0 - 9.0), af[i]);
            return 10.0 / af[i] * std::log10 (a) - lu[i] + 94.0;
        };
        const double f = juce::jlimit (hz[0], hz[count - 1], frequency);
        int i = 0;
        while (i < count - 2 && f > hz[i + 1])
            ++i;
        const double along = std::log (f / hz[i]) / std::log (hz[i + 1] / hz[i]);
        return at (i) + (at (i + 1) - at (i)) * along;
    }
    /// Noise first: before each sine, a burst of noise across the whole band pass, in the same place; the sine half a turn later
    void setNoiseFirst (bool on)        { noiseFirst = on; }
    /// Repeat: each sine over and over through its turn, eight times as fast as the turns (and the noise before it) come
    static constexpr int sineRepeats = 8;
    void setSineRepeat (bool on)        { sineRepeat = on; }
    bool isSineRepeat() const           { return sineRepeat.load(); }
    bool isNoiseFirst() const           { return noiseFirst.load(); }
    /// Chord: the picked sines of a column all at once, in the turn of the first of them, rather than one after another
    void setSineChord (bool on)         { sineChord = on; }
    /// The grid's noise, and half a turn after each band, everything but it: the spectrum below it and above it together
    void setGridInverse (bool on)       { gridInverse = on; }
    /// Held: on the grid, Sine's sine isn't hit again each turn but sounds steadily, moving to each dot in its turn,
    /// with only the noise hit under it
    /// 0: hit each turn. 1: held. 2: beeping, the sine hit over and over, eight to a turn, on the last dot hit, the
    /// noise in its own time under it
    void setSineHeld (int how)          { sineHeld = juce::jlimit (0, 2, how); }
    int getSineHeld() const             { return sineHeld.load(); }
    bool isSineChord() const            { return sineChord.load(); }
    /// Sides: the noise before a sine is three hits in quick succession, a little to its left, where it is, and a little to
    /// its right (not past the field's edge: there, the hit on that side's left out)
    void setNoiseSides (bool on)        { noiseSides = on; }
    bool isNoiseSides() const           { return noiseSides.load(); }
    void setSidePan (float distance)    { sidePan = juce::jlimit (0.01f, 0.5f, distance); } // of the field's width
    void setSideGapMs (float ms)        { sideGapMs = juce::jlimit (5.0f, 1000.0f, ms); }   // from one hit to the next
    /// Five: the noise before a sine is five bursts at once, evenly across the field from the far left to the far right
    void setNoiseFive (bool on)         { noiseFive = on; }
    bool isNoiseFive() const            { return noiseFive.load(); }
    /// Glide: on the grid, with two dots picked (or more: the first and the last), one sine that never stops, sliding from
    /// one to the other and back, its pitch, its place and its level; and at each turn, noise across the band pass where it is
    void setGlide (bool on)             { glideOn = on; }
    bool isGlide() const                { return glideOn.load(); }
    void setGlideSeconds (float s)      { glideSeconds = juce::jlimit (0.05f, 120.0f, s); } // from one dot to the other
    /// A second sine gliding with it, this many octaves above; 0 for the one alone
    void setGlideGap (float octaves)    { glideGap = juce::jlimit (0.0f, 4.0f, octaves); }
    /// Line mode's glide as noise: a steady band of noise, so many octaves wide about where the sine would be, instead of the sine
    void setGlideNoise (bool on)           { glideNoise = on; }
    bool isGlideNoise() const noexcept     { return glideNoise.load(); }
    void setGlideNoiseWidth (float octaves) { glideNoiseWidth = juce::jlimit (0.05f, 6.0f, octaves); }

    /// Checker: a board of squares, across by pan and up by frequency (20 Hz to 20 kHz, evenly in octaves), any of
    /// them on. It plays all at once, as noise filling its squares: across, the field is so many pannings, each a
    /// noise of its own, band-passed sharply to the rows that are on in its column. Before each board, noise across
    /// the whole spectrum plays at the same pannings, so the ear has what the board is cut from. The pannings start
    /// one after another, left to right, a short delay apart.
    static constexpr int maxCheckerSize = 24, maxCheckerPans = 96;
    void setChecker (int rows, int columns)
    {
        checkerRows = juce::jlimit (1, maxCheckerSize, rows);
        checkerColumns = juce::jlimit (1, maxCheckerSize, columns);
    }
    int getCheckerRows() const noexcept    { return checkerRows.load(); }
    int getCheckerColumns() const noexcept { return checkerColumns.load(); }
    void setCheckerPans (int pans)         { checkerPans = juce::jlimit (1, maxCheckerPans, pans); }
    /// How many pannings there are across: never fewer than the columns
    int getCheckerPans() const noexcept    { return std::max (checkerColumns.load(), checkerPans.load()); }
    void setCheckerDelayMs (float ms)      { checkerDelayMs = juce::jlimit (0.0f, 500.0f, ms); }
    /// A square, its row counted from the bottom
    void setCheckerCell (int row, int column, bool on)
    {
        if (row >= 0 && row < maxCheckerSize && column >= 0 && column < maxCheckerSize)
            checkerCells[(size_t) (row * maxCheckerSize + column)] = on;
    }
    bool isCheckerCell (int row, int column) const noexcept
    {
        return row >= 0 && row < maxCheckerSize && column >= 0 && column < maxCheckerSize && checkerCells[(size_t) (row * maxCheckerSize + column)].load();
    }
    /// In turn: one square at a time, in reading order from the top left, each after noise across the spectrum where it is;
    /// off, the whole board at once
    void setCheckerInTurn (bool on)        { checkerInTurn = on; }
    bool isCheckerInTurn() const noexcept  { return checkerInTurn.load(); }
    /// In turn, a column at a time: all of a column's squares that are on together, the columns left to right
    void setCheckerByColumn (bool on)      { checkerByColumn = on; }
    bool isCheckerByColumn() const noexcept { return checkerByColumn.load(); }
    /// Or a row at a time: all of a row's squares that are on together, the rows from the top down
    void setCheckerByRow (bool on)         { checkerByRow = on; }
    bool isCheckerByRow() const noexcept   { return checkerByRow.load(); }
    /// The square whose turn it is, as { row from the bottom, column }, or -1s
    std::pair<int, int> getCheckerTurn() const noexcept
    {
        const int at = playing.load() && checkerInTurn.load() ? checkerTurnShown.load() : -1;
        const int columns = std::max (1, checkerColumns.load());
        return at < 0 ? std::pair { -1, -1 } : std::pair { checkerRows.load() - 1 - at / columns, at % columns };
    }
    /// Sides: the noise before a square also at the one panning either side of it; off, just under it
    void setCheckerSides (bool on)         { checkerSides = on; }
    /// Alternate: just the board, all of it, its squares one turn and the others the next, with no context at all
    void setCheckerAlternate (bool on)     { checkerAlternate = on; }
    bool isCheckerAlternate() const noexcept { return checkerAlternate.load(); }
    /// Null: no noise across the spectrum before the squares. Instead, under whatever's playing (a square, a column, a
    /// row), the rest of its pannings' spectrum, where it isn't, is hit over and over in its own time, so many a second
    void setCheckerNull (bool on)          { checkerNull = on; }
    bool isCheckerNull() const noexcept    { return checkerNull.load(); }
    void setCheckerContextRate (float perSecond) { checkerContextRate = juce::jlimit (0.0f, 30.0f, perSecond); }
    /// Flip: every so many boards (in turn, every so many times through them), the squares that are on and the ones that are off change places; 0 for never
    void setCheckerFlipEvery (int boards)  { checkerFlipEvery = juce::jlimit (0, 64, boards); }
    bool isCheckerFlipped() const noexcept { return checkerFlipped.load(); }
    /// A square as it's playing now: the other way about while it's flipped
    bool isCheckerSounding (int row, int column) const noexcept { return isCheckerCell (row, column) != checkerFlipped.load(); }
    /// What's sounding: 1 the noise before the board, 2 the board, 0 neither yet
    int getCheckerPass() const noexcept    { return playing.load() ? checkerShown.load() : 0; }
    /// Bands: the spectrum, 20 Hz to 20 kHz, cut into so many bands of noise, each played in its turn from the top one
    /// down, with a long release of their own
    static constexpr int maxBands = 48;
    void setBands (int count)               { bands = juce::jlimit (2, maxBands, count); }
    int getBands() const noexcept           { return bands.load(); }
    void setBandsReleaseMs (float ms)       { bandsReleaseMs = juce::jlimit (50.0f, 10000.0f, ms); }
    float getBandsReleaseMs() const noexcept { return bandsReleaseMs.load(); }
    /// The range the bands are cut from; what's below it and above it is the context, two bands of noise hit together,
    /// in their own time, so many a second (0: never)
    void setBandsRange (float low, float high)
    {
        bandsLow = juce::jlimit (20.0f, 19000.0f, low);
        bandsHigh = juce::jlimit (bandsLow.load() * 1.05f, 20000.0f, high);
    }
    float getBandsLow() const noexcept      { return bandsLow.load(); }
    float getBandsHigh() const noexcept     { return bandsHigh.load(); }
    void setBandsPan (float pan)            { bandsPan = juce::jlimit (0.0f, 1.0f, pan); } // 0 far left, 1 far right: the bands and their context
    void setBandsGainDb (float db)          { bandsGainDb = juce::jlimit (-30.0f, 12.0f, db); } // the bands' level against their context's
    /// Columns: each band at so many places across, left to right, each so long after the one before
    static constexpr int maxBandsColumns = 16, maxBandsAreas = 8;
    void setBandsColumns (int count)        { bandsColumns = juce::jlimit (1, maxBandsColumns, count); }
    /// Areas: cells of the bands-by-columns grid drawn to play, all at once every turn; several, one of them picked
    void setBandsArea (int area)            { bandsArea = juce::jlimit (0, maxBandsAreas - 1, area); }
    int getBandsArea() const noexcept       { return bandsArea.load(); }
    bool getBandsCell (int area, int row, int column) const noexcept { return (bandsCells[(size_t) area][(size_t) row].load (std::memory_order_relaxed) >> column & 1u) != 0; }
    void setBandsCell (int area, int row, int column, bool on)
    {
        auto& cells = bandsCells[(size_t) juce::jlimit (0, maxBandsAreas - 1, area)][(size_t) juce::jlimit (0, maxBands - 1, row)];
        const uint32_t bit = 1u << juce::jlimit (0, maxBandsColumns - 1, column);
        cells = on ? (cells.load() | bit) : (cells.load() & ~bit);
    }
    uint32_t getBandsRowCells (int area, int row) const noexcept { return bandsCells[(size_t) area][(size_t) row].load(); }
    void setBandsRowCells (int area, int row, uint32_t cells) { bandsCells[(size_t) area][(size_t) row] = cells; }
    bool isBandsAreaDrawn() const noexcept
    {
        const int area = bandsArea.load(), count = bands.load();
        const uint32_t columnsMask = (1u << bandsColumns.load()) - 1u;
        for (int row = 0; row < count; ++row)
            if ((bandsCells[(size_t) area][(size_t) row].load() & columnsMask) != 0)
                return true;
        return false;
    }
    int getBandsColumns() const noexcept    { return bandsColumns.load(); }
    void setBandsStaggerMs (float ms)       { bandsStaggerMs = juce::jlimit (0.0f, 500.0f, ms); }
    float bandsColumnPan (int column, int count) const noexcept { return count <= 1 ? bandsPan.load() : (float) column / (float) (count - 1); }
    void startBandVoice (double cutoff, double top, float pan)
    {
        Sound sound;
        std::tie (sound.leftGain, sound.rightGain) = panGains (spacedPan (pan, (PanSpacing) panSpacing.load()), (PanLaw) panLaw.load());
        sound.peak = juce::Decibels::decibelsToGain (bandsGainDb.load() + bandsLevelDb);
        sound.cutoff = cutoff;
        sound.top = top;
        Voice* voice = &voices[0];
        for (auto& candidate : voices)
        {
            if (! candidate.active) { voice = &candidate; break; }
            if (candidate.peak < voice->peak) voice = &candidate;
        }
        voice->leftGain = sound.leftGain;
        voice->rightGain = sound.rightGain;
        voice->peak = sound.peak;
        voice->filter = {};
        voice->filter.design (sound, sampleRate);
        voice->noiseIndex = (size_t) noiseStarts.nextInt (1 << noiseOrder);
        voice->age = 0;
        voice->active = true;
        voice->fast = voice->slow = voice->sine = false;
        voice->band = true;
    }
    void setBandsContextRate (float perSecond) { bandsContextRate = juce::jlimit (0.0f, 30.0f, perSecond); }
    double bandsEdge (int band, int count) const noexcept
    {
        const double low = bandsLow.load(), high = bandsHigh.load();
        return low * std::pow (high / low, (double) band / (double) std::max (1, count));
    }
    /// The band that last played, from the bottom, or -1
    int getBandsTurn() const noexcept       { return playing.load() ? bandsShown.load() : -1; }
    static double checkerEdge (int row, int rows) noexcept { return 20.0 * std::pow (1000.0, (double) row / (double) std::max (1, rows)); }

    /// 1k: before each sine, a 1000 Hz tone in the same place across, to hear the one against the other; it takes the noise's place
    static constexpr double referenceHz = 1000.0;
    void setSineReference (bool on)     { sineReference = on; }
    bool isSineReference() const        { return sineReference.load(); }
    /// 1k: while a band's being dragged on the graph (and only then), a 1000 Hz tone, noise, a tone at the band's frequency,
    /// noise, round and round at the speed, all at one place across
    static constexpr float compareBoostDb = 0.0f; // 0: it's as loud both times // the other tone's up by this the first time round, and down by it the second
    void setCompareOn (bool on)         { compareOn = on; }
    bool isCompareOn() const            { return compareOn.load(); }
    void setComparePan (float pan)      { comparePan = juce::jlimit (0.0f, 1.0f, pan); }
    void setCompare (float frequency)   { compareHz = frequency; } // the band's, or 0 when it's let go
    void setNoiseOnce (bool on)         { noiseOnce = on; }
    bool isNoiseOnce() const            { return noiseOnce.load(); }
    /// The sine frequencies it's playing: every one that's sounded in the last few seconds, lowest first
    std::vector<float> getSineFrequencies() const
    {
        std::vector<float> frequencies;
        if (! playing.load())
            return frequencies;
        const auto now = sineClock.load();
        for (const auto& heard : sinesHeard)
            if (const float frequency = heard.frequency.load(); frequency > 0.0f && now - heard.when.load() < (juce::int64) (4.0 * sampleRate))
                frequencies.push_back (frequency);
        std::sort (frequencies.begin(), frequencies.end());
        return frequencies;
    }
    /// A grid dot's own level, in steps of 6 dB up or down from the rest
    static constexpr int minDotSteps = -8, maxDotSteps = 2;
    static constexpr float dotStepDb = 6.0f;
    void setDotSteps (int position, int steps)
    {
        if (position >= 0 && position < maxGridPositions)
            dotSteps[(size_t) position] = juce::jlimit (minDotSteps, maxDotSteps, steps);
    }
    int getDotSteps (int position) const noexcept { return position >= 0 && position < maxGridPositions ? dotSteps[(size_t) position].load() : 0; }
    float getDotLevelDb (int position) const noexcept { return dotStepDb * (float) getDotSteps (position); }
    /// The grid's dots that are the other way about: sines when the rest are noise, noise when the rest are sines
    void setSineSwapped (const std::set<int>& positions)
    {
        std::array<juce::uint64, selectionWords> bits {};
        for (int position : positions)
            if (position >= 0 && position < selectionWords * 64)
                bits[(size_t) position / 64] |= (juce::uint64) 1 << (position % 64);
        for (size_t word = 0; word < bits.size(); ++word)
            sineSwapped[word] = bits[word];
    }
    bool isSineSwapped (int position) const noexcept
    {
        return position >= 0 && position < selectionWords * 64 && ((sineSwapped[(size_t) position / 64].load() >> (position % 64)) & 1) != 0;
    }
    std::set<int> getSineSwapped() const
    {
        std::set<int> positions;
        for (int position = 0; position < maxGridPositions; ++position)
            if (isSineSwapped (position))
                positions.insert (position);
        return positions;
    }
    /// The depth's levels loudest first, down to the floor, rather than up from it
    void setDepthReversed (bool on)     { depthReversed = on; }
    bool isDepthReversed() const        { return depthReversed.load(); }
    /// What the depth works on: what plays at each level in turn before the next thing does. A dot, a row
    /// (for spots, a spot across its pan steps), a column (which goes column by column, down each, instead of
    /// row by row; for spots, a pan step down every spot), or the whole cycle of every position.
    enum class DepthUnit { dot = 0, row = 1, cycle = 2, column = 3, path = 4, picked = 5 }; // path: the grid's dots along the shortest way through them all, there and back
    void setDepthUnit (DepthUnit unit)  { depthUnit = juce::jlimit (0, 5, (int) unit); }
    DepthUnit getDepthUnit() const      { return (DepthUnit) depthUnit.load(); }

    /// How many times that plays at each level before it goes up one
    static constexpr int maxDepthRepeats = 8;
    void setDepthRepeats (int repeats)  { depthRepeats = juce::jlimit (1, maxDepthRepeats, repeats); }
    /// How far below the volume the first time round is. Each time round after it is a step louder, up to the volume.
    void setFloorDb (float newFloorDb)  { floorDb = juce::jlimit (minFloorDb, 0.0f, newFloorDb); }

    /// What the bursts are made of, as two slopes in dB an octave (positive numbers: 3 is pink), set independently:
    ///
    ///   slope     how fast each burst falls away above its lowest frequency. Pink falls 3. Anything steeper is
    ///             pink through a filter that tilts it further (level with pink at 20 Hz).
    ///   top line  how fast the bursts' bottom edges fall from one burst to the next. Each burst is turned up
    ///             or down, by how many octaves its lowest frequency is above 20 Hz, by whatever puts it on that
    ///             line: the slope less the top line, an octave.
    ///
    /// Both at 3 is plain pink noise, every burst as strong at its bottom edge as the last.
    static constexpr float pinkDbPerOctave = 3.0f, maxSlopeDbPerOctave = 12.0f;
    static constexpr float defaultDbPerOctave = 4.5f; // what both are, unless something sets them

    /// Message thread. A new slope makes new noise here, and the audio picks it up at its next block.
    void setSlope (float dbPerOctave)
    {
        slope = juce::jlimit (0.0f, maxSlopeDbPerOctave, dbPerOctave); // 0 is white
        updateTiltedNoise();
    }
    float getSlope() const { return slope.load(); }

    void setTopLine (float dbPerOctave) { topLine = juce::jlimit (0.0f, maxSlopeDbPerOctave, dbPerOctave); }
    float getTopLine() const            { return topLine.load(); }

    /// How much each burst is turned up for every octave its lowest frequency is above 20 Hz
    float burstBoostDbPerOctave() const { return getSlope() - getTopLine(); }
    void setRate (float burstsPerSecond) { rate = juce::jlimit (minRate, maxRate, burstsPerSecond); }
    /// How long each burst takes to fade out after its attack. 0 cuts it off straight away, leaving just the attack.
    /// The sines' release, as many times the noise's
    void setSineRelease (float times) { sineRelease = juce::jlimit (1.0f, 20.0f, times); }
    void setReleaseMs (float milliseconds) { releaseMs = juce::jlimit (0.0f, maxReleaseMs, milliseconds); }
    /// How long each burst takes to rise to full level. Longer is softer; 0 starts at full level.
    void setAttackMs (float milliseconds) { attackMs = juce::jlimit (0.0f, maxAttackMs, milliseconds); }

    /// Constant: everything plays at once, held, with no envelope, rather than a burst at a time. Each position
    /// keeps its own noise, and each is turned down by the square root of how many there are, so all of them
    /// together are about as loud as one. Not in guided mode, which plays its arrangements in turn.
    void setConstant (bool shouldHold)   { constant = shouldHold; }
    bool isConstant() const              { return constant.load(); }
    bool isHolding() const               { return playing.load() && constant.load() && getMode() != Mode::sequence && getMode() != Mode::points && getMode() != Mode::triangle && getMode() != Mode::angle && getMode() != Mode::finder && getMode() != Mode::checker && getMode() != Mode::bands; }
    /// While holding, whether this position (as getCurrentPosition() would give it) is one of those playing
    bool isHeld (int position) const noexcept
    {
        if (position < 0 || position >= selectionWords * 64)
            return false;
        return ((heldPositions[(size_t) position / 64].load() >> (position % 64)) & 1) != 0;
    }

    void setMode (Mode newMode)          { mode = (int) newMode; }
    Mode getMode() const                 { return (Mode) mode.load(); }
    void setSpotCount (int count)        { spotCount = juce::jlimit (1, maxSpots, count); }

    /// A spot's base frequency: its low cut (20 Hz or below means none)
    void setSpot (int index, float frequency)
    {
        if (index >= 0 && index < maxSpots)
            spotFrequency[(size_t) index] = frequency;
    }

    /// The pan range the spots play across, -1 (left) to 1 (right), and in how many steps
    void setPanRange (float low, float high)
    {
        panLow = juce::jlimit (-1.0f, 1.0f, std::min (low, high));
        panHigh = juce::jlimit (-1.0f, 1.0f, std::max (low, high));
    }
    void setPanSteps (int steps)         { panSteps = juce::jlimit (1, maxPanSteps, steps); }

    void setGrid (int rows, int columns)
    {
        numRows = juce::jlimit (1, maxRows, rows);
        numColumns = juce::jlimit (1, maxColumns, columns);
    }

    /// Or each of the grid's positions is a 2 x 2, whose four dots play in turn as one: repeating a position, or a row
    /// of them, repeats its whole 2 x 2. The rows and columns say how many there are and the size how big each is,
    /// separately: the positions spread evenly so the outermost 2 x 2s touch the field's edges.
    static constexpr float defaultGridCellSize = 0.2f;
    void setGridCellsOn (bool shouldUse)  { gridCellsOn = shouldUse; }
    bool isGridCellsOn() const noexcept   { return gridCellsOn.load(); }
    void setGridCellSize (float size)     { gridCellSize = juce::jlimit (minSquareSide, 1.0f, size); }
    float getGridCellSize() const         { return gridCellSize.load(); }
    /// The middle of a position's 2 x 2, on the field: (0, 0) the bottom left
    juce::Point<float> gridCellCentre (int position) const noexcept
    {
        const int rows = numRows.load(), columns = numColumns.load();
        const float size = gridCellSize.load(), half = 0.5f * size;
        position %= std::max (1, rows * columns); // on either layer
        const int row = juce::jlimit (0, rows - 1, position / columns), column = position % columns;
        return { columns > 1 ? half + (1.0f - size) * (float) column / (float) (columns - 1) : 0.5f,
                 rows > 1 ? 1.0f - half - (1.0f - size) * (float) row / (float) (rows - 1) : 0.5f };
    }
    /// A second layer of the grid behind the first, quieter by its depth, played after it: its positions come after
    /// the front's, so position (rows x columns) + p is p on the back layer
    static constexpr float minGridBackDb = -36.0f, defaultGridBackDb = -12.0f;
    void setGridBackOn (bool shouldUse)  { gridBackOn = shouldUse; }
    bool isGridBackOn() const noexcept   { return gridBackOn.load(); }
    int getGridLayers() const noexcept   { return gridBackOn.load() ? 2 : 1; }
    void setGridBackDb (float db)        { gridBackDb = juce::jlimit (minGridBackDb, 0.0f, db); }
    /// The grid's dots turned about the field's middle, clockwise, in degrees: each plays where it's turned to (its
    /// pan and its height both), the grid shrunk just enough to stay on the field
    void setGridRotation (float degrees) { gridRotation = juce::jlimit (-180.0f, 180.0f, degrees); }
    float getGridRotation() const noexcept { return gridRotation.load(); }
    bool isGridRotated() const noexcept { return std::abs (gridRotation.load()) > 0.05f && ! gridCellsOn.load(); }
    /// Where one of a layer's dots plays, on the field (y up), turned or not
    juce::Point<float> gridDotPlace (int onLayer) const noexcept
    {
        const int rows = numRows.load(), columns = numColumns.load();
        const int row = onLayer / std::max (1, columns), column = onLayer % std::max (1, columns);
        const auto heightsNow = getHeights();
        const juce::Point<float> flat (columns > 1 ? (float) column / (float) (columns - 1) : 0.5f,
                                       (float) heightOfFrequency (std::max (20.0, cutoffForRow (row, rows, heightsNow)), heightsNow));
        const float angle = juce::degreesToRadians (gridRotation.load());
        if (std::abs (angle) < 1.0e-3f)
            return flat;
        // Turned as it's seen, the field as wide for its height as it's drawn, so its right angles stay right angles;
        // and shrunk, if it must be, so its corners stay on the field
        const float aspect = gridAspect.load();
        const float top = (float) heightOfFrequency (std::max (20.0, cutoffForRow (0, rows, heightsNow)), heightsNow),
                    bottom = (float) heightOfFrequency (std::max (20.0, cutoffForRow (rows - 1, rows, heightsNow)), heightsNow);
        const float c = std::cos (angle), s = std::sin (angle);
        const float halfWide = 0.5f * aspect, halfTall = std::max (1.0e-3f, std::max (std::abs (top - 0.5f), std::abs (bottom - 0.5f)));
        const float fit = std::min ({ 1.0f, halfWide / (halfWide * std::abs (c) + halfTall * std::abs (s)), 0.5f / (halfWide * std::abs (s) + halfTall * std::abs (c)) });
        const float dx = (flat.x - 0.5f) * aspect * fit, dy = (flat.y - 0.5f) * fit;
        return { 0.5f + (dx * c + dy * s) / aspect, 0.5f - dx * s + dy * c };
    }
    /// How wide the field's drawn for its height: turning keeps the grid's shape as it's seen
    void setGridAspect (float widthOverHeight) { gridAspect = juce::jlimit (0.25f, 8.0f, widthOverHeight); }
    float getGridAspect() const noexcept { return gridAspect.load(); }
    float getGridBackDb() const          { return gridBackDb.load(); }

    /// Its 2 x 2: the very same square Drag mode plays
    Square gridCellSquare (int position) const noexcept
    {
        const auto centre = gridCellCentre (position);
        const float size = gridCellSize.load();
        return { 2, centre.x, centre.y, size, size };
    }
    /// One of its four dots, in reading order from the top left
    juce::Point<float> gridCellDot (int position, int dot) const noexcept { return gridCellSquare (position).dot (dot); }
    /// Which of its four dots played last
    int getCurrentGridDot() const noexcept { return currentGridDot.load(); }

    void setLevelDb (float db)          { level = juce::Decibels::decibelsToGain (db); }
    void setPlaying (bool shouldPlay)   { playing = shouldPlay; }
    bool isPlaying() const              { return playing; }

    /// The positions to play; none selected means all of them.
    void setSelection (const std::set<int>& positions)
    {
        std::array<juce::uint64, selectionWords> bits {};
        for (int position : positions)
            if (position >= 0 && position < selectionWords * 64)
                bits[(size_t) position / 64] |= (juce::uint64) 1 << (position % 64);
        for (size_t word = 0; word < bits.size(); ++word)
            selected[word] = bits[word];

        // The order they were picked in, for Picked: those no longer picked dropped, new ones added at the end
        pickList.erase (std::remove_if (pickList.begin(), pickList.end(), [&] (int position) { return positions.count (position) == 0; }), pickList.end());
        for (int position : positions)
            if (position >= 0 && position < maxGridPositions && std::find (pickList.begin(), pickList.end(), position) == pickList.end())
                pickList.push_back (position);
        pickCount = 0; // nothing's read from a half-written list
        for (size_t i = 0; i < pickList.size() && i < pickOrder.size(); ++i)
            pickOrder[i] = pickList[i];
        pickCount = (int) std::min (pickList.size(), pickOrder.size());
    }
    /// The picked positions, in the order they play (a position can be there more than once)
    std::vector<int> getPickOrder() const { return pickList; }
    /// Lays an order over the grid's dots, for Picked: any dot as many times as it's in there
    void setPickOrder (std::vector<int> order)
    {
        if (order.size() > (size_t) maxGridPositions)
            order.resize ((size_t) maxGridPositions);
        pickList = std::move (order);
        setSelection (std::set<int> (pickList.begin(), pickList.end()));
    }

    std::set<int> getSelection() const
    {
        std::set<int> positions;
        for (int position = 0; position < maxGridPositions; ++position)
            if (isSelected (position))
                positions.insert (position);
        return positions;
    }

    bool isSelected (int position) const noexcept
    {
        if (position < 0 || position >= selectionWords * 64)
            return false;
        return ((selected[(size_t) position / 64].load() >> (position % 64)) & 1) != 0;
    }

    /// The high-pass cutoff for a row (0 is the top): the rows' lines cut 20 Hz to 20 kHz into rows + 1 sections.
    /// Segments (the grid's): its rows split the heights' range (20 Hz to 20 kHz, or what's pinned) into as
    /// many bands as there are rows, side by side with no overlap and nothing left out, evenly in the heights'
    /// spacing; each row plays its own. Elsewhere, it's as Fixed.
    static BandEdges rowSegment (int row, int rows, const Heights& heights)
    {
        rows = std::max (1, rows);
        const double low = frequencyAtHeight ((double) (rows - 1 - row) / (double) rows, heights);
        const double high = frequencyAtHeight ((double) (rows - row) / (double) rows, heights);
        return { low > 20.5 ? low : 0.0, high < 19999.0 ? high : 0.0 };
    }

    /// With the heights pinned, the bottom row is at the bottom and the top row at the top (and one row is halfway).
    static double cutoffForRow (int row, int rows, const Heights& heights = Heights())
    {
        if (heights.pinned)
            return frequencyAtHeight (rows > 1 ? (double) (rows - 1 - row) / (double) (rows - 1) : 0.5, heights);
        const int line = rows - row; // 1 for the bottom row, up to rows for the top
        return frequencyAtHeight ((double) line / (double) (rows + 1), heights);
    }

    /// The position that played most recently, or -1 when stopped.
    int getCurrentPosition() const      { return playing && ! isHolding() ? currentPosition.load() : -1; }

    /// Audio thread. Adds the bursts to whatever's in the buffer, before the EQ.
    void process (juce::AudioBuffer<float>& buffer) noexcept
    {
        if (squarePathRestart.exchange (false))
            squarePathPhase = 0.0;
        const bool isPlaying = playing.load();
        const bool holding = isHolding();
        if (holding || heldCount > 0)
            updateHeld (holding);
        const bool comparing = compareOn.load() && compareHz.load() > 0.0f;
        if (! comparing)
            compareStep = compareIn = 0;
        bool anyVoice = heldCount > 0 || glideEnvelope > 1.0e-4f || comparing;
        for (const auto& voice : voices)
            anyVoice |= voice.active;
        if (! isPlaying && ! anyVoice)
        {
            samplesUntilNext = 0;
            seqRow = seqColumn = -1;
            depthLevel = depthRepeat = 0;
            return;
        }

        sineClock += buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        auto* left = buffer.getWritePointer (0);
        auto* right = buffer.getWritePointer (numChannels > 1 ? 1 : 0);
        const float gain = level.load();
        const int interval = std::max (1, (int) (sampleRate / rate.load()));
        // Take newly made noise, if there is some and the message thread isn't mid-handover
        if (hasPending.load())
        {
            const juce::SpinLock::ScopedTryLockType lock (pendingLock);
            if (lock.isLocked())
            {
                std::swap (tiltedNoise, pendingNoise); // the old one's freed by the message thread, later
                hasPending = false;
            }
        }
        const std::vector<float>* tilted = isTilted() && ! tiltedNoise.empty() ? &tiltedNoise : nullptr;

        // The band pass, designed again when it's moved; its state carries on, so moving it doesn't click
        // Glide: its two ends, as they are now
        glideActive = false;
        if (isPlaying && glideOn.load() && (Mode) mode.load() == Mode::grid && ! holding)
        {
            const auto [glideRows, glideLength] = layout (Mode::grid);
            int first = -1, last = -1;
            for (int position = 0; position < std::min (glideRows * glideLength, maxGridPositions); ++position)
                if (isSelected (position))
                {
                    if (first < 0) first = position;
                    last = position;
                }
            if (first >= 0 && last != first)
            {
                glideFrom = burstAt (Mode::grid, first, first % std::max (1, glideLength));
                glideTo = burstAt (Mode::grid, last, last % std::max (1, glideLength));
                glideFromHz = soundOf (Mode::grid, glideFrom, false, true).sine;
                glideToHz = soundOf (Mode::grid, glideTo, false, true).sine;
                glideActive = glideFromHz > 0.0 && glideToHz > 0.0;
            }
        }
        // Line mode is a glide along its line: a sine wherever the point is, its height the frequency, with the noise under it
        const bool lineGliding = isPlaying && (Mode) mode.load() == Mode::line && ! holding;
        glideActive |= lineGliding;
        // Held: the grid's sine, steady on the last dot hit, till the next
        sineHolding = isPlaying && ! glideActive && (Mode) mode.load() == Mode::grid && sineOn.load() && sineHeld.load() != 0 && ! sineChord.load() && ! holding; // a chord's sines are hit together, as ever
        sineBeeping = sineHolding && sineHeld.load() == 2;
        if (! sineHolding)
            heldHz = 0.0;
        if (! sineBeeping)
            beepIn = 0;
        glideActive |= sineHolding && ! sineBeeping && heldHz > 0.0;
        if (glideActive)
            glideNoisy = lineGliding && glideNoise.load();
        const double glideStep = 1.0 / (std::max (0.05, (double) glideSeconds.load()) * sampleRate);
        const float glideSmoothing = 1.0f - (float) std::exp (-1.0 / (0.015 * sampleRate)); // 15 ms in and out, no attack to speak of

        // Held and Chord: the column's picked sines all sound steadily, each its own, as they're picked and unpicked;
        // only the noise is hit, under them
        chordHolding = isPlaying && ! glideActive && (Mode) mode.load() == Mode::grid && sineHeld.load() == 1 && sineChord.load() && ! holding && ! gridCellsOn.load();
        if (! chordHolding)
            heldChordColumn = -1;
        for (auto& osc : chordOscs)
        {
            if (! osc.wanted && osc.envelope < 1.0e-4f)
                osc.position = -1; // faded out: free again
            osc.wanted = false;
        }
        if (chordHolding && heldChordColumn >= 0)
        {
            const auto [chordRows, chordLength] = layout (Mode::grid);
            const int chordCount = std::min (chordRows * chordLength, maxGridPositions);
            for (int position = heldChordColumn; position < chordCount; position += std::max (1, chordLength))
            {
                if (! (isSelected (position) && sineOn.load() != isSineSwapped (position)))
                    continue;
                const auto sound = soundOf (Mode::grid, burstAt (Mode::grid, position, heldChordColumn), false, true);
                if (sound.sine <= 0.0)
                    continue;
                ChordOsc* osc = nullptr;
                for (auto& candidate : chordOscs)
                    if (candidate.position == position) { osc = &candidate; break; }
                if (osc == nullptr)
                    for (auto& candidate : chordOscs)
                        if (candidate.position < 0) { osc = &candidate; osc->position = position; osc->envelope = 0.0f; break; }
                if (osc == nullptr)
                    continue; // more than there are of them
                osc->wanted = true;
                osc->step = juce::MathConstants<double>::twoPi * sound.sine / sampleRate;
                osc->left = sound.leftGain * sound.peak;
                osc->right = sound.rightGain * sound.peak;
            }
        }

        const bool sineNow = sineOn.load() || (Mode) mode.load() == Mode::finder || (Mode) mode.load() == Mode::checker || (Mode) mode.load() == Mode::bands || glideActive || comparing; // the checker's bands are its own
        const bool lowPassing = isLowPassing() && ! sineNow, highPassing = isHighPassing() && ! sineNow; // Sine: it's the sines' range instead
        if (lowPassing && lowPass.load() != designedLowPass)
        {
            designedLowPass = lowPass.load();
            const double frequency = std::min ((double) designedLowPass, FilterDesign::maxFrequency (sampleRate) * 0.9);
            for (size_t i = 0; i < lowPassStages[0].size(); ++i)
                for (auto& ear : lowPassStages)
                    ear[i].c = FilterDesign::design (Band::Shape::highCut, frequency, 0.0, butterworthQs[i], sampleRate);
        }
        if (highPassing && highPass.load() != designedHighPass)
        {
            designedHighPass = highPass.load();
            const double frequency = std::min ((double) designedHighPass, FilterDesign::maxFrequency (sampleRate) * 0.9);
            for (size_t i = 0; i < highPassStages[0].size(); ++i)
                for (auto& ear : highPassStages)
                    ear[i].c = FilterDesign::design (Band::Shape::lowCut, frequency, 0.0, butterworthQs[i], sampleRate);
        }

        const int attackSamples = std::max (1, (int) (attackMs.load() * 0.001 * sampleRate));

        // Streams: each point's own noise, through its own filter, kept going
        const bool streaming = isPlaying && streamsPlay ((Mode) mode.load());
        const bool fluttering = streaming && streamFlutter.load();
        const int streamCount = streaming ? sequenceLength.load() : 0;
        if (streaming)
        {
            streamWindowSamples = std::max (2, (int) ((float) interval * std::min (streamOverlap.load(), (float) streamCount)));
            const bool refresh = (streamRefreshIn -= buffer.getNumSamples()) <= 0 || ! wasStreaming;
            if (refresh)
                streamRefreshIn = (int) (0.05 * sampleRate);
            for (int k = 0; k < streamCount; ++k)
            {
                auto& stream = streams[(size_t) k];
                const float pan = sequencePan[(size_t) k].load(), levelDb = sequenceLevelDb[(size_t) k].load();
                const double cutoff = sequenceCutoff[(size_t) k].load();
                if (refresh || pan != stream.pan || levelDb != stream.levelDb || cutoff != stream.cutoff)
                {
                    stream.pan = pan;
                    stream.levelDb = levelDb;
                    stream.cutoff = cutoff;
                    Burst burst;
                    burst.pan = juce::jlimit (0.0f, 1.0f, pan);
                    burst.cutoff = cutoff <= 20.5 ? 0.0 : cutoff;
                    burst.levelDb = levelDb;
                    const auto sound = soundOf ((Mode) mode.load(), burst);
                    stream.filter.design (sound, sampleRate); // its state carries on
                    if (sound.sine > 0.0)
                        noteSine (sound.sine);
                    stream.targetLeft = sound.leftGain * sound.peak;
                    stream.targetRight = sound.rightGain * sound.peak;
                }
                if (! wasStreaming)
                {
                    stream.leftGain = stream.targetLeft;
                    stream.rightGain = stream.targetRight;
                    stream.windowAge = -1;
                    stream.window = 0.0f;
                }
                // Flutter: a place played twice in the round (a line's middle) sounds once
                stream.twin = false;
                for (int earlier = 0; earlier < k && fluttering; ++earlier)
                    stream.twin |= streams[(size_t) earlier].pan == pan && streams[(size_t) earlier].cutoff == cutoff && streams[(size_t) earlier].levelDb == levelDb;
            }
        }
        wasStreaming = streaming;
        // As loud, on average, however long the windows are: a raised cosine's mean square is 3/8
        const float streamGain = fluttering ? 1.0f / std::sqrt (0.375f * (float) std::max (1, streamCount))
                                            : 1.0f / std::sqrt (0.375f * (float) streamWindowSamples / (float) interval);

        // Line mode's point: there and back is 2, an end in each sweep
        const bool onLine = isPlaying && (Mode) mode.load() == Mode::line;
        const double lineStep = 1.0 / ((double) lineSweep.load() * sampleRate);

        // Drag mode's square, the same way, at a constant speed however long its line is
        const bool onSquarePath = isPlaying && (Mode) mode.load() == Mode::square && isSquareTravelling();
        const double squarePathLength = getSquarePathLength();
        const double squarePathStep = squarePathLength > 1.0e-4 ? (double) squarePathSpeed.load() / (squarePathLength * sampleRate) : 0.0;

        // The release falls 60 dB (6.9 time constants) in the time asked for; never faster than 1 ms, so "0" doesn't click
        const double releaseSeconds = std::max (0.001, (double) releaseMs.load() * 0.001);
        const float releaseCoefficient = (float) std::exp (-6.908 / (releaseSeconds * sampleRate));
        const float fastReleaseCoefficient = (float) std::exp (-6.908 * (double) sineRepeats / (releaseSeconds * sampleRate)); // a repeated sine's, as much shorter as it's faster
        const double sineReleaseSeconds = releaseSeconds * (double) sineRelease.load(); // the sines ring longer than the noise
        const float sineReleaseCoefficient = (float) std::exp (-6.908 / (sineReleaseSeconds * sampleRate));
        const float sineFastReleaseCoefficient = (float) std::exp (-6.908 * (double) sineRepeats / (sineReleaseSeconds * sampleRate));
        const float bandReleaseCoefficient = (float) std::exp (-6.908 / (std::max (0.001, (double) bandsReleaseMs.load() * 0.001) * sampleRate)); // Bands' own, long
        const float slowReleaseCoefficient = (float) std::exp (-6.908 / (releaseSeconds * (double) symmetrySlowRelease.load() * sampleRate)); // Slow's dots ring longer

        if (const float seek = lineSeek.exchange (-1.0f); seek >= 0.0f)
            linePhase = 2.0 * (double) juce::jlimit (0.0f, 0.9999f, seek); // dragged to a place in the cycle
        const bool linePausedNow = linePaused.load();

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            if (onLine && ! linePausedNow)
            {
                linePhase += lineStep;
                if (linePhase >= 2.0)
                    linePhase -= 2.0;
            }
            if (onSquarePath)
            {
                squarePathPhase += squarePathStep;
                if (squarePathPhase >= 2.0)
                    squarePathPhase -= 2.0;
            }

            if (isPlaying && ! holding && --samplesUntilNext <= 0)
            {
                nextIntervalTimes = 1;
                trigger();
                samplesUntilNext = interval * nextIntervalTimes; // Slow's dots take four turns each
            }
            else if (samplesUntilNext > interval * nextIntervalTimes)
            {
                samplesUntilNext = interval * nextIntervalTimes; // sped up mid-wait
            }

            if (! isPlaying || (Mode) mode.load() != Mode::bands)
            {
                bandsTurn = -1; // the top band first
                bandsShown = -1;
                bandsContextIn = 0;
                bandsPendingColumn = 0;
                bandsDepthLevel = -1;
            }
            else if (bandsPendingColumn > 0 && bandsPendingColumn < bandsColumns.load() && --bandsPendingIn <= 0)
            {
                startBandVoice (bandsPendingCutoff, bandsPendingTop, bandsColumnPan (bandsPendingColumn, bandsColumns.load()));
                ++bandsPendingColumn;
                bandsPendingIn = (int) ((double) bandsStaggerMs.load() * 0.001 * sampleRate);
            }
            if (! isPlaying || (Mode) mode.load() != Mode::bands)
            {
            }
            else if (bandsContextRate.load() > 0.0f && --bandsContextIn <= 0)
            {
                // The context: everything outside the range, below it and above it, hit together
                bandsContextIn = std::max (1, (int) (sampleRate / (double) bandsContextRate.load()));
                const double low = bandsLow.load(), high = bandsHigh.load();
                for (int side = 0; side < 2; ++side)
                {
                    if (side == 0 ? low <= 20.5 : high >= std::min (19990.0, FilterDesign::maxFrequency (sampleRate) * 0.9))
                        continue; // the range goes all the way: nothing's outside it here
                    Sound sound;
                    std::tie (sound.leftGain, sound.rightGain) = panGains (spacedPan (bandsPan.load(), (PanSpacing) panSpacing.load()), (PanLaw) panLaw.load());
                    sound.peak = 1.0f;
                    sound.cutoff = side == 0 ? 0.0 : high;
                    sound.top = side == 0 ? low : 0.0;
                    Voice* voice = &voices[0];
                    for (auto& candidate : voices)
                    {
                        if (! candidate.active) { voice = &candidate; break; }
                        if (candidate.peak < voice->peak) voice = &candidate;
                    }
                    voice->leftGain = sound.leftGain;
                    voice->rightGain = sound.rightGain;
                    voice->peak = sound.peak;
                    voice->filter = {};
                    voice->filter.design (sound, sampleRate);
                    voice->noiseIndex = (size_t) noiseStarts.nextInt (1 << noiseOrder);
                    voice->age = 0;
                    voice->active = true;
                    voice->fast = voice->slow = voice->sine = voice->band = false; // the usual release, not the bands' long one
                }
            }

            // Inverse: everything but the band just played, below it and above it, with the same envelope
            if (! isPlaying)
                inverseIn = 0;
            if (inverseIn > 0 && --inverseIn == 0)
                for (int side = 0; side < 2; ++side)
                {
                    if (side == 0 ? inverseSound.cutoff <= 20.5 : inverseSound.top <= 0.0)
                        continue;
                    Sound sound = inverseSound;
                    sound.cutoff = side == 0 ? 0.0 : inverseSound.top;
                    sound.top = side == 0 ? inverseSound.cutoff : 0.0;
                    Voice* voice = &voices[0];
                    for (auto& candidate : voices)
                    {
                        if (! candidate.active) { voice = &candidate; break; }
                        if (candidate.peak < voice->peak) voice = &candidate;
                    }
                    voice->leftGain = sound.leftGain;
                    voice->rightGain = sound.rightGain;
                    voice->peak = sound.peak;
                    voice->filter = {};
                    voice->filter.design (sound, sampleRate);
                    voice->noiseIndex = (size_t) noiseStarts.nextInt (1 << noiseOrder);
                    voice->age = 0;
                    voice->active = true;
                    voice->fast = voice->slow = voice->sine = voice->band = false;
                }

            // Checker's Null: what the squares playing leave of their pannings' spectrum, all at once, in its own time
            if (isPlaying && (Mode) mode.load() == Mode::checker && checkerNull.load() && ! checkerAlternate.load() && checkerStarted && checkerContextRate.load() > 0.0f)
            {
                if (--checkerContextIn <= 0)
                {
                    checkerContextIn = std::max (1, (int) (sampleRate / (double) checkerContextRate.load()));
                    const int pans = getCheckerPans();
                    checkerNullPass = true;
                    for (int panning = checkerNullFrom; panning < std::min (pans, checkerNullTo); ++panning)
                        playCheckerPan (panning, pans);
                    checkerNullPass = false;
                }
            }
            else
            {
                checkerContextIn = 0;
            }

            // Checker: its pannings, one after another from the left
            if (! isPlaying || (Mode) mode.load() != Mode::checker)
            {
                checkerRunning = false;
                checkerBoard = true; // so the first turn's the noise before it
                checkerShown = 0;
                checkerBoards = 0;
                checkerFlipped = false;
                checkerTurn = -1;
                checkerTurnShown = -1;
                checkerDepthLevel = 0;
                checkerStarted = false;
            }
            if (checkerRunning && --checkerIn <= 0)
            {
                const int pans = getCheckerPans();
                const int end = std::min (pans, checkerPanEnd);
                const int gap = (int) ((double) checkerDelayMs.load() * 0.001 * sampleRate);
                do
                    playCheckerPan (checkerPan++, pans);
                while (checkerPan < end && gap <= 0);
                checkerIn = gap;
                checkerRunning = checkerPan < end;
            }
            if (checkerRunning)
                samplesUntilNext = interval; // the next turn waits for the last panning: a turn's as long as its pannings take, and then the usual wait

            // A chord playing on the grid, and a band on the EQ being dragged: a sine beeps over and over at the band's
            // frequency, eight to a turn, for as long as it's held (1k's own tones instead, if that's on)
            if (const float at = compareHz.load(); at > 0.0f && ! comparing && isPlaying && (Mode) mode.load() == Mode::grid && sineChord.load())
            {
                if (--dragBeepIn <= 0)
                {
                    dragBeepIn = std::max (1, (int) (sampleRate / ((double) rate.load() * (double) sineRepeats)));
                    startSineHz ((double) at);
                }
            }
            else
            {
                dragBeepIn = 0;
            }

            // Beeping: the sine again and again on the last dot hit, eight to a turn, whatever the noise is doing
            if (sineBeeping && heldHz > 0.0 && --beepIn <= 0)
            {
                beepIn = std::max (1, (int) (sampleRate / ((double) rate.load() * (double) sineRepeats)));
                startVoice (Mode::grid, heldBurst, true, true);
            }

            // Noise first: the sines that were put off, as their turns come
            if (! isPlaying)
            {
                delayedCount = 0;
                cycleFirstSet = false;
            }
            for (int d = 0; d < delayedCount;)
            {
                if (--delayedSines[(size_t) d].in <= 0)
                {
                    const auto due = delayedSines[(size_t) d];
                    delayedSines[(size_t) d] = delayedSines[(size_t) --delayedCount];
                    const int turns = nextIntervalTimes;
                    startVoice (due.mode, due.burst, true, due.fast, due.noise);
                    nextIntervalTimes = turns;
                }
                else
                {
                    ++d;
                }
            }

            float l = 0.0f, r = 0.0f;
            for (auto& voice : voices)
            {
                if (! voice.active)
                    continue;

                // Quick linear attack, then an exponential release
                float envelope;
                if (voice.age < attackSamples)
                    envelope = voice.peak * (float) voice.age / (float) attackSamples;
                else
                    envelope = (voice.peak *= voice.band ? bandReleaseCoefficient : voice.fast ? (voice.sine ? sineFastReleaseCoefficient : fastReleaseCoefficient) : voice.slow ? slowReleaseCoefficient : voice.sine ? sineReleaseCoefficient : releaseCoefficient);
                ++voice.age;

                if (voice.age > attackSamples && voice.peak < 1.0e-4f)
                {
                    voice.active = false;
                    continue;
                }

                // Each burst has noise of its own, so two that overlap don't add up as one sound (or cancel)
                float noise;
                if (tilted != nullptr)
                {
                    if (voice.noiseIndex >= tilted->size())
                        voice.noiseIndex = 0;
                    noise = (*tilted)[voice.noiseIndex++];
                }
                else
                {
                    noise = voice.pink.next();
                }
                const float sample = voice.filter.process (voice.filter.sine ? 1.0f : noise);
                l += sample * envelope * voice.leftGain;
                r += sample * envelope * voice.rightGain;
            }

            // Streams: every point's noise through its filter, always; its window's what's heard
            for (int k = 0; k < streamCount; ++k)
            {
                auto& stream = streams[(size_t) k];
                float noise;
                if (tilted != nullptr)
                {
                    if (stream.noiseIndex >= tilted->size())
                        stream.noiseIndex = 0;
                    noise = (*tilted)[stream.noiseIndex++];
                }
                else
                {
                    noise = stream.pink.next();
                }
                const float sample = stream.filter.process (stream.filter.sine ? 1.0f : noise);
                float window = 0.0f;
                if (fluttering)
                {
                    // Swelling and fading at its own rate, none a simple multiple of another
                    // from 3.1 to 17.3 a second, spread by the golden ratio so no two are alike or simply related
                    const float spread = (float) k * 0.6180339f, rate = 3.1f + 14.2f * (spread - std::floor (spread));
                    stream.flutterPhase += rate / (float) sampleRate;
                    if (stream.flutterPhase >= 1.0f)
                        stream.flutterPhase -= 1.0f;
                    // Up in the attack's time (half its swell at most), down over the rest
                    const float rise = std::min (0.5f, (float) attackSamples * rate / (float) sampleRate);
                    const float along = stream.flutterPhase < rise ? 0.5f * stream.flutterPhase / rise : 0.5f + 0.5f * (stream.flutterPhase - rise) / (1.0f - rise);
                    window = stream.twin ? 0.0f : 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * along);
                }
                else if (stream.windowAge >= 0)
                {
                    // Open: up in the attack's time (half the window at most) and smoothly down over the rest, from wherever
                    // it was if it's opened again before it shut
                    const int rise = juce::jlimit (1, std::max (1, stream.windowLength / 2), attackSamples);
                    const float along = stream.windowAge < rise ? 0.5f * (float) stream.windowAge / (float) rise
                                                                : 0.5f + 0.5f * (float) (stream.windowAge - rise) / (float) std::max (1, stream.windowLength - rise);
                    window = std::max (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * along), along < 0.5f ? stream.windowFloor * (1.0f - 2.0f * along) : 0.0f);
                    if (++stream.windowAge >= stream.windowLength)
                        stream.windowAge = -1;
                }
                stream.window = window;
                if (window <= 0.0f)
                    continue;
                stream.leftGain += (stream.targetLeft - stream.leftGain) * heldSmoothing;
                stream.rightGain += (stream.targetRight - stream.rightGain) * heldSmoothing;
                l += sample * window * streamGain * stream.leftGain;
                r += sample * window * streamGain * stream.rightGain;
            }

            // Constant: each held noise into its row's band, then each band through its filter, once an ear
            if (heldCount > 0)
            {
                for (auto& band : heldBands)
                    band.left = band.right = 0.0f;
                for (int k = 0; k < heldCount; ++k)
                {
                    auto& noise = held[(size_t) k];
                    if (! noise.active)
                        continue;
                    noise.leftGain += (noise.targetLeft - noise.leftGain) * heldSmoothing;
                    noise.rightGain += (noise.targetRight - noise.rightGain) * heldSmoothing;
                    float value;
                    if (tilted != nullptr)
                    {
                        if (noise.noiseIndex >= tilted->size())
                            noise.noiseIndex = 0;
                        value = (*tilted)[noise.noiseIndex++];
                    }
                    else
                    {
                        value = noise.pink.next();
                    }
                    auto& band = heldBands[(size_t) noise.band];
                    if (band.ears[0].sine)
                        value = 1.0f; // a row's all the one sine
                    band.left += value * noise.leftGain;
                    band.right += value * noise.rightGain;
                }
                for (auto& band : heldBands)
                {
                    if (! band.active)
                        continue;
                    l += band.ears[0].process (band.left);
                    r += band.ears[1].process (band.right);
                }
            }

            // 1k: its four in turn, while a band's being dragged
            if (comparing && --compareIn <= 0)
            {
                compareIn = interval;
                startCompare (compareStep);
                compareStep = (compareStep + 1) % 8;
            }

            // The held chord's sines
            for (auto& osc : chordOscs)
            {
                if (osc.position < 0)
                    continue;
                osc.envelope += ((osc.wanted ? 1.0f : 0.0f) - osc.envelope) * glideSmoothing;
                const float value = (float) std::sin (osc.phase) * osc.envelope;
                if ((osc.phase += osc.step) >= juce::MathConstants<double>::twoPi)
                    osc.phase -= juce::MathConstants<double>::twoPi;
                l += value * osc.left;
                r += value * osc.right;
            }

            // Glide: the one sine, always sounding, wherever it's got to between its two dots
            if (glideActive || glideEnvelope > 1.0e-4f)
            {
                if (glideActive)
                {
                    glidePhase += glideStep;
                    if (glidePhase >= 2.0)
                        glidePhase -= 2.0;
                    if (--glideUpdateIn <= 0)
                    {
                        glideUpdateIn = 16;
                        const double along = glidePhase < 1.0 ? glidePhase : 2.0 - glidePhase;
                        double frequency = 0.0;
                        if (lineGliding)
                        {
                            // Where the line's point is: across is its pan, up its frequency, and its ends' levels between them
                            const float onLine = (float) lineAlongNow();
                            const bool shaped = lineShape.load() != 0; // round a shape, once a cycle
                            const auto point = shaped ? lineShapePoint ((float) (linePhase * 0.5)) : getLine().at (onLine);
                            Burst here;
                            here.pan = juce::jlimit (0.0f, 1.0f, point.x);
                            here.levelDb = shaped ? lineShapeLevel (point) : lineLevelAt (onLine);
                            here.cutoff = Square::cutoffAt (juce::jlimit (0.0f, 1.0f, point.y), getHeights());
                            if (here.cutoff <= 20.5)
                                here.cutoff = 0.0;
                            frequency = soundOf (Mode::line, here, false, true).sine;
                            glidePan = here.pan;
                            glideLevelDb = here.levelDb;
                        }
                        else if (sineHolding)
                        {
                            frequency = heldHz;
                            glidePan = heldPan;
                            glideLevelDb = heldLevelDb;
                        }
                        else
                        {
                            frequency = glideFromHz * std::pow (glideToHz / glideFromHz, along);
                            glidePan = glideFrom.pan + (glideTo.pan - glideFrom.pan) * (float) along;
                            glideLevelDb = glideFrom.levelDb + (glideTo.levelDb - glideFrom.levelDb) * (float) along;
                        }
                        glideOscStep = juce::MathConstants<double>::twoPi * frequency / sampleRate;
                        const auto [toLeft, toRight] = panGains (spacedPan (glidePan, (PanSpacing) panSpacing.load()), (PanLaw) panLaw.load());
                        const float peak = sineGain (frequency, glideLevelDb) * juce::Decibels::decibelsToGain (glideLevelDb);
                        glideLeft = toLeft * peak;
                        glideRight = toRight * peak;
                        // The second, that far above it, in the same place
                        const float gap = sineHolding ? 0.0f : glideGap.load();
                        const double second = std::min (sampleRate * 0.45, frequency * std::exp2 ((double) gap));
                        const float peak2 = gap > 0.0f ? sineGain (second, glideLevelDb) * juce::Decibels::decibelsToGain (glideLevelDb) : 0.0f;
                        glideOscStep2 = juce::MathConstants<double>::twoPi * second / sampleRate;
                        glideLeft2 = toLeft * peak2;
                        glideRight2 = toRight * peak2;
                        if (glideNoisy)
                        {
                            // A band of noise about there instead: that slice of the noise, cut sharply, as loud as the Sine dB makes it
                            const double half = std::exp2 (0.5 * (double) glideNoiseWidth.load());
                            Sound band;
                            band.cutoff = frequency / half > 20.5 ? frequency / half : 0.0;
                            band.top = frequency * half < std::min (19500.0, FilterDesign::maxFrequency (sampleRate) * 0.9) ? frequency * half : 0.0;
                            glideFilter.design (band, sampleRate); // its state carries on, so it moves without clicking
                            const float noisePeak = juce::Decibels::decibelsToGain (glideLevelDb + sineDb.load());
                            glideLeft = toLeft * noisePeak;
                            glideRight = toRight * noisePeak;
                            glideLeft2 = glideRight2 = 0.0f;
                        }
                    }
                }
                glideEnvelope += ((glideActive ? 1.0f : 0.0f) - glideEnvelope) * glideSmoothing;
                float value = 0.0f;
                if (glideNoisy)
                {
                    float noise;
                    if (tilted != nullptr)
                    {
                        if (glideNoiseIndex >= tilted->size())
                            glideNoiseIndex = 0;
                        noise = (*tilted)[glideNoiseIndex++];
                    }
                    else
                    {
                        noise = glidePink.next();
                    }
                    value = glideFilter.process (noise) * glideEnvelope;
                }
                else
                {
                    value = (float) std::sin (glideOscPhase) * glideEnvelope;
                    if ((glideOscPhase += glideOscStep) >= juce::MathConstants<double>::twoPi)
                        glideOscPhase -= juce::MathConstants<double>::twoPi;
                }
                l += value * glideLeft;
                r += value * glideRight;
                if (glideLeft2 != 0.0f || glideRight2 != 0.0f)
                {
                    const float value2 = (float) std::sin (glideOscPhase2) * glideEnvelope;
                    if ((glideOscPhase2 += glideOscStep2) >= juce::MathConstants<double>::twoPi)
                        glideOscPhase2 -= juce::MathConstants<double>::twoPi;
                    l += value2 * glideLeft2;
                    r += value2 * glideRight2;
                }
            }

            if (highPassing)
            {
                for (auto& stage : highPassStages[0])
                    l = stage.process (l);
                for (auto& stage : highPassStages[1])
                    r = stage.process (r);
            }
            if (lowPassing)
            {
                for (auto& stage : lowPassStages[0])
                    l = stage.process (l);
                for (auto& stage : lowPassStages[1])
                    r = stage.process (r);
            }

            left[i] += l * gain;
            if (numChannels > 1)
                right[i] += r * gain;
            else
                left[i] += r * gain;
        }
        lineAlong = (float) lineAlongNow();
        lineRound = (float) (linePhase * 0.5);
        squarePathAlong = (float) squareAlongNow();
    }

private:
    static constexpr double butterworthQs[] { 0.5098, 0.6013, 0.9000, 2.5629 }; // its four sections, for 8th order

    struct Biquad
    {
        FilterDesign::Biquad c;
        double s1 = 0, s2 = 0;
        float process (float x) noexcept
        {
            const double y = c.b0 * x + s1;
            s1 = c.b1 * x - c.a1 * y + s2;
            s2 = c.b2 * x - c.a2 * y;
            return (float) y;
        }
    };

    /// Paul Kellet's pink noise, scaled to 0 dB RMS (its raw RMS is about 1.74), so the level is the burst's RMS
    struct PinkNoise
    {
        juce::Random random;
        float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;

        float next() noexcept
        {
            const float white = random.nextFloat() * 2.0f - 1.0f;
            b0 = 0.99886f * b0 + white * 0.0555179f;
            b1 = 0.99332f * b1 + white * 0.0750759f;
            b2 = 0.96900f * b2 + white * 0.1538520f;
            b3 = 0.86650f * b3 + white * 0.3104856f;
            b4 = 0.55000f * b4 + white * 0.5329522f;
            b5 = -0.7616f * b5 - white * 0.0168980f;
            const float pink = b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362f;
            b6 = white * 0.115926f;
            return pink * (1.0f / 1.745f);
        }
    };

    /// Where a burst is, before it's turned into a sound: its pan (0 left, 1 right), its low cut (0 for none),
    /// how far under the volume it plays, and a band of its own if it has one
    struct Burst
    {
        int position = -1;
        float pan = 0.5f;
        double cutoff = 0.0;
        float levelDb = 0.0f;
        std::optional<BandEdges> rangeBand;
    };

    /// What a burst sounds like: its gain into each ear, its level, and its band (0 for an edge it hasn't)
    struct Sound
    {
        float leftGain = 0, rightGain = 0, peak = 1;
        double cutoff = 0.0, top = 0.0;
        std::optional<double> tilt; // Tilt's slope, if it's tilted
        double sine = 0.0; // Sine: the one frequency it plays, rather than noise in a band
    };

    /// A burst's band: a sharp low cut, Tilt's shelves, and a sharp low-pass, whichever it has
    struct Filter
    {
        bool bandLimited = false, topLimited = false, tilted = false;
        bool sine = false; // a sine wave, rather than what's put through it: what's put in is how loud
        double sinePhase = 0.0, sineStep = 0.0;
        std::array<Biquad, 4> stages; // an 8th-order Butterworth high-pass, for a sharp cut
        std::array<Biquad, tiltSections> tiltStages; // Tilt's shelves
        std::array<Biquad, 4> topStages; // a sharp low-pass, when it's a band

        /// New coefficients; the state carries on, so redesigning one that's playing doesn't click
        void design (const Sound& sound, double rate) noexcept
        {
            sine = sound.sine > 0.0;
            sineStep = juce::MathConstants<double>::twoPi * sound.sine / rate; // its phase carries on
            if (sine)
                return;
            bandLimited = sound.cutoff > 0.0;
            if (bandLimited)
                for (size_t i = 0; i < stages.size(); ++i)
                    stages[i].c = FilterDesign::design (Band::Shape::lowCut, sound.cutoff, 0.0, butterworthQs[i], rate);
            tilted = sound.tilt.has_value();
            if (tilted)
            {
                const auto sections = tiltFilter (*sound.tilt, rate);
                for (size_t i = 0; i < sections.size(); ++i)
                    tiltStages[i].c = sections[i];
            }
            topLimited = sound.top > 0.0;
            if (topLimited)
                for (size_t i = 0; i < topStages.size(); ++i)
                    topStages[i].c = FilterDesign::design (Band::Shape::highCut, sound.top, 0.0, butterworthQs[i], rate);
        }

        float process (float x) noexcept
        {
            if (sine)
            {
                const float value = x * (float) std::sin (sinePhase);
                if ((sinePhase += sineStep) >= juce::MathConstants<double>::twoPi)
                    sinePhase -= juce::MathConstants<double>::twoPi;
                return value;
            }
            if (bandLimited)
                for (auto& stage : stages)
                    x = stage.process (x);
            if (tilted)
                for (auto& stage : tiltStages)
                    x = stage.process (x);
            if (topLimited)
                for (auto& stage : topStages)
                    x = stage.process (x);
            return x;
        }
    };

    /// A burst. Each has its own noise: its own pink generator, or its own place in the looped tilted noise,
    /// somewhere random each time it plays.
    struct Voice
    {
        bool active = false;
        int age = 0;
        PinkNoise pink;
        size_t noiseIndex = 0;
        float peak = 0, leftGain = 0, rightGain = 0;
        bool slow = false; // Symmetry's Slow: one of its dots, with the longer release
        bool fast = false; // a repeated sine, with the shorter one
        bool sine = false; // a sine, with its own release
        bool band = false; // one of Bands', with theirs
        Filter filter;
    };

    /// Constant's noises, one for each position playing, each with its own noise. A row's all go through the
    /// same band, so they share its filter: they're added up first, and filtered once for each ear.
    struct HeldNoise
    {
        bool active = false;
        int band = 0; // its row
        PinkNoise pink;
        size_t noiseIndex = 0;
        float leftGain = 0, rightGain = 0, targetLeft = 0, targetRight = 0; // gliding to the targets, so changes don't click
    };
    struct HeldBand
    {
        bool active = false;
        std::array<Filter, 2> ears;
        Sound designed;
        float left = 0, right = 0; // this sample's noise, before the filter
    };

    /// Checker: one of its pannings, if any of its column's squares are on. Before the board, noise across the
    /// whole spectrum; the board, a noise for each run of rows that are on, cut sharply to them. Nothing's made
    /// up for a band's width, so a square is that slice of the noise before it; all the pannings together are as
    /// loud as one burst.
    void playCheckerPan (int index, int pans) noexcept
    {
        const int rows = checkerRows.load(), columns = checkerColumns.load();
        const int column = juce::jlimit (0, columns - 1, index * columns / std::max (1, pans));
        // In turn: just the one square
        const int turn = checkerInTurn.load() && ! checkerAlternate.load() ? checkerTurn : -2;
        const bool wholeColumn = checkerByColumn.load(), wholeRow = checkerByRow.load() && ! wholeColumn;
        if (turn == -1)
            return;
        const int turnRow = turn >= 0 ? rows - 1 - turn / columns : -1;
        auto ofBoard = [&] (int row) { return turn >= 0 && wholeRow ? row == turnRow && isCheckerSounding (row, column) : turn >= 0 && ! wholeColumn ? row == turnRow : isCheckerSounding (row, column); };
        auto sounding = [&] (int row) { return ofBoard (row) != checkerNullPass; }; // Null's context: the rows it leaves
        // Whether a panning has anything of the board to play
        auto plays = [&] (int panning)
        {
            if (panning < 0 || panning >= pans)
                return false;
            const int itsColumn = juce::jlimit (0, columns - 1, panning * columns / std::max (1, pans));
            if (turn >= 0 && wholeRow)
                return isCheckerSounding (turnRow, itsColumn);
            if (turn >= 0)
                return turn % columns == itsColumn;
            for (int row = 0; row < rows; ++row)
                if (isCheckerSounding (row, itsColumn))
                    return true;
            return false;
        };
        // The noise before the board: under what's about to play, and the one panning either side of it
        if (! (plays (index) || (! checkerBoard && checkerSides.load() && (plays (index - 1) || plays (index + 1)))))
            return;

        Sound sound;
        const float pan = ((float) index + 0.5f) / (float) std::max (1, pans);
        std::tie (sound.leftGain, sound.rightGain) = panGains (spacedPan (pan, (PanSpacing) panSpacing.load()), (PanLaw) panLaw.load());
        sound.peak = juce::Decibels::decibelsToGain (checkerLevelDb) / std::sqrt ((float) std::max (1, pans));
        auto start = [&]
        {
            Voice* voice = &voices[0];
            for (auto& candidate : voices)
            {
                if (! candidate.active) { voice = &candidate; break; }
                if (candidate.peak < voice->peak) voice = &candidate;
            }
            voice->leftGain = sound.leftGain;
            voice->rightGain = sound.rightGain;
            voice->peak = sound.peak;
            voice->filter = {};
            voice->filter.design (sound, sampleRate);
            voice->noiseIndex = (size_t) noiseStarts.nextInt (1 << noiseOrder); // each its own noise
            voice->age = 0;
            voice->active = true;
            voice->fast = voice->slow = voice->sine = voice->band = false;
        };

        if (! checkerBoard)
        {
            start();
            return;
        }
        for (int row = 0; row < rows;)
        {
            if (! sounding (row)) { ++row; continue; }
            int last = row;
            while (last + 1 < rows && sounding (last + 1))
                ++last;
            sound.cutoff = row > 0 ? checkerEdge (row, rows) : 0.0;
            sound.top = last + 1 < rows ? std::min (checkerEdge (last + 1, rows), FilterDesign::maxFrequency (sampleRate) * 0.9) : 0.0;
            start();
            row = last + 1;
        }
    }

    /// A short beep of a sine at a frequency, panned where the chord that's playing is
    void startSineHz (double frequency) noexcept
    {
        Burst burst;
        burst.pan = chordPan;
        auto sound = soundOf (Mode::grid, burst, true);
        sound.sine = juce::jlimit (20.0, sampleRate * 0.45, frequency);
        sound.peak = sineGain (sound.sine);
        noteSine (sound.sine);
        Voice* voice = &voices[0];
        for (auto& candidate : voices)
        {
            if (! candidate.active) { voice = &candidate; break; }
            if (candidate.peak < voice->peak) voice = &candidate;
        }
        voice->leftGain = sound.leftGain;
        voice->rightGain = sound.rightGain;
        voice->peak = sound.peak;
        voice->filter = {};
        voice->filter.design (sound, sampleRate);
        voice->noiseIndex = (size_t) noiseStarts.nextInt (1 << noiseOrder);
        voice->age = 0;
        voice->active = true;
        voice->slow = voice->band = false;
        voice->fast = voice->sine = true;
    }

    void trigger() noexcept
    {
        const auto modeNow = (Mode) mode.load();
        Burst burst;

        // Bands: the next band down, just that slice of the noise, in the middle
        if (modeNow == Mode::bands)
        {
            currentPosition = -1;
            const int count = bands.load();
            bandsTurn = (bandsTurn + 1) % count;
            // Depth: a level a cycle (an area's every turn, the bands' once through them all), from the floor up; the context stays where it is
            const int levels = std::max (1, depth.load());
            if ((bandsTurn == 0 || isBandsAreaDrawn()) && ++bandsDepthLevel >= levels)
                bandsDepthLevel = 0;
            bandsDepthLevel = juce::jlimit (0, levels - 1, bandsDepthLevel);
            bandsLevelDb = levels > 1 ? floorDb.load() * (float) (depthReversed.load() ? bandsDepthLevel : levels - 1 - bandsDepthLevel) / (float) (levels - 1) : 0.0f;
            const int band = count - 1 - bandsTurn;
            const double ceiling = std::min (19990.0, FilterDesign::maxFrequency (sampleRate) * 0.9);
            const int columnCount = bandsColumns.load(), area = bandsArea.load();
            bool drawn = false;
            // Its area, if one's drawn: every cell of it at once, each column its own noise, the cells one over another as one band
            for (int column = 0; column < columnCount; ++column)
                for (int row = 0; row < count; ++row)
                {
                    if (! getBandsCell (area, row, column))
                        continue;
                    int last = row;
                    while (last + 1 < count && getBandsCell (area, last + 1, column))
                        ++last;
                    const double bottomEdge = bandsEdge (row, count), topEdge = bandsEdge (last + 1, count);
                    startBandVoice (bottomEdge > 20.5 ? bottomEdge : 0.0, topEdge < ceiling ? topEdge : 0.0, bandsColumnPan (column, columnCount));
                    drawn = true;
                    row = last;
                }
            if (drawn)
            {
                bandsTurn = -1;
                bandsShown = -2 - (bandsShown.load() == -2 ? 1 : 0); // a turn, for the field to show
                return;
            }
            // None drawn: each band in its turn, at every column at once
            const double bottomEdge = bandsEdge (band, count), topEdge = bandsEdge (band + 1, count);
            for (int column = 0; column < columnCount; ++column)
                startBandVoice (bottomEdge > 20.5 ? bottomEdge : 0.0, topEdge < ceiling ? topEdge : 0.0, bandsColumnPan (column, columnCount));
            bandsShown = band;
            return;
        }

        // Checker: a turn of noise across the spectrum at its pannings, then a turn of the board itself
        if (modeNow == Mode::checker)
        {
            currentPosition = -1;
            const bool alternate = checkerAlternate.load();
            const bool nulls = alternate || checkerNull.load();
            checkerBoard = nulls || ! checkerBoard; // Null: every turn's the board's, its context in its own time
            const bool fresh = nulls || ! checkerBoard; // a turn that moves on
            // Flip: after so many boards, the other squares, from the noise before them on
            const int flipEvery = alternate ? 1 : checkerFlipEvery.load(); // Alternate: the other squares every turn
            const bool inTurn = checkerInTurn.load() && ! alternate;
            const int rows = checkerRows.load(), columns = checkerColumns.load(), pans = getCheckerPans();
            // The next square that's on after this one, in reading order from the top left; -1 when there's none left
            const bool byColumn = checkerByColumn.load(), byRow = checkerByRow.load() && ! byColumn;
            auto nextTurn = [&] (int after)
            {
                // A column at a time: the next column with anything on (kept as its top square)
                for (int column = after < 0 ? 0 : after % columns + 1; byColumn && column < columns; ++column)
                    for (int row = 0; row < rows; ++row)
                        if (isCheckerSounding (row, column))
                            return column;
                if (byColumn)
                    return -1;
                // A row at a time: the next row down with anything on (kept as its first square)
                for (int fromTop = after < 0 ? 0 : after / columns + 1; byRow && fromTop < rows; ++fromTop)
                    for (int column = 0; column < columns; ++column)
                        if (isCheckerSounding (rows - 1 - fromTop, column))
                            return fromTop * columns;
                if (byRow)
                    return -1;
                for (int at = after + 1; at < rows * columns; ++at)
                    if (isCheckerSounding (rows - 1 - at / columns, at % columns))
                        return at;
                return -1;
            };
            if (flipEvery <= 0)
                checkerFlipped = false;
            // Depth: each cycle (a board, or in turn once through its squares) a level louder, from the floor up to the volume
            bool cycled = false;
            if (! inTurn)
            {
                cycled = fresh && checkerStarted;
                checkerTurn = -1;
                if (flipEvery > 0 && fresh && checkerBoards >= flipEvery)
                {
                    checkerFlipped = ! checkerFlipped.load();
                    checkerBoards = 0;
                }
                if (checkerBoard)
                    ++checkerBoards;
            }
            else if (fresh || checkerTurn < 0)
            {
                checkerTurn = nextTurn (std::min (checkerTurn, rows * columns));
                if (checkerTurn < 0)
                {
                    cycled = checkerStarted;
                    // Through them all: again from the first, flipped if it's time
                    if (flipEvery > 0 && ++checkerBoards >= flipEvery)
                    {
                        checkerFlipped = ! checkerFlipped.load();
                        checkerBoards = 0;
                    }
                    checkerTurn = nextTurn (-1);
                }
            }
            checkerStarted = true;
            const int levels = std::max (1, depth.load());
            if (cycled && ++checkerDepthLevel >= levels)
                checkerDepthLevel = 0;
            checkerDepthLevel = std::min (checkerDepthLevel, levels - 1);
            checkerLevelDb = levels > 1 ? floorDb.load() * (float) (depthReversed.load() ? checkerDepthLevel : levels - 1 - checkerDepthLevel) / (float) (levels - 1) : 0.0f;
            checkerTurnShown = checkerTurn;
            checkerShown = checkerBoard ? 2 : 1;
            checkerPan = 0;
            checkerPanEnd = pans;
            if (inTurn && checkerTurn >= 0 && byRow)
            {
                // a row goes right across
            }
            else if (inTurn && checkerTurn >= 0)
            {
                // Just its column's pannings, so it doesn't wait for the ones to its left
                const int column = checkerTurn % columns;
                checkerPan = (column * pans + columns - 1) / columns;
                checkerPanEnd = ((column + 1) * pans + columns - 1) / columns;
                if (! checkerBoard && checkerSides.load())
                {
                    // The noise before it: under it, and the one panning either side
                    checkerPan = std::max (0, checkerPan - 1);
                    checkerPanEnd = std::min (pans, checkerPanEnd + 1);
                }
            }
            else if (inTurn)
            {
                checkerPanEnd = 0; // nothing's on
            }
            checkerNullFrom = checkerPan;
            checkerNullTo = checkerPanEnd;
            checkerIn = 0;
            checkerRunning = true;
            return;
        }

        // Glide: no dots in turn, just noise across the band pass under the sine, where it is now
        if (glideActive && ! sineHolding && (modeNow == Mode::grid || modeNow == Mode::line))
        {
            burst.pan = juce::jlimit (0.0f, 1.0f, glidePan);
            burst.levelDb = glideLevelDb;
            burst.rangeBand = BandEdges { highPass.load() > 20.5f ? (double) highPass.load() : 0.0, lowPass.load() < maxLowPass - 0.5f ? (double) lowPass.load() : 0.0 };
            currentPosition = -1;
            if (! glideNoisy)
                noteSine (glideOscStep * sampleRate / juce::MathConstants<double>::twoPi);
            startVoice (modeNow, burst, true, false, true);
            return;
        }

        // What the line plays after its first: its mirror twin, the rectangle's other corners and its dot
        if (extraNext < extraCount)
        {
            burst = extraQueue[(size_t) extraNext++];
            currentPosition = burst.position;
            startVoice (modeNow, burst);
            return;
        }

        // The line's dot hitting again first, if it hits more than once a cycle
        // Per dot: the line hits on every turn, at a steady tempo, and a dot hits along with every so many of its hits
        const bool lineLive = modeNow == Mode::square && symmetryOn.load() && symmetryLineOn.load() && symmetryGroups.load() != 7;
        const bool together = lineLive && (symmetryLinePerDot.load() || symmetryGroups.load() == 8); // Circle only: just its dot, every turn

        const bool lineAgain = lineLive && lineHitsLeft > 0 && (pendingAfterLine.has_value() || together);

        // A cycle's first burst, held back while the line's dot played: now it plays
        if (pendingAfterLine.has_value() && ! lineAgain)
        {
            lineHitsLeft = 0;
            burst = *pendingAfterLine;
            pendingAfterLine.reset();
            currentPosition = burst.position;
            lastSymmetryPosition = burst.position;
            startVoice (modeNow, burst);
            return;
        }

        if (lineAgain)
        {
            if (pendingAfterLine.has_value())
                burst = *pendingAfterLine; // still held, till the line's had its hits
            pendingAfterLine.reset();
        }
        else if (modeNow == Mode::sequence || modeNow == Mode::points || modeNow == Mode::triangle || modeNow == Mode::angle || modeNow == Mode::finder)
        {
            // The bursts it's been given, in order, round and round
            const int length = sequenceLength.load();
            if (length <= 0)
                return;
            if (const int generation = sequenceGeneration.load(); generation != playingGeneration)
            {
                playingGeneration = generation;
                sequenceIndex = 0;
                sequencePlayed = 0;
            }
            const auto index = (size_t) (sequenceIndex % length);
            burst.pan = juce::jlimit (0.0f, 1.0f, sequencePan[index].load());
            burst.cutoff = sequenceCutoff[index].load();
            if (burst.cutoff <= 20.5)
                burst.cutoff = 0.0;
            burst.levelDb = sequenceLevelDb[index].load();
            currentPosition = (int) index;
            int next = ((int) index + 1) % length;
            if (modeNow == Mode::finder)
            {
                // The finder's tones follow the depth: every tone at each level (and its repeats) before the next, on each
                // Dot; otherwise the whole round at each level, quietest first (or loudest, reversed)
                const int depthRuns = depth.load(), repeats = depthRepeats.load();
                depthLevel = juce::jlimit (0, depthRuns - 1, depthLevel);
                if (depthRuns > 1)
                    burst.levelDb += floorDb.load() * (float) (depthReversed.load() ? depthLevel : depthRuns - 1 - depthLevel) / (float) (depthRuns - 1);
                const bool each = (DepthUnit) depthUnit.load() == DepthUnit::dot;
                if (each)
                    next = (int) index;
                if (each || next == 0)
                {
                    if (++depthRepeat >= repeats)
                    {
                        depthRepeat = 0;
                        if (++depthLevel >= depthRuns)
                        {
                            depthLevel = 0;
                            if (each)
                                next = ((int) index + 1) % length;
                        }
                    }
                }
            }
            sequenceIndex = next;
            sequenceProgress = ((juce::int64) playingGeneration << 32) | (juce::int64) (++sequencePlayed);
        }
        else
        {
            const bool panned = modeNow == Mode::spots || modeNow == Mode::range; // across the pan range, in its steps

            // Everything plays a row at a time
            const auto [rowCount, rowLength] = layout (modeNow);

            // Only the grid has positions you pick out
            // or Symmetry's 1 group, with Nearest, only the columns nearest its line
            const bool nearestOnly = modeNow == Mode::square && isSymmetryEdgeNearestActive();
            bool anySelected = nearestOnly;
            for (int p = 0; modeNow == Mode::grid && p < rowCount * rowLength && ! anySelected; ++p)
                anySelected = isSelected (p);
            auto isSelected = [&] (int p) { return nearestOnly ? symmetryPositionPlays (p) : this->isSelected (p); };

            // By columns, it goes down each column in turn rather than along each row: seqRow is then the column
            // it's on, and seqColumn how far down it. Everything below is in those terms: a line, and along it.
            const auto unit = (DepthUnit) depthUnit.load();
            const bool byColumn = unit == DepthUnit::column;
            const int lineCount = byColumn ? rowLength : rowCount, lineLength = byColumn ? rowCount : rowLength;
            auto positionOf = [&] (int line, int along) { return byColumn ? along * rowLength + line : line * rowLength + along; };

            // Path (the grid's): the shortest way through all its dots (or the picked ones), there and back, the
            // ends once each way; each dot at every level, and its repeats, before the next
            // Picked: the picked dots in the order they were picked, round and round
            const bool pickedPlays = modeNow == Mode::grid && unit == DepthUnit::picked;
            const bool pathPlays = (modeNow == Mode::grid && unit == DepthUnit::path) || pickedPlays;
            if (pathPlays)
            {
                juce::uint64 key = (juce::uint64) rowCount * 1000003u + (juce::uint64) rowLength * 10007u + (juce::uint64) numRows.load() * 131u + (anySelected ? 1u : 0u);
                for (const auto& word : selected)
                    key = key * 6364136223846793005ULL + word.load() + 1442695040888963407ULL;
                const int picks = pickedPlays ? pickCount.load() : 0;
                for (int i = 0; i < picks; ++i)
                    key = key * 6364136223846793005ULL + (juce::uint64) pickOrder[(size_t) i].load() + 99991u;
                key = key * 31u + (pickedPlays ? 7u : 3u);
                if (key != gridPathKey)
                {
                    gridPathKey = key;
                    if (pickedPlays)
                    {
                        // As they were picked; with none picked, every dot as it's read
                        gridPathLength = 0;
                        for (int i = 0; i < picks; ++i)
                            if (const int position = pickOrder[(size_t) i].load(); position < rowCount * rowLength)
                                gridPath[(size_t) gridPathLength++] = position;
                        if (gridPathLength == 0)
                            for (int position = 0; position < std::min (rowCount * rowLength, maxGridPositions); ++position)
                                gridPath[(size_t) gridPathLength++] = position;
                    }
                    else
                    buildGridPath (rowCount, rowLength, anySelected);
                    gridPathAt = 0;
                    gridPathForward = true;
                    gridPathStarted = false;
                    depthLevel = depthRepeat = 0;
                    seqGridDot = 0;
                }
                const int depthRuns = depth.load(), repeats = depthRepeats.load();
                const bool gridCells = gridCellsOn.load();
                if (! gridPathStarted)
                {
                    gridPathStarted = true;
                }
                else if (gridCells && seqGridDot < 3)
                {
                    ++seqGridDot; // a 2 x 2 plays all four of its dots
                }
                else
                {
                    seqGridDot = 0;
                    if (++depthRepeat >= repeats)
                    {
                        depthRepeat = 0;
                        if (++depthLevel >= depthRuns)
                        {
                            depthLevel = 0;
                            if (pickedPlays)
                            {
                                gridPathAt = (gridPathAt + 1) % std::max (1, gridPathLength); // round again from the first picked
                            }
                            else if (gridPathLength > 1)
                            {
                                if (gridPathForward && gridPathAt >= gridPathLength - 1)
                                    gridPathForward = false; // turning back at its end
                                else if (! gridPathForward && gridPathAt <= 0)
                                    gridPathForward = true;
                                gridPathAt += gridPathForward ? 1 : -1;
                            }
                        }
                    }
                }
                depthLevel = std::min (depthLevel, depthRuns - 1);
                const int position = gridPath[(size_t) juce::jlimit (0, std::max (0, gridPathLength - 1), gridPathAt)];
                currentGridDot = seqGridDot;
                burst = burstAt (modeNow, position, gridCells ? seqGridDot : position % rowLength);
                currentPosition = burst.position;
                if (depthRuns > 1)
                    burst.levelDb += floorDb.load() * (float) (depthReversed.load() ? depthLevel : depthRuns - 1 - depthLevel) / (float) (depthRuns - 1);
                seqRow = seqColumn = -1; // so the other orders start afresh after it
            }
            else
            { // the other orders, a line at a time

            auto nextInRow = [&] (int line, int after)
            {
                for (int along = after + 1; along < lineLength; ++along)
                    if (! anySelected || isSelected (positionOf (line, along)))
                        return along;
                return -1;
            };
            auto nextRowWithSomething = [&] (int after)
            {
                for (int step = 1; step <= lineCount; ++step)
                    if (const int line = (std::max (after, -1) + step) % lineCount; nextInRow (line, -1) >= 0)
                        return line;
                return 0;
            };

            // Starting out, or the line it was on has gone (or has nothing selected in it now), or it's changed which way it goes
            const int depthRuns = depth.load(), repeats = depthRepeats.load();
            if (byColumn != seqByColumn)
            {
                seqByColumn = byColumn;
                seqRow = seqColumn = -1;
            }
            if (seqRow < 0 || seqRow >= lineCount || nextInRow (seqRow, -1) < 0)
            {
                seqRow = nextRowWithSomething (seqRow < lineCount ? seqRow : -1);
                seqColumn = -1;
                depthLevel = 0;
                depthRepeat = 0;
            }

            // A position that's a 2 x 2 plays all four of its dots before anything else happens to it
            const bool gridCells = modeNow == Mode::grid && gridCellsOn.load();
            if (seqColumn < 0)
            {
                seqColumn = std::max (0, nextInRow (seqRow, -1)); // the very first one
                seqGridDot = 0;
            }
            else if (gridCells && seqGridDot < 3 && (! anySelected || isSelected (positionOf (seqRow, seqColumn))))
            {
                ++seqGridDot;
            }
            else
            {
                seqGridDot = 0;

                // What would play next, in order
                int nextRow = seqRow, nextColumn = nextInRow (seqRow, seqColumn);
                const bool rowEnded = nextColumn < 0;
                if (rowEnded)
                {
                    nextRow = nextRowWithSomething (seqRow);
                    nextColumn = std::max (0, nextInRow (nextRow, -1));
                }
                const bool cycleEnded = rowEnded && nextRow <= seqRow;

                // The unit the depth works on (a dot, a row or column, or the whole cycle) has just played. It plays again
                // at this level until it's had its repeats, then a level louder, and after the loudest, it moves on.
                if (unit == DepthUnit::dot || ((unit == DepthUnit::row || byColumn) && rowEnded) || (unit == DepthUnit::cycle && cycleEnded))
                {
                    bool movesOn = false;
                    if (++depthRepeat >= repeats)
                    {
                        depthRepeat = 0;
                        if (++depthLevel >= depthRuns)
                        {
                            depthLevel = 0;
                            movesOn = true;
                        }
                    }

                    if (! movesOn)
                    {
                        // Back to the start of the unit
                        if (unit == DepthUnit::dot && (! anySelected || isSelected (positionOf (seqRow, seqColumn))))
                        {
                            nextRow = seqRow;
                            nextColumn = seqColumn;
                        }
                        else if (unit == DepthUnit::row || byColumn)
                        {
                            nextRow = seqRow;
                            nextColumn = std::max (0, nextInRow (seqRow, -1));
                        }
                        else if (unit == DepthUnit::cycle)
                        {
                            nextRow = nextRowWithSomething (-1);
                            nextColumn = std::max (0, nextInRow (nextRow, -1));
                        }
                    }
                }
                seqRow = nextRow;
                seqColumn = nextColumn;
            }
            depthLevel = std::min (depthLevel, depthRuns - 1); // if the depth's come down

            const int row = byColumn ? seqColumn : seqRow, column = byColumn ? seqRow : seqColumn;
            const int position = panned ? row : row * rowLength + column;
            const int repeat = gridCells ? seqGridDot : column; // for a spot or a band, which pan position it's at; for a 2 x 2, which dot
            currentGridDot = seqGridDot;
            burst = burstAt (modeNow, position, repeat);
            currentPosition = burst.position; // on the way back along a line in steps, the position it's at again

            // Quietest first: each level is a step up, from the floor to full level
            if (depthRuns > 1)
                burst.levelDb += floorDb.load() * (float) (depthReversed.load() ? depthLevel : depthRuns - 1 - depthLevel) / (float) (depthRuns - 1);
            } // the other orders
        }

        // Symmetry's line: when a new cycle starts, its dot plays first, then takes a step
        // One group in 3D: a round louder, then three quieter
        if (lineAgain)
        {
        }
        else if (modeNow == Mode::square && symmetryOn.load() && symmetryGroups.load() == 1 && symmetryRounds.load())
        {
            if (roundsLastPosition >= 0 && burst.position < roundsLastPosition)
                roundsAt = (roundsAt + 1) % 4;
            roundsLastPosition = burst.position;
            symmetryRoundShown = roundsAt;
            if (burst.position < getSymmetryShapeCount() && symmetryCentre.load() != 2)
                burst.levelDb += roundsAt == 0 ? symmetryRoundsDb.load() : -symmetryRoundsDb.load();
        }
        else
        {
            roundsAt = 0;
            roundsLastPosition = -1;
        }

        // 5 dots: a louder dot on the centre, the centre (one cycle, and a rest the next), then a quieter one
        if (modeNow == Mode::square && symmetryOn.load() && symmetryGroups.load() == 7)
        {
            if (burst.position == 0 && fiveLastPosition != 0)
                fiveCentreOnce = ! fiveCentreOnce;
            fiveLastPosition = burst.position;
            if (burst.position == 2)
                burst.levelDb += fiveSpreadDb.load(); // the louder dot, on the same spot
            else if (burst.position == 4)
                burst.levelDb -= fiveSpreadDb.load(); // the quieter one
            else if (! fiveCentreOnce && burst.position == 3)
                burst.levelDb = -200.0f; // the centre's round off
        }

        if (modeNow == Mode::square && symmetryOn.load() && symmetryLineOn.load() && symmetryGroups.load() != 7) // 5 dots has no line's dot
        {
            const float low = symmetryLineLow.load(), high = symmetryLineHigh.load();
            if (symmetryLineRestart.exchange (false))
            {
                symmetryLineT = 0.0f;
                symmetryLineRising = true;
                symmetryCircleAngle = juce::MathConstants<float>::halfPi; // the circle's from the top
                symmetryWaveCornerAt = 0;
                symmetryWaveRising = true;
                symmetryRectRound = 0.5f * rectWidth.load() / (2.0f * (rectWidth.load() + rectHeight.load())); // the top's middle
            }
            const bool rect = hasSymmetryLineRect();
            const bool wave = symmetryLineWave.load() && ! symmetryLineCircle.load() && ! rect;
            const bool zigzag = hasSymmetryLineZigzag();
            const int waveCorners = getSymmetryWaveCornerCount();
            symmetryWaveCornerAt = std::min (symmetryWaveCornerAt, waveCorners - 1); // if it's had teeth taken away
            const float lowDb = symmetryLineLowDb.load(), highDb = symmetryLineHighDb.load();
            symmetryLineY = low + (high - low) * symmetryLineT; // how far along it it's got, 0 to 1, wherever its ends are now
            // Travelling (Line only, Circle only, Square): a new cycle, and the whole shape's a step further along its
            // path; the dot held for this cycle, placed before it moved, goes where it is now
            if (lastSymmetryPosition >= 0 && ! lineAgain && (burst.position < lastSymmetryPosition || getSymmetryCount() == 1) && isLineTravelActive())
            {
                float next = lineTravelT + (lineTravelRising ? 1.0f : -1.0f) * lineTravelStep.load();
                if (next > 1.0f) { next = std::max (0.0f, 2.0f - next); lineTravelRising = false; }
                if (next < 0.0f) { next = std::min (1.0f, -next); lineTravelRising = true; }
                lineTravelT = next;
                lineTravelShown = next;
                const auto moved = burstAt (modeNow, burst.position, 0);
                burst.pan = moved.pan;
                burst.cutoff = moved.cutoff;
            }
            const bool circle = symmetryLineCircle.load();
            const auto point = circle ? symmetryCirclePoint (symmetryCircleAngle)
                             : rect ? symmetryRectPoint (symmetryRectRound)
                             : wave ? symmetryWaveCorner (symmetryWaveCornerAt)
                             : zigzag ? symmetryZigzagPoint (symmetryLineT) : symmetryLinePoint (symmetryLineY);
            // A new cycle: back to an earlier dot, or with just one dot a cycle, any dot after the first
            const bool newCycle = lastSymmetryPosition >= 0 && (burst.position < lastSymmetryPosition || getSymmetryCount() == 1);
            bool linePlays = newCycle || lineAgain;
            if (! lineAgain && isSymmetryEdgeNearestActive() && symmetryCentre.load() != 2)
            {
                // Nearest: the top row's two, the line's dot, then the rows below. The cycle's columns are the ones
                // either side of where the line's dot will play in it, fixed as it starts; its first dot, picked
                // by the last cycle's, picked again: the first that plays, from the top left
                if (newCycle || lastSymmetryPosition < 0)
                {
                    edgeNearestX = isSymmetryParallelActive() ? symmetryLineT : point.x; // along the two lines, how far along its own
                    int first = 0;
                    while (first < getSymmetryCount() - 1 && ! symmetryPositionPlays (first))
                        ++first;
                    if (burst.position != first)
                    {
                        const int rowLength = std::max (1, layout (modeNow).second), row = first / rowLength, column = first % rowLength;
                        const float depthDb = burst.levelDb - burstAt (modeNow, burst.position, seqByColumn ? seqRow : seqColumn).levelDb;
                        burst = burstAt (modeNow, first, column);
                        burst.levelDb += depthDb; // as far up from the floor as the one it replaces
                        currentPosition = burst.position;
                        seqRow = seqByColumn ? column : row;
                        seqColumn = seqByColumn ? row : column;
                    }
                }
                const int across = symmetryAcrossDots.load();
                linePlays = lastSymmetryPosition >= 0 && lastSymmetryPosition < across && burst.position >= across; // off the top row
            }
            if (together)
                linePlays = true; // the line on every turn
            const bool beforeEach = hasLineCorners() && ! together; // the line's dot before each corner, in turns
            if (beforeEach && ! lineAgain)
                linePlays = true;
            int togetherDot = -2;
            if (linePlays)
            {
                lineHitsLeft = lineAgain ? lineHitsLeft - 1 : getSymmetryLineHitsNow() - 1; // how many more before the held one plays
                if (together)
                {
                    // The dot at the same moment as this hit of the line's, not in a turn of its own
                    togetherDot = burst.position;
                    if (burst.position >= 0)
                        startVoice (modeNow, burst);
                }
                else
                {
                    pendingAfterLine = burst;
                }
                burst = {};
                burst.position = getSymmetryCount();
                const float waveShare = symmetryWaveCornerShare (symmetryWaveCornerAt);
                playSquareDot (burst, { 2, point.x, point.y, 0.0f, 0.0f }, 0,
                               (circle ? depthDbPerField * symmetryCircleDepth (symmetryCircleAngle)
                                       : lowDb + (highDb - lowDb) * (wave ? waveShare : symmetryLineT)) // nearer is louder
                                   + (zigzag ? symmetryZigzagRowDb (symmetryLineT) : 0.0f) + symmetryLineDb.load());
                // Then, mirrored, its twin, the same place mirrored across the middle, as near or far; the rectangle's
                // corners come first, each with its twin, and its dot last
                extraCount = extraNext = 0;
                const auto queue = [this] (juce::Point<float> at, int position, float levelDb)
                {
                    Burst extra;
                    extra.position = position;
                    playSquareDot (extra, { 2, at.x, at.y, 0.0f, 0.0f }, 0, levelDb);
                    extraQueue[(size_t) extraCount++] = extra;
                };
                const bool mirror = symmetryLineMirror.load();
                const int lineDot = burst.position;
                const float lineLevel = burst.levelDb;
                if (rect && symmetryGroups.load() != 5 && ! lineAgain) // on its own, its corners are the shape's dots, played already
                {
                    const auto corners = getSymmetryRect();
                    burst = {};
                    burst.position = lineDot + 2;
                    playSquareDot (burst, { 2, corners.dot (0).x, corners.dot (0).y, 0.0f, 0.0f }, 0, lineLevel);
                    for (int corner = 0; corner < 4; ++corner)
                    {
                        if (corner > 0)
                            queue (corners.dot (corner), lineDot + 2 + corner, lineLevel);
                        if (mirror)
                            queue ({ 1.0f - corners.dot (corner).x, corners.dot (corner).y }, lineDot + 6 + corner, lineLevel);
                    }
                    queue (point, lineDot, lineLevel);
                }
                if (mirror)
                    queue ({ 1.0f - point.x, point.y }, lineDot + 1, lineLevel);
                currentPosition = burst.position;

                // Round the circle, clockwise; or along the line, turning back at either end
                // Step is the share of the line it crosses in a cycle (once round the dots), however long the line is and
                // however many times it hits in that cycle: each hit goes its share of that
                int hitsACycle = getSymmetryLineHitsNow();
                if (together || beforeEach)
                {
                    int dots = 0;
                    for (int position = 0; position < getSymmetryCount(); ++position)
                        dots += symmetryPositionPlays (position) ? 1 : 0;
                    hitsACycle *= std::max (1, dots); // its hits with every dot
                }
                const float step = symmetryLineStep.load() / (float) std::max (1, hitsACycle); // round the circle or the rectangle, the same
                symmetryCircleAngle = std::remainder (symmetryCircleAngle - (circle ? juce::MathConstants<float>::twoPi * step : 0.0f), juce::MathConstants<float>::twoPi);
                if (rect)
                    symmetryRectRound = std::fmod (symmetryRectRound + step, 1.0f); // clockwise round the rectangle
                // The line's length counts its depth too, at the 3D line's dB per field, so a short line pushed far back
                // still takes a while to cross: Step is a distance, in field widths, along it in three dimensions
                // (the zigzag's, along its edges)
                const float flat = zigzag ? symmetryZigzagLength() : high - low;
                const float depth = (highDb - lowDb) / depthDbPerField, length = std::sqrt (flat * flat + depth * depth);
                juce::ignoreUnused (length);
                // The line split into a whole number of equal steps, so the dot always lands on both ends
                const int steps = juce::jmax (1, juce::roundToInt (1.0f / juce::jmax (1.0e-4f, step)));
                int at = juce::jlimit (0, steps, juce::roundToInt (symmetryLineT * (float) steps));
                at += symmetryLineRising ? 1 : -1;
                if (at > steps) { at = juce::jmax (0, steps - 1); symmetryLineRising = false; }
                if (at < 0) { at = juce::jmin (steps, 1); symmetryLineRising = true; }
                symmetryLineT = (float) at / (float) steps;
                symmetryLineY = low + (high - low) * symmetryLineT;

                // The wave's next corner, turning back at either end
                if (waveCorners > 1)
                {
                    int corner = symmetryWaveCornerAt + (symmetryWaveRising ? 1 : -1);
                    if (corner >= waveCorners) { corner = waveCorners - 2; symmetryWaveRising = false; }
                    if (corner < 0) { corner = 1; symmetryWaveRising = true; }
                    symmetryWaveCornerAt = corner;
                }
            }
            symmetryWaveShownCorner = symmetryWaveCornerAt;
            symmetryRectShownRound = symmetryRectRound;
            symmetryLineShownT = symmetryLineT;
            symmetryLineShownDb = lowDb + (highDb - lowDb) * (wave ? symmetryWaveCornerShare (symmetryWaveCornerAt) : symmetryLineT);
            symmetryCircleShownAngle = symmetryCircleAngle;
            if (togetherDot == -2)
                lastSymmetryPosition = pendingAfterLine.has_value() ? -1 : burst.position;
            else if (togetherDot >= 0)
                lastSymmetryPosition = togetherDot; // the dot that hit with the line
        }
        if (streamsPlay (modeNow) && currentPosition >= 0 && currentPosition < maxStreams)
        {
            // Its window opens; Frozen, on the same stretch of noise as every time
            auto& stream = streams[(size_t) currentPosition];
            stream.windowFloor = stream.windowAge >= 0 ? stream.window : 0.0f;
            stream.windowAge = 0;
            stream.windowLength = std::max (2, streamWindowSamples);
            if (streamFrozen.load())
            {
                stream.pink = PinkNoise { juce::Random ((juce::int64) (9000 + currentPosition)) };
                stream.noiseIndex = (size_t) (currentPosition * 7919 + 101);
            }
            return;
        }

        // Chord: a column's picked sines all sound in the turn of the first of them, and the others' own turns are passed over
        if (modeNow == Mode::grid && sineChord.load() && ! constant.load() && ! gridCellsOn.load() && burst.position >= 0 && isSelected (burst.position))
        {
            const auto [rowCount, rowLength] = layout (modeNow);
            const int count = std::min (rowCount * rowLength, maxGridPositions), column = burst.position % std::max (1, rowLength);
            auto sounds = [&] (int position) { return isSelected (position) && sineOn.load() != isSineSwapped (position); };
            if (sounds (burst.position))
            {
                int first = -1, members = 0;
                for (int position = column; position < count; position += std::max (1, rowLength))
                    if (sounds (position))
                    {
                        if (first < 0) first = position;
                        ++members;
                    }
                if (members > 1 && burst.position != first && ++chordSkips < 4096)
                {
                    trigger(); // on to whatever's next
                    return;
                }
                chordSkips = 0;
                chordPan = burst.pan; // where a dragged EQ band's beep goes too
                startVoice (modeNow, burst);
                if (members > 1)
                {
                    const float depthDb = burst.levelDb - burstAt (modeNow, burst.position, column).levelDb; // as far up from the floor
                    chordMember = true;
                    for (int position = first + rowLength; position < count; position += rowLength)
                        if (sounds (position))
                        {
                            auto other = burstAt (modeNow, position, column);
                            other.levelDb += depthDb;
                            startVoice (modeNow, other);
                        }
                    chordMember = false;
                }
                return;
            }
        }
        chordSkips = 0;
        startVoice (modeNow, burst);
    }

    /// A burst, in a voice of its own
    void startVoice (Mode modeNow, const Burst& burst, bool afterNoise = false, bool fast = false, bool noiseOnly = false) noexcept
    {
        // Take a free voice, or the quietest one
        auto freeVoice = [this]
        {
            Voice* found = &voices[0];
            for (auto& candidate : voices)
            {
                if (! candidate.active) { found = &candidate; break; }
                if (candidate.peak < found->peak) found = &candidate;
            }
            return found;
        };

        auto sound = soundOf (modeNow, burst, noiseOnly);
        if (! noiseOnly && sound.sine > 0.0 && ! afterNoise)
        {
            // Repeat: the sine over and over through its turn, eight times as fast as the turns come
            // Noise first: noise across the whole band pass plays now, where the sine will be, and the sine's put off:
            // half a turn, or repeating, to the second of its eight
            // Once: the noise only before the cycle's first sine, which is the one that comes round again: the same
            // dot at the same level (or, its level since changed, the same dot enough times over)
            bool cycleStart = true;
            if (chordMember)
                cycleStart = false;
            else if (cycleFirstSet)
            {
                cycleStart = false;
                if (burst.position == cycleFirstPosition)
                    cycleStart = (depthRepeat == 0 && std::abs (burst.levelDb - cycleFirstLevelDb) < 0.01f) || ++cycleFirstHits > 32;
            }
            if (cycleStart && ! chordMember)
            {
                cycleFirstSet = true;
                cycleFirstPosition = burst.position;
                cycleFirstLevelDb = burst.levelDb;
                cycleFirstHits = 0;
            }
            // Repeats repeat the sine alone: the noise is only before the first of them
            const bool reference = false; // the 1000 Hz tone's the graph's now
            bool noisy = chordMember ? lastNoisy : (noiseFirst.load() || reference) && depthRepeat == 0 && (cycleStart || ! noiseOnce.load());
            const bool repeating = sineRepeat.load();
            // Held: the steady sine goes to this dot, and only the noise is hit, under it
            const bool held = (sineHolding || chordHolding) && modeNow == Mode::grid;
            if (held)
            {
                noisy = chordMember ? lastNoisy : depthRepeat == 0 && (cycleStart || ! noiseOnce.load());
                if (chordHolding)
                {
                    if (! chordMember)
                        heldChordColumn = burst.position % std::max (1, layout (modeNow).second); // this column's are the ones sounding now
                }
                else if (! chordMember)
                {
                    heldHz = sound.sine;
                    heldPan = burst.pan;
                    heldLevelDb = burst.levelDb;
                    heldBurst = burst;
                    glideUpdateIn = 0;
                    noteSine (sound.sine);
                }
            }
            lastNoisy = noisy;
            const double turn = sampleRate / rate.load();
            if (held)
            {
                if (! noisy)
                    return;
            }
            else if (repeating)
            {
                for (int k = 1; k < sineRepeats && delayedCount < (int) delayedSines.size(); ++k)
                    delayedSines[(size_t) delayedCount++] = { burst, modeNow, std::max (1, (int) (turn * (double) k / (double) sineRepeats)), true };
                fast = ! noisy;
            }
            else if (noisy && delayedCount < (int) delayedSines.size())
            {
                // Sides: after the last of its hits
                const float pan = burst.pan, away = sidePan.load();
                const int hits = 1 + (pan - away >= -0.001f ? 1 : 0) + (pan + away <= 1.001f ? 1 : 0);
                const double wait = noiseSides.load() && ! noiseFive.load() && ! reference ? std::max (0.5 * turn, (double) hits * 0.001 * (double) sideGapMs.load() * sampleRate) : 0.5 * turn;
                delayedSines[(size_t) delayedCount++] = { burst, modeNow, std::max (1, (int) wait), false };
            }
            if (noisy && chordMember)
                return; // the first of the chord's played the noise
            if (noisy && reference)
            {
                // The 1000 Hz tone, where the sine will be, as loud as a sine there is
                sound.sine = referenceHz;
                sound.peak = sineGain (referenceHz, burst.levelDb) * juce::Decibels::decibelsToGain (burst.levelDb);
            }
            else if (noisy)
            {
                Burst noise = burst;
                noise.rangeBand = BandEdges { highPass.load() > 20.5f ? (double) highPass.load() : 0.0, lowPass.load() < maxLowPass - 0.5f ? (double) lowPass.load() : 0.0 };
                if (noiseFive.load())
                {
                    // Five at once, evenly across: the middle one's this voice, the others each their own
                    for (const float pan : { 0.0f, 0.25f, 0.75f, 1.0f })
                    {
                        Burst across = noise;
                        across.pan = pan;
                        startVoice (modeNow, across, true, false, true);
                    }
                    noise.pan = 0.5f;
                }
                else if (noiseSides.load())
                {
                    // Left, where it is, right: the first now, the others a gap apart
                    const float away = sidePan.load();
                    const int gap = std::max (1, (int) (0.001 * (double) sideGapMs.load() * sampleRate));
                    const Burst centre = noise;
                    int hit = 0;
                    for (const float offset : { -away, 0.0f, away })
                    {
                        const float pan = centre.pan + offset;
                        if (pan < -0.001f || pan > 1.001f)
                            continue; // at the edge already
                        Burst side = centre;
                        side.pan = juce::jlimit (0.0f, 1.0f, pan);
                        if (hit == 0)
                            noise = side;
                        else if (delayedCount < (int) delayedSines.size())
                            delayedSines[(size_t) delayedCount++] = { side, modeNow, hit * gap, false, true };
                        ++hit;
                    }
                }
                sound = soundOf (modeNow, noise, true);
            }
        }
        auto* voice = freeVoice();
        voice->leftGain = sound.leftGain;
        voice->rightGain = sound.rightGain;
        voice->peak = sound.peak;
        voice->filter = {}; // a new burst, from silence
        voice->filter.design (sound, sampleRate);
        if (sound.sine > 0.0)
            noteSine (sound.sine);
        voice->noiseIndex = (size_t) noiseStarts.nextInt (1 << noiseOrder);
        voice->age = 0;
        voice->active = true;
        voice->fast = fast;
        voice->sine = sound.sine > 0.0;
        voice->band = false;
        // Symmetry's Slow: its dots, all but the line's, take four turns each and ring longer
        voice->slow = modeNow == Mode::square && symmetryOn.load() && symmetrySlow.load() && burst.position >= 0 && burst.position < getSymmetryCount();
        nextIntervalTimes = voice->slow ? slowTurns : 1;
        if (gridInverse.load() && modeNow == Mode::grid && sound.sine <= 0.0 && ! noiseOnly && (sound.cutoff > 20.5 || sound.top > 0.0))
        {
            inverseSound = sound; // its band's other side, half a turn on
            inverseIn = std::max (1, (int) (0.5 * sampleRate / rate.load()));
        }
    }

    /// How many rows there are to play, and how many places along each: a grid's or a square's own rows, and for
    /// spots and the range's bands, a row each, with a place for each pan step
    /// In steps, the line's a row there and back; held, a row for each position, each with its own band
    std::pair<int, int> layout (Mode modeNow, bool holding = false) const noexcept
    {
        const bool panned = modeNow == Mode::spots || modeNow == Mode::range;
        const int square = symmetryOn.load() ? 2 : squareSize.load();
        if (modeNow == Mode::line && lineStepped.load())
            return holding ? std::pair { lineSteps.load(), 1 } : std::pair { 1, 2 * lineSteps.load() - 2 };
        if (modeNow == Mode::line)
            return { 1, 1 }; // just the point, wherever it is
        if (modeNow == Mode::grid && holding && gridCellsOn.load())
            return { 2 * numRows.load() * getGridLayers(), 2 * numColumns.load() }; // the field's real rows of dots, as each needs its own band
        if (modeNow == Mode::square && symmetryOn.load() && symmetryGroups.load() >= 6 && symmetryCentre.load() == 0)
            return holding ? std::pair { getSymmetryShapeCount(), 1 } : std::pair { 1, getSymmetryShapeCount() }; // the line's two ends
        if (modeNow == Mode::square && symmetryOn.load() && symmetryCentre.load() != 0)
            return holding ? std::pair { getSymmetryCount(), 1 } : std::pair { 1, getSymmetryCount() }; // round in one go; held, each its own band
        if (modeNow == Mode::square && symmetryOn.load() && symmetryGroups.load() == 2)
            return { 4, 2 }; // a row for each mirrored pair, which share a height
        if (modeNow == Mode::square && symmetryOn.load() && hasSymmetryBackBox())
            return { 4, 2 }; // the front box's two rows, then the back's
        if (modeNow == Mode::square && symmetryOn.load() && symmetryGroups.load() == 1 && getSymmetryShapeCount() != 4)
            return holding ? std::pair { getSymmetryShapeCount(), 1 } : std::pair { 1, getSymmetryShapeCount() }; // its rows aren't all as long
        if (modeNow == Mode::square && symmetryOn.load() && symmetryGroups.load() == 3)
            return holding ? std::pair { radialCount.load(), 1 } : std::pair { 1, radialCount.load() }; // round in one go; held, each its own band
        if (modeNow == Mode::square && squareLine.load() && ! symmetryOn.load())
            return { 1, 3 }; // a line's three dots, in a row
        const int rowCount = modeNow == Mode::spots ? spotCount.load() : modeNow == Mode::range ? 3 : modeNow == Mode::square ? square : numRows.load() * (modeNow == Mode::grid ? getGridLayers() : 1);
        const int rowLength = panned ? panSteps.load() : modeNow == Mode::square ? square : numColumns.load();
        return { rowCount, rowLength };
    }

    /// Where a position is (for spots and the range's bands, the row, with `repeat` its pan step): its pan,
    /// its low cut, and a band of its own if it has one
    Burst burstAt (Mode modeNow, int position, int repeat) const noexcept
    {
        Burst burst;
        burst.position = position;
        const bool panned = modeNow == Mode::spots || modeNow == Mode::range;
        if (panned)
        {
            // Left to right across the range
            const int panPositions = panSteps.load();
            const float low = panLow.load(), high = panHigh.load();
            const float spread = panPositions > 1 ? low + (high - low) * (float) repeat / (float) (panPositions - 1)
                                                  : 0.5f * (low + high);
            burst.pan = 0.5f * (spread + 1.0f);
            if (modeNow == Mode::range)
            {
                // Top, middle, bottom: row 0 is the top band
                const auto edges = rangeEdges (rangeLow.load(), rangeHigh.load(), rangeMiddle.load());
                const size_t below = (size_t) (2 - juce::jlimit (0, 2, position));
                burst.rangeBand = BandEdges { edges[below] > 20.0 ? edges[below] : 0.0, edges[below + 1] < 20000.0 ? edges[below + 1] : 0.0 };
            }
            else
            {
                burst.cutoff = spotFrequency[(size_t) juce::jlimit (0, maxSpots - 1, position)].load();
                if (burst.cutoff <= 20.0)
                    burst.cutoff = 0.0;
            }
        }
        else if (modeNow == Mode::line)
        {
            // Wherever the point's got to; in steps, the position this is, going there or coming back
            float along = (float) lineAlongNow();
            if (lineStepped.load())
            {
                const int steps = lineSteps.load();
                burst.position = position < steps ? position : 2 * steps - 2 - position;
                along = lineStepAlong (burst.position);
            }
            const bool shaped = lineShape.load() != 0;
            const auto point = shaped ? lineShapePoint ((float) (linePhase * 0.5)) : getLine().at (along);
            burst.levelDb = shaped ? lineShapeLevel (point) : lineLevelAt (along);
            burst.pan = juce::jlimit (0.0f, 1.0f, point.x);
            burst.cutoff = Square::cutoffAt (juce::jlimit (0.0f, 1.0f, point.y), getHeights());
            if (burst.cutoff <= 20.5)
                burst.cutoff = 0.0;
        }
        else if (modeNow == Mode::square)
        {
            const auto along = (float) squareAlongNow();
            if (symmetryOn.load()) // wherever that dot is: one group's can be along its edges, not just its corners
            {
                const auto point = symmetryDot (position);
                playSquareDot (burst, { 2, point.x, point.y, 0.0f, 0.0f }, 0, 0.0f); // just that one place
                if (isSymmetryDotOffField (position) || (symmetryGroups.load() == 8 && symmetryCentre.load() == 0))
                    burst.levelDb = -200.0f; // silent: off the field, or Circle only's place holder
            }
            else
            {
                playSquareDot (burst, squareAlong (along), position, squareLevelAt (along));
            }
            // The shape's dots, louder or quieter than the line and the centre
            if (symmetryOn.load() && (symmetryCentre.load() == 0 || position < getSymmetryCentreStart()))
            {
                burst.levelDb += hasSymmetryBackBox() && position >= 4 ? backBoxDb.load()
                                : symmetryGroups.load() == 7 && position >= 2 && position <= 4 ? symmetryLineDb.load() // 5 dots' centre, at the line's level
                                : symmetryShapeDb.load();
                if (symmetryGroups.load() == 6) // just the line: each end as far forward or back as it's set
                    burst.levelDb += position % 2 == 0 ? symmetryLineLowDb.load() : symmetryLineHighDb.load(); // its corners, as their end
            }
        }
        else
        {
            const int rows = numRows.load(), columns = numColumns.load();
            const bool behind = position >= rows * columns; // on the back layer
            const float layerDb = (behind ? gridBackDb.load() : 0.0f) + (modeNow == Mode::grid ? getDotLevelDb (position) : 0.0f); // and the dot's own
            const int onLayer = position % (rows * columns);
            const int row = onLayer / columns, column = onLayer % columns;
            if (gridCellsOn.load())
            {
                playSquareDot (burst, gridCellSquare (onLayer), repeat, layerDb);
                return burst;
            }
            burst.levelDb = layerDb;
            burst.pan = columns > 1 ? (float) column / (float) (columns - 1) : 0.5f;
            burst.cutoff = cutoffForRow (row, rows, getHeights());
            if (getTopEdge() == TopEdge::segments)
                burst.rangeBand = rowSegment (row, rows, getHeights());
            if (modeNow == Mode::grid && isGridRotated())
            {
                // Turned: wherever the dot's got to, across and up
                const auto at = gridDotPlace (onLayer);
                burst.pan = juce::jlimit (0.0f, 1.0f, at.x);
                burst.cutoff = Square::cutoffAt (juce::jlimit (0.0f, 1.0f, at.y), getHeights());
                if (burst.cutoff <= 20.5)
                    burst.cutoff = 0.0;
                burst.rangeBand.reset();
            }
        }
        return burst;
    }

    /// A dot of a square, for Drag mode and the grid's 2 x 2s alike: where it is, its low cut, and its level
    void playSquareDot (Burst& burst, const Square& square, int dot, float levelDb) const noexcept
    {
        const auto point = square.dot (dot);
        burst.pan = juce::jlimit (0.0f, 1.0f, point.x);
        burst.cutoff = Square::cutoffAt (juce::jlimit (0.0f, 1.0f, point.y), getHeights());
        burst.levelDb = levelDb + depthDbPerField * square.depth (dot); // nearer is louder
        if (burst.cutoff <= 20.5)
            burst.cutoff = 0.0;
    }

    /// Audio thread: how far along the line the point is, going there and coming back
    double lineAlongNow() const noexcept { return linePhase < 1.0 ? linePhase : 2.0 - linePhase; }
    double squareAlongNow() const noexcept { return squarePathPhase < 1.0 ? squarePathPhase : 2.0 - squarePathPhase; }

    /// The square with its centre this far along its line, if it's travelling
    Square squareAlong (float along) const noexcept
    {
        if (symmetryOn.load())
            return getSymmetrySquare();
        auto square = getSquare();
        if (isSquareTravelling())
        {
            const auto centre = getKeptSquarePath().at (along);
            square.x = centre.x;
            square.y = centre.y;
        }
        return square;
    }

    /// What a burst sounds like: into each ear by the pan law, its band, and its level
    Sound soundOf (Mode modeNow, Burst burst, bool asNoise = false, bool asSine = false) const noexcept
    {
        Sound sound;
        double cutoff = burst.cutoff;
        auto rangeBand = burst.rangeBand;

        // Across: spaced as asked (except on the graph, where the range is your own), then into each ear by the pan law
        float pan = burst.pan;
        if (modeNow != Mode::spots && modeNow != Mode::range)
            pan = spacedPan (pan, (PanSpacing) panSpacing.load());
        std::tie (sound.leftGain, sound.rightGain) = panGains (pan, (PanLaw) panLaw.load());

        // Pink noise has the same power in every octave, so cutting some octaves off makes it
        // quieter; make up for that so every row (or spot) is as loud.
        // As a band, its height is the band's middle: its low cut and its top are either side
        const auto heightsNow = getHeights();

        // Tilt has no cuts: its height is a slope
        std::optional<double> tiltAmount;
        if (getTopEdge() == TopEdge::tilt && modeNow != Mode::spots && modeNow != Mode::range)
        {
            const double along = cutoff > 0.0 ? heightOfFrequency (cutoff, heightsNow) : 0.0;
            tiltAmount = (2.0 * along - 1.0) * (double) getTiltRange();
            rangeBand = BandEdges {};
        }

        const auto edges = rangeBand.has_value()    ? *rangeBand
                         : modeNow == Mode::spots ? bandEdgesAround (cutoff) // a spot's frequency is your own: the band's just around it
                                                  : bandEdges (cutoff, getTopEdge(), getBandOctaves(), getBandMels(), heightsNow.bottom(), heightsNow.top(), heightsNow.spacing,
                                                              getWindowWidth());
        cutoff = std::min (edges.low, FilterDesign::maxFrequency (sampleRate) * 0.9);
        sound.cutoff = cutoff > 0.0 ? cutoff : 0.0;

        // Tilting the slope, by its height: the middle's as it is
        if (tiltAmount.has_value() && std::abs (*tiltAmount) > 0.01)
            sound.tilt = *tiltAmount;

        // Its top, if it's a band: a sharp low-pass
        double top = edges.top;
        if (top > FilterDesign::maxFrequency (sampleRate) * 0.9)
            top = 0.0;
        sound.top = top > 0.0 ? top : 0.0;

        if (sound.cutoff > 0.0 || sound.top > 0.0)
        {
            const double octavesLeft = std::log2 ((sound.top > 0.0 ? top : 20000.0) / std::max (20.0, cutoff)), octavesAll = std::log2 (20000.0 / 20.0);
            sound.peak = (float) std::sqrt (octavesAll / std::max (0.5, octavesLeft));
        }

        // Up (or down) for every octave this burst's lowest frequency is above 20 Hz, to put it on the top line
        sound.peak *= juce::Decibels::decibelsToGain (burstBoostDbPerOctave() * (float) std::log2 (std::max (20.0, cutoff) / 20.0));
        sound.peak *= juce::Decibels::decibelsToGain (burst.levelDb);

        // Sine: a sine wave rather than noise, its frequency by its height: the band pass's two ends are the bottom
        // and the top of the field, with the heights spaced between them as they're set (a range band's is its middle)
        if (asNoise)
        {
            // noise whatever it'd be: what plays before a sine
        }
        else if (modeNow == Mode::finder)
        {
            // The finder's tones: its bursts' frequencies, as they are
            sound.sine = juce::jlimit (20.0, sampleRate * 0.45, burst.cutoff > 0.0 ? burst.cutoff : 20.0);
            sound.peak = sineGain (sound.sine, burst.levelDb) * juce::Decibels::decibelsToGain (burst.levelDb);
        }
        else if (asSine || sineOn.load() != (modeNow == Mode::grid && ! constant.load() && isSineSwapped (burst.position))) // not held: a row's all share a band
        {
            const double low = std::min ((double) highPass.load(), (double) lowPass.load()), high = std::max ((double) highPass.load(), (double) lowPass.load());
            const double along = burst.cutoff > 0.0 ? heightOfFrequency (burst.cutoff, heightsNow) : 0.0;
            const double frequency = burst.rangeBand.has_value() && burst.rangeBand->low > 0.0 && burst.rangeBand->top > 0.0 ? std::sqrt (burst.rangeBand->low * burst.rangeBand->top)
                                   : high - low < 1.0 ? low : frequencyAtHeight (along, Heights (heightsNow.spacing, (float) low, (float) high));
            sound.sine = juce::jlimit (20.0, sampleRate * 0.45, frequency);
            sound.peak = sineGain (sound.sine, burst.levelDb) * juce::Decibels::decibelsToGain (burst.levelDb);
        }
        return sound;
    }

    /// Audio thread, once a block: what Constant holds now. Everything that would play in turn (only what's
    /// selected, on a grid with some selected) gets a noise of its own; those it had that aren't wanted fade out.
    void updateHeld (bool holding) noexcept
    {
        heldSmoothing = 1.0f - (float) std::exp (-1.0 / (0.015 * sampleRate)); // 15 ms
        const auto modeNow = (Mode) mode.load();
        const auto [rowCount, rowLength] = layout (modeNow, true);
        const bool panned = modeNow == Mode::spots || modeNow == Mode::range;

        bool anySelected = false;
        const bool gridCells = modeNow == Mode::grid && gridCellsOn.load();
        for (int p = 0; holding && modeNow == Mode::grid && p < rowCount * rowLength / (gridCells ? 4 : 1) && ! anySelected; ++p)
            anySelected = isSelected (p);
        // With 2 x 2s, two rows and two columns of dots are one position
        auto positionOf = [&] (int row, int column) { return gridCells ? (row / 2) * (rowLength / 2) + column / 2 : row * rowLength + column; };
        auto wanted = [&] (int row, int column) { return ! anySelected || isSelected (positionOf (row, column)); };

        int count = 0;
        for (int row = 0; holding && row < rowCount; ++row)
            for (int column = 0; column < rowLength; ++column)
                count += wanted (row, column) ? 1 : 0;
        count = std::min (count, (int) held.size());
        const float share = count > 0 ? 1.0f / std::sqrt ((float) count) : 0.0f;

        std::array<juce::uint64, selectionWords> positions {};
        std::array<bool, maxHeldBands> bandUsed {};
        int k = 0;
        for (int row = 0; holding && row < rowCount && row < maxHeldBands; ++row)
        {
            bool bandDesigned = false;
            for (int column = 0; column < rowLength && k < count; ++column)
            {
                if (! wanted (row, column))
                    continue;
                const int position = panned ? row : positionOf (row, column);
                const auto sound = soundOf (modeNow, burstAt (modeNow, position, gridCells ? (row % 2) * 2 + column % 2 : column));
                if (position < selectionWords * 64)
                    positions[(size_t) position / 64] |= (juce::uint64) 1 << (position % 64);

                // The row's band, designed again only when it's changed
                auto& band = heldBands[(size_t) row];
                if (! bandDesigned)
                {
                    const bool changed = ! band.active || band.designed.sine != sound.sine || band.designed.cutoff != sound.cutoff || band.designed.top != sound.top || band.designed.tilt != sound.tilt;
                    if (! band.active)
                        band.ears = {}; // starting from silence
                    if (changed)
                        for (auto& ear : band.ears)
                            ear.design (sound, sampleRate);
                    band.designed = sound;
                    band.active = true;
                    bandDesigned = true;
                }

                auto& noise = held[(size_t) k++];
                if (! noise.active)
                {
                    noise.leftGain = noise.rightGain = 0.0f; // fading in
                    noise.noiseIndex = (size_t) noiseStarts.nextInt (1 << noiseOrder);
                    noise.active = true;
                }
                noise.band = row;
                noise.targetLeft = sound.leftGain * sound.peak * share;
                noise.targetRight = sound.rightGain * sound.peak * share;
            }
        }

        // The rest fade out, and once they're silent, they're done
        int last = k;
        for (int i = k; i < heldCount; ++i)
        {
            auto& noise = held[(size_t) i];
            noise.targetLeft = noise.targetRight = 0.0f;
            if (noise.active && std::abs (noise.leftGain) + std::abs (noise.rightGain) < 1.0e-5f)
                noise.active = false;
            if (noise.active)
                last = i + 1;
        }
        for (int i = 0; i < last; ++i)
            if (held[(size_t) i].active)
                bandUsed[(size_t) held[(size_t) i].band] = true;
        for (size_t b = 0; b < heldBands.size(); ++b)
            heldBands[b].active = bandUsed[b];
        heldCount = last;

        for (size_t word = 0; word < positions.size(); ++word)
            heldPositions[word] = positions[word];
    }

    /// How far the noise wanted now is tilted beyond pink, in dB an octave
    float wantedTilt() const { return getSlope() - pinkDbPerOctave; }
    bool isTilted() const    { return std::abs (wantedTilt()) > 0.001f; } // otherwise it's plain pink, made as it goes

    /// Makes the noise for a new tilt, if it's changed, and leaves it for the audio thread to pick up
    void updateTiltedNoise()
    {
        const juce::ScopedLock build (buildLock);
        const float tilt = wantedTilt();
        if (! isTilted() || pinkSpectrum.empty() || std::abs (tilt - builtTilt) < 1.0e-4f)
            return;

        auto noise = makeTiltedNoise (tilt);
        builtTilt = tilt;
        const juce::SpinLock::ScopedLockType lock (pendingLock);
        pendingNoise = std::move (noise);
        hasPending = true;
    }

    static constexpr int noiseOrder = 18; // 262144 samples: 5.5 s at 48 kHz

    /// The spectrum of a few seconds of pink noise, kept so that tilting it again is quick
    void makePinkSpectrum()
    {
        const int size = 1 << noiseOrder;
        juce::dsp::FFT fft (noiseOrder);
        pinkSpectrum.assign ((size_t) size * 2, 0.0f);
        for (int i = 0; i < size; ++i)
            pinkSpectrum[(size_t) i] = nextPink();
        fft.performRealOnlyForwardTransform (pinkSpectrum.data());

        octavesAbove20.resize ((size_t) size);
        for (int bin = 0; bin < size; ++bin)
            octavesAbove20[(size_t) bin] = (float) std::log2 (std::max (20.0, (double) std::min (bin, size - bin) * sampleRate / size) / 20.0);
    }

    /// That pink noise through a filter that tilts it down (level with pink at 20 Hz), to loop. The filter is
    /// applied to the whole stretch at once, in the frequency domain, which is the same as a long FIR filter
    /// that wraps round, so the loop has no seam, and playing it costs nothing.
    std::vector<float> makeTiltedNoise (float dbPerOctave) const
    {
        const int size = 1 << noiseOrder;
        juce::dsp::FFT fft (noiseOrder);
        auto data = pinkSpectrum;

        double expectedPower = 0.0;
        const float exponent = -dbPerOctave / 6.0206f;
        // Flatter than pink (white's -3), it's level with pink at 1000 Hz, not 20: or it'd be far louder
        const float pivot = dbPerOctave < 0.0f ? (float) std::log2 (1000.0 / 20.0) : 0.0f;
        for (int bin = 0; bin < size; ++bin)
        {
            const float tilt = bin == 0 ? 0.0f : std::exp2 (exponent * (octavesAbove20[(size_t) bin] - pivot));
            data[(size_t) bin * 2] *= tilt;
            data[(size_t) bin * 2 + 1] *= tilt;
            expectedPower += (double) data[(size_t) bin * 2] * data[(size_t) bin * 2] + (double) data[(size_t) bin * 2 + 1] * data[(size_t) bin * 2 + 1];
        }
        fft.performRealOnlyInverseTransform (data.data());

        // Parseval says how loud it should have come out, whichever way the FFT scales its inverse
        double power = 0.0;
        for (int i = 0; i < size; ++i)
            power += (double) data[(size_t) i] * data[(size_t) i];
        const float scale = power > 0.0 ? (float) std::sqrt (expectedPower / size / power) : 0.0f;

        data.resize ((size_t) size);
        for (auto& sample : data)
            sample *= scale;
        return data;
    }

    /// Pink noise for making the tilted noise from (the bursts have their own)
    float nextPink() noexcept { return pinkSource.next(); }

    double sampleRate = 48000.0;

    std::atomic<int> numRows { defaultRows }, numColumns { defaultColumns }, depth { 1 }, depthRepeats { 1 }, depthUnit { (int) DepthUnit::row };
    // Which positions are picked out: a bit each, in words the audio thread can read without waiting
    static constexpr int selectionWords = (maxGridPositions + 63) / 64;
    std::array<std::atomic<juce::uint64>, (size_t) selectionWords> selected {};
    std::array<std::atomic<int>, maxGridPositions> dotSteps {}; // each grid dot's own level, in 6 dB steps
    std::array<std::atomic<juce::uint64>, (size_t) selectionWords> sineSwapped {}; // the grid's dots that are sines among noise, or noise among sines
    std::atomic<float> level { juce::Decibels::decibelsToGain (-20.0f) };
    std::atomic<float> rate { defaultRate };
    std::atomic<float> releaseMs { defaultReleaseMs }, attackMs { defaultAttackMs };
    std::atomic<float> sineRelease { 1.0f };
    std::atomic<float> floorDb { defaultFloorDb };
    std::atomic<bool> depthReversed { false };
    std::atomic<bool> sineOn { false };
    std::atomic<bool> noiseFirst { false };
    std::atomic<bool> noiseOnce { false };
    std::atomic<bool> compareOn { false };
    std::atomic<float> comparePan { 0.5f }, compareHz { 0.0f };
    int compareStep = 0, compareIn = 0; // audio thread
    void startCompare (int step) noexcept
    {
        Burst burst;
        burst.pan = comparePan.load();
        burst.rangeBand = BandEdges { highPass.load() > 20.5f ? (double) highPass.load() : 0.0, lowPass.load() < maxLowPass - 0.5f ? (double) lowPass.load() : 0.0 };
        // The noise, across the band pass: before the louder tone it's as much louder, and before the quieter one, as much quieter
        static constexpr bool noiseFollows = true; // false: every noise as loud as the next
        burst.levelDb = ! noiseFollows ? 0.0f : step == 1 ? compareBoostDb : step == 5 ? -compareBoostDb : 0.0f;
        auto sound = soundOf (Mode::grid, burst, true);
        if (step % 2 == 0)
        {
            // 1000 Hz, the band's own tone 12 dB up, 1000 Hz, the band's own 12 dB down (with the noise between them all)
            const bool own = step % 4 == 2;
            sound.sine = own ? juce::jlimit (20.0, sampleRate * 0.45, (double) compareHz.load()) : referenceHz;
            sound.peak = sineGain (sound.sine) * (! own ? 1.0f : juce::Decibels::decibelsToGain (step == 2 ? compareBoostDb : -compareBoostDb));
            noteSine (sound.sine);
        }
        Voice* voice = &voices[0];
        for (auto& candidate : voices)
        {
            if (! candidate.active) { voice = &candidate; break; }
            if (candidate.peak < voice->peak) voice = &candidate;
        }
        voice->leftGain = sound.leftGain;
        voice->rightGain = sound.rightGain;
        voice->peak = sound.peak;
        voice->filter = {};
        voice->filter.design (sound, sampleRate);
        voice->noiseIndex = (size_t) noiseStarts.nextInt (1 << noiseOrder);
        voice->age = 0;
        voice->active = true;
        voice->fast = voice->slow = false;
    }
    std::atomic<bool> sineFlat { false };
    std::atomic<bool> sineLoudness { false };
    std::atomic<bool> sineReference { false };
    std::atomic<bool> glideOn { false };
    std::atomic<int> checkerRows { 2 }, checkerColumns { 2 }, checkerPans { 16 }, checkerShown { 0 };
    std::atomic<float> checkerDelayMs { 10.0f };
    std::atomic<int> checkerFlipEvery { 0 };
    std::atomic<bool> checkerFlipped { false }, checkerInTurn { true }, checkerByColumn { false }, checkerByRow { false }, checkerSides { false }, checkerNull { true }, checkerAlternate { true };
    std::atomic<float> checkerContextRate { 4.0f };
    bool checkerNullPass = false; // audio thread: playing what the squares leave, not the squares
    int checkerNullFrom = 0, checkerNullTo = 0, checkerContextIn = 0;
    std::atomic<int> checkerTurnShown { -1 };
    std::atomic<int> bands { 10 }, bandsShown { -1 };
    std::atomic<float> bandsReleaseMs { 2000.0f };
    std::atomic<float> bandsLow { 20.0f }, bandsHigh { 20000.0f }, bandsContextRate { 4.0f }, bandsPan { 0.5f }, bandsGainDb { 0.0f }, bandsStaggerMs { 0.0f };
    std::atomic<int> bandsColumns { 1 }, bandsArea { 0 };
    std::array<std::array<std::atomic<uint32_t>, maxBands>, maxBandsAreas> bandsCells {};
    int bandsDepthLevel = -1; // audio thread
    float bandsLevelDb = 0.0f;
    int bandsPendingColumn = 0, bandsPendingIn = 0; // audio thread: the columns still to come
    double bandsPendingCutoff = 0.0, bandsPendingTop = 0.0;
    int bandsContextIn = 0; // audio thread
    int bandsTurn = -1; // audio thread: how far down from the top
    int checkerTurn = -1, checkerPanEnd = 0, checkerDepthLevel = 0; // audio thread
    float checkerLevelDb = 0.0f;
    bool checkerStarted = false;
    int checkerBoards = 0; // audio thread: how many since the last flip
    std::array<std::atomic<bool>, (size_t) (maxCheckerSize * maxCheckerSize)> checkerCells {};
    bool checkerRunning = false, checkerBoard = true; // audio thread
    int checkerPan = 0, checkerIn = 0;
    std::atomic<float> glideSeconds { 3.0f }, glideGap { 0.0f };
    double glideOscPhase2 = 0.0, glideOscStep2 = 0.0; // the second sine's
    float glideLeft2 = 0.0f, glideRight2 = 0.0f;
    // audio thread
    bool glideActive = false;
    std::atomic<bool> glideNoise { false };
    std::atomic<float> glideNoiseWidth { 1.0f };
    bool glideNoisy = false; // audio thread
    Filter glideFilter;
    PinkNoise glidePink { juce::Random (9001) };
    size_t glideNoiseIndex = 0;
    Burst glideFrom, glideTo;
    double glideFromHz = 0.0, glideToHz = 0.0, glidePhase = 0.0, glideOscPhase = 0.0, glideOscStep = 0.0;
    float glideEnvelope = 0.0f, glideLeft = 0.0f, glideRight = 0.0f, glidePan = 0.5f, glideLevelDb = 0.0f;
    int glideUpdateIn = 0;
    std::atomic<bool> noiseFive { false };
    std::atomic<bool> noiseSides { false };
    std::atomic<float> sidePan { 0.1f }, sideGapMs { 80.0f };
    std::atomic<bool> sineChord { false };
    std::atomic<bool> gridInverse { false };
    Sound inverseSound; // audio thread
    int inverseIn = 0;
    std::atomic<int> sineHeld { 1 };
    bool chordHolding = false; // audio thread: Held with Chord, a steady sine for each of the column's
    int heldChordColumn = -1;
    struct ChordOsc { int position = -1; bool wanted = false; double phase = 0.0, step = 0.0; float left = 0.0f, right = 0.0f, envelope = 0.0f; };
    std::array<ChordOsc, 48> chordOscs;
    bool sineBeeping = false; // audio thread: and it's beeping, not steady
    int beepIn = 0;
    Burst heldBurst;
    bool sineHolding = false; // audio thread: the grid's sine is the held one
    double heldHz = 0.0;      // where it is: the last dot hit
    float heldPan = 0.5f, heldLevelDb = 0.0f;
    bool chordMember = false, lastNoisy = false; // a chord's other sines take the first's noise, and its timing
    int chordSkips = 0;
    std::atomic<float> sineDb { 0.0f };
    bool cycleFirstSet = false; // Once: the cycle's first sine, to know it by when it comes round
    int cycleFirstPosition = -1, cycleFirstHits = 0;
    float cycleFirstLevelDb = 0.0f;
    std::atomic<bool> sineRepeat { false };
    struct DelayedSine { Burst burst; Mode mode = Mode::grid; int in = 0; bool fast = false; bool noise = false; };
    std::array<DelayedSine, 64> delayedSines; // audio thread
    int delayedCount = 0;
    // The sines that have sounded, and when: for whoever wants to know what's playing
    struct SineHeard { std::atomic<float> frequency { 0.0f }; std::atomic<juce::int64> when { 0 }; };
    std::array<SineHeard, 48> sinesHeard;
    std::atomic<juce::int64> sineClock { 0 };
    int sineHeardNext = 0; // audio thread
    void noteSine (double frequency) noexcept
    {
        const auto now = sineClock.load();
        for (auto& heard : sinesHeard)
            if (std::abs (heard.frequency.load() - (float) frequency) < 0.0005f * (float) frequency)
            {
                heard.when = now;
                return;
            }
        auto& heard = sinesHeard[(size_t) sineHeardNext];
        sineHeardNext = (sineHeardNext + 1) % (int) sinesHeard.size();
        heard.frequency = (float) frequency;
        heard.when = now;
    }
    std::atomic<float> slope { defaultDbPerOctave }, topLine { defaultDbPerOctave };

    // The tilted noise the audio thread plays, and the next one, made on the message thread
    std::vector<float> tiltedNoise;
    juce::CriticalSection buildLock; // makers only: never the audio thread
    std::vector<float> pinkSpectrum, octavesAbove20;
    float builtTilt = 0.0f;
    juce::SpinLock pendingLock;
    std::vector<float> pendingNoise;
    std::atomic<bool> hasPending { false };
    std::atomic<int> mode { (int) Mode::spots }, spotCount { 3 }, panSteps { 1 }, heightSpacing { (int) HeightSpacing::octaves };
    std::atomic<int> panSpacing { (int) PanSpacing::even }, panLaw { (int) PanLaw::power };
    std::atomic<bool> heightsPinned { false };
    std::atomic<float> pinLow { defaultPinLow }, pinHigh { defaultPinHigh };
    std::array<std::atomic<float>, maxSpots> spotFrequency { 200.0f, 1000.0f, 5000.0f, 12000.0f };
    std::atomic<float> panLow { 0.0f }, panHigh { 0.0f };
    std::array<std::atomic<float>, maxSequenceLength> sequencePan {}, sequenceLevelDb {};
    std::array<std::atomic<double>, maxSequenceLength> sequenceCutoff {};
    std::atomic<int> sequenceLength { 0 }, sequenceGeneration { 0 };
    std::atomic<juce::int64> sequenceProgress { 0 }; // which sequence (its generation), and how many of its bursts have started
    int playingGeneration = 0, sequenceIndex = 0, sequencePlayed = 0; // the audio thread's
    std::atomic<int> squareSize { 3 };
    std::atomic<float> squareX { 0.5f }, squareY { 0.5f }, squareWidth { 0.5f }, squareHeight { 0.5f };
    std::atomic<bool> squareLine { false };
    std::atomic<float> squareLength { 0.6f }, squareDirX { 1.0f }, squareDirY { 0.0f }, squareDirZ { 0.0f };
    std::atomic<bool> playing { false }, constant { false };
    std::atomic<int> currentPosition { -1 };
    std::array<std::atomic<juce::uint64>, (size_t) selectionWords> heldPositions {}; // what Constant's holding, written by the audio thread

    // Audio thread: Constant's noises, and their rows' bands
    std::array<HeldNoise, maxGridPositions * 4> held {}; // four to a position, when they're 2 x 2s
    static constexpr int maxHeldBands = std::max (2 * 2 * maxRows, maxLineSteps); // a row each (two to a 2 x 2, both layers), or a position each along a line in steps
    std::array<HeldBand, maxHeldBands> heldBands {};
    int heldCount = 0; // how far into `held` there's anything playing
    float heldSmoothing = 0.01f;

    std::atomic<float> lineX1 { 0.15f }, lineY1 { 0.25f }, lineX2 { 0.85f }, lineY2 { 0.75f }, lineSweep { defaultLineSweep }, lineAlong { 0.0f };
    std::atomic<bool> lineStepped { false };
    std::atomic<float> lineStartDb { 0.0f }, lineEndDb { 0.0f }, lineRound { 0.0f };
    std::atomic<int> lineShape { 0 };
    float chordPan = 0.5f; // audio thread: the pan of the chord last hit
    int dragBeepIn = 0; // audio thread: till the dragged EQ band's next beep
    std::atomic<bool> linePaused { false }; // the point stays where it is, still sounding
    std::atomic<float> lineSeek { -1.0f };  // a place in the cycle to jump to, 0 to 1, or none
    std::atomic<bool> squarePathOn { false }, squarePathRestart { false };
    std::atomic<float> squarePathX1 { 0.25f }, squarePathY1 { 0.5f }, squarePathX2 { 0.75f }, squarePathY2 { 0.5f },
                       squarePathSpeed { defaultSquarePathSpeed }, squarePathAlong { 0.0f },
                       squareLevelDb { 0.0f }, squarePathStartDb { 0.0f }, squarePathEndDb { 0.0f };
    std::atomic<bool> gridCellsOn { false };
    std::atomic<float> gridCellSize { defaultGridCellSize };
    std::atomic<int> currentGridDot { 0 };
    std::atomic<bool> gridBackOn { false };
    std::atomic<bool> symmetryOn { false };
    std::atomic<float> symmetryWidth { defaultSymmetrySide }, symmetryHeight { defaultSymmetrySide };
    std::atomic<int> symmetryAcrossDots { defaultEdgeDots }, symmetryUpDots { defaultEdgeDots };
    std::atomic<float> symmetryX { 0.5f }, symmetryY { 0.5f };
    std::atomic<bool> symmetryEdgeNearest { false }, symmetryParallel { false };
    std::atomic<float> symmetryParallelGap { defaultParallelGap }, fiveSpreadDb { defaultFiveSpreadDb };
    std::atomic<float> edgeNearestX { 0.5f }; // across, where the line's dot played at this cycle's start
    std::atomic<int> symmetryGroups { 1 };
    std::atomic<float> boxX { 0.5f }, boxY { 0.5f }, boxWidth { 0.6f }, boxHeight { 0.4f }, boxPadding { defaultBoxPadding };
    std::atomic<float> symmetryShapeDb { 0.0f }, symmetryLineDb { 0.0f };
    std::atomic<bool> boxBackOn { false };
    std::atomic<float> backBoxX { 0.5f }, backBoxY { 0.5f }, backBoxWidth { 0.36f }, backBoxHeight { 0.24f }, backBoxDb { defaultBackBoxDb };
    std::atomic<int> radialCount { defaultRadialCount };
    std::atomic<int> symmetryCentre { 0 };
    std::atomic<bool> symmetryLineOn { false }, symmetryLineRestart { true }, symmetryLineAcross { false };
    std::atomic<float> symmetryLineOffset { 0.5f }, symmetryLineTilt { 0.0f }, symmetryLineLowDb { 0.0f }, symmetryLineHighDb { 0.0f };
    std::atomic<bool> symmetryLineCircle { false };
    std::atomic<float> circleTiltX { 0.0f }, circleTiltY { 0.0f };
    std::atomic<float> circleX { 0.5f }, circleY { 0.5f }, circleRadius { 0.25f }, symmetryCircleShownAngle { juce::MathConstants<float>::halfPi };
    float symmetryCircleAngle = juce::MathConstants<float>::halfPi; // audio thread
    std::atomic<float> symmetryLineLow { 0.1f }, symmetryLineHigh { 0.9f }, symmetryLineStep { defaultLineStepShare }, symmetryLineShownT { 0.0f };
    float symmetryLineY = 0.1f;        // audio thread
    float symmetryLineT = 0.0f;        // audio thread: how far along the line, 0 at its low end and 1 at its high
    int symmetryWaveCornerAt = 0;      // audio thread: the wave's corner it'll play next
    float symmetryRectRound = 0.125f;  // audio thread: how far round the rectangle its dot is, clockwise from its top left
    std::atomic<bool> symmetryLineRect { false };
    std::atomic<float> rectX { 0.5f }, rectY { 0.5f }, rectWidth { 0.3f }, rectHeight { 0.3f }, symmetryRectShownRound { 0.125f }; // the top's middle, as it starts
    bool symmetryWaveRising = true;    // audio thread
    std::atomic<bool> symmetryLineWave { false };
    std::atomic<int> waveTeeth { defaultWaveTeeth }, symmetryWaveShownCorner { 0 };
    std::atomic<float> waveSwing { defaultWaveSwing }, zigzagFirstDb { 0.0f }, zigzagSecondDb { 0.0f };
    std::atomic<bool> symmetryLineZigzag { false };
    std::atomic<float> symmetryLineShownDb { 0.0f };
    bool symmetryLineRising = true;    // audio thread
    int lastSymmetryPosition = -1;     // audio thread
    std::optional<Burst> pendingAfterLine; // audio thread
    int roundsAt = 0, roundsLastPosition = -1; // audio thread: one group in 3D, which of its four rounds it's on
    std::atomic<int> symmetryRoundShown { 0 };
    std::atomic<bool> symmetryRounds { false };
    std::atomic<float> symmetryRoundsDb { defaultRoundsDb };
    float lineTravelT = 0.0f;  // audio thread: how far along its path Line only's line is
    bool lineTravelRising = true;
    std::atomic<float> lineTravelShown { 0.0f }, lineTravelStep { defaultLineTravelStep };
    std::atomic<float> lineTravelX1 { 0.3f }, lineTravelY1 { 0.5f }, lineTravelX2 { 0.7f }, lineTravelY2 { 0.5f };
    std::atomic<bool> lineTravelOn { false }, circleTravelOn { true }, squareTravelOn { true };
    std::atomic<bool> lineCornersOn { false };
    std::atomic<float> gridRotation { 0.0f }, gridAspect { 1.0f };
    std::atomic<float> lineCornersGap { defaultLineCornersGap };
    int lineHitsLeft = 0;      // audio thread: how many more times the line's dot hits before the cycle goes on
    std::atomic<int> symmetryLineHits { 1 };
    std::atomic<bool> symmetryLinePerDot { false };
    int nextIntervalTimes = 1; // audio thread: how many turns the burst just started takes
    std::atomic<bool> symmetrySlow { false };
    std::atomic<float> symmetrySlowRelease { defaultSlowRelease };
    bool fiveCentreOnce = false;           // audio thread: 5 dots' centre plays once this cycle, then rests
    int fiveLastPosition = -1;
    std::atomic<bool> symmetryLineMirror { false };
    std::array<Burst, 10> extraQueue;  // audio thread: what the line plays after its first burst, in turn
    int extraCount = 0, extraNext = 0; // audio thread
    std::atomic<float> radialRadius { defaultRadialRadius }, radialAngle { defaultRadialAngle };
    std::atomic<float> pairX { defaultPairX }, pairY { defaultPairY }, pairWidth { defaultPairWidth }, pairHeight { defaultPairHeight };
    std::atomic<float> gridBackDb { defaultGridBackDb };
    int seqGridDot = 0; // audio thread: which of a 2 x 2's dots it's on
    double squarePathPhase = 0.0; // audio thread: 0 to 1 is there, 1 to 2 back
    std::atomic<int> lineSteps { defaultLineSteps };
    double linePhase = 0.0; // audio thread: 0 to 1 is there, 1 to 2 back

    // Audio thread
    /// A point's stream: its noise and its filter never stop; its window's what's heard
    struct Stream
    {
        PinkNoise pink;
        size_t noiseIndex = 0;
        Filter filter;
        float pan = -1.0f, levelDb = 0.0f;
        double cutoff = -1.0;
        float leftGain = 0, rightGain = 0, targetLeft = 0, targetRight = 0;
        int windowAge = -1, windowLength = 2; // -1: shut
        float window = 0.0f, windowFloor = 0.0f; // how open it is now; and how open it was when it opened again
        float flutterPhase = 0.0f;
        bool twin = false; // the same place as an earlier one in the round
    };
    std::array<Stream, maxStreams> streams {};
    std::atomic<bool> streamsOn { true }, streamFlutter { false }, streamFrozen { false };
    std::atomic<float> streamOverlap { defaultStreamOverlap };
    int streamWindowSamples = 2, streamRefreshIn = 0;
    bool wasStreaming = false;
    std::array<Voice, 256> voices {}; // enough for the fastest bursts to ring for a second each before the quietest is reused
    int samplesUntilNext = 0;
    int seqRow = -1, seqColumn = -1; // where it's playing: the row, and the place along it (by columns, the column, and how far down)
    bool seqByColumn = false;
    // Path: the grid's positions in the order the shortest way through them goes, and where along it it's got to
    std::array<int, maxGridPositions> gridPath {};
    int gridPathLength = 0, gridPathAt = 0;
    bool gridPathForward = true, gridPathStarted = false;
    juce::uint64 gridPathKey = 0;
    std::vector<int> pickList; // message thread: the picked positions in the order they were picked
    std::array<std::atomic<int>, maxGridPositions> pickOrder {};
    std::atomic<int> pickCount { 0 };

    /// Audio thread, when the grid or what's picked on it changes: the shortest way through all its dots (or the
    /// picked ones). With ten or fewer, every way is tried, so it's the shortest there is. With more: from the first,
    /// always on to the nearest not yet visited; then any stretch of it turned round, or any dot moved elsewhere along
    /// it, wherever that shortens it, till nothing does. That's short, though not always the very shortest. On a whole
    /// grid it's along a row, back along the next, and so on (or down and up its columns, if they're closer together).
    void buildGridPath (int rowCount, int rowLength, bool anySelected) noexcept
    {
        const int rows = std::max (1, numRows.load());
        std::array<float, maxGridPositions> x {}, y {}, z {};
        int count = 0;
        for (int position = 0; position < std::min (rowCount * rowLength, maxGridPositions); ++position)
        {
            if (anySelected && ! isSelected (position))
                continue;
            const int row = position / rowLength, column = position % rowLength;
            x[(size_t) count] = rowLength > 1 ? (float) column / (float) (rowLength - 1) : 0.5f;
            y[(size_t) count] = rows > 1 ? (float) (row % rows) / (float) (rows - 1) : 0.5f;
            z[(size_t) count] = 0.5f * (float) (row / rows); // the back layer, behind
            gridPath[(size_t) count++] = position;
        }
        gridPathLength = count;
        if (count < 3)
            return;
        std::array<int, maxGridPositions> order {}; // indices into x, y, z
        std::array<bool, maxGridPositions> used {};
        const auto distance = [&] (int a, int b)
        {
            const float dx = x[(size_t) a] - x[(size_t) b], dy = y[(size_t) a] - y[(size_t) b], dz = z[(size_t) a] - z[(size_t) b];
            return std::sqrt (dx * dx + dy * dy + dz * dz);
        };
        if (count <= 10)
        {
            // Few enough to try every way: the shortest ending at each dot through each set of them, built up a dot at a time
            constexpr int most = 10;
            std::array<std::array<float, most>, 1 << most> best {};
            std::array<std::array<signed char, most>, 1 << most> from {};
            const int sets = 1 << count;
            for (int set = 1; set < sets; ++set)
                for (int last = 0; last < count; ++last)
                {
                    if ((set & (1 << last)) == 0)
                        continue;
                    const int rest = set & ~(1 << last);
                    best[(size_t) set][(size_t) last] = rest == 0 ? 0.0f : 1.0e9f;
                    from[(size_t) set][(size_t) last] = -1;
                    for (int before = 0; before < count; ++before)
                        if ((rest & (1 << before)) != 0)
                            if (const float length = best[(size_t) rest][(size_t) before] + distance (before, last); length < best[(size_t) set][(size_t) last] - 1.0e-6f)
                                best[(size_t) set][(size_t) last] = length, from[(size_t) set][(size_t) last] = (signed char) before;
                }
            int last = 0;
            for (int candidate = 1; candidate < count; ++candidate)
                if (best[(size_t) sets - 1][(size_t) candidate] < best[(size_t) sets - 1][(size_t) last] - 1.0e-6f)
                    last = candidate;
            int set = sets - 1;
            for (int i = count - 1; i >= 0; --i)
            {
                order[(size_t) i] = last;
                const int before = from[(size_t) set][(size_t) last];
                set &= ~(1 << last);
                last = before;
            }
            if (order[0] > order[(size_t) count - 1])
                std::reverse (order.begin(), order.begin() + count); // from its end nearer the top left
            std::array<int, maxGridPositions> exact {};
            for (int i = 0; i < count; ++i)
                exact[(size_t) i] = gridPath[(size_t) order[(size_t) i]];
            std::copy (exact.begin(), exact.begin() + count, gridPath.begin());
            return;
        }
        order[0] = 0;
        used[0] = true;
        for (int i = 1; i < count; ++i)
        {
            int nearest = -1;
            float best = 1.0e9f;
            for (int candidate = 0; candidate < count; ++candidate)
                if (! used[(size_t) candidate])
                    if (const float d = distance (order[(size_t) i - 1], candidate); d < best - 1.0e-6f)
                        best = d, nearest = candidate;
            order[(size_t) i] = nearest;
            used[(size_t) nearest] = true;
        }
        for (int pass = 0; pass < 30; ++pass)
        {
            bool shorter = false;
            for (int i = 0; i < count - 1; ++i)
                for (int j = i + 1; j < count; ++j)
                {
                    if (i == 0 && j == count - 1)
                        continue; // the whole of it turned round is no shorter
                    // Turning i to j round: the joins either side of the stretch change
                    const float before = (i > 0 ? distance (order[(size_t) i - 1], order[(size_t) i]) : 0.0f) + (j < count - 1 ? distance (order[(size_t) j], order[(size_t) j + 1]) : 0.0f);
                    const float after = (i > 0 ? distance (order[(size_t) i - 1], order[(size_t) j]) : 0.0f) + (j < count - 1 ? distance (order[(size_t) i], order[(size_t) j + 1]) : 0.0f);
                    if (after < before - 1.0e-5f)
                    {
                        std::reverse (order.begin() + i, order.begin() + j + 1);
                        shorter = true;
                    }
                }
            // And any one dot taken out and put between two others, wherever that shortens it
            for (int i = 0; i < count; ++i)
            {
                const int dot = order[(size_t) i];
                const float out = (i > 0 ? distance (order[(size_t) i - 1], dot) : 0.0f) + (i < count - 1 ? distance (dot, order[(size_t) i + 1]) : 0.0f)
                                  - (i > 0 && i < count - 1 ? distance (order[(size_t) i - 1], order[(size_t) i + 1]) : 0.0f);
                int to = -1; // it goes before what's at 'to' now (count: at the end)
                float most = 1.0e-5f;
                for (int j = 0; j <= count; ++j)
                {
                    if (j == i || j == i + 1)
                        continue;
                    const float in = (j > 0 ? distance (order[(size_t) j - 1], dot) : 0.0f) + (j < count ? distance (dot, order[(size_t) j]) : 0.0f)
                                     - (j > 0 && j < count ? distance (order[(size_t) j - 1], order[(size_t) j]) : 0.0f);
                    if (out - in > most)
                        most = out - in, to = j;
                }
                if (to >= 0)
                {
                    if (to > i)
                        std::rotate (order.begin() + i, order.begin() + i + 1, order.begin() + to);
                    else
                        std::rotate (order.begin() + to, order.begin() + i, order.begin() + i + 1);
                    shorter = true;
                }
            }
            if (! shorter)
                break;
        }
        std::array<int, maxGridPositions> positions {};
        for (int i = 0; i < count; ++i)
            positions[(size_t) i] = gridPath[(size_t) order[(size_t) i]];
        std::copy (positions.begin(), positions.begin() + count, gridPath.begin());
    }
    int depthLevel = 0;  // which level the row's being played at: 0 is the quietest
    int depthRepeat = 0; // how many times it's been played at that level
    PinkNoise pinkSource { juce::Random (42) };
    std::atomic<float> rangeLow { defaultRangeLow }, rangeHigh { defaultRangeHigh }, rangeMiddle { defaultRangeMiddle };
    std::atomic<float> highPass { minHighPass };
    float designedHighPass = 0.0f;              // audio thread
    std::array<std::array<Biquad, 4>, 2> highPassStages {};
    std::atomic<float> lowPass { maxLowPass }, bandOctaves { defaultBandOctaves }, bandMels { defaultBandMels };
    std::atomic<int> topEdge { (int) TopEdge::window };
    std::atomic<float> tiltRange { defaultTilt }, windowWidth { defaultWindowWidth };
    float designedLowPass = 0.0f;                // audio thread
    std::array<std::array<Biquad, 4>, 2> lowPassStages {}; // left and right
    juce::Random noiseStarts { 7 }; // where in the tilted noise each burst starts: audio thread
};
