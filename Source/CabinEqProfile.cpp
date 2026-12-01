/*
  ==============================================================================

    CabinEqProfile.cpp
    Created: 10 Oct 2024 7:51:38pm
    Author:  Tyler Gee

  ==============================================================================
*/

#include "CabinEqProfile.h"
#include "FilterChain.h"

namespace
{
    // What profiles used to store before they were flattened
    const juce::Identifier idAmplTree { "AmplTree" };
    const juce::Identifier idMultiBandStep { "MultiBandStep" };
    const juce::Identifier idStepEnabled { "Enabled" };
    const juce::Identifier idLocked { "Locked" };
    const juce::Identifier idMelodyVolume { "MelodyVolume" };
    const juce::Identifier idNoiseVolume { "NoiseVolume" };
}

CabinEqProfile::CabinEqProfile (juce::ValueTree profileTree, juce::UndoManager* undoManager)
    : tree (profileTree), undoManager (undoManager)
{}

juce::ValueTree CabinEqProfile::createTree (const juce::String& name, const BandProfile& bandProfile)
{
    juce::ValueTree profileTree (idProfile);
    profileTree.setProperty (idProfileName, name, nullptr);
    profileTree.setProperty (idProfileVolume, bandProfile.getVolume(), nullptr);

    juce::ValueTree bandsTree (idBands);
    int nextId = 0;
    for (auto band : bandProfile.getBands())
    {
        band.id = nextId++;
        bandsTree.appendChild (treeFromBand (band), nullptr);
    }
    profileTree.appendChild (bandsTree, nullptr);

    profileTree.appendChild (treeFromPoints (idCurve, bandProfile.getPoints (BandProfile::both)), nullptr);
    if (bandProfile.isSplit())
    {
        profileTree.appendChild (treeFromPoints (idCurveLeft, bandProfile.getPoints (BandProfile::leftTweak)), nullptr);
        profileTree.appendChild (treeFromPoints (idCurveRight, bandProfile.getPoints (BandProfile::rightTweak)), nullptr);
        profileTree.setProperty (idCurveSplit, true, nullptr);
    }
    profileTree.setProperty (idBandsOn, bandProfile.getBandsOn(), nullptr);
    profileTree.setProperty (idCurveOn, bandProfile.getCurveOn(), nullptr);
    profileTree.setProperty (idMode, bandProfile.getCurveOn() && ! bandProfile.getBandsOn() ? "curve" : "bands", nullptr); // for older builds
    return profileTree;
}

bool CabinEqProfile::migrate (juce::ValueTree profileTree)
{
    bool changed = false;

    for (const auto& oldProperty : { idLocked, idMelodyVolume, idNoiseVolume })
    {
        if (profileTree.hasProperty (oldProperty))
        {
            profileTree.removeProperty (oldProperty, nullptr);
            changed = true;
        }
    }

    if (! profileTree.hasProperty (idProfileVolume))
    {
        profileTree.setProperty (idProfileVolume, 0.0f, nullptr);
        changed = true;
    }

    auto bandsTree = profileTree.getChildWithName (idBands);
    if (! bandsTree.isValid())
    {
        bandsTree = juce::ValueTree (idBands);
        profileTree.appendChild (bandsTree, nullptr);
        changed = true;
    }

    auto amplTree = profileTree.getChildWithName (idAmplTree);
    if (amplTree.isValid())
    {
        int nextId = bandsTree.getNumChildren();
        for (const auto& step : amplTree)
        {
            if (! step.hasType (idMultiBandStep))
                continue;

            const bool stepIsEnabled = step.getProperty (idStepEnabled, true);
            for (const auto& oldBand : step)
            {
                if (! oldBand.hasType (idBand) || nextId >= FilterChain::maxBands)
                    continue;

                auto band = bandFromTree (oldBand);
                band.id = nextId++;
                band.enabled = band.enabled && stepIsEnabled;
                bandsTree.appendChild (treeFromBand (band), nullptr);
            }
        }

        profileTree.removeChild (amplTree, nullptr);
        changed = true;
    }

    return changed;
}

bool CabinEqProfile::isValid() const
{
    return tree.isValid() && tree.hasType (idProfile);
}

juce::ValueTree CabinEqProfile::getTree() const
{
    return tree;
}

juce::String CabinEqProfile::getName() const
{
    return tree.getProperty (idProfileName).toString();
}

float CabinEqProfile::getVolume() const
{
    return tree.getProperty (idProfileVolume, 0.0f);
}

BandProfile CabinEqProfile::getBandProfile() const
{
    std::vector<Band> bands;
    for (const auto& bandTree : tree.getChildWithName (idBands))
        if (bandTree.hasType (idBand))
            bands.push_back (bandFromTree (bandTree));

    BandProfile profile (std::move (bands), getVolume());
    profile.setPoints (pointsFromTree (tree.getChildWithName (idCurve)));
    if (isCurveSplit())
        profile.setSplit (pointsFromTree (tree.getChildWithName (idCurveLeft)), pointsFromTree (tree.getChildWithName (idCurveRight)));
    profile.setBandsOn (getBandsOn());
    profile.setCurveOn (getCurveOn());
    return profile;
}

bool CabinEqProfile::getBandsOn() const
{
    if (tree.hasProperty (idBandsOn))
        return (bool) tree.getProperty (idBandsOn);
    return tree.getProperty (idMode).toString() != "curve"; // saved before the layers were separate
}

bool CabinEqProfile::getCurveOn() const
{
    if (tree.hasProperty (idCurveOn))
        return (bool) tree.getProperty (idCurveOn);
    return tree.getProperty (idMode).toString() == "curve";
}

void CabinEqProfile::setBandsOn (bool on)
{
    tree.setProperty (idBandsOn, on, undoManager);
}

void CabinEqProfile::setCurveOn (bool on)
{
    tree.setProperty (idCurveOn, on, undoManager);
}

juce::ValueTree CabinEqProfile::treeFromPoints (const juce::Identifier& name, const std::vector<CurvePoint>& points)
{
    juce::ValueTree curveTree (name);
    int id = 0;
    for (const auto& point : points)
    {
        if (id >= maxPoints)
            break;
        juce::ValueTree pointTree (idPoint);
        pointTree.setProperty (idId, id++, nullptr);
        writePoint (pointTree, point, nullptr);
        curveTree.appendChild (pointTree, nullptr);
    }
    return curveTree;
}

std::vector<CurvePoint> CabinEqProfile::pointsFromTree (const juce::ValueTree& curveTree)
{
    std::vector<CurvePoint> points;
    for (const auto& pointTree : curveTree)
        if (pointTree.hasType (idPoint))
            points.push_back ({ (int) pointTree.getProperty (idId, 0),
                                juce::jlimit (CurvePoint::minFreq, CurvePoint::maxFreq, (float) pointTree.getProperty (idFreq, 1000.0f)),
                                juce::jlimit (CurvePoint::minGain, CurvePoint::maxGain, (float) pointTree.getProperty (idGain, 0.0f)),
                                juce::jlimit (-CurvePoint::maxFreqSplit, CurvePoint::maxFreqSplit, (float) pointTree.getProperty (idFreqSplit, 0.0f)),
                                juce::jlimit (-CurvePoint::maxGainSplit, CurvePoint::maxGainSplit, (float) pointTree.getProperty (idGainSplit, 0.0f)) });
    return points;
}

void CabinEqProfile::writePoint (juce::ValueTree pointTree, const CurvePoint& point, juce::UndoManager* undo)
{
    pointTree.setProperty (idFreq, juce::jlimit (CurvePoint::minFreq, CurvePoint::maxFreq, point.freq), undo);
    pointTree.setProperty (idGain, juce::jlimit (CurvePoint::minGain, CurvePoint::maxGain, point.gain), undo);

    // The differences between the ears are only kept when there are some
    for (auto [id, value, limit] : { std::tuple { idFreqSplit, point.freqSplit, CurvePoint::maxFreqSplit },
                                     std::tuple { idGainSplit, point.gainSplit, CurvePoint::maxGainSplit } })
    {
        if (value != 0.0f)
            pointTree.setProperty (id, juce::jlimit (-limit, limit, value), undo);
        else if (pointTree.hasProperty (id))
            pointTree.removeProperty (id, undo);
    }
}

juce::Identifier CabinEqProfile::curveNameFor (int layer) const
{
    if (isCurveSplit() && layer == BandProfile::leftTweak)
        return idCurveLeft;
    if (isCurveSplit() && layer == BandProfile::rightTweak)
        return idCurveRight;
    return idCurve;
}

juce::ValueTree CabinEqProfile::getCurveTree (int layer)
{
    const auto name = curveNameFor (layer);
    auto curveTree = tree.getChildWithName (name);
    if (! curveTree.isValid())
    {
        curveTree = juce::ValueTree (name);
        tree.appendChild (curveTree, undoManager);
    }
    return curveTree;
}

bool CabinEqProfile::isCurveSplit() const
{
    return (bool) tree.getProperty (idCurveSplit, false);
}

void CabinEqProfile::setCurveSplit (bool shouldSplit)
{
    if (shouldSplit == isCurveSplit())
        return;

    // The ears' tweaks live only while split: they start empty, and go when the ears are joined
    for (const auto& name : { idCurveLeft, idCurveRight })
    {
        if (auto old = tree.getChildWithName (name); old.isValid())
            tree.removeChild (old, undoManager);
        if (shouldSplit)
            tree.appendChild (juce::ValueTree (name), undoManager);
    }
    tree.setProperty (idCurveSplit, shouldSplit, undoManager);
}

std::optional<CurvePoint> CabinEqProfile::getPoint (int id, int layer) const
{
    return getBandProfile().getPointWithId (id, layer);
}

int CabinEqProfile::getNumPoints (int layer) const
{
    return tree.getChildWithName (curveNameFor (layer)).getNumChildren();
}

int CabinEqProfile::addPoint (const CurvePoint& point, int layer)
{
    if (getNumPoints (layer) >= maxPoints)
        return -1;

    int id = -1;
    for (const auto& pointTree : tree.getChildWithName (curveNameFor (layer)))
        id = std::max ((int) pointTree.getProperty (idId, 0), id);
    ++id;

    juce::ValueTree pointTree (idPoint);
    pointTree.setProperty (idId, id, nullptr);
    writePoint (pointTree, point, nullptr);
    getCurveTree (layer).appendChild (pointTree, undoManager);
    return id;
}

void CabinEqProfile::updatePoint (const CurvePoint& point, int layer)
{
    auto pointTree = getCurveTree (layer).getChildWithProperty (idId, point.id);
    if (! pointTree.isValid())
        return;
    writePoint (pointTree, point, undoManager);
}

void CabinEqProfile::removePoint (int id, int layer)
{
    auto curveTree = getCurveTree (layer);
    auto pointTree = curveTree.getChildWithProperty (idId, id);
    if (pointTree.isValid())
        curveTree.removeChild (pointTree, undoManager);
}

void CabinEqProfile::setPoints (const std::vector<CurvePoint>& points, int layer)
{
    auto curveTree = getCurveTree (layer);
    curveTree.removeAllChildren (undoManager);
    for (auto pointTree : treeFromPoints (curveTree.getType(), points))
        curveTree.appendChild (pointTree.createCopy(), undoManager);
}

std::optional<Band> CabinEqProfile::getBand (int id) const
{
    auto bandTree = tree.getChildWithName (idBands).getChildWithProperty (idId, id);
    if (bandTree.isValid())
        return bandFromTree (bandTree);
    return std::nullopt;
}

int CabinEqProfile::getNumBands() const
{
    return tree.getChildWithName (idBands).getNumChildren();
}

int CabinEqProfile::addBand (const Band& band)
{
    if (getNumBands() >= FilterChain::maxBands)
        return -1;

    auto newBand = band;
    newBand.id = getNextBandId();
    getBandsTree().appendChild (treeFromBand (newBand), undoManager);
    return newBand.id;
}

void CabinEqProfile::updateBand (const Band& band)
{
    auto bandTree = getBandsTree().getChildWithProperty (idId, band.id);
    if (! bandTree.isValid())
        return;

    // setProperty does nothing when the value's the same, so unchanged properties cost nothing
    bandTree.setProperty (idFreq, band.freq, undoManager);
    bandTree.setProperty (idAmpl, band.ampl, undoManager);
    bandTree.setProperty (idBandwidth, band.bandwidth, undoManager);
    bandTree.setProperty (idBandType, static_cast<int> (band.type), undoManager);
    bandTree.setProperty (idShape, static_cast<int> (band.shape), undoManager);
    bandTree.setProperty (idEnabled, band.enabled, undoManager);
    bandTree.setProperty (idFreqSplit, band.freqSplit, undoManager);
    bandTree.setProperty (idGainSplit, band.gainSplit, undoManager);
}

void CabinEqProfile::removeBand (int id)
{
    auto bandsTree = getBandsTree();
    auto bandTree = bandsTree.getChildWithProperty (idId, id);
    if (bandTree.isValid())
        bandsTree.removeChild (bandTree, undoManager);
}

void CabinEqProfile::setBands (const std::vector<Band>& bands)
{
    auto bandsTree = getBandsTree();
    bandsTree.removeAllChildren (undoManager);

    int nextId = 0;
    for (auto band : bands)
    {
        if (nextId >= FilterChain::maxBands)
            break;
        band.id = nextId++;
        bandsTree.appendChild (treeFromBand (band), undoManager);
    }
}

void CabinEqProfile::setVolume (float volume)
{
    tree.setProperty (idProfileVolume, volume, undoManager);
}

void CabinEqProfile::renameTo (const juce::String& newName)
{
    tree.setProperty (idProfileName, newName, undoManager);
}

Band CabinEqProfile::bandFromTree (const juce::ValueTree& bandTree)
{
    Band band ((int) bandTree.getProperty (idId, 0),
               (float) bandTree.getProperty (idFreq, 1000.0f),
               (float) bandTree.getProperty (idAmpl, 0.0f),
               (float) bandTree.getProperty (idBandwidth, 1.0f),
               static_cast<Band::Type> (juce::jlimit (0, 3, (int) bandTree.getProperty (idBandType, 0))),
               static_cast<Band::Shape> (juce::jlimit (0, 4, (int) bandTree.getProperty (idShape, 0))),
               (bool) bandTree.getProperty (idEnabled, true));

    band.freq = juce::jlimit (Band::minFreq, Band::maxFreq, band.freq);
    band.ampl = juce::jlimit (Band::minGain, Band::maxGain, band.ampl);
    band.setQ (band.qFactor);
    band.freqSplit = juce::jlimit (-Band::maxFreqSplit, Band::maxFreqSplit, (float) bandTree.getProperty (idFreqSplit, 0.0f));
    band.gainSplit = juce::jlimit (-Band::maxGainSplit, Band::maxGainSplit, (float) bandTree.getProperty (idGainSplit, 0.0f));
    return band;
}

juce::ValueTree CabinEqProfile::treeFromBand (const Band& band)
{
    juce::ValueTree bandTree (idBand);
    bandTree.setProperty (idId, band.id, nullptr);
    bandTree.setProperty (idFreq, band.freq, nullptr);
    bandTree.setProperty (idAmpl, band.ampl, nullptr);
    bandTree.setProperty (idBandwidth, band.bandwidth, nullptr);
    bandTree.setProperty (idBandType, static_cast<int> (band.type), nullptr);
    bandTree.setProperty (idShape, static_cast<int> (band.shape), nullptr);
    bandTree.setProperty (idEnabled, band.enabled, nullptr);
    if (band.freqSplit != 0.0f)
        bandTree.setProperty (idFreqSplit, band.freqSplit, nullptr);
    if (band.gainSplit != 0.0f)
        bandTree.setProperty (idGainSplit, band.gainSplit, nullptr);
    return bandTree;
}

juce::ValueTree CabinEqProfile::getBandsTree()
{
    auto bandsTree = tree.getChildWithName (idBands);
    if (! bandsTree.isValid())
    {
        bandsTree = juce::ValueTree (idBands);
        tree.appendChild (bandsTree, undoManager);
    }
    return bandsTree;
}

int CabinEqProfile::getNextBandId() const
{
    int id = -1;
    for (const auto& bandTree : tree.getChildWithName (idBands))
        id = std::max ((int) bandTree.getProperty (idId, 0), id);
    return id + 1;
}
