/*
  ==============================================================================

    BandProfile.h
    Created: 10 Oct 2024 7:05:33pm
    Author:  Tyler Gee

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "CurveResponse.h"

/// One parametric EQ band.
class Band
{
public:
    /// Which channels the band applies to. Stored as "bandtype" in saved profiles.
    enum class Type : int
    {
        both = 0,
        left = 1,
        right = 2,
        split = 3 // both ears, each its own: the band's a little different in each (gainSplit, freqSplit)
    };

    /// The filter's shape. Stored as "shape"; profiles saved before shapes existed are all peaks.
    enum class Shape : int
    {
        peak = 0,
        lowShelf = 1,
        highShelf = 2,
        lowCut = 3,
        highCut = 4
    };

    Band();
    Band (int id, float freq, float ampl, float bandwidth, Type type, Shape shape = Shape::peak, bool enabled = true);
    static Band withQ (int id, float freq, float ampl, float qFactor, Type type, Shape shape = Shape::peak, bool enabled = true);
    static float bandwidthToQFactor (float bandwidth);
    static float qFactorToBandwidth (float qFactor);

    void setQ (float newQ);
    void setBandwidth (float newBandwidth);

    /// Cuts have no gain, so their gain is ignored everywhere.
    bool hasGain() const;
    /// Whether the band is audible on this channel (0 = left, 1 = right).
    bool appliesToChannel (int channel) const;
    /// The band as this ear (0 left, 1 right) has it: for one split between the ears, half its difference each way
    /// from what's shown, as a curve point's is; any other band as it is
    Band forEar (int ear) const;
    /// Whether it can be different in each ear: a band for both, split or not (a one-sided band's only in one)
    bool canSplit() const { return type == Type::both || type == Type::split; }
    /// With this ear (0 left, 1 right) at this frequency and gain, and the other as it was: split, unless they're the same again
    Band withEar (int ear, float earFreq, float earGain) const;

    static juce::String shapeName (Shape shape);
    static juce::String typeName (Type type);

    static constexpr float minFreq = 10.0f;
    static constexpr float maxFreq = 22000.0f;
    static constexpr float minGain = -30.0f;
    static constexpr float maxGain = 30.0f;
    static constexpr float minQ = 0.1f;
    static constexpr float maxQ = 30.0f;
    static constexpr float defaultQ = 1.41f; // one octave for a peak
    static constexpr float defaultCutQ = 0.7071f; // Butterworth

    int id;
    float freq;
    float ampl; // gain in dB
    float bandwidth; // in octaves
    float qFactor;
    Type type;
    Shape shape;
    bool enabled;
    float freqSplit = 0.0f; // split between the ears, left less right: octaves
    float gainSplit = 0.0f; // and dB
    static constexpr float maxFreqSplit = 2.0f, maxGainSplit = 24.0f;
};

/// A profile's EQ as a plain value for the DSP and the UI: either bands (IIR filters that add up), or a curve
/// through points (played by a FIR filter), and a preamp.
class BandProfile
{
public:
    BandProfile() = default; // an empty curve
    BandProfile (std::vector<Band> bands, float volume);
    BandProfile (std::vector<CurvePoint> points, float volume); // a curve profile

    /// What plays: the bands, the curve, or both, chained (the bands first, then the curve on top). Each keeps its own edits.
    bool getBandsOn() const { return bandsOn; }
    bool getCurveOn() const { return curveOn; }

    const std::vector<Band>& getBands() const;
    std::optional<Band> getBandWithId (int id) const;
    /// A curve's layers: the curve both ears get, and, when the ears are split, each ear's tweak on top of it
    /// (the gains of a tweak's points are how far that ear is from the shared curve).
    enum Layer { both = 0, leftTweak = 1, rightTweak = 2 };
    const std::vector<CurvePoint>& getPoints (int layer = both) const;
    std::optional<CurvePoint> getPointWithId (int id, int layer = both) const;
    bool isSplit() const { return split; }

    /// Whether the curve's any different in the two ears: tweaks, or a point that differs between them
    bool earsDiffer() const { return split || pointsDiffer; }
    /// The curve's own points as one ear has them (0 left, 1 right)
    std::vector<CurvePoint> getEarPoints (int ear) const;
    /// The curve through the points, without the ears' tweaks: as one ear has them (0 left, 1 right), or as they're
    /// drawn and edited, in the middle
    float sharedDbAt (float frequency, int ear = -1) const;
    /// What an ear hears (0 left, 1 right), or with -1, the average of the two, or with -2, the curve through the
    /// points as drawn (no tweaks, and no differences between the ears)
    float curveDbAt (float frequency, int ear = -1) const;
    float getVolume() const; // preamp, in dB

    // Both kinds are kept, so switching back and forth loses nothing
    void setBandsOn (bool on) { bandsOn = on; }
    void setCurveOn (bool on) { curveOn = on; }
    void setPoints (std::vector<CurvePoint> newPoints);
    void setSplit (std::vector<CurvePoint> newLeftTweak, std::vector<CurvePoint> newRightTweak);
    void setBands (std::vector<Band> newBands) { bands = std::move (newBands); }

private:
    bool bandsOn = false, curveOn = true; // a new, empty profile is a curve; one made from bands is bands
    std::vector<Band> bands;
    std::vector<CurvePoint> points, leftTweakPoints, rightTweakPoints;
    bool split = false;
    bool pointsDiffer = false;
    CurveResponse shared, leftShared, rightShared; // through the points: as drawn, and as each ear has them
    CurveResponse leftResponse, rightResponse;     // the ears' tweaks. All kept in step with the points, for curveDbAt
    float volume = 0.0f;
};
