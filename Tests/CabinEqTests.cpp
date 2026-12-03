/*
  ==============================================================================

    CabinEqTests.cpp

    Headless tests for the DSP and the saved state. Build and run with:
        cmake --build build --target CabinEQ_Tests
        build/CabinEQ_Tests_artefacts/Release/CabinEQ_Tests

  ==============================================================================
*/

#include <JuceHeader.h>
#include <map>
#include <set>
#include "../Source/CabinEqAudioProcessor.h"
#include "../Source/FilterChain.h"
#include "../Source/BandEqCurve.h"
#include "../Source/EqPresetFile.h"
#include "../Source/CabinPeqGraph.h"
#include "../Source/CalibrationPanel.h"
#include "../Source/CalibrationSettings.h"
#include "../Source/CurveFilter.h"

namespace
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 256;

    /// Runs a sine through the chain until it settles, and returns the gain it measured in dB.
    float measureGainDb (FilterChain& chain, float frequency, int channel = 0)
    {
        juce::AudioBuffer<float> buffer (2, blockSize);
        double phase = 0.0;
        const double increment = juce::MathConstants<double>::twoPi * frequency / sampleRate;
        const int settleBlocks = (int) (sampleRate * 0.5 / blockSize) + 8 + (int) (sampleRate / frequency / blockSize);
        const int measureBlocks = std::max (8, (int) (sampleRate * 0.1 / blockSize));

        double inPower = 0.0, outPower = 0.0;
        for (int block = 0; block < settleBlocks + measureBlocks; ++block)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                auto sample = (float) std::sin (phase);
                phase += increment;
                buffer.setSample (0, i, sample);
                buffer.setSample (1, i, sample);
                if (block >= settleBlocks)
                    inPower += sample * sample;
            }

            juce::dsp::AudioBlock<float> audioBlock (buffer);
            chain.process (audioBlock);

            if (block >= settleBlocks)
                for (int i = 0; i < blockSize; ++i)
                    outPower += buffer.getSample (channel, i) * buffer.getSample (channel, i);
        }
        return (float) (10.0 * std::log10 (outPower / inPower));
    }

    juce::MemoryBlock stateOf (juce::AudioProcessor& processor)
    {
        juce::MemoryBlock block;
        processor.getStateInformation (block);
        return block;
    }

    void pumpMessages()
    {
        // Lets the processor's AsyncUpdater run, which works out auto gain
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }
}

//==============================================================================
class FilterResponseTests : public juce::UnitTest
{
public:
    FilterResponseTests() : juce::UnitTest ("Filters match the drawn curve", "CabinEQ") {}

    void runTest() override
    {
        const std::vector<Band> cases {
            Band::withQ (0, 1000.0f, 6.0f, 1.41f, Band::Type::both, Band::Shape::peak),
            Band::withQ (0, 120.0f, -9.0f, 4.0f, Band::Type::both, Band::Shape::peak),
            Band::withQ (0, 200.0f, 5.0f, 0.71f, Band::Type::both, Band::Shape::lowShelf),
            Band::withQ (0, 6000.0f, -4.0f, 0.71f, Band::Type::both, Band::Shape::highShelf),
            Band::withQ (0, 80.0f, 0.0f, 0.71f, Band::Type::both, Band::Shape::lowCut),
            Band::withQ (0, 9000.0f, 0.0f, 0.71f, Band::Type::both, Band::Shape::highCut),
        };

        for (const auto& band : cases)
        {
            beginTest (Band::shapeName (band.shape) + " at " + juce::String (band.freq) + " Hz");

            FilterChain chain;
            chain.prepare (sampleRate);
            chain.setBands ({ band });

            BandEqCurve curve;
            curve.setSampleRate (sampleRate);
            curve.updateWithBands ({ band });

            for (float frequency : { 40.0f, 100.0f, band.freq, 1000.0f, 3000.0f, 12000.0f })
            {
                const float expected = curve.dbAtFrequency (frequency);
                const float measured = measureGainDb (chain, frequency);
                expectWithinAbsoluteError (measured, expected, 0.15f,
                                           "at " + juce::String (frequency) + " Hz");
            }
        }

        beginTest ("Left-only and right-only bands");
        {
            FilterChain chain;
            chain.prepare (sampleRate);
            chain.setBands ({ Band::withQ (0, 1000.0f, 6.0f, 1.0f, Band::Type::left),
                              Band::withQ (1, 1000.0f, -6.0f, 1.0f, Band::Type::right) });
            expectWithinAbsoluteError (measureGainDb (chain, 1000.0f, 0), 6.0f, 0.1f);
            expectWithinAbsoluteError (measureGainDb (chain, 1000.0f, 1), -6.0f, 0.1f);
        }

        beginTest ("Disabled bands do nothing");
        {
            FilterChain chain;
            chain.prepare (sampleRate);
            auto band = Band::withQ (0, 1000.0f, 12.0f, 1.0f, Band::Type::both);
            band.enabled = false;
            chain.setBands ({ band });
            expectWithinAbsoluteError (measureGainDb (chain, 1000.0f), 0.0f, 0.01f);
        }
    }
};

//==============================================================================
class SmoothingTests : public juce::UnitTest
{
public:
    SmoothingTests() : juce::UnitTest ("Changes don't click", "CabinEQ") {}

    void runTest() override
    {
        beginTest ("A big jump in gain glides");
        {
            // A low sine moves by at most ~0.0013 per sample. A click would be far bigger.
            FilterChain chain;
            chain.prepare (sampleRate);
            chain.setBands ({ Band::withQ (0, 100.0f, 0.0f, 1.0f, Band::Type::both) });

            const float maxStep = runSineAndChange (chain, [] (FilterChain& c) {
                c.setBands ({ Band::withQ (0, 100.0f, 18.0f, 1.0f, Band::Type::both) });
            });
            expectLessThan (maxStep, 0.02f);
        }

        beginTest ("Adding, reshaping and removing bands fades them");
        {
            FilterChain chain;
            chain.prepare (sampleRate);
            chain.setBands ({});

            float maxStep = runSineAndChange (chain, [] (FilterChain& c) {
                c.setBands ({ Band::withQ (5, 90.0f, 15.0f, 2.0f, Band::Type::both) });
            });
            expectLessThan (maxStep, 0.02f);

            maxStep = runSineAndChange (chain, [] (FilterChain& c) {
                c.setBands ({ Band::withQ (5, 90.0f, 15.0f, 0.7f, Band::Type::both, Band::Shape::lowShelf) });
            });
            expectLessThan (maxStep, 0.02f);

            maxStep = runSineAndChange (chain, [] (FilterChain& c) { c.setBands ({}); });
            expectLessThan (maxStep, 0.02f);
        }

        beginTest ("Bands that go and come straight back keep their slots");
        {
            std::vector<Band> bands;
            for (int i = 0; i < 24; ++i)
                bands.push_back (Band::withQ (i, 30.0f * std::pow (1.3f, (float) i), 3.0f, 3.0f, Band::Type::both));

            FilterChain disturbed, untouched;
            for (auto* chain : { &disturbed, &untouched })
            {
                chain->prepare (sampleRate);
                chain->setBands (bands);
            }

            juce::Random random (9);
            float maxDifference = 0.0f;
            for (int block = 0; block < 40; ++block)
            {
                if (block == 10)
                {
                    disturbed.setBands ({});
                    disturbed.setBands (bands);
                }

                juce::AudioBuffer<float> a (2, blockSize), b (2, blockSize);
                for (int i = 0; i < blockSize; ++i)
                    a.setSample (0, i, random.nextFloat() - 0.5f);
                a.copyFrom (1, 0, a, 0, 0, blockSize);
                b.makeCopyOf (a);
                juce::dsp::AudioBlock<float> blockA (a), blockB (b);
                disturbed.process (blockA);
                untouched.process (blockB);
                for (int i = 0; i < blockSize; ++i)
                    maxDifference = std::max (maxDifference, std::abs (a.getSample (0, i) - b.getSample (0, i)));
            }
            expectLessThan (maxDifference, 1.0e-6f);
        }

        beginTest ("Random edits never blow up");
        {
            FilterChain chain;
            chain.prepare (sampleRate);
            juce::Random random (1234);
            juce::AudioBuffer<float> buffer (2, blockSize);
            float peak = 0.0f;

            for (int block = 0; block < 4000; ++block)
            {
                if (block % 3 == 0)
                {
                    std::vector<Band> bands;
                    const int numBands = random.nextInt (FilterChain::maxBands + 1);
                    for (int i = 0; i < numBands; ++i)
                        bands.push_back (Band::withQ (random.nextInt (40),
                                                      20.0f * std::pow (1000.0f, random.nextFloat()),
                                                      random.nextFloat() * 36.0f - 18.0f,
                                                      0.1f + random.nextFloat() * 20.0f,
                                                      static_cast<Band::Type> (random.nextInt (3)),
                                                      static_cast<Band::Shape> (random.nextInt (5)),
                                                      random.nextInt (4) != 0));
                    // Ids must be unique within a profile
                    std::sort (bands.begin(), bands.end(), [] (auto& a, auto& b) { return a.id < b.id; });
                    bands.erase (std::unique (bands.begin(), bands.end(), [] (auto& a, auto& b) { return a.id == b.id; }), bands.end());
                    chain.setBands (bands);
                }

                for (int channel = 0; channel < 2; ++channel)
                    for (int i = 0; i < blockSize; ++i)
                        buffer.setSample (channel, i, random.nextFloat() * 0.5f - 0.25f);

                juce::dsp::AudioBlock<float> audioBlock (buffer);
                chain.process (audioBlock);

                for (int channel = 0; channel < 2; ++channel)
                    for (int i = 0; i < blockSize; ++i)
                        peak = std::max (peak, std::abs (buffer.getSample (channel, i)));
            }

            expect (std::isfinite (peak), "output stayed finite");

            // Stacked random boosts can be very loud, but the filters must stay stable:
            // once the bands are gone and the input stops, the output has to die away
            chain.setBands ({});
            float tail = 0.0f;
            for (int block = 0; block < (int) sampleRate / blockSize; ++block)
            {
                buffer.clear();
                juce::dsp::AudioBlock<float> audioBlock (buffer);
                chain.process (audioBlock);
                tail = buffer.getMagnitude (0, blockSize);
            }
            expectLessThan (tail, 1.0e-6f);
        }
    }

private:
    /// Plays a 50 Hz sine, calls change halfway through, and returns the biggest sample-to-sample step.
    static float runSineAndChange (FilterChain& chain, std::function<void (FilterChain&)> change)
    {
        juce::AudioBuffer<float> buffer (2, blockSize);
        double phase = 0.0;
        const double increment = juce::MathConstants<double>::twoPi * 50.0 / sampleRate;
        float last = 0.0f, maxStep = 0.0f;
        const int numBlocks = (int) (sampleRate / blockSize);

        for (int block = 0; block < numBlocks; ++block)
        {
            if (block == numBlocks / 2)
                change (chain);

            for (int i = 0; i < blockSize; ++i)
            {
                const auto sample = (float) (0.1 * std::sin (phase));
                phase += increment;
                buffer.setSample (0, i, sample);
                buffer.setSample (1, i, sample);
            }

            juce::dsp::AudioBlock<float> audioBlock (buffer);
            chain.process (audioBlock);

            for (int i = 0; i < blockSize; ++i)
            {
                const float sample = buffer.getSample (0, i);
                if (block > 4) // ignore the filter's own start-up
                    maxStep = std::max (maxStep, std::abs (sample - last));
                last = sample;
            }
        }
        return maxStep;
    }
};

//==============================================================================
class ProcessorStateTests : public juce::UnitTest
{
public:
    ProcessorStateTests() : juce::UnitTest ("Profiles and saved state", "CabinEQ") {}

    void runTest() override
    {
        beginTest ("A new instance has one profile, selected");
        {
            CabinEqAudioProcessor processor;
            auto names = processor.getProfiles().getProfileNames();
            expectEquals ((int) names.size(), 1);
            expectEquals (processor.getProfiles().getSelectedProfileName(), CabinEqProfileManager::defaultProfileName);
            expect (processor.isAutoGainOn(), "auto gain is on for new users");
        }

        beginTest ("State round trips");
        {
            CabinEqAudioProcessor processor;
            auto& profiles = processor.getProfiles();
            auto second = profiles.addProfile ("HD 600");
            second.addBand (Band::withQ (0, 3000.0f, -2.5f, 2.0f, Band::Type::left, Band::Shape::peak));
            second.addBand (Band::withQ (0, 105.0f, 6.0f, 0.7f, Band::Type::both, Band::Shape::lowShelf));
            second.setVolume (-6.5f);
            processor.selectProfile ("HD 600");

            CabinEqAudioProcessor restored;
            auto state = stateOf (processor);
            restored.setStateInformation (state.getData(), (int) state.getSize());

            expectEquals (restored.getProfiles().getSelectedProfileName(), juce::String ("HD 600"));
            auto bandProfile = restored.getSelectedBandProfile();
            expectEquals ((int) bandProfile.getBands().size(), 2);
            expectWithinAbsoluteError (bandProfile.getVolume(), -6.5f, 0.001f);
            expectEquals ((int) bandProfile.getBands()[0].type, (int) Band::Type::left);
            expectEquals ((int) bandProfile.getBands()[1].shape, (int) Band::Shape::lowShelf);
            expectWithinAbsoluteError (bandProfile.getBands()[1].qFactor, 0.7f, 0.001f);
        }

        beginTest ("Old state migrates");
        {
            // What a95b4b7 saved: bands under AmplTree/MultiBandStep, and a master volume
            const char* oldXml = R"(
                <Params lastSelectedProfileId="Old" masterVolumeId="-2" hasLicenseId="0">
                  <PARAM id="dummyParam" value="0"/>
                  <Profile ProfileName="Old" Locked="1" ProfileVolume="1.5" MelodyVolume="0" NoiseVolume="0">
                    <AmplTree>
                      <MultiBandStep id="0" Enabled="1">
                        <Band id="0" freq="1000" ampl="4" bandwidth="1" bandtype="0"/>
                        <Band id="1" freq="60" ampl="-3" bandwidth="2" bandtype="2"/>
                      </MultiBandStep>
                      <MultiBandStep id="1" Enabled="0">
                        <Band id="0" freq="8000" ampl="-6" bandwidth="0.5" bandtype="1"/>
                      </MultiBandStep>
                    </AmplTree>
                  </Profile>
                  <Profile ProfileName="Empty" ProfileVolume="0">
                    <AmplTree><MultiBandStep id="0" Enabled="1"/></AmplTree>
                  </Profile>
                </Params>)";

            juce::MemoryBlock state;
            juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (oldXml), state);

            CabinEqAudioProcessor processor;
            processor.setStateInformation (state.getData(), (int) state.getSize());

            expectEquals ((int) processor.getProfiles().getProfileNames().size(), 2);
            expectEquals (processor.getProfiles().getSelectedProfileName(), juce::String ("Old"));
            expect (! processor.isAutoGainOn(), "auto gain stays off for existing users");

            auto bandProfile = processor.getSelectedBandProfile();
            const auto& bands = bandProfile.getBands();
            expectEquals ((int) bands.size(), 3);
            expectWithinAbsoluteError (bandProfile.getVolume(), -0.5f, 0.001f); // 1.5 preamp + -2 master
            expect (bands[0].enabled && bands[1].enabled, "bands from the enabled step are on");
            expect (! bands[2].enabled, "bands from the disabled step are kept, but off");
            expectEquals ((int) bands[1].type, (int) Band::Type::right);
            expectWithinAbsoluteError (bands[1].bandwidth, 2.0f, 0.001f);

            std::set<int> ids;
            for (const auto& band : bands)
                ids.insert (band.id);
            expectEquals ((int) ids.size(), 3, "ids are unique after merging steps");

            auto xml = processor.parameters.copyState().toXmlString();
            expect (! xml.contains ("AmplTree") && ! xml.contains ("Locked") && ! xml.contains ("dummyParam")
                    && ! xml.contains ("masterVolumeId") && ! xml.contains ("hasLicenseId"), "old properties are gone");
        }

        beginTest ("A new profile starts as a curve, and one made from bands (an import) stays bands");
        {
            CabinEqAudioProcessor processor;
            auto& profiles = processor.getProfiles();
            expect (profiles.getSelectedProfile().getCurveOn() && ! profiles.getSelectedProfile().getBandsOn(), "a new profile is a curve");
            auto empty = profiles.addProfile ("Empty");
            expect (empty.getCurveOn() && ! empty.getBandsOn());
            auto imported = profiles.addProfile ("Imported", BandProfile ({ Band::withQ (0, 500.0f, 3.0f, 1.0f, Band::Type::both) }, 0.0f));
            expect (imported.getBandsOn() && ! imported.getCurveOn(), "an import is bands");
            juce::ValueTree saved (CabinEqProfile::idProfile);
            saved.setProperty (CabinEqProfile::idProfileName, "Saved before curves", nullptr);
            expect (CabinEqProfile (saved, nullptr).getBandsOn() && ! CabinEqProfile (saved, nullptr).getCurveOn(), "a profile saved before curves is bands");
        }

        beginTest ("Undo and redo, and undo selects the profile it changed");
        {
            CabinEqAudioProcessor processor;
            auto& profiles = processor.getProfiles();
            auto& undo = processor.getUndoManager();

            auto first = profiles.getSelectedProfile();
            first.setBandsOn (true), first.setCurveOn (false);
            undo.beginNewTransaction();
            first.addBand (Band::withQ (0, 500.0f, 3.0f, 1.0f, Band::Type::both));

            undo.beginNewTransaction();
            auto other = profiles.addProfile ("Other");
            processor.selectProfile ("Other");

            processor.undo(); // removes "Other"
            pumpMessages();
            expectEquals ((int) profiles.getProfileNames().size(), 1);
            expectEquals (profiles.getSelectedProfileName(), CabinEqProfileManager::defaultProfileName);

            processor.undo(); // removes the band
            expectEquals (profiles.getSelectedProfile().getNumBands(), 0);

            processor.redo();
            expectEquals (profiles.getSelectedProfile().getNumBands(), 1);
        }

        beginTest ("Renaming the selected profile doesn't disturb the audio");
        {
            // Before, renaming briefly sent no bands, and 20 bands came back in each other's slots
            auto makeProcessor = [] (std::unique_ptr<CabinEqAudioProcessor>& processor)
            {
                processor = std::make_unique<CabinEqAudioProcessor>();
                std::vector<Band> bands;
                for (int i = 0; i < 20; ++i)
                    bands.push_back (Band::withQ (i, 40.0f * std::pow (1.35f, (float) i), (i % 2 == 0 ? 4.0f : -4.0f), 2.0f, Band::Type::both));
                processor->getSelectedProfile().setBands (bands);
                processor->setPlayConfigDetails (2, 2, sampleRate, blockSize);
                processor->prepareToPlay (sampleRate, blockSize);
                processor->parameters.getParameter (ParamIDs::autoGain)->setValueNotifyingHost (0.0f);
            };

            std::unique_ptr<CabinEqAudioProcessor> renamed, untouched;
            makeProcessor (renamed);
            makeProcessor (untouched);

            juce::Random random (3);
            juce::MidiBuffer midi;
            float maxDifference = 0.0f;
            for (int block = 0; block < 60; ++block)
            {
                if (block == 20)
                    renamed->getProfiles().renameProfile (CabinEqProfileManager::defaultProfileName, "Renamed");

                juce::AudioBuffer<float> a (2, blockSize), b (2, blockSize);
                for (int channel = 0; channel < 2; ++channel)
                    for (int i = 0; i < blockSize; ++i)
                        a.setSample (channel, i, random.nextFloat() * 0.5f - 0.25f);
                b.makeCopyOf (a);
                renamed->processBlock (a, midi);
                untouched->processBlock (b, midi);

                for (int channel = 0; channel < 2; ++channel)
                    for (int i = 0; i < blockSize; ++i)
                        maxDifference = std::max (maxDifference, std::abs (a.getSample (channel, i) - b.getSample (channel, i)));
            }
            expectEquals (renamed->getProfiles().getSelectedProfileName(), juce::String ("Renamed"));
            expectLessThan (maxDifference, 1.0e-6f);
        }

        beginTest ("Undoing an import goes back to the profile you were on");
        {
            CabinEqAudioProcessor processor;
            auto& profiles = processor.getProfiles();
            profiles.addProfile ("A");
            profiles.addProfile ("B");
            processor.selectProfile ("B");
            pumpMessages();

            processor.getUndoManager().beginNewTransaction();
            auto imported = profiles.addProfile ("Imported", BandProfile ({ Band::withQ (0, 1000.0f, 3.0f, 1.0f, Band::Type::both) }, 0.0f));
            processor.selectProfile (imported.getName());
            pumpMessages();

            processor.undo();
            pumpMessages();
            expectEquals (profiles.getSelectedProfileName(), juce::String ("B"));
        }

        beginTest ("Profile names stay unique");
        {
            CabinEqAudioProcessor processor;
            auto& profiles = processor.getProfiles();
            auto copy = profiles.duplicateProfile (CabinEqProfileManager::defaultProfileName);
            expectEquals (copy.getName(), CabinEqProfileManager::defaultProfileName + " copy");
            profiles.addProfile ("A");
            profiles.addProfile ("A");
            expect (profiles.getProfileNamed ("A 2").has_value());
            profiles.renameProfile ("A 2", "A");
            expect (profiles.getProfileNamed ("A 2").has_value(), "renaming onto a taken name keeps it unique");
        }
    }
};

//==============================================================================
class ProcessorAudioTests : public juce::UnitTest
{
public:
    ProcessorAudioTests() : juce::UnitTest ("Processor audio", "CabinEQ") {}

    void runTest() override
    {
        beginTest ("Bypass passes audio through untouched");
        {
            CabinEqAudioProcessor processor;
            processor.getSelectedProfile().addBand (Band::withQ (0, 1000.0f, 12.0f, 1.0f, Band::Type::both));
            processor.getSelectedProfile().setVolume (-6.0f);
            processor.setPlayConfigDetails (2, 2, sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);
            processor.parameters.getParameter (ParamIDs::bypass)->setValueNotifyingHost (1.0f);

            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::MidiBuffer midi;
            juce::Random random (7);
            float maxDifference = 0.0f;

            for (int block = 0; block < 50; ++block)
            {
                juce::AudioBuffer<float> input (2, blockSize);
                for (int channel = 0; channel < 2; ++channel)
                    for (int i = 0; i < blockSize; ++i)
                        input.setSample (channel, i, random.nextFloat() - 0.5f);
                buffer.makeCopyOf (input);
                processor.processBlock (buffer, midi);

                if (block > 10)
                    for (int channel = 0; channel < 2; ++channel)
                        for (int i = 0; i < blockSize; ++i)
                            maxDifference = std::max (maxDifference, std::abs (buffer.getSample (channel, i) - input.getSample (channel, i)));
            }
            expectEquals (maxDifference, 0.0f);
        }

        beginTest ("Blocks bigger than promised are fine");
        {
            CabinEqAudioProcessor processor;
            processor.getSelectedProfile().addBand (Band::withQ (0, 1000.0f, 6.0f, 1.0f, Band::Type::both));
            processor.setPlayConfigDetails (2, 2, sampleRate, 64);
            processor.prepareToPlay (sampleRate, 64);

            juce::AudioBuffer<float> buffer (2, 4096);
            buffer.clear();
            buffer.setSample (0, 0, 1.0f);
            juce::MidiBuffer midi;
            processor.processBlock (buffer, midi);
            expect (std::isfinite (buffer.getMagnitude (0, 4096)));
        }

        beginTest ("The editor opens at its remembered size");
        {
            CabinEqAudioProcessor processor;
            {
                std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
                expectEquals (editor->getWidth(), 1080);
                expectEquals (editor->getHeight(), 680);
                editor->setSize (900, 600);
            }
            std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
            expectEquals (editor->getWidth(), 900);
        }

        beginTest ("Master volume boosts, even bypassed, and nothing limits or compresses it");
        {
            CabinEqAudioProcessor processor;
            processor.setPlayConfigDetails (2, 2, sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);
            auto* volume = processor.parameters.getParameter (ParamIDs::volume);
            volume->setValueNotifyingHost (volume->convertTo0to1 (12.0f));

            auto run = [&processor] (float amplitude)
            {
                juce::MidiBuffer midi;
                juce::AudioBuffer<float> buffer (2, blockSize);
                double phase = 0.0;
                float peak = 0.0f;
                for (int block = 0; block < 100; ++block)
                {
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const auto sample = (float) (amplitude * std::sin (phase));
                        phase += juce::MathConstants<double>::twoPi * 1000.0 / sampleRate;
                        buffer.setSample (0, i, sample);
                        buffer.setSample (1, i, sample);
                    }
                    processor.processBlock (buffer, midi);
                    if (block > 20)
                        peak = std::max (peak, buffer.getMagnitude (0, blockSize));
                }
                return peak;
            };

            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (run (0.01f) / 0.01f), 12.0f, 0.2f, "a quiet signal gets 12 dB louder");
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (run (0.8f) / 0.8f), 12.0f, 0.05f, "a loud one gets exactly the same 12 dB, past full scale");
            expectGreaterThan (run (0.8f), 3.0f, "nothing holds it under full scale");

            processor.parameters.getParameter (ParamIDs::bypass)->setValueNotifyingHost (1.0f);
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (run (0.01f) / 0.01f), 12.0f, 0.2f, "and it still applies with the EQ off");
        }

        beginTest ("Mono plays the average of left and right in both ears, with the EQ on or off");
        {
            CabinEqAudioProcessor processor;
            processor.setPlayConfigDetails (2, 2, sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);
            processor.parameters.getParameter (ParamIDs::autoGain)->setValueNotifyingHost (0.0f);

            // A sine in the left ear only; returns each ear's level relative to it, and the most the ears differ
            auto run = [&processor]
            {
                juce::MidiBuffer midi;
                juce::AudioBuffer<float> buffer (2, blockSize);
                double phase = 0.0, in = 0.0, left = 0.0, right = 0.0;
                float difference = 0.0f;
                for (int block = 0; block < 60; ++block)
                {
                    buffer.clear();
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const auto sample = (float) (0.2 * std::sin (phase));
                        phase += juce::MathConstants<double>::twoPi * 1000.0 / sampleRate;
                        buffer.setSample (0, i, sample);
                        if (block >= 30) in += sample * sample;
                    }
                    processor.processBlock (buffer, midi);
                    if (block >= 30)
                        for (int i = 0; i < blockSize; ++i)
                        {
                            left += buffer.getSample (0, i) * buffer.getSample (0, i);
                            right += buffer.getSample (1, i) * buffer.getSample (1, i);
                            difference = std::max (difference, std::abs (buffer.getSample (0, i) - buffer.getSample (1, i)));
                        }
                }
                return std::tuple { (float) std::sqrt (left / in), (float) std::sqrt (right / in), difference };
            };

            auto [stereoLeft, stereoRight, stereoDifference] = run();
            expectWithinAbsoluteError (stereoLeft, 1.0f, 0.01f, "stereo: the left is as it came in");
            expectWithinAbsoluteError (stereoRight, 0.0f, 0.001f, "and the right is silent");

            processor.parameters.getParameter (ParamIDs::mono)->setValueNotifyingHost (1.0f);
            auto [monoLeft, monoRight, monoDifference] = run();
            expectWithinAbsoluteError (monoLeft, 0.5f, 0.01f, "mono: half of it in the left");
            expectWithinAbsoluteError (monoRight, 0.5f, 0.01f, "and half in the right");
            expectLessThan (monoDifference, 1.0e-5f, "sample for sample the same");

            processor.parameters.getParameter (ParamIDs::bypass)->setValueNotifyingHost (1.0f);
            auto [bypassedLeft, bypassedRight, bypassedDifference] = run();
            expectWithinAbsoluteError (bypassedRight, 0.5f, 0.01f, "still mono with the EQ off");
            expectLessThan (bypassedDifference, 1.0e-5f);
            juce::ignoreUnused (stereoDifference, bypassedLeft);
        }

        beginTest ("Auto gain cancels a boost");
        {
            CabinEqAudioProcessor processor;
            processor.getSelectedProfile().setBandsOn (true), processor.getSelectedProfile().setCurveOn (false);
            processor.getSelectedProfile().addBand (Band::withQ (0, 1000.0f, 6.0f, 0.3f, Band::Type::both));
            pumpMessages();
            expectLessThan (processor.getAutoGainDb(), -3.0f);
            expectGreaterThan (processor.getAutoGainDb(), -6.5f);
        }
    }
};

//==============================================================================
class PresetFileTests : public juce::UnitTest
{
public:
    PresetFileTests() : juce::UnitTest ("Equalizer APO / AutoEQ files", "CabinEQ") {}

    void runTest() override
    {
        beginTest ("Reads an AutoEQ ParametricEQ.txt");
        {
            const juce::String text = "Preamp: -6.2 dB\n"
                                      "Filter 1: ON LSC Fc 105 Hz Gain 5.8 dB Q 0.70\n"
                                      "Filter 2: ON PK Fc 2310 Hz Gain -2.3 dB Q 1.93\n"
                                      "Filter 3: OFF PK Fc 4000 Hz Gain 3 dB Q 2\n"
                                      "Filter 4: ON HSC Fc 10000 Hz Gain -4.1 dB Q 0.70\n"
                                      "Filter 5: ON HP Fc 20 Hz\n"
                                      "Filter 6: ON PK Fc 300 Hz Gain 1 dB BW Oct 1\n";
            auto result = EqPresetFile::parse (text);
            expect (result.has_value());
            if (! result.has_value())
                return;

            const auto& bands = result->getBands();
            expectEquals ((int) bands.size(), 6);
            expectWithinAbsoluteError (result->getVolume(), -6.2f, 0.001f);
            expectEquals ((int) bands[0].shape, (int) Band::Shape::lowShelf);
            expectWithinAbsoluteError (bands[1].freq, 2310.0f, 0.01f);
            expectWithinAbsoluteError (bands[1].ampl, -2.3f, 0.001f);
            expectWithinAbsoluteError (bands[1].qFactor, 1.93f, 0.001f);
            expect (! bands[2].enabled);
            expectEquals ((int) bands[4].shape, (int) Band::Shape::lowCut);
            expectWithinAbsoluteError (bands[5].bandwidth, 1.0f, 0.001f);
        }

        beginTest ("Writes what it reads");
        {
            BandProfile original ({ Band::withQ (0, 105.0f, 5.8f, 0.7f, Band::Type::both, Band::Shape::lowShelf),
                                    Band::withQ (1, 2310.0f, -2.3f, 1.93f, Band::Type::both),
                                    Band::withQ (2, 9000.0f, 0.0f, 0.71f, Band::Type::both, Band::Shape::highCut) },
                                  -6.2f);
            auto parsed = EqPresetFile::parse (EqPresetFile::write (original));
            expect (parsed.has_value());
            if (parsed.has_value())
            {
                expectEquals ((int) parsed->getBands().size(), 3);
                expectWithinAbsoluteError (parsed->getBands()[1].qFactor, 1.93f, 0.01f);
                expectEquals ((int) parsed->getBands()[2].shape, (int) Band::Shape::highCut);
            }
        }

        beginTest ("Rejects text with no filters");
        expect (! EqPresetFile::parse ("hello world").has_value());
    }
};

//==============================================================================
class GraphInteractionTests : public juce::UnitTest
{
public:
    GraphInteractionTests() : juce::UnitTest ("Graph interaction", "CabinEQ") {}

    void runTest() override
    {
        CabinEqAudioProcessor processor;
        CabinPeqGraph graph (processor);
        graph.setBounds (0, 0, 1000, 500);
        auto& profile = processor.getProfiles();
        profile.getSelectedProfile().setBandsOn (true), profile.getSelectedProfile().setCurveOn (false); // a new profile starts as a curve
        graph.refresh();

        beginTest ("Clicking the line adds a band, and dragging shapes it");
        {
            // With no bands the line is at 0 dB, halfway down the plot
            const juce::Point<float> onLine { 500.0f, (500.0f - 22.0f) * 0.5f };
            press (graph, onLine);
            drag (graph, onLine, onLine.translated (0.0f, -60.0f));
            release (graph, onLine.translated (0.0f, -60.0f));

            auto bands = profile.getSelectedProfile().getBandProfile().getBands();
            expectEquals ((int) bands.size(), 1);
            if (! bands.empty())
            {
                expectGreaterThan (bands[0].ampl, 2.0f);
                expectWithinAbsoluteError (bands[0].freq, 632.0f, 40.0f); // the middle of 20 Hz to 20 kHz
            }
            expectEquals (graph.getFocusedBandId(), bands.empty() ? -2 : bands[0].id);

            processor.undo();
            expectEquals (profile.getSelectedProfile().getNumBands(), 0, "adding and dragging undo as one step");
            processor.redo();
            graph.refresh();
        }

        beginTest ("Both, L and R pick which ear new bands are for, and lock the other ear's");
        {
            profile.getSelectedProfile().setBands ({ Band::withQ (0, 3000.0f, 0.0f, 1.0f, Band::Type::right) });
            graph.refresh();
            graph.keyPressed (juce::KeyPress ('l'));
            const auto onLine = juce::Point<float> (300.0f, (500.0f - 22.0f) * 0.5f);
            press (graph, onLine);
            release (graph, onLine);
            auto bands = profile.getSelectedProfile().getBandProfile().getBands();
            expectEquals ((int) bands.size(), 2);
            if (bands.size() == 2)
            {
                expect (bands[1].type == Band::Type::left, "added for the left ear");
                expect (graph.isBandLocked (bands[0]), "the right ear's band is locked");
                expect (! graph.isBandLocked (bands[1]));
            }
            graph.keyPressed (juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0));
            expectEquals (graph.getNumSelected(), 1, "select all leaves the locked one out");
            graph.keyPressed (juce::KeyPress ('b'));
            expect (! graph.isBandLocked (bands[0]), "with Both, nothing's locked");
            press (graph, onLine.translated (200.0f, 0.0f));
            release (graph, onLine.translated (200.0f, 0.0f));
            expect (profile.getSelectedProfile().getBandProfile().getBands().back().type == Band::Type::both);
            profile.getSelectedProfile().setBands ({});
            graph.refresh();
        }

        beginTest ("Double-clicking the line adds one band, and leaves it on");
        {
            profile.getSelectedProfile().setBands ({});
            graph.refresh();
            const juce::Point<float> onLine { 300.0f, (500.0f - 22.0f) * 0.5f };
            press (graph, onLine);
            release (graph, onLine);
            graph.mouseDown (event (graph, onLine, onLine, juce::ModifierKeys::leftButtonModifier, 2));
            graph.mouseUp (event (graph, onLine, onLine, {}, 2));
            graph.mouseDoubleClick (event (graph, onLine, onLine, {}, 2));

            auto bands = profile.getSelectedProfile().getBandProfile().getBands();
            expectEquals ((int) bands.size(), 1);
            expect (! bands.empty() && bands[0].enabled, "the band is on");
            profile.getSelectedProfile().setBands ({});
            graph.refresh();
        }

        beginTest ("Shift-drag up widens a band, Shift-click selects, right-click deletes");
        {
            profile.getSelectedProfile().setBands ({ Band::withQ (0, 1000.0f, 6.0f, 2.0f, Band::Type::both) });
            graph.refresh();
            const auto bandId = profile.getSelectedProfile().getBandProfile().getBands()[0].id;

            // Where the handle is: 1 kHz across 20 Hz to 20 kHz, +6 dB in a +/-30 dB plot inset by 14 px
            const float xFor1k = std::log (1000.0f / 20.0f) / std::log (1000.0f) * 1000.0f;
            const float yFor6dB = 14.0f + (30.0f - 6.0f) / 60.0f * (478.0f - 28.0f);
            const juce::Point<float> handle { xFor1k, yFor6dB };

            const auto shift = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
            graph.mouseDown (event (graph, handle, handle, shift));
            for (int step = 1; step <= 10; ++step)
                graph.mouseDrag (event (graph, handle.translated (0.0f, -6.0f * (float) step), handle, shift));
            graph.mouseUp (event (graph, handle.translated (0.0f, -60.0f), handle, {}));

            auto widened = profile.getSelectedProfile().getBand (bandId);
            expect (widened.has_value() && widened->qFactor < 1.4f && widened->qFactor > 1.0f, "dragging up 60 px lowered the Q from 2 to about 1.2 (wider)");
            expectWithinAbsoluteError (widened.has_value() ? widened->ampl : 0.0f, 6.0f, 0.01f, "the gain didn't move");

            graph.refresh();
            graph.mouseDown (event (graph, handle, handle, shift));
            graph.mouseUp (event (graph, handle, handle, {}));
            expectEquals (graph.getNumSelected(), 1, "shift-click without dragging selects");

            // Drag to move it, then hold Shift partway: it stops moving and gets wider instead
            const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            const auto before = *profile.getSelectedProfile().getBand (bandId);
            graph.mouseDown (event (graph, handle, handle, left));
            graph.mouseDrag (event (graph, handle.translated (0.0f, -20.0f), handle, left));
            const auto moved = *profile.getSelectedProfile().getBand (bandId);
            for (int step = 1; step <= 5; ++step)
                graph.mouseDrag (event (graph, handle.translated (0.0f, -20.0f - 10.0f * (float) step), handle, shift));
            graph.mouseUp (event (graph, handle.translated (0.0f, -70.0f), handle, {}));
            const auto after = *profile.getSelectedProfile().getBand (bandId);
            expectGreaterThan (moved.ampl, before.ampl, "the plain drag moved it up");
            expectWithinAbsoluteError (after.ampl, moved.ampl, 0.01f, "holding Shift stopped it moving");
            expectLessThan (after.qFactor, moved.qFactor, "and made it wider");

            graph.refresh();
            graph.mouseDown (event (graph, handle, handle, shift));
            graph.mouseUp (event (graph, handle, handle, {}));

            // The band moved up 20 px in that drag, so find it again
            const auto now = *profile.getSelectedProfile().getBand (bandId);
            const juce::Point<float> movedHandle { handle.x, 14.0f + (30.0f - now.ampl) / 60.0f * (478.0f - 28.0f) };
            graph.mouseDown (event (graph, movedHandle, movedHandle, juce::ModifierKeys::rightButtonModifier));
            expectEquals (profile.getSelectedProfile().getNumBands(), 0, "right-click deletes");
            processor.undo();
            expectEquals (profile.getSelectedProfile().getNumBands(), 1, "and undo brings it back");
            profile.getSelectedProfile().setBands ({});
            graph.refresh();
        }

        beginTest ("The view's dB range zooms from the -/+ and the axis, without limiting bands");
        {
            auto range = [&processor] { return (float) processor.parameters.state.getProperty ("graphRange", 30.0f); };
            processor.parameters.state.setProperty ("graphRange", 30.0f, nullptr);

            // The control sits in the top right: - on its left, + on its right
            const juce::Point<float> minus { 1000.0f - 8.0f - 120.0f + 13.0f, 17.0f }, plus { 1000.0f - 8.0f - 13.0f, 17.0f };
            press (graph, minus);
            release (graph, minus);
            expectEquals (range(), 24.0f, "- zooms in a step");
            press (graph, plus);
            release (graph, plus);
            press (graph, plus);
            release (graph, plus);
            expectEquals (range(), 36.0f, "+ zooms out, past the old +/-30 dB");

            // Drag up on the axis to zoom in
            const juce::Point<float> onAxis { 20.0f, 240.0f };
            press (graph, onAxis);
            drag (graph, onAxis, onAxis.translated (0.0f, -150.0f));
            release (graph, onAxis.translated (0.0f, -150.0f));
            expectWithinAbsoluteError (range(), 36.0f / std::exp (1.0f), 0.5f);

            // A band can still be bigger than what's shown
            processor.parameters.state.setProperty ("graphRange", 6.0f, nullptr);
            profile.getSelectedProfile().setBands ({ Band::withQ (0, 1000.0f, 20.0f, 1.0f, Band::Type::both) });
            graph.refresh();
            expectWithinAbsoluteError (profile.getSelectedProfile().getBandProfile().getBands()[0].ampl, 20.0f, 0.01f);
            profile.getSelectedProfile().setBands ({});
            processor.parameters.state.setProperty ("graphRange", 30.0f, nullptr);
            graph.refresh();
        }

        beginTest ("Scrolling over a band zooms, and leaves its width alone");
        {
            profile.getSelectedProfile().setBands ({ Band::withQ (0, 632.0f, 0.0f, 2.0f, Band::Type::both) });
            graph.refresh();
            const juce::Point<float> onBand { 500.0f, (500.0f - 22.0f) * 0.5f };
            juce::MouseWheelDetails wheel {};
            wheel.deltaY = 0.5f;
            wheel.deltaX = 0.05f; // a little sideways, as trackpads do
            graph.mouseWheelMove (event (graph, onBand, onBand, {}), wheel);
            expectWithinAbsoluteError (profile.getSelectedProfile().getBandProfile().getBands()[0].qFactor, 2.0f, 0.001f);

            auto& state = processor.parameters.state;
            const float low = state.getProperty ("graphLowFrequency"), high = state.getProperty ("graphHighFrequency");
            expectWithinAbsoluteError (low * std::pow (high / low, 0.5f), 632.5f, 3.0f, "zoomed in on the frequency under the mouse");
            profile.getSelectedProfile().setBands ({});
            graph.mouseDoubleClick (event (graph, { 500.0f, 490.0f }, { 500.0f, 490.0f }, {}, 2));
        }

        beginTest ("Scrolling zooms in on frequencies around the mouse, and double-clicking the axis resets");
        {
            auto& state = processor.parameters.state;
            auto frequencyAt = [] (float x, float low, float high) { return low * std::pow (high / low, x / 1000.0f); };

            const juce::Point<float> mouse { 700.0f, 300.0f };
            const float before = frequencyAt (mouse.x, 20.0f, 20000.0f);
            juce::MouseWheelDetails wheel {};
            wheel.deltaY = 0.5f;
            graph.mouseWheelMove (event (graph, mouse, mouse, {}), wheel);

            const float low = state.getProperty ("graphLowFrequency"), high = state.getProperty ("graphHighFrequency");
            expectLessThan (high / low, 1000.0f * 0.75f, "the view got narrower");
            expectWithinAbsoluteError (frequencyAt (mouse.x, low, high) / before, 1.0f, 0.01f, "the frequency under the mouse stayed put");

            // Double-click the frequency axis along the bottom
            const juce::Point<float> axis { 500.0f, 490.0f };
            graph.mouseDown (event (graph, axis, axis, juce::ModifierKeys::leftButtonModifier));
            graph.mouseUp (event (graph, axis, axis, {}));
            graph.mouseDoubleClick (event (graph, axis, axis, {}, 2));
            expectWithinAbsoluteError ((float) state.getProperty ("graphLowFrequency"), 20.0f, 0.01f);
            expectWithinAbsoluteError ((float) state.getProperty ("graphHighFrequency"), 20000.0f, 0.1f);
        }

        beginTest ("The end spots resize the group around its middle, the middle one moves it, and two spots have a grip");
        {
            auto& state = processor.parameters.state;
            auto& player = processor.getCalibration();
            auto xFor = [] (float hz) { return std::log (hz / 20.0f) / std::log (1000.0f) * 1000.0f; };
            const float chipY = 478.0f - 16.0f, lineY = 100.0f;
            auto dragFromTo = [&] (juce::Point<float> from, juce::Point<float> to)
            {
                graph.mouseMove (event (graph, from, from, {}));
                graph.mouseDown (event (graph, from, from, juce::ModifierKeys::leftButtonModifier));
                graph.mouseDrag (event (graph, to, from, juce::ModifierKeys::leftButtonModifier));
                graph.mouseUp (event (graph, to, from, {}));
            };
            auto frequency = [&state] (int spot) { return CalibrationSettings::getSpotFrequency (state, spot); };
            auto place = [&] (std::vector<float> frequencies)
            {
                for (size_t i = 0; i < frequencies.size(); ++i)
                    CalibrationSettings::setSpotFrequency (state, player, (int) i, frequencies[i]);
            };

            expectEquals (CalibrationSettings::getSpotCount (state), 3, "three spots to start with");
            expect (CalibrationSettings::getMode (state) == CalibrationPlayer::Mode::grid, "the grid to start with");
            CalibrationSettings::setMode (state, player, CalibrationPlayer::Mode::spots);
            place ({ 200.0f, 1000.0f, 5000.0f });
            graph.setCalibrationSpotsVisible (true);

            // The top spot's chip, 5 kHz to 10 kHz: the middle spot stays, and the bottom spreads out to match
            dragFromTo ({ xFor (5000.0f), chipY }, { xFor (10000.0f), chipY });
            expectWithinAbsoluteError (frequency (2), 10000.0f, 150.0f);
            expectWithinAbsoluteError (frequency (1), 1000.0f, 0.5f, "the middle stayed put");
            expectWithinAbsoluteError (frequency (0), 100.0f, 2.0f, "the bottom went out as far (in octaves)");

            // The middle spot's line moves them all by the same ratio
            dragFromTo ({ xFor (1000.0f), lineY }, { xFor (1500.0f), lineY });
            expectWithinAbsoluteError (frequency (0), 150.0f, 3.0f);
            expectWithinAbsoluteError (frequency (2), 15000.0f, 300.0f);

            // The bottom spot's chip, dragged in: the top comes in to match, the middle stays
            dragFromTo ({ xFor (150.0f), chipY }, { xFor (300.0f), chipY });
            expectWithinAbsoluteError (frequency (0), 300.0f, 6.0f);
            expectWithinAbsoluteError (frequency (1), 1500.0f, 1.0f, "the middle stayed put");
            expectWithinAbsoluteError (frequency (2), 7500.0f, 150.0f);
            expectEquals (profile.getSelectedProfile().getNumBands(), 0, "and none of that added a band");

            // Four spots spread out between the ends; the inner ones move them
            CalibrationSettings::setSpotCount (state, player, 4);
            expectWithinAbsoluteError (frequency (0), 300.0f, 6.0f);
            expectWithinAbsoluteError (frequency (3), 7500.0f, 150.0f);
            const float inner = frequency (1);
            dragFromTo ({ xFor (inner), lineY }, { xFor (inner * 0.5f), lineY });
            expectWithinAbsoluteError (frequency (0), 150.0f, 4.0f, "an inner spot moved them all");

            // Two spots: the grip between them moves both
            CalibrationSettings::setSpotCount (state, player, 2);
            place ({ 200.0f, 800.0f });
            dragFromTo ({ xFor (400.0f), chipY }, { xFor (800.0f), chipY });
            expectWithinAbsoluteError (frequency (0), 400.0f, 8.0f);
            expectWithinAbsoluteError (frequency (1), 1600.0f, 32.0f, "both moved by the same ratio");

            CalibrationSettings::setSpotCount (state, player, 3);
            graph.setCalibrationSpotsVisible (false);
        }

        beginTest ("Dragging empty space selects, and Delete removes");
        {
            profile.getSelectedProfile().addBand (Band::withQ (0, 100.0f, 3.0f, 1.0f, Band::Type::both));
            profile.getSelectedProfile().addBand (Band::withQ (0, 3000.0f, -3.0f, 1.0f, Band::Type::both));
            graph.refresh();

            press (graph, { 50.0f, 40.0f }); // just right of the dB axis, which zooms
            drag (graph, { 50.0f, 40.0f }, { 995.0f, 470.0f });
            release (graph, { 995.0f, 470.0f });
            expectEquals (graph.getNumSelected(), 2);

            graph.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
            expectEquals (profile.getSelectedProfile().getNumBands(), 0);
        }

        beginTest ("In curve mode, points come out of the 0 dB line; elsewhere, dragging selects, and selected points drag together");
        {
            auto p = profile.getSelectedProfile();
            p.setBandsOn (false), p.setCurveOn (true);
            graph.refresh();

            // Where the plot puts things, as in the band tests
            auto xFor = [] (float hz) { return std::log (hz / 20.0f) / std::log (1000.0f) * 1000.0f; };
            auto yFor = [] (float db) { return 14.0f + (30.0f - db) / 60.0f * (478.0f - 28.0f); };
            const float xFor1k = xFor (1000.0f);
            const juce::Point<float> onLine { xFor1k, yFor (0.0f) + 3.0f }, at { xFor1k, yFor (6.0f) };

            // Pull one out of the line
            press (graph, onLine);
            drag (graph, onLine, at.translated (0.0f, 3.0f));
            release (graph, at);
            expectEquals (p.getNumPoints(), 1);
            expectEquals (p.getNumBands(), 0, "no band was added");
            auto points = p.getBandProfile().getPoints();
            if (! points.empty())
            {
                expectWithinAbsoluteError (points[0].freq, 1000.0f, 15.0f);
                expectWithinAbsoluteError (points[0].gain, 6.0f, 0.2f);
            }
            processor.undo();
            graph.refresh();
            expectEquals (p.getNumPoints(), 0, "adding and dragging undo as one step");
            processor.redo();
            graph.refresh();

            // Clicking away from the line doesn't add one; it clears the selection
            press (graph, { xFor (200.0f), yFor (15.0f) });
            release (graph, { xFor (200.0f), yFor (15.0f) });
            expectEquals (p.getNumPoints(), 1, "clicking empty space adds nothing");
            expectEquals (graph.getNumSelected(), 0);

            // Right-click deletes it
            graph.mouseMove (event (graph, at, at, {}));
            graph.mouseDown (event (graph, at, at, juce::ModifierKeys::rightButtonModifier));
            graph.mouseUp (event (graph, at, at, {}));
            expectEquals (p.getNumPoints(), 0);

            // Drag a box around two points, then drag one: both move
            p.setPoints ({ { 0, 300.0f, 6.0f }, { 1, 3000.0f, 9.0f }, { 2, 10000.0f, -3.0f } });
            graph.refresh();
            const juce::Point<float> boxFrom { xFor (200.0f), yFor (15.0f) }, boxTo { xFor (5000.0f), yFor (3.0f) };
            press (graph, boxFrom);
            drag (graph, boxFrom, boxTo);
            release (graph, boxTo);
            expectEquals (graph.getNumSelected(), 2, "the box selected the two inside it");

            const juce::Point<float> grab { xFor (300.0f), yFor (6.0f) }, dropAt { xFor (300.0f), yFor (0.0f) };
            press (graph, grab);
            drag (graph, grab, dropAt);
            release (graph, dropAt);
            points = p.getBandProfile().getPoints();
            expectEquals ((int) points.size(), 3, "dragging points doesn't add any");
            expectWithinAbsoluteError (points[0].gain, 0.0f, 0.3f, "the one dragged moved down 6 dB");
            expectWithinAbsoluteError (points[1].gain, 3.0f, 0.3f, "and so did the other selected one");
            expectWithinAbsoluteError (points[2].gain, -3.0f, 0.01f, "the unselected one stayed");

            // Experimental: Shift-drag a point to swing the points on its side about it
            p.setPoints ({ { 0, 50.0f, 0.0f }, { 1, 100.0f, 0.0f }, { 2, 200.0f, 2.0f }, { 3, 2000.0f, 1.0f }, { 4, 8000.0f, 1.0f } });
            graph.refresh();
            const auto shift = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
            auto shiftDrag = [&] (juce::Point<float> from, float pixelsUp)
            {
                graph.mouseMove (event (graph, from, from, {}));
                graph.mouseDown (event (graph, from, from, shift));
                for (int step = 1; step <= 10; ++step)
                    graph.mouseDrag (event (graph, from.translated (0.0f, -pixelsUp * (float) step / 10.0f), from, shift));
                graph.mouseUp (event (graph, from.translated (0.0f, -pixelsUp), from, {}));
            };

            // 200 Hz is left of the middle of the graph, so its left side swings: 75 px up is 10 dB at the edge
            shiftDrag ({ xFor (200.0f), yFor (2.0f) }, 75.0f);
            points = p.getBandProfile().getPoints();
            const float arm = std::log2 (200.0f / 20.0f);
            expectWithinAbsoluteError (points[0].gain, 10.0f * 2.0f / arm, 0.25f, "two octaves away: most of the way");
            expectWithinAbsoluteError (points[1].gain, 10.0f * 1.0f / arm, 0.25f, "one octave away: half as far");
            expectWithinAbsoluteError (points[2].gain, 2.0f, 0.001f, "the point itself stays where it is");
            expectWithinAbsoluteError (points[3].gain, 1.0f, 0.001f, "and so does the other side");
            processor.undo();
            graph.refresh();
            expectWithinAbsoluteError (p.getBandProfile().getPoints()[0].gain, 0.0f, 0.001f, "one undo puts it all back");

            // 2 kHz is right of the middle, so its right side swings (down, here)
            shiftDrag ({ xFor (2000.0f), yFor (1.0f) }, -75.0f);
            points = p.getBandProfile().getPoints();
            expectWithinAbsoluteError (points[4].gain, 1.0f - 10.0f * 2.0f / std::log2 (20000.0f / 2000.0f), 0.25f);
            expectWithinAbsoluteError (points[1].gain, 0.0f, 0.001f, "the left side stays");

            // A Shift-click without a drag still just selects
            graph.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            const int before = graph.getNumSelected();
            shiftDrag ({ xFor (200.0f), yFor (2.0f) }, 0.0f);
            expectEquals (graph.getNumSelected(), before + 1, "Shift-click adds it to the selection");
            expectWithinAbsoluteError (p.getBandProfile().getPoints()[2].gain, 2.0f, 0.001f);

            // Split: R picks the right ear's tweak, whose centre line is the shared curve
            p.setPoints ({ { 0, 1000.0f, 2.0f } }); // both ears: +2 dB
            p.setCurveSplit (true);
            graph.refresh();
            graph.keyPressed (juce::KeyPress ('r'));
            const juce::Point<float> onShared { xFor1k, yFor (2.0f) + 3.0f };
            press (graph, onShared);
            drag (graph, onShared, at.translated (0.0f, 3.0f));
            release (graph, at);
            expectEquals (p.getNumPoints (BandProfile::rightTweak), 1, "the right ear got the point");
            expectEquals (p.getNumPoints (BandProfile::leftTweak), 0, "the left didn't");
            expectEquals (p.getNumPoints(), 1, "nor did both");
            auto tweak = p.getBandProfile().getPoints (BandProfile::rightTweak);
            expect (! tweak.empty() && std::abs (tweak[0].gain - 4.0f) < 0.2f, "pulled up to +6 dB over a +2 dB curve: a +4 dB tweak");
            expectWithinAbsoluteError (p.getBandProfile().curveDbAt (1000.0f, 1), 6.0f, 0.2f);
            expectWithinAbsoluteError (p.getBandProfile().curveDbAt (1000.0f, 0), 2.0f, 0.01f);

            graph.keyPressed (juce::KeyPress ('b'));
            expectEquals (graph.getNumSelected(), 0, "switching layers starts with nothing selected");
            p.setCurveSplit (false);

            // Bands underneath: the curve sits on them, so you drag what you hear
            p.setPoints ({});
            p.setBands ({ Band::withQ (0, 1000.0f, 6.0f, 0.3f, Band::Type::both) }); // about +6 dB around 1 kHz
            p.setBandsOn (true);
            processor.setEditingCurve (true);
            graph.refresh();
            const float bandsAt1k = graph.layerBaseDb (1000.0f);
            expectWithinAbsoluteError (bandsAt1k, 6.0f, 0.2f, "the curve's centre line is the bands");

            press (graph, { xFor1k, yFor (0.0f) });
            release (graph, { xFor1k, yFor (0.0f) });
            expectEquals (p.getNumPoints(), 0, "the 0 dB line isn't where points come from any more");

            const juce::Point<float> onBands { xFor1k, yFor (bandsAt1k) + 2.0f }, upTo { xFor1k, yFor (9.0f) };
            press (graph, onBands);
            drag (graph, onBands, upTo.translated (0.0f, 2.0f));
            release (graph, upTo);
            auto onTop = p.getBandProfile().getPoints();
            expectEquals ((int) onTop.size(), 1);
            expect (! onTop.empty() && std::abs (onTop[0].gain - 3.0f) < 0.3f, "dragged to +9 dB on +6 dB of bands: the curve adds +3");

            // Tab swaps to the bands, whose handles are then the ones you can grab
            graph.keyPressed (juce::KeyPress (juce::KeyPress::tabKey));
            expect (! processor.isEditingCurve(), "Tab swaps to the bands");
            graph.keyPressed (juce::KeyPress (juce::KeyPress::tabKey));
            expect (processor.isEditingCurve(), "and back");
            p.setPoints ({});
            p.setBandsOn (false);
            p.setBands ({});

            p.setBandsOn (true), p.setCurveOn (false);
            graph.refresh();
        }

        beginTest ("With three points selected, two pads shape the middle one, and how it differs between the ears");
        {
            auto p = profile.getSelectedProfile();
            p.setBands ({});
            p.setBandsOn (false), p.setCurveOn (true);
            p.setPoints ({ { 0, 500.0f, 0.0f }, { 1, 1000.0f, 3.0f }, { 2, 4000.0f, 0.0f }, { 3, 12000.0f, -2.0f } });
            graph.refresh();

            CurveShapePanel* pads = nullptr;
            for (auto* child : graph.getChildren())
                if (auto* found = dynamic_cast<CurveShapePanel*> (child))
                    pads = found;
            expect (pads != nullptr);
            if (pads == nullptr)
                return;

            // Select the first three by dragging a box round them
            auto xFor = [] (float hz) { return std::log (hz / 20.0f) / std::log (1000.0f) * 1000.0f; };
            auto yFor = [] (float db) { return 14.0f + (30.0f - db) / 60.0f * (478.0f - 28.0f); };
            expect (! pads->isVisible(), "no pads with nothing selected");
            press (graph, { xFor (400.0f), yFor (12.0f) });
            drag (graph, { xFor (400.0f), yFor (12.0f) }, { xFor (5000.0f), yFor (-12.0f) });
            release (graph, { xFor (5000.0f), yFor (-12.0f) });
            expectEquals (graph.getNumSelected(), 3);
            expect (pads->isVisible(), "three selected: the pads are there");

            auto middle = [&p] { return *p.getPoint (1); };

            // Frequency pad: across is where it is between the outer two (in octaves); up makes it higher in the left ear
            pads->frequencyPad.onGestureStart();
            pads->frequencyPad.onChange ({ 0.5f, 0.5f });
            expectWithinAbsoluteError (middle().freq, std::sqrt (500.0f * 4000.0f), 5.0f, "halfway across is halfway between them, in octaves");
            expectWithinAbsoluteError (middle().freqSplit, 0.0f, 0.001f, "and the middle of the pad is the same in both ears");
            pads->frequencyPad.onChange ({ 0.5f, 0.75f });
            expectWithinAbsoluteError (middle().freqSplit, 0.5f, 0.01f, "three quarters up: half an octave higher in the left ear");
            pads->frequencyPad.onChange ({ 0.0f, 1.0f });
            expectLessThan (middle().freq, 540.0f, "all the way left is just above the lower point");
            expectGreaterThan (middle().forEar (1).freq, 500.0f, "and neither ear's version goes past it");
            expectLessThan (middle().forEar (0).freq, 4000.0f);
            expectWithinAbsoluteError (p.getPoint (0)->freq, 500.0f, 0.001f, "the outer two don't move");
            expectWithinAbsoluteError (p.getPoint (2)->freq, 4000.0f, 0.001f);

            // Gain pad: up is its gain; left makes it louder in the left ear
            pads->gainPad.onGestureStart();
            pads->gainPad.onChange ({ 0.5f, 0.75f });
            expectWithinAbsoluteError (middle().gain, 12.0f, 0.05f, "three quarters up is +12 dB");
            expectWithinAbsoluteError (middle().gainSplit, 0.0f, 0.001f);
            pads->gainPad.onChange ({ 0.25f, 0.5f });
            expectWithinAbsoluteError (middle().gain, 0.0f, 0.05f, "the middle is 0 dB");
            expectWithinAbsoluteError (middle().gainSplit, 6.0f, 0.05f, "a quarter across: 6 dB louder in the left ear");
            expectWithinAbsoluteError (middle().forEar (0).gain, 3.0f, 0.05f, "half of it each way");
            expectWithinAbsoluteError (middle().forEar (1).gain, -3.0f, 0.05f);

            // Double-click makes the ears the same again; undo brings the difference back
            pads->gainPad.onReset();
            expectWithinAbsoluteError (middle().gainSplit, 0.0f, 0.001f);
            processor.undo();
            graph.refresh();
            expectWithinAbsoluteError (middle().gainSplit, 6.0f, 0.05f);

            // Dragging the point on the graph keeps its difference
            graph.keyPressed (juce::KeyPress (juce::KeyPress::upKey));
            expectWithinAbsoluteError (middle().gainSplit, 6.0f, 0.05f, "nudging it keeps how the ears differ");

            // A fourth point selected, or one fewer: no pads
            graph.keyPressed (juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0));
            expect (! pads->isVisible(), "four selected: no pads");

            p.setPoints ({});
            graph.refresh();
        }
    }

private:
    static juce::MouseEvent event (juce::Component& c, juce::Point<float> position, juce::Point<float> downPosition, juce::ModifierKeys mods, int clicks = 1)
    {
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), position, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                 &c, &c, juce::Time::getCurrentTime(), downPosition, juce::Time::getCurrentTime(), clicks, false);
    }

    static void press (CabinPeqGraph& graph, juce::Point<float> at)
    {
        graph.mouseMove (event (graph, at, at, {}));
        graph.mouseDown (event (graph, at, at, juce::ModifierKeys::leftButtonModifier));
    }

    static void drag (CabinPeqGraph& graph, juce::Point<float> from, juce::Point<float> to)
    {
        for (int step = 1; step <= 10; ++step)
            graph.mouseDrag (event (graph, from + (to - from) * (float) step / 10.0f, from, juce::ModifierKeys::leftButtonModifier));
    }

    static void release (CabinPeqGraph& graph, juce::Point<float> at)
    {
        graph.mouseUp (event (graph, at, at, {}));
    }
};

//==============================================================================
class CalibrationTests : public juce::UnitTest
{
public:
    CalibrationTests() : juce::UnitTest ("Calibration sounds", "CabinEQ") {}

    void runTest() override
    {
        beginTest ("Plays each position in reading order, left to right");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (3, 5);
            player.setLevelDb (-20.0f);
            player.setRate (1.0f / 0.3f);
            player.setPlaying (true);

            // The first burst is the top-left position: all in the left ear
            juce::AudioBuffer<float> buffer (2, (int) (0.25 * sampleRate));
            buffer.clear();
            player.process (buffer);
            expectEquals (player.getCurrentPosition(), 0);
            expectGreaterThan (buffer.getRMSLevel (0, 0, buffer.getNumSamples()), 0.01f);
            expectLessThan (buffer.getRMSLevel (1, 0, buffer.getNumSamples()), 1.0e-4f);

            // A burst every 0.3 s, at that rate
            juce::AudioBuffer<float> more (2, (int) (0.3 * sampleRate));
            more.clear();
            player.process (more);
            expectEquals (player.getCurrentPosition(), 1);

            // Stopping lets the tails die away, then it's silent
            player.setPlaying (false);
            juce::AudioBuffer<float> tail (2, (int) (2.0 * sampleRate));
            tail.clear();
            player.process (tail);
            expectLessThan (tail.getMagnitude (tail.getNumSamples() - 4800, 4800), 1.0e-4f);
        }

        beginTest ("Only selected positions play, in reading order");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (3, 5);
            player.setSelection ({ 2, 7, 12 });
            player.setRate (1.0f / 0.3f);
            player.setPlaying (true);

            std::vector<int> heard;
            juce::AudioBuffer<float> buffer (2, (int) (0.3 * sampleRate));
            for (int burst = 0; burst < 6; ++burst)
            {
                buffer.clear();
                player.process (buffer);
                heard.push_back (player.getCurrentPosition());
            }
            expect (heard == std::vector<int> { 2, 7, 12, 2, 7, 12 });
        }

        beginTest ("Three rows cut 20 Hz to 20 kHz into four sections, one low cut per row");
        {
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (2, 3), 20.0 * std::pow (1000.0, 0.25), 0.01); // ~112 Hz
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (1, 3), 20.0 * std::pow (1000.0, 0.5), 0.01);  // ~632 Hz
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (0, 3), 20.0 * std::pow (1000.0, 0.75), 0.01); // ~3.6 kHz
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (0, 1), 20.0 * std::pow (1000.0, 0.5), 0.01, "one row cuts in the middle");

            // The top row of three has almost nothing below its 3.6 kHz cut
            auto lowEnergyOfRow = [] (int row)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (3, 1);
                player.setSelection ({ row });
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) sampleRate);
                buffer.clear();
                player.process (buffer);

                // Steeply low-pass what came out at 200 Hz (48 dB/octave) and see how much is left
                FilterChain lowPass;
                lowPass.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, 200.0f, 0.0f, 0.7071f, Band::Type::both, Band::Shape::highCut));
                lowPass.setBands (cuts);
                lowPass.reset();
                juce::dsp::AudioBlock<float> block (buffer);
                lowPass.process (block);
                return buffer.getRMSLevel (0, 0, buffer.getNumSamples());
            };
            expectLessThan (lowEnergyOfRow (0) * 50.0f, lowEnergyOfRow (2), "the top row has far less bass than the bottom one");
        }

        beginTest ("The heights can be spaced in octaves, mels or Hz, between the same 20 Hz and 20 kHz");
        {
            using Spacing = CalibrationPlayer::HeightSpacing;
            for (auto spacing : { Spacing::octaves, Spacing::mels, Spacing::hertz })
            {
                expectWithinAbsoluteError (CalibrationPlayer::frequencyAtHeight (0.0, spacing), 20.0, 0.01, "the bottom's 20 Hz whichever it is");
                expectWithinAbsoluteError (CalibrationPlayer::frequencyAtHeight (1.0, spacing), 20000.0, 0.5, "and the top's 20 kHz");
                for (double fraction : { 0.1, 0.25, 0.5, 0.8 })
                    expectWithinAbsoluteError (CalibrationPlayer::heightOfFrequency (CalibrationPlayer::frequencyAtHeight (fraction, spacing), spacing), fraction, 1.0e-6,
                                               "and back again");
            }
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (1, 3), 632.46, 0.01, "octaves unless you say otherwise");

            // In Hz, three rows are each the same number of Hz from the next
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (2, 3, Spacing::hertz), 5015.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (1, 3, Spacing::hertz), 10010.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (0, 3, Spacing::hertz), 15005.0, 0.01);

            // In mels they're between: each the same number of mels from the next
            const double low = CalibrationPlayer::cutoffForRow (2, 3, Spacing::mels), middle = CalibrationPlayer::cutoffForRow (1, 3, Spacing::mels),
                         high = CalibrationPlayer::cutoffForRow (0, 3, Spacing::mels);
            expectWithinAbsoluteError (CalibrationPlayer::toMels (middle) - CalibrationPlayer::toMels (low),
                                       CalibrationPlayer::toMels (high) - CalibrationPlayer::toMels (middle), 0.001);
            expectWithinAbsoluteError (CalibrationPlayer::toMels (1000.0), 1000.0, 0.1, "1 kHz is 1000 mels");
            expect (low > CalibrationPlayer::cutoffForRow (2, 3) && low < CalibrationPlayer::cutoffForRow (2, 3, Spacing::hertz));
            expect (middle > 632.46 && middle < 10010.0);

            // Drag mode's field and the guided heights go by it too
            expectWithinAbsoluteError (CalibrationPlayer::Square::cutoffAt (0.5f, Spacing::hertz), 10010.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForHeight (-1.0f, Spacing::hertz), 5015.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForHeight (1.0f), CalibrationPlayer::cutoffForRow (0, 3), 0.01);

            // What plays: the bottom row of three, in Hz, has lost its bass (it's cut at 5 kHz, not 112 Hz)
            auto lowEnergyOfBottomRow = [] (Spacing spacing)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setTopEdge (CalibrationPlayer::TopEdge::fixed); // its height as a low cut, up to the top
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setHeightSpacing (spacing);
                player.setGrid (3, 1);
                player.setSelection ({ 2 });
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) sampleRate);
                buffer.clear();
                player.process (buffer);

                FilterChain lowPass;
                lowPass.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, 1000.0f, 0.0f, 0.7071f, Band::Type::both, Band::Shape::highCut));
                lowPass.setBands (cuts);
                lowPass.reset();
                juce::dsp::AudioBlock<float> block (buffer);
                lowPass.process (block);
                return buffer.getRMSLevel (0, 0, buffer.getNumSamples());
            };
            expectLessThan (lowEnergyOfBottomRow (Spacing::hertz) * 50.0f, lowEnergyOfBottomRow (Spacing::octaves));
            expectLessThan (lowEnergyOfBottomRow (Spacing::hertz), lowEnergyOfBottomRow (Spacing::mels), "mels are between");

            // Pinned, the bottom row is exactly the bottom frequency and the top row exactly the top one
            using Heights = CalibrationPlayer::Heights;
            const Heights pinned (Spacing::octaves, 200.0f, 3200.0f);
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (2, 3, pinned), 200.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (1, 3, pinned), 800.0, 0.01, "halfway in octaves");
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (0, 3, pinned), 3200.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (0, 1, pinned), 800.0, 0.01, "one row is halfway");
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForRow (1, 3, Heights (Spacing::hertz, 200.0f, 3200.0f)), 1700.0, 0.01, "or halfway in Hz");
            expectWithinAbsoluteError (CalibrationPlayer::Square::cutoffAt (0.0f, pinned), 200.0, 0.01, "Drag mode's field is between them");
            expectWithinAbsoluteError (CalibrationPlayer::Square::cutoffAt (1.0f, pinned), 3200.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForHeight (-1.0f, pinned), 200.0, 0.01, "and so are the guided heights");
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForHeight (0.0f, pinned), 800.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::cutoffForHeight (1.0f, pinned), 3200.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::heightOfFrequency (800.0, pinned), 0.5, 1.0e-6);
            {
                CalibrationPlayer player;
                expect (! player.getHeights().pinned, "not unless you ask");
                player.setHeightPins (true, 5000.0f, 50.0f);
                expect (player.getHeights().pinned && player.getHeights().low == 50.0f && player.getHeights().high == 5000.0f, "the lower one's the bottom");
                player.setHeightPins (true, 1.0f, 90000.0f);
                expect (player.getHeights().low == 20.0f && player.getHeights().high == 20000.0f);
            }

            // It's kept with the other calibration settings, and handed to the player with them
            CabinEqAudioProcessor processor;
            auto& state = processor.parameters.state;
            expect (CalibrationSettings::getHeightSpacing (state) == Spacing::octaves);
            CalibrationSettings::setHeightSpacing (state, processor.getCalibration(), Spacing::mels);
            expect (processor.getCalibration().getHeightSpacing() == Spacing::mels);
            processor.getCalibration().setHeightSpacing (Spacing::octaves);
            CalibrationSettings::apply (state, processor.getCalibration());
            expect (processor.getCalibration().getHeightSpacing() == Spacing::mels);
            CalibrationSettings::setHeightPins (state, processor.getCalibration(), true, 150.0f, 6000.0f);
            processor.getCalibration().setHeightPins (false, 20.0f, 20000.0f);
            CalibrationSettings::apply (state, processor.getCalibration());
            expect (processor.getCalibration().getHeights() == Heights (Spacing::mels, 150.0f, 6000.0f), "the pins too");
        }

        beginTest ("The panel: Slide, with its width under it and nothing else to choose");
        {
            CabinEqAudioProcessor processor;
            CalibrationPanel panel (processor);
            panel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
            expect (processor.getCalibration().getTopEdge() == CalibrationPlayer::TopEdge::window);
            juce::Slider* width = nullptr;
            for (auto* child : panel.getChildren())
            {
                if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && (button->getButtonText() == "Cut" || button->getButtonText() == "Tilt"))
                    expect (! button->isVisible(), "the other tops are hidden");
                if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getTextFromValue (100.0).contains ("oct"))
                    width = slider;
            }
            expect (width != nullptr && width->isEnabled() && width->isVisible(), "the width's there to set");
            if (width != nullptr)
            {
                width->setValue (40.0, juce::sendNotificationSync);
                expectWithinAbsoluteError (processor.getCalibration().getWindowWidth(), 0.4f, 0.001f);
            }
        }

        beginTest ("The noise's slope and top line are sliders again, both -4.5 dB an octave to start, and kept");
        {
            CabinEqAudioProcessor processor;
            {
                CalibrationPanel panel (processor);
                panel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
                expectWithinAbsoluteError (processor.getCalibration().getSlope(), 4.5f, 0.001f);
                expectWithinAbsoluteError (processor.getCalibration().getTopLine(), 4.5f, 0.001f);
                std::vector<juce::Slider*> found;
                for (auto* child : panel.getChildren())
                    if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getTextFromValue (4.5) == "-4.5 dB/oct")
                        found.push_back (slider);
                expectEquals ((int) found.size(), 2, "a slope and a top line");
                if (found.size() == 2)
                {
                    expect (found[0]->isVisible() && found[1]->isVisible() && found[1]->getBottom() <= CalibrationPanel::preferredHeight, "both on the panel");
                    found[0]->setValue (6.0, juce::sendNotificationSync);
                    found[1]->setValue (3.0, juce::sendNotificationSync);
                    expectWithinAbsoluteError (processor.getCalibration().getSlope(), 6.0f, 0.001f);
                    expectWithinAbsoluteError (processor.getCalibration().getTopLine(), 3.0f, 0.001f);
                }
            }
            processor.getCalibration().setSlope (4.5f);
            CalibrationPanel again (processor);
            expectWithinAbsoluteError (processor.getCalibration().getSlope(), 6.0f, 0.001f, "kept with the other settings");
            expectWithinAbsoluteError (processor.getCalibration().getTopLine(), 3.0f, 0.001f);
        }

        beginTest ("A sharp low-pass on the calibration takes away what's above it, and is off all the way up");
        {
            // How much of a burst with no low cut is above 4 kHz: high-pass what came out steeply there
            auto highEnergy = [] (float lowPass)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setTopEdge (CalibrationPlayer::TopEdge::fixed); // its height as a low cut, up to the top
                player.setMode (CalibrationPlayer::Mode::square);
                player.setSquare ({ 2, 0.5f, 0.04f, 0.08f, 0.08f }); // at the bottom of the field: barely any low cut
                player.setLowPass (lowPass);
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) (0.5 * sampleRate));
                buffer.clear();
                player.process (buffer);
                FilterChain highPass;
                highPass.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, 4000.0f, 0.0f, 0.7071f, Band::Type::both, Band::Shape::lowCut));
                highPass.setBands (cuts);
                highPass.reset();
                juce::dsp::AudioBlock<float> block (buffer);
                highPass.process (block);
                return buffer.getRMSLevel (0, 0, buffer.getNumSamples()) + buffer.getRMSLevel (1, 0, buffer.getNumSamples());
            };
            expect (! CalibrationPlayer().isLowPassing(), "off to begin with");
            const float open = highEnergy (CalibrationPlayer::maxLowPass), cut = highEnergy (1000.0f);
            expectGreaterThan (open, 0.0f);
            expectLessThan (cut * 100.0f, open, "at 1 kHz, almost nothing's left above 4");
            expectLessThan (highEnergy (8000.0f), open);
        }

        beginTest ("Tilt: the height tilts the slope, holding 20 Hz going down and 20 kHz going up");
        {
            auto response = [] (double tilt, double frequency)
            {
                double db = 0.0;
                for (const auto& section : CalibrationPlayer::tiltFilter (tilt, sampleRate))
                    db += FilterDesign::magnitudeDb (section, frequency, sampleRate);
                return db;
            };
            // Darker: 20 Hz held, then falling 3 dB an octave more
            expectWithinAbsoluteError (response (-3.0, 20.0), 0.0, 0.01, "20 Hz exactly where it was");
            for (double frequency : { 100.0, 632.0, 4000.0 })
                expectWithinAbsoluteError (response (-3.0, frequency), -3.0 * std::log2 (frequency / 20.0), 1.5, "falling 3 dB an octave more at " + juce::String (frequency));
            expectWithinAbsoluteError (response (-3.0, 16000.0), -3.0 * std::log2 (16000.0 / 20.0), 2.0);
            // Brighter: 20 kHz held, rising 3 dB an octave on the way up
            expectWithinAbsoluteError (response (3.0, 18000.0), 0.0, 0.8, "20 kHz where it was");
            for (double frequency : { 100.0, 632.0, 4000.0 })
                expectWithinAbsoluteError (response (3.0, frequency), -3.0 * std::log2 (20000.0 / frequency), 1.5, "and quieter going down, at " + juce::String (frequency));

            // What plays: three rows: the top brighter than the middle, the bottom darker, the middle as the noise is
            auto brightness = [] (int row)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setTopEdge (CalibrationPlayer::TopEdge::tilt);
                player.setGrid (3, 1);
                player.setSelection ({ row });
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) (0.5 * sampleRate));
                buffer.clear();
                player.process (buffer);
                auto highs = buffer;
                FilterChain filter;
                filter.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, 3000.0f, 0.0f, 0.7071f, Band::Type::both, Band::Shape::lowCut));
                filter.setBands (cuts);
                filter.reset();
                juce::dsp::AudioBlock<float> block (highs);
                filter.process (block);
                return highs.getRMSLevel (0, 0, highs.getNumSamples()) / std::max (1.0e-9f, buffer.getRMSLevel (0, 0, buffer.getNumSamples()));
            };
            const float top = brightness (0), middle = brightness (1), bottom = brightness (2);
            expectGreaterThan (top, middle * 2.0f, "the top row's brighter");
            expectGreaterThan (middle, bottom * 2.0f, "and the bottom darker");
        }

        beginTest ("Slide: one window as wide as the spectrum, slid up and down it, is what plays to begin with");
        {
            using Edge = CalibrationPlayer::TopEdge;
            expect (CalibrationPlayer().getTopEdge() == Edge::window, "the default");
            auto slide = [] (double frequency, CalibrationPlayer::HeightSpacing spacing = CalibrationPlayer::HeightSpacing::octaves)
            {
                return CalibrationPlayer::bandEdges (frequency, Edge::window, 0.0f, 0.0f, 20.0, 20000.0, spacing);
            };
            const auto middle = slide (632.456);
            expect (middle.low == 0.0 && middle.top == 0.0, "halfway, it's everything");
            const auto low = slide (CalibrationPlayer::cutoffForRow (2, 3)), high = slide (CalibrationPlayer::cutoffForRow (0, 3));
            expect (low.low == 0.0 && high.top == 0.0, "the bottom row is only the low end, the top only the high end");
            expectWithinAbsoluteError (low.top, 632.456, 0.5, "a quarter of the way up, its top's halfway...");
            expectWithinAbsoluteError (high.low, 632.456, 0.5, "...and three quarters of the way, its bottom is: the same sound, moved");
            expectWithinAbsoluteError (slide (20.0).top, 20.0, 0.01, "at the very bottom, a sliver of the bottom");
            expectWithinAbsoluteError (slide (20000.0).low, 20000.0, 1.0, "at the very top, a sliver of the top");

            // Narrower: the middle is a band round the middle, and the ends are smaller slivers
            auto narrow = [] (double frequency) { return CalibrationPlayer::bandEdges (frequency, Edge::window, 0.0f, 0.0f, 20.0, 20000.0,
                                                                                         CalibrationPlayer::HeightSpacing::octaves, 0.5f); };
            const double octaves = std::log2 (1000.0);
            const auto narrowMiddle = narrow (632.456);
            expectWithinAbsoluteError (std::log2 (narrowMiddle.top / narrowMiddle.low), octaves * 0.5, 1.0e-6, "half the range wide");
            expectWithinAbsoluteError (narrow (20.0).top, 20.0, 0.01, "still a sliver at the very bottom");
            {
                CalibrationPlayer player;
                expectWithinAbsoluteError (player.getWindowWidth(), 1.0f, 1.0e-6f, "all of it, to begin with");
                player.setWindowWidth (10.0f);
                expectWithinAbsoluteError (player.getWindowWidth(), CalibrationPlayer::maxWindowWidth, 1.0e-6f);
            }

            // In mels with the Mel spacing: the window moves evenly in mels
            const auto melLow = slide (CalibrationPlayer::cutoffForRow (2, 3, CalibrationPlayer::HeightSpacing::mels), CalibrationPlayer::HeightSpacing::mels);
            expectWithinAbsoluteError (melLow.top, CalibrationPlayer::cutoffForRow (1, 3, CalibrationPlayer::HeightSpacing::mels), 0.5);
        }

        beginTest ("Auto: the grid's rows split the spectrum into as many bands as there are rows, side by side");
        {
            using Heights = CalibrationPlayer::Heights;
            const Heights heights;
            for (int rows : { 1, 3, 7 })
            {
                double expectedLow = 0.0;
                for (int row = rows - 1; row >= 0; --row) // from the bottom up
                {
                    const auto band = CalibrationPlayer::rowSegment (row, rows, heights);
                    if (row == rows - 1)
                        expect (band.low == 0.0, "the bottom one has no low cut");
                    else
                        expectWithinAbsoluteError (band.low, expectedLow, 0.01, "each starts where the one below stops");
                    if (row == 0)
                        expect (band.top == 0.0, "and the top one plays to the top");
                    else
                        expectWithinAbsoluteError (std::log2 (band.top / std::max (20.0, band.low)), std::log2 (1000.0) / rows, 1.0e-6, "evenly, in octaves");
                    expectedLow = band.top;
                }
            }
            const auto hertz = CalibrationPlayer::rowSegment (1, 2, Heights (CalibrationPlayer::HeightSpacing::hertz));
            expectWithinAbsoluteError (hertz.top, 10010.0, 0.01, "or in Hz, with the Hz spacing");
            const auto pinned = CalibrationPlayer::rowSegment (0, 2, Heights (CalibrationPlayer::HeightSpacing::octaves, 100.0f, 10000.0f));
            expectWithinAbsoluteError (pinned.low, 1000.0, 0.01, "between what's pinned");
            expectWithinAbsoluteError (pinned.top, 10000.0, 0.01);

            // Elsewhere it's as Fixed
            const auto elsewhere = CalibrationPlayer::bandEdges (500.0, CalibrationPlayer::TopEdge::segments, 2.0f, 500.0f);
            expect (elsewhere.low == 500.0 && elsewhere.top == 0.0);

            // What plays: two rows, the bottom has little over 632 Hz, the top little under it
            auto playRow = [] (int row, Band::Shape shape)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setTopEdge (CalibrationPlayer::TopEdge::segments);
                player.setGrid (2, 1);
                player.setSelection ({ row });
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) (0.4 * sampleRate));
                buffer.clear();
                player.process (buffer);
                const float total = buffer.getRMSLevel (0, 0, buffer.getNumSamples());
                FilterChain filter;
                filter.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, shape == Band::Shape::lowCut ? 2500.0f : 160.0f, 0.0f, 0.7071f, Band::Type::both, shape));
                filter.setBands (cuts);
                filter.reset();
                juce::dsp::AudioBlock<float> block (buffer);
                filter.process (block);
                return buffer.getRMSLevel (0, 0, buffer.getNumSamples()) / std::max (1.0e-9f, total);
            };
            expectLessThan (playRow (1, Band::Shape::lowCut), 0.05f, "the bottom row has almost nothing two octaves over its top");
            expectLessThan (playRow (0, Band::Shape::highCut), 0.05f, "and the top almost nothing two octaves under its bottom");
        }

        beginTest ("Range mode: a range split into a top, a middle and a bottom, played top to bottom, all inside the range");
        {
            const auto edges = CalibrationPlayer::rangeEdges (100.0, 6400.0, 0.5); // six octaves
            expectWithinAbsoluteError (edges[0], 100.0, 0.001);
            expectWithinAbsoluteError (edges[1], 100.0 * std::pow (2.0, 1.5), 0.01, "the middle is half the octaves, in the middle: the bottom's an octave and a half");
            expectWithinAbsoluteError (edges[2], 6400.0 / std::pow (2.0, 1.5), 0.01);
            expectWithinAbsoluteError (edges[3], 6400.0, 0.001);

            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::range);
            player.setRange (400.0f, 3200.0f, 0.5f);
            player.setPanSteps (1);
            player.setRate (10.0f);
            player.setReleaseMs (60.0f);
            player.setPlaying (true);

            // Top, middle, bottom, round again
            std::vector<int> order;
            juce::AudioBuffer<float> buffer (2, (int) (0.1 * sampleRate));
            juce::AudioBuffer<float> all (2, (int) (0.1 * sampleRate) * 12);
            for (int burst = 0; burst < 12; ++burst)
            {
                buffer.clear();
                player.process (buffer);
                order.push_back (player.getCurrentPosition());
                for (int channel = 0; channel < 2; ++channel)
                    all.copyFrom (channel, burst * buffer.getNumSamples(), buffer, channel, 0, buffer.getNumSamples());
            }
            expect (std::vector<int> (order.begin(), order.begin() + 6) == std::vector<int> { 0, 1, 2, 0, 1, 2 }, "top, middle, bottom");

            // Nothing much outside 400 Hz to 3.2 kHz
            auto energyThrough = [&all] (Band::Shape shape, float frequency)
            {
                auto copy = all;
                FilterChain filter;
                filter.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, frequency, 0.0f, 0.7071f, Band::Type::both, shape));
                filter.setBands (cuts);
                filter.reset();
                juce::dsp::AudioBlock<float> block (copy);
                filter.process (block);
                return copy.getRMSLevel (0, 0, copy.getNumSamples());
            };
            const float total = all.getRMSLevel (0, 0, all.getNumSamples());
            expectGreaterThan (total, 0.0f);
            expectLessThan (energyThrough (Band::Shape::highCut, 150.0f) * 30.0f, total, "little under the range");
            expectLessThan (energyThrough (Band::Shape::lowCut, 9000.0f) * 30.0f, total, "and little over it");

            // Kept with the other settings
            CabinEqAudioProcessor processor;
            CalibrationSettings::setRange (processor.parameters.state, processor.getCalibration(), 3000.0f, 200.0f, 0.3f);
            processor.getCalibration().setRange (20.0f, 20000.0f, 0.5f);
            CalibrationSettings::apply (processor.parameters.state, processor.getCalibration());
            expectWithinAbsoluteError (processor.getCalibration().getRangeLow(), 200.0f, 0.01f, "the lower is the bottom");
            expectWithinAbsoluteError (processor.getCalibration().getRangeHigh(), 3000.0f, 0.01f);
            expectWithinAbsoluteError (processor.getCalibration().getRangeMiddle(), 0.3f, 0.001f);
            processor.parameters.state.setProperty (CalibrationSettings::idMode, 4, nullptr);
            expect (CalibrationSettings::getMode (processor.parameters.state) == CalibrationPlayer::Mode::range);
        }

        beginTest ("The band pass's low cut takes away what's below it, whatever's playing");
        {
            auto lowEnergy = [] (float highPass)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::square);
                player.setSquare ({ 2, 0.5f, 0.04f, 0.08f, 0.08f }); // barely any low cut of their own
                player.setHighPass (highPass);
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) (0.5 * sampleRate));
                buffer.clear();
                player.process (buffer);
                FilterChain lowPass;
                lowPass.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, 300.0f, 0.0f, 0.7071f, Band::Type::both, Band::Shape::highCut));
                lowPass.setBands (cuts);
                lowPass.reset();
                juce::dsp::AudioBlock<float> block (buffer);
                lowPass.process (block);
                return buffer.getRMSLevel (0, 0, buffer.getNumSamples()) + buffer.getRMSLevel (1, 0, buffer.getNumSamples());
            };
            expect (! CalibrationPlayer().isHighPassing(), "off to begin with");
            expectLessThan (lowEnergy (2000.0f) * 100.0f, lowEnergy (CalibrationPlayer::minHighPass), "at 2 kHz, almost nothing's left under 300 Hz");

            // And both ends at once, on a band of its own
            CalibrationPlayer player;
            player.setHighPass (500.0f);
            player.setLowPass (4000.0f);
            player.setTopEdge (CalibrationPlayer::TopEdge::octaves);
            expect (player.isHighPassing() && player.isLowPassing(), "the band pass doesn't care what the bursts are");
        }

        beginTest ("Each burst can be a band a set number of octaves or mels wide, centred on its height");
        {
            using Edge = CalibrationPlayer::TopEdge;
            auto edges = [] (double frequency, Edge edge, float octaves, float mels)
            {
                const auto e = CalibrationPlayer::bandEdges (frequency, edge, octaves, mels);
                return std::pair { e.low, e.top };
            };
            expect (edges (500.0, Edge::fixed, 2.0f, 500.0f) == std::pair { 500.0, 0.0 }, "fixed: the height's the low cut, and no top of its own");
            expect (edges (10.0, Edge::fixed, 2.0f, 500.0f) == std::pair { 0.0, 0.0 }, "and 20 Hz or under is no cut");
            // The heights reach half a band past each end: at the bottom, the band's top is the bottom
            const auto atBottom = edges (20.0, Edge::octaves, 2.0f, 500.0f);
            expect (atBottom.first == 0.0, "no low cut down there");
            expectWithinAbsoluteError (atBottom.second, 20.0, 0.01, "and its top is 20 Hz");
            const auto atTop = edges (20000.0, Edge::octaves, 2.0f, 500.0f);
            expectWithinAbsoluteError (atTop.first, 20000.0, 1.0, "at the top, the low cut's 20 kHz");
            expect (atTop.second == 0.0);
            const auto middle = edges (632.456, Edge::octaves, 2.0f, 500.0f);
            expectWithinAbsoluteError (middle.first, 316.23, 0.1, "halfway, the band's middle is halfway: an octave either side");
            expectWithinAbsoluteError (middle.second, 1264.9, 0.1);
            const auto somewhere = edges (3000.0, Edge::octaves, 2.0f, 500.0f);
            expectWithinAbsoluteError (std::log2 (somewhere.second / somewhere.first), 2.0, 1.0e-6, "always that wide");

            // So with a wide band, the lowest of three rows is only its lowest frequencies
            const auto lowestRow = edges (CalibrationPlayer::cutoffForRow (2, 3), Edge::octaves, 6.0f, 0.0f);
            expect (lowestRow.first == 0.0);
            expectWithinAbsoluteError (lowestRow.second, 20.0 * std::pow (2.0, -3.0 + 0.25 * (std::log2 (1000.0) + 6.0) + 3.0), 0.5, "its top is low");
            expectLessThan (lowestRow.second, 400.0);
            expect (edges (CalibrationPlayer::cutoffForRow (0, 3), Edge::octaves, 6.0f, 0.0f).second == 0.0, "and the top one plays to the top");

            // Pinned, the same about your own two
            expectWithinAbsoluteError (CalibrationPlayer::bandEdges (100.0, Edge::octaves, 2.0f, 0.0f, 100.0, 10000.0).top, 100.0, 0.01);
            expectWithinAbsoluteError (CalibrationPlayer::bandEdges (10000.0, Edge::octaves, 2.0f, 0.0f, 100.0, 10000.0).low, 10000.0, 0.5);

            // In mels: the same width to the ear, so wider in octaves down low than up high
            const auto lowMels = edges (400.0, Edge::mels, 2.0f, 500.0f), highMels = edges (4000.0, Edge::mels, 2.0f, 500.0f);
            expectWithinAbsoluteError (CalibrationPlayer::toMels (lowMels.second) - CalibrationPlayer::toMels (lowMels.first), 500.0, 0.01, "500 mels wide");
            expectGreaterThan (std::log2 (lowMels.second / lowMels.first), std::log2 (highMels.second / highMels.first));
            expectWithinAbsoluteError (edges (20.0, Edge::mels, 2.0f, 500.0f).second, 20.0, 0.01, "and its bottom's top is 20 Hz too");

            // What plays: a band two octaves wide around 632 Hz has little above 5 kHz; fixed has plenty
            auto highEnergy = [] (Edge edge)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setGrid (1, 1); // one row: halfway, 632 Hz
                player.setTopEdge (edge);
                player.setBandOctaves (2.0f);
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) (0.5 * sampleRate));
                buffer.clear();
                player.process (buffer);
                FilterChain highPass;
                highPass.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, 5000.0f, 0.0f, 0.7071f, Band::Type::both, Band::Shape::lowCut));
                highPass.setBands (cuts);
                highPass.reset();
                juce::dsp::AudioBlock<float> block (buffer);
                highPass.process (block);
                return buffer.getRMSLevel (0, 0, buffer.getNumSamples()) + buffer.getRMSLevel (1, 0, buffer.getNumSamples());
            };
            expectLessThan (highEnergy (Edge::octaves) * 20.0f, highEnergy (Edge::fixed));
        }

        beginTest ("Each burst has noise of its own: two playing at once, one in each ear, have nothing in common");
        {
            for (float slope : { 3.0f, 4.5f }) // plain pink, made as it goes, and the tilted noise it loops
            {
                CalibrationPlayer player;
                player.setSlope (slope);
                player.setTopLine (slope);
                player.prepare (sampleRate);
                player.setTopEdge (CalibrationPlayer::TopEdge::fixed); // its height as a low cut, up to the top
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setGrid (1, 2); // hard left, then hard right
                player.setRate (CalibrationPlayer::maxRate);
                player.setReleaseMs (2000.0f);
                player.setPlaying (true);

                // Past the first two bursts' starts, both ringing: compare the ears
                juce::AudioBuffer<float> buffer (2, (int) (0.05 * sampleRate));
                buffer.clear();
                player.process (buffer);
                player.setPlaying (false);
                juce::AudioBuffer<float> later (2, (int) (0.3 * sampleRate));
                later.clear();
                player.process (later);

                double both = 0.0, left = 0.0, right = 0.0;
                for (int i = 0; i < later.getNumSamples(); ++i)
                {
                    const double l = later.getSample (0, i), r = later.getSample (1, i);
                    both += l * r;
                    left += l * l;
                    right += r * r;
                }
                expectGreaterThan (left, 0.0);
                expectGreaterThan (right, 0.0);
                expectLessThan (std::abs (both / std::sqrt (left * right)), 0.1, "slope " + juce::String (slope) + ": they'd be the same sound if they shared noise");
            }
        }

        beginTest ("Constant: everything plays at once, steadily, each with noise of its own, and fades out when it stops");
        {
            auto render = [] (CalibrationPlayer& player, double seconds)
            {
                juce::AudioBuffer<float> buffer (2, (int) (seconds * sampleRate));
                buffer.clear();
                for (int start = 0; start < buffer.getNumSamples(); start += 512)
                {
                    juce::AudioBuffer<float> block (buffer.getArrayOfWritePointers(), 2, start, std::min (512, buffer.getNumSamples() - start));
                    player.process (block);
                }
                return buffer;
            };
            auto power = [] (const juce::AudioBuffer<float>& buffer, int from, int to)
            {
                double sum = 0.0;
                for (int channel = 0; channel < 2; ++channel)
                    for (int i = from; i < to; ++i)
                        sum += (double) buffer.getSample (channel, i) * buffer.getSample (channel, i);
                return sum / (double) (to - from);
            };

            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (3, 5);
            player.setConstant (true);
            player.setPlaying (true);
            expect (player.isHolding());
            auto all = render (player, 1.0);
            for (int position = 0; position < 15; ++position)
                expect (player.isHeld (position), "every position, at once");
            expect (! player.isHeld (15));
            expectEquals (player.getCurrentPosition(), -1, "nothing's playing in turn");

            // Steady: no envelope, so every stretch of it is as loud as the next
            // (in long stretches: most of its power's near 20 Hz, which takes a while to even out)
            const int tenth = (int) (0.1 * sampleRate);
            const double first = power (all, 2 * tenth, 6 * tenth), second = power (all, 6 * tenth, 10 * tenth);
            expectGreaterThan (first, 0.0);
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (std::sqrt (second / first)), 0.0, 1.5);

            // Picking some out holds just those; all fifteen together are about as loud as one
            player.setSelection ({ 7 });
            auto one = render (player, 0.6);
            expect (player.isHeld (7) && ! player.isHeld (0) && ! player.isHeld (14), "just what's selected");
            const double ratio = power (one, tenth * 3, tenth * 6) / power (all, tenth * 3, tenth * 6);
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (std::sqrt (ratio)), 0.0, 3.0, "turned down by how many there are");

            // Stopping fades it out quickly, with no tail
            player.setPlaying (false);
            auto after = render (player, 0.2);
            expect (! player.isHeld (7));
            expectLessThan (power (after, tenth, 2 * tenth), power (all, 2 * tenth, 6 * tenth) * 1.0e-6, "60 dB down soon after");

            // Hard left and hard right at once have nothing in common
            player.setSelection ({});
            player.setGrid (1, 2);
            player.setPlaying (true);
            auto ears = render (player, 2.0);
            double both = 0.0, left = 0.0, right = 0.0;
            for (int i = tenth; i < ears.getNumSamples(); ++i)
            {
                const double l = ears.getSample (0, i), r = ears.getSample (1, i);
                both += l * r;
                left += l * l;
                right += r * r;
            }
            expectGreaterThan (left, 0.0);
            expectGreaterThan (right, 0.0);
            expectLessThan (std::abs (both / std::sqrt (left * right)), 0.1, "they'd be one sound if they shared noise");

            // Guided mode plays its arrangements in turn regardless
            player.setMode (CalibrationPlayer::Mode::sequence);
            expect (! player.isHolding());
        }

        beginTest ("Line mode: a point goes back and forth along a line on the field, and plays wherever it's got to");
        {
            auto render = [] (CalibrationPlayer& player, double seconds)
            {
                juce::AudioBuffer<float> buffer (2, (int) (seconds * sampleRate));
                buffer.clear();
                for (int start = 0; start < buffer.getNumSamples(); start += 480)
                {
                    juce::AudioBuffer<float> block (buffer.getArrayOfWritePointers(), 2, start, std::min (480, buffer.getNumSamples() - start));
                    player.process (block);
                }
                return buffer;
            };
            auto earsDb = [] (const juce::AudioBuffer<float>& buffer, double from, double to) // right over left
            {
                const int a = (int) (from * sampleRate), n = (int) ((to - from) * sampleRate);
                return juce::Decibels::gainToDecibels (buffer.getRMSLevel (1, a, n) / std::max (1.0e-9f, buffer.getRMSLevel (0, a, n)));
            };

            for (bool hold : { false, true })
            {
                const juce::String what = hold ? "held: " : "bursts: ";
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::line);
                player.setLine ({ 0.0f, 0.5f, 1.0f, 0.5f }); // left to right, halfway up
                player.setLineSweep (1.0f);
                player.setRate (40.0f);
                player.setAttackMs (1.0f);
                player.setReleaseMs (20.0f);
                player.setConstant (hold);
                player.setPlaying (true);
                expect (player.isHolding() == hold);

                auto there = render (player, 1.0);
                expectWithinAbsoluteError (player.getLineAlong(), 1.0f, 0.01f, what + "at the far end after a sweep");
                expectLessThan (earsDb (there, 0.02, 0.12), -10.0f, what + "starting on the left");
                expectGreaterThan (earsDb (there, 0.88, 0.98), 10.0f, what + "and ending on the right");
                expectWithinAbsoluteError (earsDb (there, 0.45, 0.55), 0.0f, 4.0f, what + "through the middle");
                auto back = render (player, 0.75);
                expectWithinAbsoluteError (player.getLineAlong(), 0.25f, 0.01f, what + "and back again");
                expectLessThan (earsDb (back, 0.6, 0.72), -3.0f, what + "a third of the way from the left again");
            }

            // Up is higher, by the heights, as in Drag mode: the bottom has much more low end than the top
            auto lowEnd = [&] (float y)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setTopEdge (CalibrationPlayer::TopEdge::fixed);
                player.setMode (CalibrationPlayer::Mode::line);
                player.setLine ({ 0.5f, y, 0.5f, y });
                player.setConstant (true);
                player.setPlaying (true);
                auto buffer = render (player, 0.5);
                FilterChain filter;
                filter.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, 200.0f, 0.0f, 0.7071f, Band::Type::both, Band::Shape::highCut));
                filter.setBands (cuts);
                filter.reset();
                juce::dsp::AudioBlock<float> block (buffer);
                filter.process (block);
                return buffer.getRMSLevel (0, (int) (0.2 * sampleRate), (int) (0.3 * sampleRate));
            };
            expectGreaterThan (lowEnd (0.1f), lowEnd (0.8f) * 30.0f);

            // Kept with the rest, on the field
            CabinEqAudioProcessor processor;
            auto& state = processor.parameters.state;
            CalibrationSettings::setLine (state, processor.getCalibration(), { -0.5f, 0.2f, 0.7f, 1.4f });
            CalibrationSettings::setLineSweep (state, processor.getCalibration(), 9.0f);
            processor.getCalibration().setLine ({});
            processor.getCalibration().setLineSweep (1.0f);
            CalibrationSettings::apply (state, processor.getCalibration());
            expect (processor.getCalibration().getLine() == CalibrationPlayer::Line { 0.0f, 0.2f, 0.7f, 1.0f }, "on the field");
            expectWithinAbsoluteError (processor.getCalibration().getLineSweep(), 9.0f, 0.001f);
            CalibrationSettings::setMode (state, processor.getCalibration(), CalibrationPlayer::Mode::line);
            expect (CalibrationSettings::getMode (state) == CalibrationPlayer::Mode::line);

            CalibrationPanel panel (processor);
            panel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
            bool sweepShown = false;
            for (auto* child : panel.getChildren())
                if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getTextFromValue (4.0).contains ("sweep"))
                    sweepShown = slider->isVisible() && ! slider->getBounds().isEmpty();
            expect (sweepShown, "its sweep's there to set");

            // Steps, from the panel: the positions slider instead, and On each goes to Dot
            juce::TextButton* steps = nullptr;
            for (auto* child : panel.getChildren())
                if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == "Steps")
                    steps = button;
            expect (steps != nullptr && steps->isVisible() && ! steps->getBounds().isEmpty(), "Steps is there to pick");
            if (steps != nullptr)
            {
                processor.getCalibration().setDepthUnit (CalibrationPlayer::DepthUnit::row);
                steps->onClick();
                expect (processor.getCalibration().isLineStepped());
                expect (processor.getCalibration().getDepthUnit() == CalibrationPlayer::DepthUnit::dot, "each position its repeats before the next");
                expect ((bool) state.getProperty (CalibrationSettings::idLineStepped, false), "kept");
                bool positionsShown = false, sweepHidden = true;
                for (auto* child : panel.getChildren())
                    if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr)
                    {
                        if (slider->getTextFromValue (8.0).contains ("positions"))
                            positionsShown = slider->isVisible() && ! slider->getBounds().isEmpty();
                        if (slider->getTextFromValue (4.0).contains ("sweep"))
                            sweepHidden = ! slider->isVisible();
                    }
                expect (positionsShown && sweepHidden, "how many positions, in place of the sweep");
            }
            panel.stop();
        }

        beginTest ("Drag mode's square travels back and forth along a line at a constant speed");
        {
            auto run = [] (CalibrationPlayer& player, double seconds)
            {
                juce::AudioBuffer<float> buffer (2, 480);
                for (int block = 0; block < (int) std::round (seconds * sampleRate / 480.0); ++block)
                {
                    buffer.clear();
                    player.process (buffer);
                }
            };
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::square);
            player.setSquare ({ 2, 0.5f, 0.5f, 0.2f, 0.2f });
            player.setSquarePath ({ 0.1f, 0.5f, 0.9f, 0.5f }); // its start's as far left as a square this wide fits
            player.setSquarePathSpeed (0.5f);
            player.setSquarePathOn (true);
            player.setPlaying (true);

            run (player, 0.4);
            expectWithinAbsoluteError (player.getMovingSquare().x, 0.3f, 0.005f, "0.5 widths a second, for 0.4 s");
            expectWithinAbsoluteError (player.getMovingSquare().dot (0).x, 0.2f, 0.005f, "its dots go with it");
            run (player, 1.2);
            expectWithinAbsoluteError (player.getMovingSquare().x, 0.9f, 0.005f, "at the far end");
            run (player, 0.4);
            expectWithinAbsoluteError (player.getMovingSquare().x, 0.7f, 0.005f, "and on its way back");

            // Twice as long a line takes twice as long: the speed's the same
            player.setSquarePath ({ 0.1f, 0.5f, 0.5f, 0.5f });
            player.restartSquarePath();
            run (player, 0.4);
            expectWithinAbsoluteError (player.getMovingSquare().x, 0.3f, 0.005f, "just as fast along a shorter line");

            // Its ends keep the whole square on the field; the 3D line doesn't travel
            player.setSquarePath ({ 0.0f, 0.0f, 1.0f, 1.0f });
            expect (player.getKeptSquarePath() == CalibrationPlayer::Line { 0.1f, 0.1f, 0.9f, 0.9f });
            auto line = player.getSquare();
            line.line = true;
            player.setSquare (line);
            expect (! player.isSquareTravelling());
            expectWithinAbsoluteError (player.getMovingSquare().x, 0.5f, 0.001f);

            // From the panel: Path on, draw a new line, turn it off and it stays where it got to
            CabinEqAudioProcessor processor;
            auto& state = processor.parameters.state;
            auto& panelPlayer = processor.getCalibration();
            CalibrationSettings::setMode (state, panelPlayer, CalibrationPlayer::Mode::square);
            CalibrationSettings::setSquare (state, panelPlayer, { 2, 0.5f, 0.5f, 0.2f, 0.2f });
            CalibrationPanel panel (processor);
            panel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
            juce::TextButton* path = nullptr;
            for (auto* child : panel.getChildren())
                if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == "Path")
                    path = button;
            expect (path != nullptr && path->isVisible() && ! path->getBounds().isEmpty(), "Path is there to pick");
            if (path != nullptr)
            {
                path->onClick();
                expect (panelPlayer.isSquarePathOn());
                expectWithinAbsoluteError (panelPlayer.getSquarePath().x1, 0.5f, 0.001f, "the first line starts where the square is");
                const auto field = panel.getFieldArea().toFloat();
                auto onField = [field] (float x, float y) { return juce::Point<float> (field.getX() + x * field.getWidth(), field.getBottom() - y * field.getHeight()); };
                auto mouse = [&panel] (juce::Point<float> at, juce::Point<float> down)
                {
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier,
                                             0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &panel, &panel, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, false);
                };
                const auto from = onField (0.2f, 0.3f), to = onField (0.7f, 0.8f);
                panel.mouseDown (mouse (from, from));
                panel.mouseDrag (mouse (to, from));
                panel.mouseUp (mouse (to, from));
                const auto drawn = panelPlayer.getKeptSquarePath();
                expectWithinAbsoluteError (drawn.x1, 0.2f, 0.01f, "drawn from where it was pressed");
                expectWithinAbsoluteError (drawn.y2, 0.8f, 0.01f, "to where it was let go");
                expectWithinAbsoluteError ((float) state.getProperty (CalibrationSettings::idSquarePathX2), 0.7f, 0.01f, "and kept");
                panelPlayer.prepare (sampleRate);
                panelPlayer.setPlaying (true);
                run (panelPlayer, 0.4);
                const auto got = panelPlayer.getMovingSquare();
                path->onClick();
                expect (! panelPlayer.isSquarePathOn());
                expectWithinAbsoluteError (panelPlayer.getSquare().x, got.x, 0.001f, "turned off, it stays where it's got to");
                expectWithinAbsoluteError (panelPlayer.getSquare().y, got.y, 0.001f);
            }
            panel.stop();
        }

        beginTest ("Drag mode's level: the square pushed forward or back, and each end of its path, faded along it");
        {
            auto heldPower = [] (CalibrationPlayer& player)
            {
                // Past any fade from what it was before, then a long average, as it's noise
                for (int block = 0; block < 100; ++block)
                {
                    juce::AudioBuffer<float> buffer (2, 480);
                    buffer.clear();
                    player.process (buffer);
                }
                double power = 0.0;
                for (int block = 0; block < 200; ++block)
                {
                    juce::AudioBuffer<float> buffer (2, 480);
                    buffer.clear();
                    player.process (buffer);
                    for (int channel = 0; channel < 2; ++channel)
                        power += juce::square ((double) buffer.getRMSLevel (channel, 0, buffer.getNumSamples()));
                }
                return (float) (10.0 * std::log10 (power));
            };
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::square);
            player.setSquare ({ 2, 0.5f, 0.7f, 0.2f, 0.2f });
            player.setConstant (true);
            player.setPlaying (true);
            const float full = heldPower (player);
            player.setSquareLevel (-12.0f);
            expectWithinAbsoluteError (heldPower (player) - full, -12.0f, 1.5f, "the square pushed back is quieter");
            player.setSquareLevel (0.0f);

            // Travelling, very slowly so it stays by its start: that end's level, not the square's
            player.setSquareLevel (6.0f);
            player.setSquarePath ({ 0.1f, 0.7f, 0.9f, 0.7f });
            player.setSquarePathSpeed (CalibrationPlayer::minSquarePathSpeed);
            player.setSquarePathLevels (-12.0f, 0.0f);
            player.setSquarePathOn (true);
            expectWithinAbsoluteError (heldPower (player) - full, -12.0f, 2.0f, "at its start, its start's level");
            expectWithinAbsoluteError (player.squareLevelAt (0.5f), -6.0f, 0.001f, "halfway, halfway between");
            expectWithinAbsoluteError (player.squareLevelAt (1.0f), 0.0f, 0.001f);
            player.setSquarePathLevels (-99.0f, 99.0f);
            expectEquals (player.getSquarePathStartDb(), CalibrationPlayer::minLineLevelDb);
            expectEquals (player.getSquarePathEndDb(), CalibrationPlayer::maxLineLevelDb);

            // Level is a third dimension of the line: 0.4 across and 5.4 dB (0.3 deep) is 0.5 long, so a second at 0.25 is halfway
            {
                CalibrationPlayer deep;
                deep.prepare (sampleRate);
                deep.setMode (CalibrationPlayer::Mode::square);
                deep.setSquare ({ 2, 0.5f, 0.5f, 0.2f, 0.2f });
                deep.setSquarePath ({ 0.3f, 0.5f, 0.7f, 0.5f });
                deep.setSquarePathLevels (0.0f, 0.3f * CalibrationPlayer::depthDbPerField);
                deep.setSquarePathSpeed (0.25f);
                deep.setSquarePathOn (true);
                deep.setPlaying (true);
                expectWithinAbsoluteError ((float) deep.getSquarePathLength(), 0.5f, 0.001f);
                for (int block = 0; block < (int) sampleRate / 480; ++block)
                {
                    juce::AudioBuffer<float> buffer (2, 480);
                    buffer.clear();
                    deep.process (buffer);
                }
                expectWithinAbsoluteError (deep.getMovingSquare().x, 0.5f, 0.005f, "the extra depth slows it across the field");

                // With both ends in one place, it still travels through level alone
                deep.setSquarePath ({ 0.5f, 0.5f, 0.5f, 0.5f });
                deep.setSquarePathLevels (0.0f, 9.0f);
                expectWithinAbsoluteError ((float) deep.getSquarePathLength(), 0.5f, 0.001f);
                deep.restartSquarePath();
                for (int block = 0; block < (int) sampleRate / 480; ++block)
                {
                    juce::AudioBuffer<float> buffer (2, 480);
                    buffer.clear();
                    deep.process (buffer);
                }
                expectWithinAbsoluteError (deep.getMovingSquareLevel(), 4.5f, 0.05f, "halfway through its level");
            }

            // From the panel: Shift-drag the square, then each end of its path, and turning Path off keeps its level
            CabinEqAudioProcessor processor;
            auto& state = processor.parameters.state;
            auto& panelPlayer = processor.getCalibration();
            CalibrationSettings::setMode (state, panelPlayer, CalibrationPlayer::Mode::square);
            CalibrationSettings::setSquare (state, panelPlayer, { 2, 0.5f, 0.5f, 0.2f, 0.2f });
            CalibrationPanel panel (processor);
            panel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
            const auto field = panel.getFieldArea().toFloat();
            auto onField = [field] (float x, float y) { return juce::Point<float> (field.getX() + x * field.getWidth(), field.getBottom() - y * field.getHeight()); };
            auto shiftDrag = [&panel] (juce::Point<float> from, float pixelsUp)
            {
                const juce::ModifierKeys mods (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
                auto mouse = [&panel, mods, from] (juce::Point<float> at)
                {
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                             &panel, &panel, juce::Time::getCurrentTime(), from, juce::Time::getCurrentTime(), 1, false);
                };
                const auto to = from.translated (0.0f, -pixelsUp);
                panel.mouseDown (mouse (from));
                panel.mouseDrag (mouse (to));
                panel.mouseUp (mouse (to));
            };
            const auto before = panelPlayer.getSquare();
            shiftDrag (onField (0.5f, 0.5f), -48.0f);
            expectWithinAbsoluteError (panelPlayer.getSquare().x, before.x, 0.001f, "Shift-dragging doesn't move it");
            expectWithinAbsoluteError (panelPlayer.getSquare().y, before.y, 0.001f);
            expectWithinAbsoluteError (panelPlayer.getSquareLevel(), -6.0f, 0.01f, "48 pixels down, 6 dB back");
            expectWithinAbsoluteError ((float) state.getProperty (CalibrationSettings::idSquareLevelDb), -6.0f, 0.01f, "and kept");

            juce::TextButton* path = nullptr;
            for (auto* child : panel.getChildren())
                if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == "Path")
                    path = button;
            expect (path != nullptr);
            if (path != nullptr)
            {
                path->onClick();
                expectWithinAbsoluteError (panelPlayer.getSquarePathStartDb(), -6.0f, 0.01f, "its first path starts as loud as it was");
                expectWithinAbsoluteError (panelPlayer.getSquarePathEndDb(), -6.0f, 0.01f);
                const auto kept = panelPlayer.getKeptSquarePath();
                shiftDrag (onField (kept.x2, kept.y2), 24.0f);
                expectWithinAbsoluteError (panelPlayer.getSquarePathEndDb(), -3.0f, 0.01f, "Shift-dragging its end pushes just that");
                expectWithinAbsoluteError (panelPlayer.getSquarePathStartDb(), -6.0f, 0.01f);
                shiftDrag (onField (kept.x1, kept.y1), -24.0f);
                expectWithinAbsoluteError (panelPlayer.getSquarePathStartDb(), -9.0f, 0.01f, "and its start");
                expectWithinAbsoluteError (panelPlayer.getSquarePathEndDb(), -3.0f, 0.01f);
                expect (panelPlayer.getKeptSquarePath() == kept, "without moving them");
                path->onClick();
                expectWithinAbsoluteError (panelPlayer.getSquareLevel(), -9.0f, 0.01f, "turned off, it stays as loud as it had got");
            }
            panel.stop();
        }

        beginTest ("The grid's positions as 2 x 2s: the outermost touch the edges, and a repeat repeats all four dots");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (2, 3);
            player.setGridCellsOn (true);
            for (float size : { 0.1f, 0.2f, 0.45f })
            {
                player.setGridCellSize (size);
                expectWithinAbsoluteError (player.gridCellDot (0, 0).x, 0.0f, 0.001f, "its first touches the left");
                expectWithinAbsoluteError (player.gridCellDot (0, 0).y, 1.0f, 0.001f, "and the top");
                expectWithinAbsoluteError (player.gridCellDot (5, 3).x, 1.0f, 0.001f, "its last touches the right");
                expectWithinAbsoluteError (player.gridCellDot (5, 3).y, 0.0f, 0.001f, "and the bottom");
                expectWithinAbsoluteError (player.gridCellCentre (1).x, 0.5f, 0.001f, "evenly between, however big");
            }
            player.setGridCellSize (0.2f);
            player.setDepthUnit (CalibrationPlayer::DepthUnit::dot);
            player.setDepthRepeats (2);
            player.setReleaseMs (50.0f);
            player.setRate (1.0f / 0.2f);
            player.setPlaying (true);
            std::vector<int> positions, dots;
            for (int burst = 0; burst < 10; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * sampleRate));
                buffer.clear();
                player.process (buffer);
                positions.push_back (player.getCurrentPosition());
                dots.push_back (player.getCurrentGridDot());
            }
            expect (positions == std::vector<int> { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1 }, "twice through its 2 x 2 before the next");
            expect (dots == std::vector<int> { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1 }, "all four dots each time");

            // Only what's selected plays
            player.setPlaying (false);
            player.setDepthRepeats (1);
            player.setSelection ({ 4 });
            player.setPlaying (true);
            positions.clear();
            for (int burst = 0; burst < 5; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * sampleRate));
                buffer.clear();
                player.process (buffer);
                positions.push_back (player.getCurrentPosition());
            }
            expect (positions == std::vector<int> (5, 4));
            player.setSelection ({});

            // Held: all of them, even on the biggest grid
            player.setGrid (CalibrationPlayer::maxRows, CalibrationPlayer::maxColumns);
            player.setConstant (true);
            juce::AudioBuffer<float> buffer (2, 4800);
            buffer.clear();
            player.process (buffer);
            const int count = CalibrationPlayer::maxRows * CalibrationPlayer::maxColumns;
            for (int position = 0; position < count; ++position)
                expect (player.isHeld (position));
            expectGreaterThan (buffer.getRMSLevel (0, 2400, 2400), 0.0f);

            // From the panel: its button, and the grid's dots stay where they are, each picking its 2 x 2
            CabinEqAudioProcessor processor;
            auto& state = processor.parameters.state;
            auto& panelPlayer = processor.getCalibration();
            state.setProperty ("calibrationRows", 2, nullptr);
            state.setProperty ("calibrationColumns", 3, nullptr);
            CalibrationSettings::setMode (state, panelPlayer, CalibrationPlayer::Mode::grid);
            CalibrationPanel panel (processor);
            panel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
            juce::TextButton* cells = nullptr;
            for (auto* child : panel.getChildren())
                if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == "2 x 2" && button->isVisible())
                    cells = button;
            expect (cells != nullptr && ! cells->getBounds().isEmpty(), "2 x 2 is there on the grid");
            if (cells != nullptr)
            {
                cells->onClick();
                expect (panelPlayer.isGridCellsOn() && (bool) state.getProperty (CalibrationSettings::idGridCellsOn), "on, and kept");
                const auto field = panel.getFieldArea().toFloat();
                const juce::Point<float> at (field.getX() + field.getWidth() * 0.5f, field.getY() + field.getHeight() * 0.75f); // the bottom row's middle dot
                panel.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier,
                                                   0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &panel, &panel, juce::Time::getCurrentTime(), at, juce::Time::getCurrentTime(), 1, false));
                expect (panelPlayer.getSelection() == std::set<int> { 4 }, "clicking one picks it");
            }
            panel.stop();
        }

        beginTest ("Line mode in steps: its positions one at a time, there and back, each its repeats before the next");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::line);
            player.setLine ({ 0.0f, 0.5f, 1.0f, 0.5f });
            player.setLineStepped (true);
            player.setLineSteps (4);
            player.setDepthUnit (CalibrationPlayer::DepthUnit::dot);
            player.setDepthRepeats (2);
            player.setReleaseMs (50.0f);
            player.setRate (1.0f / 0.2f);
            player.setPlaying (true);
            std::vector<int> positions;
            std::vector<float> rightOverLeft;
            for (int burst = 0; burst < 14; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * sampleRate));
                buffer.clear();
                player.process (buffer);
                positions.push_back (player.getCurrentPosition());
                rightOverLeft.push_back (juce::Decibels::gainToDecibels (buffer.getRMSLevel (1, 0, buffer.getNumSamples()) / std::max (1.0e-9f, buffer.getRMSLevel (0, 0, buffer.getNumSamples()))));
            }
            expect (positions == std::vector<int> { 0, 0, 1, 1, 2, 2, 3, 3, 2, 2, 1, 1, 0, 0 }, "there and back, twice each, the ends once each way");
            expectLessThan (rightOverLeft[0], -10.0f, "its start on the left");
            expectGreaterThan (rightOverLeft[6], 10.0f, "its end on the right");
            expectWithinAbsoluteError (player.lineStepAlong (1), 1.0f / 3.0f, 0.001f, "evenly along");

            // Held, every position at once
            player.setConstant (true);
            juce::AudioBuffer<float> buffer (2, 4800);
            buffer.clear();
            player.process (buffer);
            for (int position = 0; position < 4; ++position)
                expect (player.isHeld (position));
            expect (! player.isHeld (4));

            // Each end as loud as asked, faded evenly in dB between: a start 12 dB down is that much quieter than the end
            player.setConstant (false);
            player.setLineSteps (2);
            player.setDepthRepeats (1);
            player.setLine ({ 0.0f, 0.85f, 1.0f, 0.85f }); // high, so little of the noise is down where it wanders
            player.setLineLevels (-12.0f, 0.0f);
            expectWithinAbsoluteError (player.lineLevelAt (0.5f), -6.0f, 0.001f, "halfway, halfway in dB");
            for (int warmUp = 0; warmUp < 4; ++warmUp) // past the held noise fading out
            {
                juce::AudioBuffer<float> block (2, (int) (0.2 * sampleRate));
                player.process (block);
            }
            std::array<double, 2> power {};
            for (int burst = 0; burst < 16; ++burst)
            {
                juce::AudioBuffer<float> block (2, (int) (0.2 * sampleRate));
                block.clear();
                player.process (block);
                for (int channel = 0; channel < 2; ++channel)
                    power[(size_t) juce::jlimit (0, 1, player.getCurrentPosition())] += juce::square ((double) block.getRMSLevel (channel, 0, block.getNumSamples()));
            }
            expectWithinAbsoluteError ((float) juce::Decibels::gainToDecibels (std::sqrt (power[0] / power[1])), -12.0f, 2.0f, "the start 12 dB under the end");
            player.setLineLevels (-99.0f, 99.0f);
            expectEquals (player.getLineStartDb(), CalibrationPlayer::minLineLevelDb);
            expectEquals (player.getLineEndDb(), CalibrationPlayer::maxLineLevelDb);

            // Kept
            CabinEqAudioProcessor processor;
            auto& state = processor.parameters.state;
            CalibrationSettings::setLineLevels (state, processor.getCalibration(), -6.0f, 3.0f);
            processor.getCalibration().setLineLevels (0.0f, 0.0f);
            CalibrationSettings::apply (state, processor.getCalibration());
            expectWithinAbsoluteError (processor.getCalibration().getLineStartDb(), -6.0f, 0.001f, "its levels kept");
            expectWithinAbsoluteError (processor.getCalibration().getLineEndDb(), 3.0f, 0.001f);

            // From the panel: Shift-dragging an end up pushes it forward, louder, and leaves it where it is
            {
                CalibrationSettings::setMode (state, processor.getCalibration(), CalibrationPlayer::Mode::line);
                CalibrationSettings::setLine (state, processor.getCalibration(), { 0.2f, 0.5f, 0.8f, 0.5f });
                CalibrationSettings::setLineLevels (state, processor.getCalibration(), 0.0f, 0.0f);
                CalibrationPanel panel (processor);
                panel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
                const auto field = panel.getFieldArea().toFloat();
                const juce::Point<float> end (field.getX() + 0.8f * field.getWidth(), field.getBottom() - 0.5f * field.getHeight());
                auto mouse = [&panel] (juce::Point<float> at, juce::Point<float> down, bool shift)
                {
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at,
                                             juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | (shift ? juce::ModifierKeys::shiftModifier : 0)),
                                             0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &panel, &panel, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, false);
                };
                panel.mouseDown (mouse (end, end, true));
                panel.mouseDrag (mouse (end.translated (0.0f, -40.0f), end, true));
                panel.mouseUp (mouse (end.translated (0.0f, -40.0f), end, true));
                expectWithinAbsoluteError (processor.getCalibration().getLineEndDb(), 5.0f, 0.01f, "40 pixels up, 5 dB louder");
                expectWithinAbsoluteError (processor.getCalibration().getLineStartDb(), 0.0f, 0.001f, "the other end as it was");
                expectWithinAbsoluteError (processor.getCalibration().getLine().y2, 0.5f, 0.001f, "and the end hasn't moved");
                bool sliderShows = false;
                for (auto* child : panel.getChildren())
                    if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->isVisible() && slider->getSliderStyle() == juce::Slider::LinearVertical)
                        sliderShows = sliderShows || std::abs (slider->getValue() - 5.0) < 0.01;
                expect (sliderShows, "and its slider shows it");
                panel.stop();
            }

            CalibrationSettings::setLineStepped (state, processor.getCalibration(), true);
            CalibrationSettings::setLineSteps (state, processor.getCalibration(), 99);
            processor.getCalibration().setLineStepped (false);
            processor.getCalibration().setLineSteps (5);
            CalibrationSettings::apply (state, processor.getCalibration());
            expect (processor.getCalibration().isLineStepped());
            expectEquals (processor.getCalibration().getLineSteps(), CalibrationPlayer::maxLineSteps);
        }

        beginTest ("The panel: Constant holds everything, is kept, and leaves the timing controls with nothing to do");
        {
            CabinEqAudioProcessor processor;
            CalibrationPanel panel (processor);
            panel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
            juce::TextButton* constant = nullptr;
            for (auto* child : panel.getChildren())
                if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == "Hold")
                    constant = button;
            expect (constant != nullptr && constant->isVisible() && ! constant->getBounds().isEmpty());
            expect (! processor.getCalibration().isConstant(), "off to begin with");
            if (constant != nullptr)
            {
                constant->setToggleState (true, juce::dontSendNotification);
                constant->onClick();
                expect (processor.getCalibration().isConstant());
                expect ((bool) processor.parameters.state.getProperty ("calibrationConstant", false), "kept");
                for (auto* child : panel.getChildren())
                    if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getTextFromValue (2.5).contains (" / s"))
                        expect (! slider->isEnabled(), "the speed means nothing held");
                CalibrationPanel again (processor);
                expect (processor.getCalibration().isConstant(), "back on in a new panel");
            }
        }

        beginTest ("Positions across can bunch towards the middle or the sides, and there are three pan laws");
        {
            using Spacing = CalibrationPlayer::PanSpacing;
            using Law = CalibrationPlayer::PanLaw;
            for (auto spacing : { Spacing::even, Spacing::centre, Spacing::sides })
                for (float fixed : { 0.0f, 0.5f, 1.0f })
                    expectWithinAbsoluteError (CalibrationPlayer::spacedPan (fixed, spacing), fixed, 1.0e-6f, "the ends and the middle stay put");
            expectWithinAbsoluteError (CalibrationPlayer::spacedPan (0.75f, Spacing::even), 0.75f, 1.0e-6f);
            expectWithinAbsoluteError (CalibrationPlayer::spacedPan (0.75f, Spacing::centre), 0.625f, 1.0e-6f, "halfway out is a quarter of the way out");
            expectWithinAbsoluteError (CalibrationPlayer::spacedPan (0.25f, Spacing::centre), 0.375f, 1.0e-6f, "on the left as on the right");
            expectGreaterThan (CalibrationPlayer::spacedPan (0.75f, Spacing::sides), 0.75f);

            auto power = CalibrationPlayer::panGains (0.5f, Law::power), linear = CalibrationPlayer::panGains (0.5f, Law::linear),
                 decibels = CalibrationPlayer::panGains (0.5f, Law::decibels);
            expectWithinAbsoluteError (power.first, 0.7071f, 0.001f, "equal power: the middle is 3 dB down in each ear");
            expectWithinAbsoluteError (linear.first, 0.5f, 0.001f, "linear: 6 dB down");
            expectWithinAbsoluteError (decibels.first, 0.7071f, 0.001f);
            expectWithinAbsoluteError (power.first, power.second, 1.0e-6f);
            expect (CalibrationPlayer::panGains (0.0f, Law::linear) == std::pair<float, float> (1.0f, 0.0f));
            for (float pan : { 0.0f, 0.2f, 0.9f })
            {
                const auto gains = CalibrationPlayer::panGains (pan, Law::decibels);
                expectWithinAbsoluteError (gains.first * gains.first + gains.second * gains.second, 1.0f, 1.0e-4f, "as loud all the way across");
                expectWithinAbsoluteError (juce::Decibels::gainToDecibels (gains.second / gains.first), (2.0f * pan - 1.0f) * 30.0f, 0.01f,
                                           "the same number of dB between the ears for every step");
            }

            // What plays: the grid's left column, with the dB law, is still faintly in the right ear
            auto rightOverLeft = [] (Law law, Spacing spacing, int column)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setPanLaw (law);
                player.setPanSpacing (spacing);
                player.setGrid (1, 5);
                player.setSelection ({ column });
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * sampleRate));
                buffer.clear();
                player.process (buffer);
                return buffer.getRMSLevel (1, 0, buffer.getNumSamples()) / std::max (1.0e-9f, buffer.getRMSLevel (0, 0, buffer.getNumSamples()));
            };
            expectLessThan (rightOverLeft (Law::power, Spacing::even, 0), 1.0e-4f, "hard left, usually");
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (rightOverLeft (Law::decibels, Spacing::even, 0)), -30.0f, 0.2f);
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (rightOverLeft (Law::decibels, Spacing::even, 1)), -15.0f, 0.2f, "the second of five is halfway out");
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (rightOverLeft (Law::decibels, Spacing::centre, 1)), -7.5f, 0.2f, "or a quarter, bunched to the middle");

            // Kept with the other calibration settings
            CabinEqAudioProcessor processor;
            CalibrationSettings::setPanLaw (processor.parameters.state, processor.getCalibration(), Law::linear);
            CalibrationSettings::setPanSpacing (processor.parameters.state, processor.getCalibration(), Spacing::sides);
            processor.getCalibration().setPanLaw (Law::power);
            processor.getCalibration().setPanSpacing (Spacing::even);
            CalibrationSettings::apply (processor.parameters.state, processor.getCalibration());
            expect (processor.getCalibration().getPanLaw() == Law::linear && processor.getCalibration().getPanSpacing() == Spacing::sides);
        }

        beginTest ("Depth goes round all the positions several times, a level louder each time round");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
                player.setTopEdge (CalibrationPlayer::TopEdge::fixed); // its height as a low cut, up to the top
            player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (1, 2);
            player.setDepth (3);
            player.setReleaseMs (100.0f); // each burst is gone before the next, so they can be measured apart
            player.setRate (1.0f / 0.3f);
            player.setPlaying (true);

            std::vector<int> positions;
            std::vector<float> levels;
            for (int burst = 0; burst < 7; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.3 * sampleRate));
                buffer.clear();
                player.process (buffer);
                positions.push_back (player.getCurrentPosition());
                const int length = (int) (0.05 * sampleRate);
                levels.push_back (juce::Decibels::gainToDecibels (std::max (buffer.getRMSLevel (0, 0, length), buffer.getRMSLevel (1, 0, length))));
            }
            expect (positions == std::vector<int> { 0, 1, 0, 1, 0, 1, 0 }, "every position, then every position again");
            expectWithinAbsoluteError (levels[1] - levels[0], 0.0f, 3.0f, "the first time round, both are at the floor");
            expectWithinAbsoluteError (levels[2] - levels[0], 10.0f, 3.0f, "the second time round is 10 dB louder");
            expectWithinAbsoluteError (levels[4] - levels[2], 10.0f, 3.0f, "and the third another 10 dB");
            expectWithinAbsoluteError (levels[6] - levels[0], 0.0f, 3.0f, "then it starts again from the floor");
        }

        beginTest ("Depth goes a row at a time, and repeats play the row again at each level before it goes up");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
                player.setTopEdge (CalibrationPlayer::TopEdge::fixed); // its height as a low cut, up to the top
            player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (2, 2);
            player.setDepth (2);
            player.setDepthRepeats (2);
            player.setFloorDb (-12.0f);
            player.setSlope (3.0f);    // pink, on pink's line: both rows are made as loud as each other
            player.setTopLine (3.0f);
            player.setReleaseMs (100.0f); // each burst is gone before the next
            player.setRate (1.0f / 0.3f);
            player.setPlaying (true);

            std::vector<int> positions;
            std::vector<float> levels;
            for (int burst = 0; burst < 17; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.3 * sampleRate));
                buffer.clear();
                player.process (buffer);
                positions.push_back (player.getCurrentPosition());
                const int length = (int) (0.05 * sampleRate);
                levels.push_back (juce::Decibels::gainToDecibels (std::max (buffer.getRMSLevel (0, 0, length), buffer.getRMSLevel (1, 0, length))));
            }
            expect (positions == std::vector<int> { 0, 1, 0, 1, 0, 1, 0, 1, 2, 3, 2, 3, 2, 3, 2, 3, 0 },
                    "the top row four times (two levels, twice each), then the bottom row four times, then the top again");
            expectWithinAbsoluteError (levels[2] - levels[0], 0.0f, 3.0f, "its repeat is at the same level");
            expectWithinAbsoluteError (levels[4] - levels[0], 12.0f, 3.0f, "then it's a level louder");
            expectWithinAbsoluteError (levels[6] - levels[4], 0.0f, 3.0f, "twice");
            expectWithinAbsoluteError (levels[10] - levels[8], 0.0f, 3.0f, "the next row starts again from the floor, twice");
            expectWithinAbsoluteError (levels[12] - levels[8], 12.0f, 3.0f, "then louder");

            // With just one dot of the bottom row picked out, that's the row
            player.setSelection ({ 3 });
            juce::AudioBuffer<float> buffer (2, (int) (0.3 * sampleRate));
            for (int burst = 0; burst < 3; ++burst)
            {
                buffer.clear();
                player.process (buffer);
                expectEquals (player.getCurrentPosition(), 3);
            }

            CalibrationPlayer fresh;
            expectWithinAbsoluteError (fresh.getSlope(), 4.5f, 0.001f, "left alone, the noise falls 4.5 dB an octave");
            expectWithinAbsoluteError (fresh.getTopLine(), 4.5f, 0.001f, "and so do the bursts' bottom edges");
        }

        beginTest ("The grid goes up to 12 rows of 18, and any of them can be picked out");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (99, 99);
            expectEquals (CalibrationPlayer::maxRows, 12);
            expectEquals (CalibrationPlayer::maxColumns, 18);

            // The very last dot, and one from each stretch of the selection's bits
            const std::set<int> picked { 5, 70, 130, 12 * 18 - 1 };
            player.setSelection (picked);
            expect (player.getSelection() == picked);
            expect (player.isSelected (215) && ! player.isSelected (214));

            player.setRate (CalibrationPlayer::maxRate);
            player.setPlaying (true);
            std::set<int> played;
            juce::AudioBuffer<float> buffer (2, (int) (sampleRate / CalibrationPlayer::maxRate));
            for (int burst = 0; burst < 8; ++burst)
            {
                buffer.clear();
                player.process (buffer);
                played.insert (player.getCurrentPosition());
            }
            expect (played == picked, "only the picked ones play, all the way to the last");
        }

        beginTest ("The depth can work on each dot, each row, each column, or the whole cycle");
        {
            using Unit = CalibrationPlayer::DepthUnit;
            // A 2 x 2 grid, two levels. Returns the order, and which bursts were the loud ones.
            auto play = [this] (Unit unit, int repeats, int bursts)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setGrid (2, 2);
                player.setDepth (2);
                player.setDepthRepeats (repeats);
                player.setDepthUnit (unit);
                player.setFloorDb (-12.0f);
                player.setSlope (3.0f); // pink, on pink's line: every dot is made as loud as the others
                player.setTopLine (3.0f);
                player.setReleaseMs (100.0f);
                player.setRate (1.0f / 0.3f);
                player.setPlaying (true);

                std::vector<int> positions;
                std::vector<float> levels;
                for (int burst = 0; burst < bursts; ++burst)
                {
                    juce::AudioBuffer<float> buffer (2, (int) (0.3 * sampleRate));
                    buffer.clear();
                    player.process (buffer);
                    positions.push_back (player.getCurrentPosition());
                    const int length = (int) (0.05 * sampleRate);
                    levels.push_back (juce::Decibels::gainToDecibels (std::max (buffer.getRMSLevel (0, 0, length), buffer.getRMSLevel (1, 0, length))));
                }
                const float loudest = *std::max_element (levels.begin(), levels.end());
                std::vector<bool> loud;
                for (float level : levels)
                    loud.push_back (level > loudest - 6.0f);
                return std::pair { positions, loud };
            };

            auto [dots, dotsLoud] = play (Unit::dot, 1, 9);
            expect (dots == std::vector<int> { 0, 0, 1, 1, 2, 2, 3, 3, 0 }, "dot: each dot at both levels before the next dot");
            expect (dotsLoud == std::vector<bool> { false, true, false, true, false, true, false, true, false });

            auto [rows, rowsLoud] = play (Unit::row, 1, 9);
            expect (rows == std::vector<int> { 0, 1, 0, 1, 2, 3, 2, 3, 0 }, "row: each row at both levels before the next row");
            expect (rowsLoud == std::vector<bool> { false, false, true, true, false, false, true, true, false });

            auto [columns, columnsLoud] = play (Unit::column, 1, 9);
            expect (columns == std::vector<int> { 0, 2, 0, 2, 1, 3, 1, 3, 0 }, "column: down each column, at both levels before the next column");
            expect (columnsLoud == std::vector<bool> { false, false, true, true, false, false, true, true, false });

            auto [cycle, cycleLoud] = play (Unit::cycle, 1, 9);
            expect (cycle == std::vector<int> { 0, 1, 2, 3, 0, 1, 2, 3, 0 }, "cycle: every dot at one level, then every dot at the next");
            expect (cycleLoud == std::vector<bool> { false, false, false, false, true, true, true, true, false });

            auto [dotsTwice, dotsTwiceLoud] = play (Unit::dot, 2, 6);
            expect (dotsTwice == std::vector<int> { 0, 0, 0, 0, 1, 1 }, "dot, with two repeats: twice at each level");
            expect (dotsTwiceLoud == std::vector<bool> { false, false, true, true, false, false });

            auto [cycleTwice, cycleTwiceLoud] = play (Unit::cycle, 2, 12);
            expect (cycleTwice == std::vector<int> { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3 }, "cycle, with two repeats: twice round at each level");
            expect (! cycleTwiceLoud[7] && cycleTwiceLoud[8], "and only then louder");
        }

        beginTest ("The floor sets the quietest time round; the rest climb evenly from there to full level");
        {
            auto levelsWith = [this] (int depth, float floorDb)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setGrid (1, 1);
                player.setDepth (depth);
                player.setFloorDb (floorDb);
                player.setReleaseMs (100.0f); // each burst is gone before the next, so they can be measured apart
                player.setRate (1.0f / 0.3f);
                player.setPlaying (true);

                std::vector<float> levels;
                for (int burst = 0; burst < depth; ++burst)
                {
                    juce::AudioBuffer<float> buffer (2, (int) (0.3 * sampleRate));
                    buffer.clear();
                    player.process (buffer);
                    levels.push_back (juce::Decibels::gainToDecibels (buffer.getRMSLevel (0, 0, (int) (0.05 * sampleRate))));
                }
                return levels;
            };

            auto levels = levelsWith (3, -30.0f);
            expectWithinAbsoluteError (levels[2] - levels[0], 30.0f, 3.0f, "the first is the floor: 30 dB under the last");
            expectWithinAbsoluteError (levels[1] - levels[0], 15.0f, 3.0f, "the middle one is halfway");

            levels = levelsWith (2, -40.0f);
            expectWithinAbsoluteError (levels[1] - levels[0], 40.0f, 3.0f, "two plays: the floor, then full level");

            const float alone = levelsWith (1, -40.0f)[0];
            expectWithinAbsoluteError (alone, levelsWith (1, 0.0f)[0], 3.0f, "with a depth of one there's no run, so the floor does nothing");
        }

        beginTest ("Speed sets how often bursts come");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (1, 12);
            player.setRate (4.0f);
            player.setPlaying (true);
            juce::AudioBuffer<float> buffer (2, (int) (2.0 * sampleRate) - 10);
            buffer.clear();
            player.process (buffer);
            expectEquals (player.getCurrentPosition(), 7, "8 bursts in 2 s at 4 per second");
        }

        beginTest ("Release sets how long a burst rings, and 0 ms leaves just the attack");
        {
            // How long after a single burst starts the output is last above -60 dB of its peak
            auto ringSeconds = [this] (float releaseMs)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setGrid (1, 1);
                player.setRate (CalibrationPlayer::minRate); // one burst, then 2 s of nothing
                player.setReleaseMs (releaseMs);
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) (1.9 * sampleRate));
                buffer.clear();
                player.process (buffer);

                // Noise is jumpy, so compare 2 ms RMS windows against the loudest one
                const int window = (int) (0.002 * sampleRate);
                std::vector<float> rms;
                for (int start = 0; start + window <= buffer.getNumSamples(); start += window)
                    rms.push_back (buffer.getRMSLevel (0, start, window));
                const float peak = *std::max_element (rms.begin(), rms.end());
                expectGreaterThan (peak, 0.0f);
                int last = 0;
                for (int i = 0; i < (int) rms.size(); ++i)
                    if (rms[(size_t) i] > peak * 0.001f)
                        last = i;
                return (float) ((last + 1) * window / sampleRate);
            };

            expectLessThan (ringSeconds (0.0f), 0.012f, "0 ms: the 4 ms attack, then gone");
            expectWithinAbsoluteError (ringSeconds (300.0f), 0.3f, 0.08f);
            expectWithinAbsoluteError (ringSeconds (1500.0f), 1.5f, 0.3f);
        }

        beginTest ("Attack sets how long a burst takes to reach full level");
        {
            // When a single burst's 2 ms RMS first gets within 3 dB of its loudest
            auto riseSeconds = [this] (float attackMs)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setTopEdge (CalibrationPlayer::TopEdge::fixed); // its height as a low cut, up to the top
                player.setMode (CalibrationPlayer::Mode::grid);
                player.setGrid (1, 1);
                player.setRate (CalibrationPlayer::minRate);
                player.setAttackMs (attackMs);
                player.setReleaseMs (CalibrationPlayer::maxReleaseMs); // a slow fade, so the peak is where the attack ends
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) (0.6 * sampleRate));
                buffer.clear();
                player.process (buffer);

                const int window = (int) (0.002 * sampleRate);
                std::vector<float> rms;
                for (int start = 0; start + window <= buffer.getNumSamples(); start += window)
                    rms.push_back (buffer.getRMSLevel (0, start, window));
                // Smooth over 5 windows: noise is jumpy
                std::vector<float> smooth (rms.size());
                for (size_t i = 0; i < rms.size(); ++i)
                {
                    float sum = 0.0f; int n = 0;
                    for (size_t j = i >= 2 ? i - 2 : 0; j < std::min (rms.size(), i + 3); ++j) { sum += rms[j]; ++n; }
                    smooth[i] = sum / (float) n;
                }
                const float peak = *std::max_element (smooth.begin(), smooth.end());
                for (size_t i = 0; i < smooth.size(); ++i)
                    if (smooth[i] > peak * 0.7f)
                        return (float) ((double) (i * (size_t) window) / sampleRate);
                return -1.0f;
            };

            expectLessThan (riseSeconds (0.0f), 0.01f, "0 ms: full level straight away");
            const float soft = riseSeconds (100.0f);
            expectGreaterThan (soft, 0.04f, "100 ms: it takes a while to come up");
            expectLessThan (soft, 0.11f);
        }

        beginTest ("Spots mode plays each spot in turn, across the pan range");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::spots);
            player.setSpotCount (2);
            player.setSpot (0, 500.0f);
            player.setSpot (1, 3000.0f);
            player.setPanRange (-1.0f, -1.0f); // hard left
            player.setRate (1.0f / 0.3f);
            player.setPlaying (true);

            juce::AudioBuffer<float> buffer (2, (int) (0.25 * sampleRate));
            buffer.clear();
            player.process (buffer);
            expectEquals (player.getCurrentPosition(), 0);
            expectLessThan (buffer.getRMSLevel (1, 0, buffer.getNumSamples()), 1.0e-4f, "spot A is all in the left ear");

            std::vector<int> heard;
            for (int burst = 0; burst < 3; ++burst)
            {
                juce::AudioBuffer<float> more (2, (int) (0.3 * sampleRate));
                more.clear();
                player.process (more);
                heard.push_back (player.getCurrentPosition());
            }
            expect (heard == std::vector<int> { 1, 0, 1 }, "it goes back and forth between the two");
        }

        beginTest ("Pan steps sweep each spot across the range, and a spot goes through its depth levels before the next spot");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::spots);
            player.setSpotCount (2);
            player.setPanRange (-1.0f, 1.0f);
            player.setPanSteps (3);
            player.setDepth (2);
            player.setFloorDb (-10.0f);
            player.setReleaseMs (100.0f); // each burst is gone before the next
            player.setRate (1.0f / 0.3f);
            player.setPlaying (true);

            std::vector<int> positions;
            std::vector<float> lefts, rights, levels;
            for (int burst = 0; burst < 13; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.3 * sampleRate));
                buffer.clear();
                player.process (buffer);
                positions.push_back (player.getCurrentPosition());
                const int start = (int) (0.005 * sampleRate), length = (int) (0.04 * sampleRate);
                lefts.push_back (buffer.getRMSLevel (0, start, length));
                rights.push_back (buffer.getRMSLevel (1, start, length));
                levels.push_back (juce::Decibels::gainToDecibels (std::max (lefts.back(), rights.back())));
            }

            expect (positions == std::vector<int> { 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0 }, "A across its three pans, twice (once for each level), then B the same");
            expectGreaterThan (lefts[0], rights[0] * 10.0f, "it starts on the left");
            expectWithinAbsoluteError (lefts[1] / rights[1], 1.0f, 0.5f, "the middle step is in the centre");
            expectGreaterThan (rights[2], lefts[2] * 10.0f, "and ends on the right");
            expectWithinAbsoluteError (levels[2] - levels[0], 0.0f, 3.0f, "the first time across, every pan is at the floor");
            expectWithinAbsoluteError (levels[3] - levels[0], 10.0f, 3.0f, "the second time across is louder");
            expectWithinAbsoluteError (levels[9] - levels[6], 10.0f, 3.0f, "and B does the same");
            expectWithinAbsoluteError (levels[12] - levels[0], 0.0f, 3.0f, "then A starts again from the floor");
        }

        beginTest ("Each spot plays from its frequency all the way up");
        {
            // How much of the first burst (spot A's) gets through a steep filter at `cut`
            auto measure = [] (float spotA, float spotB, Band::Shape shape, float cut)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::spots);
                player.setSpotCount (2);
                player.setSpot (0, spotA);
                player.setSpot (1, spotB);
                player.setRate (0.5f); // just the one burst in the second we listen to
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, (int) sampleRate);
                buffer.clear();
                player.process (buffer);

                FilterChain filter;
                filter.prepare (sampleRate);
                std::vector<Band> cuts;
                for (int i = 0; i < 4; ++i)
                    cuts.push_back (Band::withQ (i, cut, 0.0f, 0.7071f, Band::Type::both, shape));
                filter.setBands (cuts);
                filter.reset();
                juce::dsp::AudioBlock<float> block (buffer);
                filter.process (block);
                return buffer.getRMSLevel (0, 0, buffer.getNumSamples());
            };

            // A at 500 Hz, with B at 3 kHz above it, still has plenty above 6 kHz...
            const float above = measure (500.0f, 3000.0f, Band::Shape::lowCut, 6000.0f);
            expectGreaterThan (above, 1.0e-3f, "it goes past the spot above it");
            // ...and next to nothing below 150 Hz
            expectLessThan (measure (500.0f, 3000.0f, Band::Shape::highCut, 150.0f) * 50.0f, above, "and its low cut still works");
        }

        beginTest ("The noise's slope and top line are set separately: how fast a burst falls away, and how fast their bottom edges do");
        {
            // The power of a stretch of bursts in the octave around a frequency, in dB. `spot` is the bursts'
            // low cut (0 for none).
            auto octavePower = [this] (float slope, float topLine, float spot, std::vector<float> centres)
            {
                CalibrationPlayer player;
                player.prepare (sampleRate);
                player.setMode (CalibrationPlayer::Mode::spots);
                player.setSpotCount (1);
                player.setSpot (0, spot);
                player.setSlope (slope);
                player.setTopLine (topLine);
                player.setRate (CalibrationPlayer::maxRate); // dense, so there's plenty to measure
                player.setPlaying (true);

                const int order = 17, size = 1 << order;
                juce::AudioBuffer<float> buffer (2, size);
                buffer.clear();
                player.process (buffer);

                juce::dsp::FFT fft (order);
                std::vector<float> data ((size_t) size * 2, 0.0f);
                std::copy_n (buffer.getReadPointer (0), size, data.begin());
                fft.performFrequencyOnlyForwardTransform (data.data());

                std::vector<float> powers;
                for (float centre : centres)
                {
                    double power = 0.0;
                    const int low = (int) (centre / std::sqrt (2.0f) * size / sampleRate), high = (int) (centre * std::sqrt (2.0f) * size / sampleRate);
                    for (int bin = low; bin < high; ++bin)
                        power += (double) data[(size_t) bin] * data[(size_t) bin];
                    powers.push_back ((float) (10.0 * std::log10 (power)));
                }
                return powers;
            };
            auto octaves = [] (float from, float to) { return std::log2 (to / from); };

            // The slope, with no low cut: pink has the same power in each octave; steeper loses the difference, from level at 20 Hz
            const auto pink = octavePower (3.0f, 3.0f, 0.0f, { 250.0f, 4000.0f });
            expectWithinAbsoluteError (pink[0] - pink[1], 0.0f, 1.5f, "a slope of 3 is pink: 250 Hz and 4 kHz octaves are as strong");
            for (float slope : { 4.5f, 6.0f, 7.5f })
            {
                const auto tilted = octavePower (slope, 3.0f, 0.0f, { 250.0f, 4000.0f });
                expectWithinAbsoluteError (tilted[0] - tilted[1], (slope - 3.0f) * 4.0f, 2.0f, "four octaves up, it's down by four times what the slope is over pink's");
                expectWithinAbsoluteError (tilted[0] - pink[0], -(slope - 3.0f) * octaves (20.0f, 250.0f), 1.5f, "and it's level with pink at 20 Hz");
            }

            // The top line: how much further under a pink burst's a burst's bottom edge is, for bursts from 4 kHz
            // against bursts from 500 Hz. Three octaves apart, so three times what the top line is over pink's,
            // whatever the slope: shallower than it, the same, or steeper.
            auto edgeUnderPink = [&] (float slope, float topLine, float spot)
            {
                const std::vector<float> justAbove { spot * 1.75f };
                return octavePower (slope, topLine, spot, justAbove)[0] - octavePower (3.0f, 3.0f, spot, justAbove)[0];
            };
            for (auto [slope, topLine] : { std::pair { 4.5f, 3.0f }, std::pair { 7.5f, 3.0f }, std::pair { 4.5f, 4.5f }, std::pair { 6.0f, 4.5f },
                                           std::pair { 9.0f, 6.0f }, std::pair { 4.5f, 6.0f }, std::pair { 3.0f, 4.5f } })
                expectWithinAbsoluteError (edgeUnderPink (slope, topLine, 4000.0f) - edgeUnderPink (slope, topLine, 500.0f), -(topLine - 3.0f) * 3.0f, 1.5f,
                                           "slope " + juce::String (slope) + ", top line " + juce::String (topLine));

            // A slope of 4.5 on pink's top line: just above its bottom edge, a burst from 2 kHz is about as strong as a pink one
            expectWithinAbsoluteError (edgeUnderPink (4.5f, 3.0f, 2000.0f), -1.5f * octaves (2000.0f, 3500.0f), 1.5f, "on pink's line, it starts as strong as pink");

            CalibrationPlayer limits;
            limits.setSlope (1.0f);
            limits.setTopLine (20.0f);
            expectWithinAbsoluteError (limits.getSlope(), 3.0f, 0.001f, "the slope is no shallower than pink");
            expectWithinAbsoluteError (limits.getTopLine(), 12.0f, 0.001f, "and neither goes past 12 dB an octave");
        }

        beginTest ("Square mode plays a square of dots in reading order: across is pan, up is the low cut");
        {
            using Square = CalibrationPlayer::Square;
            const Square square { 3, 0.5f, 0.5f, 0.4f, 0.6f };
            expectWithinAbsoluteError (square.dot (0).x, 0.3f, 0.001f, "the first is the top left");
            expectWithinAbsoluteError (square.dot (0).y, 0.8f, 0.001f);
            expectWithinAbsoluteError (square.dot (4).x, 0.5f, 0.001f, "the middle one is its centre");
            expectWithinAbsoluteError (square.dot (4).y, 0.5f, 0.001f);
            expectWithinAbsoluteError (square.dot (8).x, 0.7f, 0.001f, "the last is the bottom right");
            expectWithinAbsoluteError (square.dot (8).y, 0.2f, 0.001f);
            expectWithinAbsoluteError ((float) Square::cutoffAt (0.0f), 20.0f, 0.01f, "the bottom of the field is 20 Hz: no cut");
            expectWithinAbsoluteError ((float) Square::cutoffAt (0.5f), 632.5f, 1.0f, "halfway up is halfway in octaves");
            expectWithinAbsoluteError ((float) Square::cutoffAt (1.0f), 20000.0f, 1.0f);

            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::square);
            player.setSquare ({ 2, 0.5f, 0.5f, 0.8f, 0.5f });
            player.setReleaseMs (100.0f);
            player.setRate (1.0f / 0.3f);
            player.setPlaying (true);

            std::vector<int> positions;
            std::vector<float> lefts, rights;
            for (int burst = 0; burst < 5; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.3 * sampleRate));
                buffer.clear();
                player.process (buffer);
                positions.push_back (player.getCurrentPosition());
                lefts.push_back (buffer.getRMSLevel (0, 0, (int) (0.05 * sampleRate)));
                rights.push_back (buffer.getRMSLevel (1, 0, (int) (0.05 * sampleRate)));
            }
            expect (positions == std::vector<int> { 0, 1, 2, 3, 0 }, "its four dots, then round again");
            expectGreaterThan (lefts[0], rights[0] * 3.0f, "the top left dot is on the left");
            expectGreaterThan (rights[1], lefts[1] * 3.0f, "the top right one on the right");
            expectGreaterThan (lefts[2], rights[2] * 3.0f, "then the bottom left");

            // It can't be dragged off the field, or made too small to see
            player.setSquare ({ 7, -1.0f, 2.0f, 0.5f, 0.001f });
            const auto kept = player.getSquare();
            expectEquals (kept.size, 3);
            expectWithinAbsoluteError (kept.x, 0.25f, 0.001f);
            expectWithinAbsoluteError (kept.height, CalibrationPlayer::minSquareSide, 0.001f);
            expectWithinAbsoluteError (kept.y, 1.0f - kept.height * 0.5f, 0.001f);
        }

        beginTest ("Clicking a position repeats just it");
        {
            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::grid);
            player.setGrid (3, 5);
            player.setSelection ({ 14 }); // bottom right
            player.setPlaying (true);
            juce::AudioBuffer<float> buffer (2, (int) (1.0 * sampleRate));
            buffer.clear();
            player.process (buffer);
            expectEquals (player.getCurrentPosition(), 14);
            expectLessThan (buffer.getRMSLevel (0, 0, buffer.getNumSamples()), 1.0e-4f, "the right column is all in the right ear");
        }

        beginTest ("Nothing plays until it's started");
        {
            CabinEqAudioProcessor processor;
            processor.setPlayConfigDetails (2, 2, sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);
            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::MidiBuffer midi;
            float peak = 0.0f;
            for (int block = 0; block < 20; ++block)
            {
                buffer.clear();
                processor.processBlock (buffer, midi);
                peak = std::max (peak, buffer.getMagnitude (0, blockSize));
            }
            expectEquals (peak, 0.0f);

            processor.getCalibration().setPlaying (true);
            buffer.clear();
            processor.processBlock (buffer, midi);
            processor.processBlock (buffer, midi);
            expectGreaterThan (buffer.getMagnitude (0, blockSize), 0.0f, "and then it plays, through the processor");
        }
    }
};

//==============================================================================
class CalibrationPanelTests : public juce::UnitTest
{
public:
    CalibrationPanelTests() : juce::UnitTest ("Calibration grid", "CabinEQ") {}

    void runTest() override
    {
        beginTest ("Arrow keys move the selection, Shift+arrow grows it, and the edges stop it");
        CabinEqAudioProcessor processor;
        processor.parameters.state.setProperty (CalibrationSettings::idMode, (int) CalibrationPlayer::Mode::grid, nullptr);
        CalibrationPanel panel (processor);
        panel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
        auto& player = processor.getCalibration();
        player.setGrid (3, 5);

        auto press = [&panel] (int key, juce::ModifierKeys mods = {}) { panel.keyPressed (juce::KeyPress (key, mods, 0)); };

        press (juce::KeyPress::rightKey); // nothing selected: starts at the top left
        expect (player.getSelection() == std::set<int> { 0 });
        press (juce::KeyPress::rightKey);
        press (juce::KeyPress::downKey);
        expect (player.getSelection() == std::set<int> { 6 }, "moved right then down");
        press (juce::KeyPress::rightKey, juce::ModifierKeys::shiftModifier);
        expect (player.getSelection() == std::set<int> { 6, 7 }, "shift+right added the next one");
        for (int i = 0; i < 5; ++i)
            press (juce::KeyPress::rightKey);
        expect (player.getSelection() == std::set<int> { 8, 9 }, "the pair moved right until it hit the edge");
        expect (player.isPlaying(), "and it started playing");
        panel.stop();

        beginTest ("Clicks turn grid positions on and off, and a second layer behind plays after the front, quieter");
        {
            player.setSelection ({});
            const auto field = panel.getFieldArea().toFloat();
            auto click = [&panel, field] (int row, int column)
            {
                const juce::Point<float> at (field.getX() + field.getWidth() * ((float) column + 0.5f) / 5.0f, field.getY() + field.getHeight() * ((float) row + 0.5f) / 3.0f);
                const auto event = juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                     &panel, &panel, juce::Time::getCurrentTime(), at, juce::Time::getCurrentTime(), 1, false);
                panel.mouseDown (event);
                panel.mouseUp (event);
            };
            click (0, 1);
            click (1, 2);
            expect (player.getSelection() == std::set<int> { 1, 7 }, "a second click adds, rather than starting over");
            click (0, 1);
            expect (player.getSelection() == std::set<int> { 7 }, "and clicking one that's on turns it off");

            juce::TextButton* threeD = nullptr, * back = nullptr;
            for (auto* child : panel.getChildren())
                if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->isVisible() && button->getButtonText() == "3D")
                    threeD = button;
            expect (threeD != nullptr, "3D is there on the grid");
            if (threeD != nullptr)
            {
                threeD->onClick();
                expect (player.isGridBackOn() && (bool) processor.parameters.state.getProperty (CalibrationSettings::idGridBackOn), "on, and kept");
                for (auto* child : panel.getChildren())
                    if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->isVisible() && button->getButtonText() == "Back")
                        back = button;
                expect (back != nullptr, "with Front and Back to pick");
                if (back != nullptr)
                {
                    back->onClick();
                    click (1, 2);
                    expect (player.getSelection() == std::set<int> { 7, 22 }, "clicking on the back layer picks its own position");
                }
                threeD->onClick();
            }
            player.setSelection ({});
        }

        beginTest ("Symmetry: four dots centred on the middle, mirrored, any one dragged and the others following");
        {
            CalibrationPlayer mirrored;
            mirrored.prepare (48000.0);
            mirrored.setMode (CalibrationPlayer::Mode::square);
            mirrored.setSquare ({ 3, 0.2f, 0.3f, 0.2f, 0.2f }); // Drag's own square, which Symmetry leaves alone
            mirrored.setSymmetryOn (true);
            mirrored.setSymmetry (0.4f, 0.6f);
            const auto square = mirrored.getMovingSquare();
            expectWithinAbsoluteError (square.dot (0).x, 0.3f, 0.001f);
            expectWithinAbsoluteError (square.dot (0).y, 0.8f, 0.001f);
            expectWithinAbsoluteError (square.dot (3).x, 0.7f, 0.001f);
            expectWithinAbsoluteError (square.dot (3).y, 0.2f, 0.001f);
            mirrored.setDepthUnit (CalibrationPlayer::DepthUnit::dot);
            mirrored.setDepthRepeats (1);
            mirrored.setReleaseMs (50.0f);
            mirrored.setRate (1.0f / 0.2f);
            mirrored.setPlaying (true);
            std::vector<int> positions;
            for (int burst = 0; burst < 5; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                buffer.clear();
                mirrored.process (buffer);
                positions.push_back (mirrored.getCurrentPosition());
            }
            expect (positions == std::vector<int> { 0, 1, 2, 3, 0 }, "its four dots in turn, as if picked on a grid");
            // Two groups: the left one anywhere, its mirror on the right, played a dot and then its twin
            mirrored.setPlaying (false);
            mirrored.setSymmetryGroups (2);
            mirrored.setSymmetryPair (0.2f, 0.6f, 0.2f, 0.4f);
            expectWithinAbsoluteError (mirrored.symmetryDot (0).x, 0.1f, 0.001f);
            expectWithinAbsoluteError (mirrored.symmetryDot (1).x, 0.9f, 0.001f, "its twin, mirrored");
            expectWithinAbsoluteError (mirrored.symmetryDot (1).y, 0.8f, 0.001f, "at the same height");
            expectWithinAbsoluteError (mirrored.symmetryDot (7).x, 0.7f, 0.001f, "the left group's bottom right's twin");
            mirrored.setPlaying (true);
            positions.clear();
            for (int burst = 0; burst < 9; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                buffer.clear();
                mirrored.process (buffer);
                positions.push_back (mirrored.getCurrentPosition());
            }
            {
                juce::String got;
                for (int p : positions) got << p << " ";
                bool inOrder = true; // from wherever it had got to
                for (size_t i = 1; i < positions.size(); ++i)
                    inOrder = inOrder && positions[i] == (positions[i - 1] + 1) % 8;
                expect (inOrder, "all eight, in mirrored pairs: " + got);
            }
            mirrored.setSymmetryPair (0.9f, 0.5f, 0.2f, 0.2f);
            expectWithinAbsoluteError (mirrored.getSymmetryPairSquare().x, 0.5f, 0.001f, "the left group's centre stays on the left");
            // Radial: evenly round a circle about the middle, played round it
            mirrored.setSymmetryGroups (3);
            mirrored.setRadial (4, 0.3f, juce::MathConstants<float>::halfPi);
            expectWithinAbsoluteError (mirrored.symmetryDot (0).y, 0.8f, 0.001f, "the first at the top");
            expectWithinAbsoluteError (mirrored.symmetryDot (1).x, 0.8f, 0.001f, "the next clockwise, on the right");
            expectWithinAbsoluteError (mirrored.symmetryDot (2).y, 0.2f, 0.001f);
            expectWithinAbsoluteError (mirrored.symmetryDot (3).x, 0.2f, 0.001f);
            mirrored.setRadial (20, 0.9f, 0.0f);
            expectEquals (mirrored.getRadialCount(), CalibrationPlayer::maxRadialCount);
            expectWithinAbsoluteError (mirrored.getRadialRadius(), 0.5f, 0.001f, "kept on the field");
            mirrored.setRadial (5, 0.3f, 0.0f);
            positions.clear();
            for (int burst = 0; burst < 6; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                buffer.clear();
                mirrored.process (buffer);
                positions.push_back (mirrored.getCurrentPosition());
            }
            bool round = true;
            for (size_t i = 1; i < positions.size(); ++i)
                round = round && positions[i] == (positions[i - 1] + 1) % 5;
            expect (round, "round the circle in turn");
            mirrored.setConstant (true);
            {
                juce::AudioBuffer<float> buffer (2, 4800);
                buffer.clear();
                mirrored.process (buffer);
                for (int dot = 0; dot < 5; ++dot)
                    expect (mirrored.isHeld (dot), "held, every one");
            }
            mirrored.setConstant (false);

            // The line: one more dot on the centre line once a cycle, after the others, a step further each time
            mirrored.setRadial (3, 0.3f, 0.0f);
            mirrored.setSymmetryLineRange (0.2f, 0.4f);
            mirrored.setSymmetryLineStep (0.15f);
            mirrored.setSymmetryLineOn (true);
            positions.clear();
            std::vector<float> lineHeights;
            for (int burst = 0; burst < 17; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                buffer.clear();
                mirrored.process (buffer);
                positions.push_back (mirrored.getCurrentPosition());
                if (positions.back() == 3)
                    lineHeights.push_back (mirrored.getSymmetryLineY());
            }
            {
                juce::String got;
                for (int p : positions) got << p << " ";
                int lines = 0;
                bool afterLast = true;
                for (size_t i = 0; i < positions.size(); ++i)
                    if (positions[i] == 3)
                    {
                        ++lines;
                        afterLast = afterLast && i > 0 && positions[i - 1] == 2 && (i + 1 >= positions.size() || positions[i + 1] == 0);
                    }
                expectGreaterOrEqual (lines, 3, "once a cycle: " + got);
                expect (afterLast, "after the last dot, before the first: " + got);
            }
            // From 0.2, 0.15 a time, turning back at the ends: 0.35, then 0.4 - 0.1 = 0.3, then 0.15 past 0.2 by 0.05, so 0.25
            expect (lineHeights.size() >= 3);
            if (lineHeights.size() >= 3)
            {
                expectWithinAbsoluteError (lineHeights[0], 0.35f, 0.001f, "a step up");
                expectWithinAbsoluteError (lineHeights[1], 0.3f, 0.001f, "turned back at the top");
                expectWithinAbsoluteError (lineHeights[2], 0.25f, 0.001f, "and turned again at the bottom");
            }
            // Across: the same, left and right along the horizontal centre line
            mirrored.setSymmetryLineAcross (true);
            expectWithinAbsoluteError (mirrored.symmetryLinePoint (0.3f).x, 0.3f, 0.001f);
            expectWithinAbsoluteError (mirrored.symmetryLinePoint (0.3f).y, 0.5f, 0.001f, "on the horizontal centre line");
            mirrored.setSymmetryLineOffset (0.7f);
            expectWithinAbsoluteError (mirrored.symmetryLinePoint (0.3f).y, 0.7f, 0.001f, "moved up, still across");
            mirrored.setSymmetryLineAcross (false);
            expectWithinAbsoluteError (mirrored.symmetryLinePoint (0.3f).x, 0.7f, 0.001f, "and upright, moved right");
            mirrored.setSymmetryLineOffset (0.5f);
            expectWithinAbsoluteError (mirrored.symmetryLinePoint (0.3f).x, 0.5f, 0.001f);

            // Tilted a quarter turn about its middle: upright from 0.1 to 0.9 becomes level, its top end on the left
            mirrored.setSymmetryLineRange (0.1f, 0.9f);
            mirrored.setSymmetryLineTilt (juce::MathConstants<float>::halfPi);
            expectWithinAbsoluteError (mirrored.symmetryLinePoint (0.9f).x, 0.1f, 0.001f);
            expectWithinAbsoluteError (mirrored.symmetryLinePoint (0.9f).y, 0.5f, 0.001f);
            mirrored.setSymmetryLineTilt (0.0f);

            // A circle instead: from the top, a quarter turn clockwise each cycle
            mirrored.setSymmetryCircle (0.5f, 0.5f, 0.2f);
            mirrored.setSymmetryLineStep (0.25f);
            mirrored.setSymmetryLineCircle (true);
            {
                std::vector<juce::Point<float>> played;
                for (int burst = 0; burst < 13; ++burst)
                {
                    const auto next = mirrored.getSymmetryExtraDot();
                    juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                    buffer.clear();
                    mirrored.process (buffer);
                    if (mirrored.getCurrentPosition() == mirrored.getSymmetryCount())
                        played.push_back (next);
                }
                expect (played.size() >= 2);
                if (played.size() >= 2)
                {
                    expectWithinAbsoluteError (played[0].y, 0.7f, 0.01f, "the top first");
                    expectWithinAbsoluteError (played[1].x, 0.7f, 0.01f, "then a quarter turn clockwise, on the right");
                    expectWithinAbsoluteError (played[1].y, 0.5f, 0.01f);
                }
            }
            // Tilted in depth: its top toward you, so the top's nearer (louder) and drawn lower, nearer its centre
            mirrored.setSymmetryCircle (0.5f, 0.5f, 0.2f);
            mirrored.setSymmetryCircleTilt (juce::MathConstants<float>::pi / 3.0f, 0.0f);
            expectWithinAbsoluteError (mirrored.symmetryCirclePoint (juce::MathConstants<float>::halfPi).y, 0.6f, 0.001f, "half as far up at 60 degrees");
            expectWithinAbsoluteError (mirrored.symmetryCircleDepth (juce::MathConstants<float>::halfPi), 0.2f * std::sqrt (3.0f) * 0.5f, 0.001f, "and toward you");
            expectWithinAbsoluteError (mirrored.symmetryCircleDepth (0.0f), 0.0f, 0.001f, "its sides as near as its centre");
            mirrored.setSymmetryCircleTilt (0.0f, juce::MathConstants<float>::pi / 3.0f);
            expectWithinAbsoluteError (mirrored.symmetryCircleDepth (0.0f), 0.2f * std::sqrt (3.0f) * 0.5f, 0.001f, "turned about its upright, its right toward you");
            mirrored.setSymmetryCircleTilt (0.0f, 0.0f);
            mirrored.setSymmetryLineCircle (false);
            // Mirrored: the line's dot, then its twin across the middle, after the shape's dots
            mirrored.setSymmetryLineOffset (0.3f);
            mirrored.setSymmetryLineMirror (true);
            positions.clear();
            for (int burst = 0; burst < 12; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                buffer.clear();
                mirrored.process (buffer);
                positions.push_back (mirrored.getCurrentPosition());
            }
            {
                juce::String got;
                for (int p : positions) got << p << " ";
                const int line = mirrored.getSymmetryCount();
                bool twinAfter = std::count (positions.begin(), positions.end(), line) >= 2;
                for (size_t i = 0; i + 1 < positions.size(); ++i)
                    if (positions[i] == line)
                        twinAfter = twinAfter && positions[i + 1] == line + 1 && (i + 2 >= positions.size() || positions[i + 2] == 0);
                expect (twinAfter, "the line's dot, its twin, then the shape again: " + got);
            }
            mirrored.setSymmetryLineMirror (false);
            mirrored.setSymmetryLineOffset (0.5f);

            // Depth counts toward its length: 0.2 tall and 0.15 deep (2.7 dB) is 0.25 long, so 0.15 a step is 60% of the way
            mirrored.setSymmetryLineOn (false);
            mirrored.setSymmetryLineRange (0.2f, 0.4f);
            mirrored.setSymmetryLineLevels (0.0f, 0.15f * CalibrationPlayer::depthDbPerField);
            mirrored.setSymmetryLineStep (0.15f);
            mirrored.setSymmetryLineOn (true);
            lineHeights.clear();
            for (int burst = 0; burst < 9 && lineHeights.size() < 2; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                buffer.clear();
                mirrored.process (buffer);
                if (mirrored.getCurrentPosition() == mirrored.getSymmetryCount())
                    lineHeights.push_back (mirrored.getSymmetryLineY());
            }
            expect (! lineHeights.empty());
            if (! lineHeights.empty())
                expectWithinAbsoluteError (lineHeights[0], 0.2f + 0.6f * 0.2f, 0.001f, "slower for its depth");

            // Both ends in one place, still going back and forth in depth
            mirrored.setSymmetryLineOn (false);
            mirrored.setSymmetryLineRange (0.3f, 0.3f);
            mirrored.setSymmetryLineLevels (-9.0f, 9.0f); // a field width deep
            mirrored.setSymmetryLineStep (0.25f);
            mirrored.setSymmetryLineOn (true);
            {
                std::vector<float> levels;
                for (int burst = 0; burst < 20 && levels.size() < 3; ++burst)
                {
                    juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                    buffer.clear();
                    mirrored.process (buffer);
                    if (mirrored.getCurrentPosition() == mirrored.getSymmetryCount())
                        levels.push_back (mirrored.getSymmetryLineDbNow()); // where it'll be next
                }
                expect (levels.size() == 3);
                if (levels.size() == 3)
                {
                    // A field width deep, a quarter of it a step: 4.5 dB each time
                    expectWithinAbsoluteError (levels[0], -4.5f, 0.01f, "a step forward");
                    expectWithinAbsoluteError (levels[1], 0.0f, 0.01f);
                    expectWithinAbsoluteError (levels[2], 4.5f, 0.01f);
                }
            }
            mirrored.setSymmetryLineLevels (0.0f, 0.0f);

            // A square wave along it instead: its corners in turn, out one side then the other, back and forth
            {
                mirrored.setSymmetryLineOn (false);
                mirrored.setSymmetryLineAcross (false);
                mirrored.setSymmetryLineTilt (0.0f);
                mirrored.setSymmetryLineOffset (0.5f);
                mirrored.setSymmetryLineRange (0.2f, 0.8f);
                mirrored.setSymmetryLineWave (true);
                mirrored.setSymmetryWaveTeeth (1);
                mirrored.setSymmetryWaveSwing (0.1f);
                mirrored.setSymmetryLineOn (true);
                expectEquals (mirrored.getSymmetryWaveCornerCount(), 4);
                // Upright, so along is up and out is to the left (anticlockwise from up), then the right
                expect (mirrored.symmetryWaveCorner (0).getDistanceFrom ({ 0.4f, 0.2f }) < 0.001f, "the first out one side at the low end");
                expect (mirrored.symmetryWaveCorner (1).getDistanceFrom ({ 0.4f, 0.5f }) < 0.001f, "along to the middle");
                expect (mirrored.symmetryWaveCorner (2).getDistanceFrom ({ 0.6f, 0.5f }) < 0.001f, "across to the other side");
                expect (mirrored.symmetryWaveCorner (3).getDistanceFrom ({ 0.6f, 0.8f }) < 0.001f, "along to the high end");
                std::vector<juce::Point<float>> played;
                for (int burst = 0; burst < 60 && played.size() < 6; ++burst)
                {
                    juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                    buffer.clear();
                    mirrored.process (buffer);
                    if (mirrored.getCurrentPosition() == mirrored.getSymmetryCount())
                        played.push_back (mirrored.getSymmetryExtraDot()); // where it'll play next
                }
                expect (played.size() == 6);
                if (played.size() == 6)
                {
                    // Having played one corner, it's at the next: up the wave, then back down it
                    const int expected[] = { 1, 2, 3, 2, 1, 0 };
                    for (int i = 0; i < 6; ++i)
                        expect (played[(size_t) i].getDistanceFrom (mirrored.symmetryWaveCorner (expected[i])) < 0.001f, "corner " + juce::String (i));
                }
                mirrored.setSymmetryLineWave (false);
                mirrored.setSymmetryLineRange (0.3f, 0.7f);
            }

            // Or a rectangle: its four corners each cycle, in reading order, then its dot, a step further round its edge each time
            {
                mirrored.setSymmetryLineOn (false);
                mirrored.setSymmetryLineRect (true);
                mirrored.setSymmetryRect (0.5f, 0.5f, 0.4f, 0.2f);
                mirrored.setSymmetryLineStep (0.25f); // a quarter of the way round
                mirrored.setSymmetryLineOn (true);
                const auto rect = mirrored.getSymmetryRect();
                expect (mirrored.symmetryRectPoint (0.0f).getDistanceFrom (rect.dot (0)) < 0.001f, "from its top left");
                expect (mirrored.symmetryRectPoint (0.4f / 1.2f).getDistanceFrom (rect.dot (1)) < 0.001f, "clockwise to its top right");
                expect (mirrored.symmetryRectPoint (0.5f).getDistanceFrom (rect.dot (3)) < 0.001f, "halfway round, its bottom right");
                const int count = mirrored.getSymmetryCount();
                std::vector<int> order;
                std::vector<juce::Point<float>> dots;
                for (int burst = 0; burst < 80 && dots.size() < 3; ++burst)
                {
                    juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                    buffer.clear();
                    const auto dotBefore = mirrored.getSymmetryExtraDot();
                    mirrored.process (buffer);
                    const int position = mirrored.getCurrentPosition();
                    if (position >= count)
                        order.push_back (position);
                    if (position == count + 2)
                        dots.push_back (dotBefore); // where this cycle's will play, before the cycle moves it on
                }
                expect (dots.size() == 3);
                expect (order.size() >= 5 && order[0] == count + 2 && order[1] == count + 3 && order[2] == count + 4 && order[3] == count + 5 && order[4] == count,
                        "its corners, then its dot");
                if (dots.size() == 3)
                {
                    // The top's middle, then a quarter further round each time: 0.3 of the way along its 2.4 field-width edge
                    expect (dots[0].getDistanceFrom (mirrored.symmetryRectPoint (0.2f / 1.2f)) < 0.001f, "from the top's middle");
                    expect (dots[1].getDistanceFrom (mirrored.symmetryRectPoint (0.2f / 1.2f + 0.25f)) < 0.001f, "a quarter round");
                    expect (dots[2].getDistanceFrom (mirrored.symmetryRectPoint (0.2f / 1.2f + 0.5f)) < 0.001f, "half round");
                }
                mirrored.setSymmetryLineRect (false);
                mirrored.setSymmetryLineStep (CalibrationPlayer::defaultLineStepShare);
            }

            // The shape's dots quieter than the line: the box's first corner at -20 dB is a tenth as loud, the line's dot as it was
            {
                mirrored.setSymmetryGroups (4);
                mirrored.setSymmetryLineRange (0.3f, 0.7f);
                const auto loudness = [&mirrored] (float shapeDb, int position)
                {
                    mirrored.setSymmetryShapeDb (shapeDb);
                    double sum = 0.0;
                    int found = 0;
                    for (int burst = 0; burst < 40 && found < 3; ++burst)
                    {
                        juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                        buffer.clear();
                        mirrored.process (buffer);
                        if (mirrored.getCurrentPosition() == position)
                        {
                            sum += buffer.getRMSLevel (0, 0, buffer.getNumSamples()) + buffer.getRMSLevel (1, 0, buffer.getNumSamples());
                            ++found;
                        }
                    }
                    return found > 0 ? sum / found : 0.0;
                };
                const double cornerLoud = loudness (0.0f, 0), cornerQuiet = loudness (-20.0f, 0);
                expect (cornerLoud > 0.0 && cornerQuiet > 0.0);
                expect (cornerQuiet < cornerLoud * 0.2 && cornerQuiet > cornerLoud * 0.04, "the corners a tenth as loud");
                const double lineQuiet = loudness (-20.0f, mirrored.getSymmetryCount());
                expect (lineQuiet > cornerQuiet * 4.0, "the line's dot as loud as ever");

                // And the line's own level: at -20 dB, a tenth as loud as it was
                mirrored.setSymmetryShapeDb (0.0f);
                const double lineLoud = loudness (0.0f, mirrored.getSymmetryCount());
                mirrored.setSymmetryLineDb (-20.0f);
                const double lineDown = loudness (0.0f, mirrored.getSymmetryCount());
                mirrored.setSymmetryLineDb (0.0f);
                expect (lineDown < lineLoud * 0.2 && lineDown > lineLoud * 0.04, "the line a tenth as loud");

                // 3D: the back box's four after the front's, at their own level
                mirrored.setSymmetryBoxBackOn (true);
                mirrored.setSymmetryBackBox (0.5f, 0.5f, 0.36f, 0.24f);
                expectEquals (mirrored.getSymmetryCount(), 8);
                mirrored.setSymmetryBackBoxDb (0.0f);
                const double backLoud = loudness (0.0f, 4);
                mirrored.setSymmetryBackBoxDb (-20.0f);
                const double backQuiet = loudness (0.0f, 4), frontStill = loudness (0.0f, 0);
                expect (backQuiet < backLoud * 0.2 && backQuiet > backLoud * 0.04, "the back a tenth as loud");
                expect (frontStill > backQuiet * 4.0, "the front as it was");
                mirrored.setSymmetryBoxBackOn (false);
                mirrored.setSymmetryBackBoxDb (CalibrationPlayer::defaultBackBoxDb);
                mirrored.setSymmetryShapeDb (0.0f);
                mirrored.setSymmetryGroups (1);
            }
            mirrored.setSymmetryLineOn (false);

            // The centre as well, or instead: one in the middle, or with two groups, each group's, mirrored
            mirrored.setSymmetryGroups (1);
            mirrored.setSymmetryCentre (1);
            expectEquals (mirrored.getSymmetryCount(), 5);
            expectWithinAbsoluteError (mirrored.symmetryDot (4).x, 0.5f, 0.001f, "the middle, after the four");
            expectWithinAbsoluteError (mirrored.symmetryDot (4).y, 0.5f, 0.001f);
            mirrored.setSymmetryCentre (2);
            expectEquals (mirrored.getSymmetryCount(), 1, "just the middle");
            mirrored.setSymmetryGroups (2);
            mirrored.setSymmetryPair (0.25f, 0.6f, 0.2f, 0.2f);
            expectEquals (mirrored.getSymmetryCount(), 2);
            expectWithinAbsoluteError (mirrored.symmetryDot (0).x, 0.25f, 0.001f, "the left group's middle");
            expectWithinAbsoluteError (mirrored.symmetryDot (1).x, 0.75f, 0.001f, "and its twin's");
            expectWithinAbsoluteError (mirrored.symmetryDot (1).y, 0.6f, 0.001f);
            mirrored.setSymmetryCentre (1);
            positions.clear();
            for (int burst = 0; burst < 12; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                buffer.clear();
                mirrored.process (buffer);
                positions.push_back (mirrored.getCurrentPosition());
            }
            {
                bool inOrder = true;
                for (size_t i = 1; i < positions.size(); ++i)
                    inOrder = inOrder && positions[i] == (positions[i - 1] + 1) % 10;
                expect (inOrder, "the eight, then both middles, round again");
            }
            // Just the middle, with the circle: the one dot a cycle, then the circle's, by turns
            mirrored.setSymmetryGroups (1);
            mirrored.setSymmetryCentre (2);
            mirrored.setSymmetryLineCircle (true);
            mirrored.setSymmetryLineOn (true);
            mirrored.setSymmetryCircle (0.3f, 0.7f, 0.1f);
            expectWithinAbsoluteError (mirrored.symmetryDot (0).x, 0.3f, 0.001f, "the centre's the circle's");
            expectWithinAbsoluteError (mirrored.symmetryDot (0).y, 0.7f, 0.001f);
            positions.clear();
            for (int burst = 0; burst < 8; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                buffer.clear();
                mirrored.process (buffer);
                positions.push_back (mirrored.getCurrentPosition());
            }
            {
                juce::String got;
                for (int p : positions) got << p << " ";
                bool alternates = true;
                for (size_t i = 1; i < positions.size(); ++i)
                    alternates = alternates && positions[i] != positions[i - 1];
                expect (alternates && std::count (positions.begin(), positions.end(), 1) >= 3, "the middle and the circle's dot by turns: " + got);
            }
            mirrored.setSymmetryLineOn (false);
            mirrored.setSymmetryLineCircle (false);
            mirrored.setSymmetryCentre (0);
            mirrored.setSymmetryGroups (1);
            mirrored.setSymmetryOn (false);
            expectEquals (mirrored.getMovingSquare().size, 3, "and Drag's square is still its own");

            juce::TextButton* symmetry = nullptr, * drag = nullptr;
            for (auto* child : panel.getChildren())
                if (auto* button = dynamic_cast<juce::TextButton*> (child))
                {
                    if (button->getButtonText() == "Symmetry") symmetry = button;
                    if (button->getButtonText() == "Drag") drag = button;
                }
            expect (symmetry != nullptr && symmetry->isVisible() && drag != nullptr);
            if (symmetry != nullptr && drag != nullptr)
            {
                symmetry->onClick();
                expect (player.getMode() == CalibrationPlayer::Mode::square && player.isSymmetryOn());
                const auto field = panel.getFieldArea().toFloat();
                auto onField = [field] (float x, float y) { return juce::Point<float> (field.getX() + x * field.getWidth(), field.getBottom() - y * field.getHeight()); };
                auto mouse = [&panel] (juce::Point<float> at, juce::Point<float> down)
                {
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                             &panel, &panel, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, false);
                };
                const auto start = player.getSymmetrySquare();
                const auto from = onField (start.dot (3).x, start.dot (3).y), to = onField (0.9f, 0.2f);
                panel.mouseDown (mouse (from, from));
                panel.mouseDrag (mouse (to, from));
                expectWithinAbsoluteError (player.getSymmetrySquare().width, 0.8f, 0.01f, "the bottom right dot dragged out, as it goes");
                expectWithinAbsoluteError (player.getSymmetrySquare().height, 0.6f, 0.01f);
                expectWithinAbsoluteError (player.getMovingSquare().dot (0).x, 0.1f, 0.01f, "and the top left follows, mirrored");
                expectWithinAbsoluteError (player.getMovingSquare().dot (0).y, 0.8f, 0.01f);
                panel.mouseUp (mouse (to, from));
                expectWithinAbsoluteError ((float) processor.parameters.state.getProperty (CalibrationSettings::idSymmetryWidth), 0.8f, 0.01f, "kept");
                // Two groups, from the panel: a corner of the right group resizes the left one, mirrored
                juce::TextButton* twoGroups = nullptr;
                for (auto* child : panel.getChildren())
                    if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == "2 groups")
                        twoGroups = button;
                expect (twoGroups != nullptr && twoGroups->isVisible());
                if (twoGroups != nullptr)
                {
                    twoGroups->onClick();
                    CalibrationSettings::setSymmetryPair (processor.parameters.state, player, 0.25f, 0.5f, 0.2f, 0.2f);
                    const auto twinOfTopLeft = player.symmetryDot (1); // (0.85, 0.6)
                    const auto pressAt = onField (twinOfTopLeft.x, twinOfTopLeft.y), dragTo = onField (0.95f, 0.8f);
                    panel.mouseDown (mouse (pressAt, pressAt));
                    panel.mouseDrag (mouse (dragTo, pressAt));
                    panel.mouseUp (mouse (dragTo, pressAt));
                    const auto left = player.getSymmetryPairSquare();
                    expectWithinAbsoluteError (left.width, 0.3f, 0.01f, "from its fixed corner at 0.35 out to 0.05, mirrored");
                    expectWithinAbsoluteError (left.height, 0.4f, 0.01f);
                    expectWithinAbsoluteError (player.symmetryDot (1).x, 0.95f, 0.01f, "the dragged dot's under the mouse");
                    expectWithinAbsoluteError (player.symmetryDot (1).y, 0.8f, 0.01f);

                    // Inside the left group moves both
                    const auto inside = onField (left.x, left.y), movedTo = onField (left.x - 0.05f, left.y - 0.1f);
                    panel.mouseDown (mouse (inside, inside));
                    panel.mouseDrag (mouse (movedTo, inside));
                    panel.mouseUp (mouse (movedTo, inside));
                    expectWithinAbsoluteError (player.getSymmetryPairSquare().y, left.y - 0.1f, 0.01f, "moved down");
                    expectWithinAbsoluteError (player.symmetryDot (1).x, 1.0f - player.symmetryDot (0).x, 0.001f, "still mirrored");
                    // Radial, from the panel: dragging a dot puts it under the mouse, the ring turned and resized to suit
                    for (auto* child : panel.getChildren())
                        if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == "Radial")
                            button->onClick();
                    expectEquals (player.getSymmetryGroups(), 3);
                    CalibrationSettings::setRadial (processor.parameters.state, player, 6, 0.3f, juce::MathConstants<float>::halfPi);
                    const auto second = player.symmetryDot (1);
                    const auto grab = onField (second.x, second.y), there = onField (0.5f, 0.1f);
                    panel.mouseDown (mouse (grab, grab));
                    panel.mouseDrag (mouse (there, grab));
                    panel.mouseUp (mouse (there, grab));
                    expectWithinAbsoluteError (player.symmetryDot (1).x, 0.5f, 0.01f, "the dragged dot's under the mouse");
                    expectWithinAbsoluteError (player.symmetryDot (1).y, 0.1f, 0.01f);
                    expectWithinAbsoluteError (player.getRadialRadius(), 0.4f, 0.01f, "the ring as far out as it");
                    CalibrationSettings::setSymmetryGroups (processor.parameters.state, player, 1);
                }
                // The line, dragged from its middle, moves side to side and keeps its range
                CalibrationSettings::setSymmetryGroups (processor.parameters.state, player, 1);
                CalibrationSettings::setSymmetryLine (processor.parameters.state, player, true, 0.1f, 0.9f, 0.05f);
                {
                    const auto onLine = onField (0.5f, 0.3f), movedTo = onField (0.7f, 0.35f);
                    panel.mouseDown (mouse (onLine, onLine));
                    panel.mouseDrag (mouse (movedTo, onLine));
                    panel.mouseUp (mouse (movedTo, onLine));
                    expectWithinAbsoluteError (player.getSymmetryLineOffset(), 0.7f, 0.01f, "dragged right");
                    expectWithinAbsoluteError (player.getSymmetryLineLow(), 0.15f, 0.01f, "and up with the mouse, as long as it was");
                    expectWithinAbsoluteError (player.getSymmetryLineHigh(), 0.95f, 0.01f);
                    CalibrationSettings::setSymmetryLine (processor.parameters.state, player, true, 0.1f, 0.9f, 0.05f);

                    // Shift-dragged round its middle tilts it, snapping to level near a quarter turn, and to upright near none
                    CalibrationSettings::setSymmetryLineOffset (processor.parameters.state, player, 0.5f);
                    const juce::ModifierKeys shift (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
                    auto shiftMouse = [&panel, shift] (juce::Point<float> at, juce::Point<float> down)
                    {
                        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, shift, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                 &panel, &panel, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, false);
                    };
                    const auto upper = onField (0.5f, 0.7f), turned = onField (0.3f, 0.51f); // nearly a quarter turn, in field terms
                    panel.mouseDown (shiftMouse (upper, upper));
                    panel.mouseDrag (shiftMouse (turned, upper));
                    panel.mouseUp (shiftMouse (turned, upper));
                    expectWithinAbsoluteError (player.getSymmetryLineTilt(), juce::MathConstants<float>::halfPi, 0.001f, "snapped level");
                    const auto end = onField (player.symmetryLinePoint (0.7f).x, player.symmetryLinePoint (0.7f).y), slight = onField (0.49f, 0.7f); // round to just short of upright
                    panel.mouseDown (shiftMouse (end, end));
                    panel.mouseDrag (shiftMouse (slight, end));
                    panel.mouseUp (shiftMouse (slight, end));
                    expectWithinAbsoluteError (player.getSymmetryLineTilt(), 0.0f, 0.001f, "and back upright, snapped");
                    expectWithinAbsoluteError (player.getSymmetryLineLow(), 0.1f, 0.001f, "tilting leaves its range alone");

                    // An end dragged anywhere goes there, and the other stays put
                    CalibrationSettings::setSymmetryLineTilt (processor.parameters.state, player, 0.0f);
                    CalibrationSettings::setSymmetryLineOffset (processor.parameters.state, player, 0.5f);
                    CalibrationSettings::setSymmetryLine (processor.parameters.state, player, true, 0.1f, 0.9f, 0.05f);
                    {
                        const auto top = onField (0.5f, 0.9f), there = onField (0.8f, 0.6f);
                        panel.mouseDown (mouse (top, top));
                        panel.mouseDrag (mouse (there, top));
                        panel.mouseUp (mouse (there, top));
                        const auto low = player.symmetryLinePoint (player.getSymmetryLineLow()), high = player.symmetryLinePoint (player.getSymmetryLineHigh());
                        expectWithinAbsoluteError (low.x, 0.5f, 0.005f, "the bottom end stayed put");
                        expectWithinAbsoluteError (low.y, 0.1f, 0.005f);
                        expectWithinAbsoluteError (high.x, 0.8f, 0.005f, "the top end's where it was dragged");
                        expectWithinAbsoluteError (high.y, 0.6f, 0.005f);
                    }
                    // Turned level, it goes right up to the edges it can reach, and no further
                    CalibrationSettings::setSymmetryLineTilt (processor.parameters.state, player, juce::MathConstants<float>::halfPi);
                    CalibrationSettings::setSymmetryLineOffset (processor.parameters.state, player, 0.5f);
                    CalibrationSettings::setSymmetryLine (processor.parameters.state, player, true, 0.3f, 0.7f, 0.05f); // 0.4 long, level
                    {
                        const auto grabbed = onField (0.6f, 0.5f), farLeftUp = onField (-0.3f, 1.2f);
                        panel.mouseDown (mouse (grabbed, grabbed));
                        panel.mouseDrag (mouse (farLeftUp, grabbed));
                        panel.mouseUp (mouse (farLeftUp, grabbed));
                        const auto a = player.symmetryLinePoint (player.getSymmetryLineLow()), b = player.symmetryLinePoint (player.getSymmetryLineHigh());
                        expectWithinAbsoluteError (std::min (a.x, b.x), 0.0f, 0.005f, "right to the left edge");
                        expectWithinAbsoluteError (std::max (a.x, b.x), 0.4f, 0.005f, "as long as it was");
                        expectWithinAbsoluteError (a.y, 1.0f, 0.005f, "and right to the top, being level");
                    }
                    CalibrationSettings::setSymmetryLineTilt (processor.parameters.state, player, 0.0f);
                    CalibrationSettings::setSymmetryLineOffset (processor.parameters.state, player, 0.5f);
                    CalibrationSettings::setSymmetryLine (processor.parameters.state, player, true, 0.1f, 0.9f, 0.05f);

                    // Alt-dragging the top end down pushes it back; the dot fades between the ends
                    const juce::ModifierKeys alt (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier);
                    auto altMouse = [&panel, alt] (juce::Point<float> at, juce::Point<float> down)
                    {
                        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, alt, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                 &panel, &panel, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, false);
                    };
                    const auto topEnd = onField (player.symmetryLinePoint (0.9f).x, player.symmetryLinePoint (0.9f).y), pushed = topEnd.translated (0.0f, 96.0f);
                    panel.mouseDown (altMouse (topEnd, topEnd));
                    panel.mouseDrag (altMouse (pushed, topEnd));
                    panel.mouseUp (altMouse (pushed, topEnd));
                    expectWithinAbsoluteError (player.getSymmetryLineHighDb(), -12.0f, 0.01f, "96 pixels down, 12 dB back");
                    expectWithinAbsoluteError (player.getSymmetryLineLowDb(), 0.0f, 0.01f, "the other end left alone");
                    expectWithinAbsoluteError (player.symmetryLineLevelAt (0.5f), -6.0f, 0.01f, "halfway, halfway between");
                    expectWithinAbsoluteError (player.getSymmetryLineHigh(), 0.9f, 0.001f, "and it didn't move");
                    CalibrationSettings::setSymmetryLineLevels (processor.parameters.state, player, 0.0f, 0.0f);

                    // The circle: its edge dragged out resizes it, its centre moves it
                    CalibrationSettings::setSymmetryLineCircle (processor.parameters.state, player, true);
                    CalibrationSettings::setSymmetryCircle (processor.parameters.state, player, 0.5f, 0.5f, 0.2f);
                    const auto edge = onField (0.5f, 0.7f), further = onField (0.5f, 0.8f);
                    panel.mouseDown (mouse (edge, edge));
                    panel.mouseDrag (mouse (further, edge));
                    panel.mouseUp (mouse (further, edge));
                    expectWithinAbsoluteError (player.getSymmetryCircleRadius(), 0.3f, 0.01f, "resized from its edge");
                    const auto centre = onField (0.5f, 0.5f), moved = onField (0.4f, 0.45f);
                    panel.mouseDown (mouse (centre, centre));
                    panel.mouseDrag (mouse (moved, centre));
                    panel.mouseUp (mouse (moved, centre));
                    expectWithinAbsoluteError (player.getSymmetryCircleCentre().x, 0.4f, 0.01f, "moved by its centre");
                    const auto insideIt = onField (0.45f, 0.4f), insideMoved = onField (0.55f, 0.35f);
                    panel.mouseDown (mouse (insideIt, insideIt));
                    panel.mouseDrag (mouse (insideMoved, insideIt));
                    panel.mouseUp (mouse (insideMoved, insideIt));
                    expectWithinAbsoluteError (player.getSymmetryCircleCentre().x, 0.5f, 0.01f, "dragged from inside it, without jumping to the mouse");
                    expectWithinAbsoluteError (player.getSymmetryCircleCentre().y, 0.4f, 0.01f);

                    // Alt-dragged up, it tilts its top toward you; double-clicked, it lies flat again
                    const juce::ModifierKeys altKey (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier);
                    const auto inCircle = onField (0.5f, 0.4f), up60 = inCircle.translated (0.0f, -60.0f);
                    auto altEvent = [&panel, altKey] (juce::Point<float> at, juce::Point<float> down)
                    {
                        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, altKey, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                 &panel, &panel, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, false);
                    };
                    panel.mouseDown (altEvent (inCircle, inCircle));
                    panel.mouseDrag (altEvent (up60, inCircle));
                    panel.mouseUp (altEvent (up60, inCircle));
                    expectWithinAbsoluteError (player.getSymmetryCircleTiltX(), 0.5f, 0.01f, "60 pixels up, half a radian");
                    expectWithinAbsoluteError (player.getSymmetryCircleCentre().y, 0.4f, 0.01f, "and it didn't move");
                    panel.mouseDoubleClick (mouse (inCircle, inCircle));
                    expectWithinAbsoluteError (player.getSymmetryCircleTiltX(), 0.0f, 0.001f, "laid flat");
                    expectWithinAbsoluteError (player.getSymmetryCircleRadius(), 0.3f, 0.01f);
                    CalibrationSettings::setSymmetryLineCircle (processor.parameters.state, player, false);
                    CalibrationSettings::setSymmetryLineOffset (processor.parameters.state, player, 0.5f);
                    CalibrationSettings::setSymmetryLine (processor.parameters.state, player, false, 0.1f, 0.9f, 0.05f);
                }
                // The box: its corners, a level line inside them by the padding, resized from a corner and moved from inside
                {
                    juce::TextButton* boxButton = nullptr;
                    for (auto* child : panel.getChildren())
                        if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == "Box")
                            boxButton = button;
                    expect (boxButton != nullptr && boxButton->isVisible());
                    if (boxButton != nullptr)
                    {
                        CalibrationSettings::setSymmetryCentre (processor.parameters.state, player, 0);
                        CalibrationSettings::setSymmetryBox (processor.parameters.state, player, 0.5f, 0.5f, 0.6f, 0.4f);
                        CalibrationSettings::setSymmetryBoxPadding (processor.parameters.state, player, 0.2f);
                        boxButton->onClick();
                        expectEquals (player.getSymmetryGroups(), 4);
                        expect (player.isSymmetryLineOn() && player.isSymmetryLineAcross(), "with its level line");
                        expectWithinAbsoluteError (player.symmetryLinePoint (player.getSymmetryLineLow()).x, 0.32f, 0.001f, "inside its left side by a fifth of its width");
                        expectWithinAbsoluteError (player.symmetryLinePoint (player.getSymmetryLineHigh()).x, 0.68f, 0.001f);
                        expectWithinAbsoluteError (player.symmetryLinePoint (0.5f).y, 0.5f, 0.001f, "through its middle");

                        const auto corner = onField (0.8f, 0.3f), out = onField (0.9f, 0.1f); // its bottom right, out to the corner
                        panel.mouseDown (mouse (corner, corner));
                        panel.mouseDrag (mouse (out, corner));
                        panel.mouseUp (mouse (out, corner));
                        const auto resized = player.getSymmetryBox();
                        expectWithinAbsoluteError (resized.width, 0.7f, 0.01f, "from its top left, which stays");
                        expectWithinAbsoluteError (resized.height, 0.6f, 0.01f);
                        expectWithinAbsoluteError (player.symmetryLinePoint (0.5f).y, 0.4f, 0.01f, "its line still through its middle");

                        const auto inside = onField (resized.x, resized.y - 0.1f), moved = onField (resized.x - 0.1f, resized.y - 0.05f);
                        panel.mouseDown (mouse (inside, inside));
                        panel.mouseDrag (mouse (moved, inside));
                        panel.mouseUp (mouse (moved, inside));
                        expectWithinAbsoluteError (player.getSymmetryBox().x, resized.x - 0.1f, 0.01f, "moved");
                        expectWithinAbsoluteError (player.symmetryLinePoint (player.getSymmetryLineLow()).x,
                                                   player.getSymmetryBox().x - 0.5f * resized.width * (1.0f - 2.0f * 0.2f), 0.01f, "its line with it");

                        // 3D: a back box inside the front, quieter than the line, the front louder; its corners and inside it its own to drag
                        juce::TextButton* threeD = nullptr;
                        for (auto* child : panel.getChildren())
                            if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == "3D" && button->isVisible())
                                threeD = button; // the box's, not the grid's
                        expect (threeD != nullptr && threeD->isVisible());
                        if (threeD != nullptr)
                        {
                            CalibrationSettings::setSymmetryShapeDb (processor.parameters.state, player, 0.0f);
                            CalibrationSettings::setSymmetryLineDb (processor.parameters.state, player, 0.0f);
                            CalibrationSettings::setSymmetryBackBox (processor.parameters.state, player, 0.9f, 0.9f, 0.1f, 0.1f); // outside it: put inside
                            threeD->onClick();
                            expect (player.hasSymmetryBackBox());
                            expectEquals (player.getSymmetryShapeCount(), 8);
                            const auto front = player.getSymmetryBox(), back = player.getSymmetryBackBox();
                            expectWithinAbsoluteError (back.width, 0.6f * front.width, 0.001f, "inside the front");
                            expectWithinAbsoluteError (back.x, front.x, 0.001f);
                            expect (player.getSymmetryShapeDb() > 0.0f && player.getSymmetryBackBoxDb() < 0.0f, "the front louder than the line, the back quieter");
                            expect (player.symmetryShapeDot (4) == back.dot (0) && player.symmetryShapeDot (7) == back.dot (3), "the back's four after the front's");

                            const auto backCorner = onField (back.dot (3).x, back.dot (3).y), backOut = onField (back.dot (3).x + 0.05f, back.dot (3).y - 0.05f);
                            panel.mouseDown (mouse (backCorner, backCorner));
                            panel.mouseDrag (mouse (backOut, backCorner));
                            panel.mouseUp (mouse (backOut, backCorner));
                            expectWithinAbsoluteError (player.getSymmetryBackBox().width, back.width + 0.05f, 0.01f, "the back resized");
                            expectWithinAbsoluteError (player.getSymmetryBox().width, front.width, 0.0001f, "the front as it was");

                            const auto backNow = player.getSymmetryBackBox();
                            const auto inBack = onField (backNow.x, backNow.y), movedBack = onField (backNow.x + 0.05f, backNow.y);
                            panel.mouseDown (mouse (inBack, inBack));
                            panel.mouseDrag (mouse (movedBack, inBack));
                            panel.mouseUp (mouse (movedBack, inBack));
                            expectWithinAbsoluteError (player.getSymmetryBackBox().x, backNow.x + 0.05f, 0.01f, "the back moved");
                            expectWithinAbsoluteError (player.getSymmetryBox().x, front.x, 0.0001f, "the front where it was");
                            panel.keyPressed (juce::KeyPress (juce::KeyPress::leftKey));
                            expectWithinAbsoluteError (player.getSymmetryBackBox().x, backNow.x + 0.025f, 0.01f, "the arrows move the back, the last dragged");
                            threeD->onClick();
                            expect (! player.hasSymmetryBackBox());
                            CalibrationSettings::setSymmetryShapeDb (processor.parameters.state, player, 0.0f);
                        }
                        // The line's own level, in Box and every other mode with the line on
                        const auto lineDbShown = [&panel]
                        {
                            for (auto* child : panel.getChildren())
                                if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->isVisible()
                                                                                        && slider->getTextFromValue (0.0).endsWith ("dB line"))
                                    return true;
                            return false;
                        };
                        expect (lineDbShown(), "the line's level in Box");
                        for (auto name : { "1 group", "2 groups", "Radial" })
                            for (auto* child : panel.getChildren())
                                if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == name)
                                {
                                    player.setSymmetryLineOn (true);
                                    button->onClick();
                                    expect (lineDbShown(), juce::String ("the line's level with ") + name);
                                }
                        CalibrationSettings::setSymmetryGroups (processor.parameters.state, player, 1);
                    }
                }
                drag->onClick();
                expect (! player.isSymmetryOn(), "Drag goes back to its own square");
                CalibrationSettings::setMode (processor.parameters.state, player, CalibrationPlayer::Mode::grid);
            }
            player.setPlaying (false);
        }

        beginTest ("The back layer: after the front, quieter by its depth, and held with it");
        {
            auto heldPower = [] (CalibrationPlayer& p)
            {
                for (int block = 0; block < 100; ++block)
                {
                    juce::AudioBuffer<float> buffer (2, 480);
                    buffer.clear();
                    p.process (buffer);
                }
                double power = 0.0;
                for (int block = 0; block < 200; ++block)
                {
                    juce::AudioBuffer<float> buffer (2, 480);
                    buffer.clear();
                    p.process (buffer);
                    for (int channel = 0; channel < 2; ++channel)
                        power += juce::square ((double) buffer.getRMSLevel (channel, 0, buffer.getNumSamples()));
                }
                return (float) (10.0 * std::log10 (power));
            };
            CalibrationPlayer layered;
            layered.prepare (48000.0);
            layered.setMode (CalibrationPlayer::Mode::grid);
            layered.setGrid (2, 3);
            layered.setGridBackOn (true);
            layered.setDepthUnit (CalibrationPlayer::DepthUnit::dot);
            layered.setDepthRepeats (1);
            layered.setReleaseMs (50.0f);
            layered.setRate (1.0f / 0.2f);
            layered.setPlaying (true);
            std::vector<int> positions;
            for (int burst = 0; burst < 13; ++burst)
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.2 * 48000.0));
                buffer.clear();
                layered.process (buffer);
                positions.push_back (layered.getCurrentPosition());
            }
            expect (positions == std::vector<int> { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0 }, "the front, then the back");

            layered.setPlaying (false);
            layered.setConstant (true);
            layered.setSelection ({ 4 });
            layered.setPlaying (true);
            const float front = heldPower (layered);
            layered.setSelection ({ 10 });
            expectWithinAbsoluteError (heldPower (layered) - front, CalibrationPlayer::defaultGridBackDb, 1.5f, "the same place behind, 12 dB quieter");

            // Every dot of both layers, held, even as 2 x 2s on the biggest grid
            layered.setSelection ({});
            layered.setGridCellsOn (true);
            layered.setGrid (CalibrationPlayer::maxRows, CalibrationPlayer::maxColumns);
            juce::AudioBuffer<float> buffer (2, 4800);
            buffer.clear();
            layered.process (buffer);
            for (int position = 0; position < CalibrationPlayer::maxGridPositions; ++position)
                expect (layered.isHeld (position));
            expectGreaterThan (buffer.getRMSLevel (0, 2400, 2400), 0.0f);
        }

        beginTest ("Drag mode: a square of dots that you move about the field and resize from its corner");
        {
            CabinEqAudioProcessor dragProcessor;
            auto& state = dragProcessor.parameters.state;
            auto& dragPlayer = dragProcessor.getCalibration();
            CalibrationSettings::setMode (state, dragPlayer, CalibrationPlayer::Mode::square);
            CalibrationSettings::setSquare (state, dragPlayer, { 2, 0.5f, 0.5f, 0.4f, 0.4f });
            CalibrationPanel dragPanel (dragProcessor);
            dragPanel.setBounds (0, 0, 900, CalibrationPanel::preferredHeight);
            const auto field = dragPanel.getFieldArea().toFloat();
            auto onField = [field] (float x, float y) { return juce::Point<float> (field.getX() + x * field.getWidth(), field.getBottom() - y * field.getHeight()); };
            auto mouse = [&dragPanel] (juce::Point<float> at, juce::Point<float> down, bool isDown)
            {
                return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, isDown ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys(),
                                         0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &dragPanel, &dragPanel, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, false);
            };
            auto dragFromTo = [&] (juce::Point<float> from, juce::Point<float> to)
            {
                dragPanel.mouseDown (mouse (from, from, true));
                dragPanel.mouseDrag (mouse (to, from, true));
                dragPanel.mouseUp (mouse (to, from, false));
            };

            // Grab it by its middle and move it up and to the right
            dragFromTo (onField (0.5f, 0.5f), onField (0.7f, 0.6f));
            auto square = dragPlayer.getSquare();
            expectWithinAbsoluteError (square.x, 0.7f, 0.01f);
            expectWithinAbsoluteError (square.y, 0.6f, 0.01f);
            expectWithinAbsoluteError (square.width, 0.4f, 0.001f, "moving it doesn't resize it");
            expect (dragPlayer.isPlaying(), "and it starts playing");
            expectWithinAbsoluteError ((float) state.getProperty (CalibrationSettings::idSquareX), 0.7f, 0.01f, "where it is is saved");

            // Clicking somewhere else on the field brings it there; the edges keep it wholly on
            dragFromTo (onField (0.05f, 0.95f), onField (0.05f, 0.95f));
            square = dragPlayer.getSquare();
            expectWithinAbsoluteError (square.x, 0.2f, 0.01f, "as far left as it fits");
            expectWithinAbsoluteError (square.y, 0.8f, 0.01f, "and as far up");

            // Its bottom right corner (just outside its dots) resizes it about its centre
            CalibrationSettings::setSquare (state, dragPlayer, { 2, 0.5f, 0.5f, 0.4f, 0.4f });
            const auto corner = onField (0.7f, 0.3f).translated (13.0f, 13.0f);
            dragFromTo (corner, corner.translated (0.1f * field.getWidth(), 0.05f * field.getHeight()));
            square = dragPlayer.getSquare();
            expectWithinAbsoluteError (square.width, 0.6f, 0.005f, "wider by twice as far as the corner went");
            expectWithinAbsoluteError (square.height, 0.5f, 0.005f);
            expectWithinAbsoluteError (square.x, 0.5f, 0.001f, "its centre stays put");

            // Arrows nudge it
            dragPanel.keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
            expectGreaterThan (dragPlayer.getSquare().x, 0.5f);

            // As a 3D line: dragging the field beside it turns it toward you, and its ends move them
            CalibrationPlayer::Square line;
            line.line = true;
            line.length = 0.6f;
            CalibrationSettings::setSquare (state, dragPlayer, line);
            dragPanel.resized();
            const float across = std::min (field.getWidth(), field.getHeight());
            dragFromTo (onField (0.5f, 0.15f), onField (0.5f, 0.15f).translated (across / 6.0f, 0.0f)); // a sixth of a half turn: 30 degrees
            auto turned = dragPlayer.getSquare();
            expectWithinAbsoluteError (turned.dirX, std::cos (juce::MathConstants<float>::pi / 6.0f), 0.01f, "turned about the up axis");
            expectWithinAbsoluteError (turned.dirZ, -std::sin (juce::MathConstants<float>::pi / 6.0f), 0.01f, "its last end away from you");
            expectWithinAbsoluteError (turned.dirY, 0.0f, 0.001f);
            expectWithinAbsoluteError (turned.length, 0.6f, 0.001f, "turning doesn't stretch it");
            expectLessThan (turned.depth (2), 0.0f);
            expectWithinAbsoluteError ((float) state.getProperty (CalibrationSettings::idSquareDirZ), turned.dirZ, 0.001f, "which way it points is saved");

            // Its last end, dragged up: it points up as well, and still as far back
            const auto lastEnd = dragPanel.getFieldArea().toFloat();
            const auto endAt = onField (turned.dot (2).x, turned.dot (2).y);
            dragFromTo (endAt, endAt.translated (0.0f, -0.2f * lastEnd.getHeight()));
            const auto moved = dragPlayer.getSquare();
            expectWithinAbsoluteError (moved.dot (2).y, turned.dot (2).y + 0.2f, 0.01f, "the end follows the mouse");
            expectWithinAbsoluteError (moved.depth (2), turned.depth (2), 0.001f, "as far back as it was");
            expectWithinAbsoluteError (moved.dot (1).y, 0.5f, 0.001f, "its middle stays put");

            // Double-clicking lays it flat again
            dragPanel.mouseDoubleClick (mouse (onField (0.5f, 0.15f), onField (0.5f, 0.15f), false));
            expectWithinAbsoluteError (dragPlayer.getSquare().dirZ, 0.0f, 0.001f);
            dragPanel.stop();
        }

        beginTest ("Drag mode's 3D line: its three dots play where they are on the field, nearer you louder");
        {
            CalibrationPlayer::Square line;
            line.line = true;
            line.length = 0.8f;
            line.y = 0.85f; // high, so little of the noise is down where it wanders
            line.dirX = 0.6f; line.dirY = 0.0f; line.dirZ = 0.8f; // its last end out toward you
            expectEquals (line.count(), 3);
            expectWithinAbsoluteError (line.dot (0).x, 0.5f - 0.24f, 0.001f, "its first end");
            expectWithinAbsoluteError (line.dot (1).x, 0.5f, 0.001f, "its middle");
            expectWithinAbsoluteError (line.depth (2), 0.32f, 0.001f, "its last end, near you");
            expectWithinAbsoluteError (line.depth (1), 0.0f, 0.001f);

            CalibrationPlayer player;
            player.prepare (sampleRate);
            player.setMode (CalibrationPlayer::Mode::square);
            player.setSquare (line);
            player.setReleaseMs (100.0f);
            player.setRate (1.0f / 0.3f);
            player.setPlaying (true);
            std::vector<int> positions;
            std::array<double, 3> power {};
            for (int burst = 0; burst < 15; ++burst) // round five times, to even out the noise
            {
                juce::AudioBuffer<float> buffer (2, (int) (0.3 * sampleRate));
                buffer.clear();
                player.process (buffer);
                const int position = player.getCurrentPosition();
                positions.push_back (position);
                for (int channel = 0; channel < 2; ++channel)
                    power[(size_t) juce::jlimit (0, 2, position)] += juce::square ((double) buffer.getRMSLevel (channel, 0, buffer.getNumSamples()));
            }
            expect (std::vector<int> (positions.begin(), positions.begin() + 4) == std::vector<int> { 0, 1, 2, 0 }, "its two ends and its middle, then round again");
            const float nearer = (float) juce::Decibels::gainToDecibels (std::sqrt (power[2] / power[1])), farther = (float) juce::Decibels::gainToDecibels (std::sqrt (power[0] / power[1]));
            const float expected = CalibrationPlayer::depthDbPerField * 0.32f;
            expectWithinAbsoluteError (nearer, expected, 2.0f, "the near end louder by its depth");
            expectWithinAbsoluteError (farther, -expected, 2.0f, "the far end quieter");

            // However it points, it stays on the field
            line.dirX = 0.0f; line.dirY = 1.0f; line.dirZ = 0.0f;
            line.length = 3.0f;
            line.y = 0.9f;
            player.setSquare (line);
            const auto kept = player.getSquare();
            expectWithinAbsoluteError (kept.length, 1.0f, 0.001f);
            expectWithinAbsoluteError (kept.dot (2).y, 1.0f, 0.001f, "its top end at the top");
            expectWithinAbsoluteError (kept.dot (0).y, 0.0f, 0.001f);
        }
    }
};

//==============================================================================
class CurveTests : public juce::UnitTest
{
public:
    CurveTests() : juce::UnitTest ("Curve EQ (FIR)", "CabinEQ") {}

    void runTest() override
    {
        beginTest ("The curve goes through every point, never overshoots, and is flat beyond them");
        {
            CurveResponse curve ({ { 0, 100.0f, 6.0f }, { 1, 1000.0f, -3.0f }, { 2, 5000.0f, -3.0f }, { 3, 10000.0f, 4.0f } });
            expectWithinAbsoluteError (curve.dbAtFrequency (100.0f), 6.0f, 1.0e-4f);
            expectWithinAbsoluteError (curve.dbAtFrequency (1000.0f), -3.0f, 1.0e-4f);
            expectWithinAbsoluteError (curve.dbAtFrequency (10000.0f), 4.0f, 1.0e-4f);
            expectWithinAbsoluteError (curve.dbAtFrequency (20.0f), 6.0f, 1.0e-4f, "flat below the first point");
            expectWithinAbsoluteError (curve.dbAtFrequency (20000.0f), 4.0f, 1.0e-4f, "flat above the last");

            float lowest = 100.0f, highest = -100.0f;
            for (float f = 1000.0f; f <= 5000.0f; f *= 1.01f)
            {
                lowest = std::min (lowest, curve.dbAtFrequency (f));
                highest = std::max (highest, curve.dbAtFrequency (f));
            }
            expectWithinAbsoluteError (lowest, -3.0f, 1.0e-3f, "no dip between two equal points");
            expectWithinAbsoluteError (highest, -3.0f, 1.0e-3f, "and no bump");

            for (float f = 100.0f; f <= 1000.0f; f *= 1.01f)
                expect (curve.dbAtFrequency (f) <= 6.0f + 1.0e-3f && curve.dbAtFrequency (f) >= -3.0f - 1.0e-3f, "stays between its neighbours");
        }

        beginTest ("Tracing some bands gives a curve within 0.3 dB of them, with few points");
        {
            BandEqCurve bands;
            bands.updateWithBands ({ Band::withQ (0, 120.0f, 5.0f, 0.7f, Band::Type::both, Band::Shape::lowShelf),
                                     Band::withQ (1, 3000.0f, -4.0f, 2.0f, Band::Type::both) });
            auto points = CurveResponse::tracing ([&bands] (float f) { return bands.dbAtFrequency (f); });
            CurveResponse curve (points);
            float worst = 0.0f;
            for (float f = 20.0f; f <= 20000.0f; f *= 1.02f)
                worst = std::max (worst, std::abs (curve.dbAtFrequency (f) - bands.dbAtFrequency (f)));
            expectLessThan (worst, 0.35f);
            expectLessThan ((int) points.size(), 25, "it didn't need many points");
            expect (CurveResponse::tracing ([] (float) { return 0.0f; }).empty(), "a flat response needs none");
        }

        beginTest ("The FIR filter's response matches the curve");
        {
            CurveResponse curve ({ { 0, 60.0f, 8.0f }, { 1, 300.0f, 0.0f }, { 2, 2500.0f, -6.0f }, { 3, 8000.0f, 3.0f } });
            const int length = CurveFilter::lengthFor (sampleRate);
            auto impulse = CurveFilter::design ([&curve] (float f) { return curve.dbAtFrequency (f); }, sampleRate, length);
            expectEquals (impulse.getNumSamples(), 16384);

            // Its spectrum, from a zero-padded FFT
            const int order = 16, size = 1 << order;
            juce::dsp::FFT fft (order);
            std::vector<float> data ((size_t) size * 2, 0.0f);
            std::copy_n (impulse.getReadPointer (0), length, data.begin());
            fft.performFrequencyOnlyForwardTransform (data.data());

            float worst = 0.0f;
            for (float f = 30.0f; f <= 16000.0f; f *= 1.05f)
            {
                const int bin = juce::roundToInt (f * size / sampleRate);
                const float measured = juce::Decibels::gainToDecibels (data[(size_t) bin]);
                worst = std::max (worst, std::abs (measured - curve.dbAtFrequency ((float) bin * (float) sampleRate / (float) size)));
            }
            expectLessThan (worst, 0.5f);

            // Minimum phase: nearly all its energy comes right at the start, so it adds hardly any delay
            double total = 0.0, early = 0.0;
            for (int n = 0; n < length; ++n)
            {
                const double energy = impulse.getSample (0, n) * impulse.getSample (0, n);
                total += energy;
                if (n < (int) (0.005 * sampleRate))
                    early += energy;
            }
            expectGreaterThan (early / total, 0.95, "95% of it is in the first 5 ms");
        }

        beginTest ("Split ears: each ear gets its own curve, with the same timing in both");
        {
            CurveResponse left ({ { 0, 100.0f, 0.0f }, { 1, 1000.0f, 6.0f }, { 2, 10000.0f, 0.0f } });
            CurveResponse right ({ { 0, 100.0f, 0.0f }, { 1, 1500.0f, -4.0f }, { 2, 10000.0f, 2.0f } });
            auto impulse = CurveFilter::designSplit ([&] (float f) { return left.dbAtFrequency (f); },
                                                     [&] (float f) { return right.dbAtFrequency (f); }, sampleRate);
            expectEquals (impulse.getNumChannels(), 2);

            const int order = 16, size = 1 << order;
            juce::dsp::FFT fft (order);
            auto spectrum = [&] (int channel)
            {
                std::vector<std::complex<float>> time ((size_t) size), frequency ((size_t) size);
                for (int n = 0; n < impulse.getNumSamples(); ++n)
                    time[(size_t) n] = impulse.getSample (channel, n);
                fft.perform (time.data(), frequency.data(), false);
                return frequency;
            };
            const auto l = spectrum (0), r = spectrum (1);

            float worstLevel = 0.0f, worstPhase = 0.0f;
            for (float f = 300.0f; f <= 16000.0f; f *= 1.05f)
            {
                const int bin = juce::roundToInt (f * size / sampleRate);
                const float at = (float) bin * (float) sampleRate / (float) size;
                worstLevel = std::max (worstLevel, std::abs (juce::Decibels::gainToDecibels (std::abs (l[(size_t) bin])) - left.dbAtFrequency (at)));
                worstLevel = std::max (worstLevel, std::abs (juce::Decibels::gainToDecibels (std::abs (r[(size_t) bin])) - right.dbAtFrequency (at)));
                worstPhase = std::max (worstPhase, std::abs (std::arg (l[(size_t) bin] * std::conj (r[(size_t) bin]))));
            }
            expectLessThan (worstLevel, 0.5f, "each ear matches its curve");
            expectLessThan (worstPhase, 0.02f, "and the two ears' phase is the same, so the timing between them is untouched");

            // A delay of about 11 ms, the same for both ears
            const int expectedDelay = CurveFilter::splitLengthFor (sampleRate) / 2;
            expectWithinAbsoluteError (expectedDelay, 512, 0);
        }

        beginTest ("Splitting a curve adds a tweak for each ear on top of the shared curve; joining keeps the shared curve");
        {
            CabinEqAudioProcessor processor;
            auto profile = processor.getSelectedProfile();
            profile.setPoints ({ { 0, 200.0f, 3.0f }, { 1, 4000.0f, -2.0f } });
            profile.setCurveSplit (true);
            auto split = profile.getBandProfile();
            expect (split.isSplit());
            expectEquals (profile.getNumPoints (BandProfile::leftTweak), 0, "the ears start with no tweaks");
            expectWithinAbsoluteError (split.curveDbAt (200.0f, 0), 3.0f, 0.01f, "so they both hear the shared curve");

            profile.addPoint ({ 0, 4000.0f, 5.0f }, BandProfile::rightTweak);
            split = profile.getBandProfile();
            expectWithinAbsoluteError (split.curveDbAt (4000.0f, 1), 3.0f, 0.01f, "the right ear hears both plus its tweak");
            expectWithinAbsoluteError (split.curveDbAt (4000.0f, 0), -2.0f, 0.01f, "the left doesn't");

            // Editing the shared curve moves both ears, keeping the tweak
            profile.updatePoint ({ 1, 4000.0f, 0.0f });
            split = profile.getBandProfile();
            expectWithinAbsoluteError (split.curveDbAt (4000.0f, 1), 5.0f, 0.01f);
            expectWithinAbsoluteError (split.curveDbAt (4000.0f, 0), 0.0f, 0.01f);

            // It round-trips through saved state
            auto copy = CabinEqProfile::createTree ("Copy", profile.getBandProfile());
            expectEquals (CabinEqProfile (copy, nullptr).getNumPoints (BandProfile::rightTweak), 1);

            processor.getUndoManager().beginNewTransaction();
            profile.setCurveSplit (false);
            expect (! profile.getBandProfile().isSplit());
            expectEquals (profile.getNumPoints(), 2, "joined: the shared curve stays");
            expectWithinAbsoluteError (profile.getBandProfile().curveDbAt (4000.0f, 1), 0.0f, 0.01f, "and the tweaks go");
            processor.undo();
            expectEquals (profile.getNumPoints (BandProfile::rightTweak), 1, "undo brings the tweak back");
        }

        beginTest ("Bands and curve are independent, and both on they stack");
        {
            CabinEqAudioProcessor processor;
            processor.parameters.getParameter (ParamIDs::autoGain)->setValueNotifyingHost (0.0f);
            processor.setPlayConfigDetails (2, 2, sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);

            auto profile = processor.getSelectedProfile();
            profile.setBandsOn (true), profile.setCurveOn (false);
            profile.addBand (Band::withQ (0, 1000.0f, 6.0f, 0.3f, Band::Type::both));
            profile.setPoints ({ { 0, 1000.0f, 6.0f } });

            auto gainAt1k = [&processor] (int blocks)
            {
                juce::AudioBuffer<float> buffer (2, blockSize);
                juce::MidiBuffer midi;
                double phase = 0.0, in = 0.0, out = 0.0;
                for (int block = 0; block < blocks; ++block)
                {
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const auto sample = (float) (0.1 * std::sin (phase));
                        phase += juce::MathConstants<double>::twoPi * 1000.0 / sampleRate;
                        buffer.setSample (0, i, sample);
                        buffer.setSample (1, i, sample);
                        if (block >= blocks / 2) in += sample * sample;
                    }
                    processor.processBlock (buffer, midi);
                    if (block >= blocks / 2)
                        for (int i = 0; i < blockSize; ++i)
                            out += buffer.getSample (0, i) * buffer.getSample (0, i);
                }
                return (float) (10.0 * std::log10 (out / in));
            };
            auto settle = [&] (int blocks) { juce::Thread::sleep (300); gainAt1k (40); juce::Thread::sleep (300); return gainAt1k (blocks); };

            expectWithinAbsoluteError (settle (200), 6.0f, 0.3f, "bands alone: +6");

            profile.setCurveOn (true);
            expectWithinAbsoluteError (settle (200), 12.0f, 0.4f, "bands and curve: +6 and +6 stack to +12");
            expectEquals (profile.getNumPoints(), 1, "the curve's points are still there");

            profile.setBandsOn (false);
            expectWithinAbsoluteError (settle (200), 6.0f, 0.3f, "curve alone: +6");
            expectEquals (profile.getNumBands(), 1, "the bands are still there");

            profile.setBandsOn (true), profile.setCurveOn (false);
            expectWithinAbsoluteError (settle (200), 6.0f, 0.3f, "and back to bands alone");
        }

        beginTest ("With both layers on, the layer you edit is the one you last picked; with one on, it's that one");
        {
            CabinEqAudioProcessor processor;
            auto profile = processor.getSelectedProfile();
            profile.setBandsOn (true), profile.setCurveOn (true);
            processor.setEditingCurve (false);
            expect (! processor.isEditingCurve(), "bands, when you last picked bands");
            processor.setEditingCurve (true);
            expect (processor.isEditingCurve(), "the curve, once you pick it");
            profile.setCurveOn (false);
            expect (! processor.isEditingCurve(), "with only bands on, you edit the bands");
        }

        beginTest ("A point can differ between the ears: each ear's curve goes through its own version of it");
        {
            const CurvePoint point { 0, 1000.0f, 2.0f, 0.5f, 6.0f }; // half an octave higher, and 6 dB louder, in the left ear
            expectWithinAbsoluteError (point.forEar (0).freq, 1000.0f * std::pow (2.0f, 0.25f), 0.1f);
            expectWithinAbsoluteError (point.forEar (1).freq, 1000.0f / std::pow (2.0f, 0.25f), 0.1f);
            expectWithinAbsoluteError (point.forEar (0).gain, 5.0f, 0.001f);
            expectWithinAbsoluteError (point.forEar (1).gain, -1.0f, 0.001f);

            BandProfile curve (std::vector<CurvePoint> { { 0, 200.0f, 0.0f }, point, { 2, 8000.0f, 0.0f } }, 0.0f);
            expect (curve.earsDiffer());
            expectWithinAbsoluteError (curve.curveDbAt (point.forEar (0).freq, 0), 5.0f, 0.01f, "the left ear's curve goes through its version");
            expectWithinAbsoluteError (curve.curveDbAt (point.forEar (1).freq, 1), -1.0f, 0.01f, "and the right's through its");
            expectWithinAbsoluteError (curve.curveDbAt (1000.0f, -2), 2.0f, 0.01f, "as drawn, it's where the point is");
            expectWithinAbsoluteError (curve.curveDbAt (200.0f, 0), curve.curveDbAt (200.0f, 1), 0.001f, "a point with no difference is the same in both");
            expect (! BandProfile (std::vector<CurvePoint> { { 0, 200.0f, 3.0f } }, 0.0f).earsDiffer());

            // Saved with the profile, and gone from it when it's zero again
            auto tree = CabinEqProfile::createTree ("Ears", curve);
            CabinEqProfile saved (tree, nullptr);
            auto read = *saved.getPoint (1);
            expectWithinAbsoluteError (read.freqSplit, 0.5f, 0.0001f);
            expectWithinAbsoluteError (read.gainSplit, 6.0f, 0.0001f);
            read.freqSplit = read.gainSplit = 0.0f;
            saved.updatePoint (read);
            expect (! saved.getBandProfile().earsDiffer());
            expect (! tree.toXmlString().contains ("Split="), "nothing's kept for a point that's the same in both ears");
        }

        beginTest ("A point that's louder in one ear plays that way through the processor, with no Split L/R needed");
        {
            CabinEqAudioProcessor processor;
            processor.parameters.getParameter (ParamIDs::autoGain)->setValueNotifyingHost (0.0f);
            processor.setPlayConfigDetails (2, 2, sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);

            auto profile = processor.getSelectedProfile();
            profile.setBandsOn (false), profile.setCurveOn (true);
            profile.setPoints ({ { 0, 1000.0f, 2.0f, 0.0f, 6.0f } }); // one point: +5 dB in the left ear, -1 in the right, everywhere

            auto gains = [&processor] (int blocks)
            {
                juce::AudioBuffer<float> buffer (2, blockSize);
                juce::MidiBuffer midi;
                double phase = 0.0, in = 0.0, outL = 0.0, outR = 0.0;
                for (int block = 0; block < blocks; ++block)
                {
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const auto sample = (float) (0.1 * std::sin (phase));
                        phase += juce::MathConstants<double>::twoPi * 1000.0 / sampleRate;
                        buffer.setSample (0, i, sample);
                        buffer.setSample (1, i, sample);
                        if (block >= blocks / 2) in += sample * sample;
                    }
                    processor.processBlock (buffer, midi);
                    if (block >= blocks / 2)
                        for (int i = 0; i < blockSize; ++i)
                        {
                            outL += buffer.getSample (0, i) * buffer.getSample (0, i);
                            outR += buffer.getSample (1, i) * buffer.getSample (1, i);
                        }
                }
                return std::pair { (float) (10.0 * std::log10 (outL / in)), (float) (10.0 * std::log10 (outR / in)) };
            };

            juce::Thread::sleep (300);
            gains (40);
            juce::Thread::sleep (300);
            auto [leftGain, rightGain] = gains (200);
            expectWithinAbsoluteError (leftGain, 5.0f, 0.3f);
            expectWithinAbsoluteError (rightGain, -1.0f, 0.3f);
        }

        beginTest ("A split curve plays each ear its own gain through the processor");
        {
            CabinEqAudioProcessor processor;
            processor.parameters.getParameter (ParamIDs::autoGain)->setValueNotifyingHost (0.0f);
            processor.setPlayConfigDetails (2, 2, sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);

            auto profile = processor.getSelectedProfile();
            profile.setBandsOn (false), profile.setCurveOn (true);
            profile.setPoints ({ { 0, 1000.0f, 1.0f } });
            profile.setCurveSplit (true);
            profile.setPoints ({ { 0, 1000.0f, 5.0f } }, BandProfile::leftTweak);
            profile.setPoints ({ { 0, 1000.0f, -5.0f } }, BandProfile::rightTweak);

            auto gains = [&processor] (int blocks)
            {
                juce::AudioBuffer<float> buffer (2, blockSize);
                juce::MidiBuffer midi;
                double phase = 0.0, in = 0.0, outL = 0.0, outR = 0.0;
                for (int block = 0; block < blocks; ++block)
                {
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const auto sample = (float) (0.1 * std::sin (phase));
                        phase += juce::MathConstants<double>::twoPi * 1000.0 / sampleRate;
                        buffer.setSample (0, i, sample);
                        buffer.setSample (1, i, sample);
                        if (block >= blocks / 2) in += sample * sample;
                    }
                    processor.processBlock (buffer, midi);
                    if (block >= blocks / 2)
                        for (int i = 0; i < blockSize; ++i)
                        {
                            outL += buffer.getSample (0, i) * buffer.getSample (0, i);
                            outR += buffer.getSample (1, i) * buffer.getSample (1, i);
                        }
                }
                return std::pair { (float) (10.0 * std::log10 (outL / in)), (float) (10.0 * std::log10 (outR / in)) };
            };

            juce::Thread::sleep (300);
            gains (40);
            juce::Thread::sleep (300);
            auto [leftGain, rightGain] = gains (200);
            expectWithinAbsoluteError (leftGain, 6.0f, 0.3f);
            expectWithinAbsoluteError (rightGain, -4.0f, 0.3f);
        }

        beginTest ("A curve profile plays through the processor, and switching back to bands undoes it");
        {
            CabinEqAudioProcessor processor;
            processor.parameters.getParameter (ParamIDs::autoGain)->setValueNotifyingHost (0.0f);
            processor.setPlayConfigDetails (2, 2, sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);

            auto profile = processor.getSelectedProfile();
            profile.setPoints ({ { 0, 1000.0f, 6.0f } }); // one point: +6 dB everywhere
            profile.setBandsOn (false), profile.setCurveOn (true);

            auto gainAt1k = [&processor] (int blocks)
            {
                juce::AudioBuffer<float> buffer (2, blockSize);
                juce::MidiBuffer midi;
                double phase = 0.0, in = 0.0, out = 0.0;
                for (int block = 0; block < blocks; ++block)
                {
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const auto sample = (float) (0.1 * std::sin (phase));
                        phase += juce::MathConstants<double>::twoPi * 1000.0 / sampleRate;
                        buffer.setSample (0, i, sample);
                        buffer.setSample (1, i, sample);
                        if (block >= blocks / 2) in += sample * sample;
                    }
                    processor.processBlock (buffer, midi);
                    if (block >= blocks / 2)
                        for (int i = 0; i < blockSize; ++i)
                            out += buffer.getSample (0, i) * buffer.getSample (0, i);
                }
                return (float) (10.0 * std::log10 (out / in));
            };

            // The design happens in the background; give it a moment
            juce::Thread::sleep (300);
            gainAt1k (40);
            juce::Thread::sleep (300);
            expectWithinAbsoluteError (gainAt1k (200), 6.0f, 0.3f);

            profile.setBandsOn (true), profile.setCurveOn (false);
            juce::Thread::sleep (300);
            gainAt1k (40);
            juce::Thread::sleep (300);
            expectWithinAbsoluteError (gainAt1k (200), 0.0f, 0.1f, "back to bands (there are none)");
        }

        beginTest ("Dragging a point changes the sound smoothly, without clicks");
        {
            CurveFilter filter;
            filter.setCurve (std::vector<CurvePoint> { { 0, 100.0f, 0.0f } });
            filter.prepare ({ sampleRate, (juce::uint32) blockSize, 2 });

            juce::AudioBuffer<float> buffer (2, blockSize);
            double phase = 0.0;
            float last = 0.0f, maxStep = 0.0f;
            for (int block = 0; block < 400; ++block)
            {
                // Drag a point from 0 to +12 dB over about a second, a new position every other block
                if (block % 2 == 0 && block < 200)
                    filter.setCurve (std::vector<CurvePoint> { { 0, 100.0f, 12.0f * (float) block / 200.0f } });

                for (int i = 0; i < blockSize; ++i)
                {
                    const auto sample = (float) (0.05 * std::sin (phase));
                    phase += juce::MathConstants<double>::twoPi * 60.0 / sampleRate;
                    buffer.setSample (0, i, sample);
                    buffer.setSample (1, i, sample);
                }
                juce::dsp::AudioBlock<float> block2 (buffer);
                filter.process (block2);
                juce::Thread::sleep (1); // let the designer keep up, as it would in real time

                for (int i = 0; i < blockSize; ++i)
                {
                    const float sample = buffer.getSample (0, i);
                    if (block > 4)
                        maxStep = std::max (maxStep, std::abs (sample - last));
                    last = sample;
                }
            }
            // A 60 Hz sine at up to about 0.2 moves at most ~0.0016 a sample; a click would be far more
            expectLessThan (maxStep, 0.01f);
        }
    }
};

//==============================================================================
class GuidedSearchTests : public juce::UnitTest
{
public:
    GuidedSearchTests() : juce::UnitTest ("Guided calibration", "CabinEQ") {}

    /// A curve for the search to work on, and a record of what it asked for
    struct Bench
    {
        GuidedSearch::Vector curve, heard;
        std::vector<GuidedSearch::Arrangement> played;
        std::vector<int> refinedTo;
        juce::StringArray events;
        int kept = 0, reverted = 0;
        std::unique_ptr<GuidedSearch> search;

        Bench()
        {
            GuidedSearch::Callbacks callbacks;
            callbacks.readVertices = [this] { return curve; };
            callbacks.preview = [this] (const GuidedSearch::Vector& v) { heard = v; };
            callbacks.commit = [this] (const GuidedSearch::Vector& v) { curve = heard = v; ++kept; };
            callbacks.revert = [this] (const GuidedSearch::Vector& v) { heard = v; ++reverted; };
            callbacks.refine = [this] (int count)
            {
                // Each new vertex between two old ones takes their average, as a curve through them would nearly
                const int before = (int) curve.size() / 2;
                GuidedSearch::Vector finer ((size_t) count * 2, 0.0f);
                for (int ear = 0; ear < 2 && before > 1; ++ear)
                    for (int i = 0; i < count; ++i)
                    {
                        const float at = (float) i * (float) (before - 1) / (float) (count - 1);
                        const int below = std::min ((int) at, before - 2);
                        finer[(size_t) (ear * count + i)] = curve[(size_t) (ear * before + below)] * (1.0f - (at - (float) below))
                                                          + curve[(size_t) (ear * before + below + 1)] * (at - (float) below);
                    }
                curve = finer;
                refinedTo.push_back (count);
                return curve;
            };
            callbacks.playArrangement = [this] (const GuidedSearch::Arrangement& arrangement) { played.push_back (arrangement); };
            callbacks.log = [this] (const juce::var& line) { events.add (line["event"].toString()); };
            search = std::make_unique<GuidedSearch> (GuidedSearch::Config(), std::move (callbacks));
        }

        /// Hears a new arrangement through, if that's what it's waiting for
        void listenFirst()
        {
            if (search->getPhase() == GuidedSearch::Phase::introducing)
                search->framePlayed();
        }

        /// Explores to (x, y), lets go, hears it out, and says whether it's better
        void choose (float x, float y, bool better)
        {
            listenFirst();
            search->padMoved ({ x, y });
            search->padReleased();
            search->framePlayed();
            search->choose (better);
        }

        /// Hears before and after on a check, and answers
        void check (GuidedSearch::Response response)
        {
            search->framePlayed(); // before has played: now after
            search->respond (response);
        }

        void keep (float x, float y)
        {
            choose (x, y, true);
            check (GuidedSearch::Response::better);
            check (GuidedSearch::Response::same);
        }

        void skip() { search->choose (false); }
    };

    void runTest() override
    {
        using Phase = GuidedSearch::Phase;
        using Response = GuidedSearch::Response;
        using Dimension = GuidedSearch::Dimension;
        using Position = GuidedSearch::Position;
        using Arrangement = GuidedSearch::Arrangement;

        // The eight corners, however they're ordered
        auto corners = []
        {
            std::vector<Position> all;
            for (float level : { -1.0f, 1.0f })
                for (float height : { -1.0f, 1.0f })
                    for (float pan : { -1.0f, 1.0f })
                        all.push_back ({ pan, height, level });
            return all;
        };
        auto contains = [] (const std::vector<Position>& positions, const Position& position)
        {
            return std::find (positions.begin(), positions.end(), position) != positions.end();
        };
        auto hasEveryCorner = [&] (const Arrangement& arrangement)
        {
            const auto positions = arrangement.positions();
            for (const auto& corner : corners())
                if (! contains (positions, corner))
                    return false;
            return true;
        };
        auto sameSounds = [&] (const Arrangement& a, const Arrangement& b)
        {
            const auto first = a.positions(), second = b.positions();
            if (first.size() != second.size())
                return false;
            for (const auto& position : first)
                if (! contains (second, position))
                    return false;
            return true;
        };
        auto withLayerBetween = [] (Dimension dimension, float at)
        {
            Arrangement arrangement;
            arrangement.layers[(size_t) dimension] = { -1.0f, at, 1.0f };
            return arrangement;
        };

        beginTest ("It starts with five vertices, the planes in the order given, the widest range, and the corners of a box");
        {
            Bench bench;
            bench.search->begin();
            expect (bench.refinedTo == std::vector<int> { 5 }, "the curve's made five vertices");
            expectEquals (bench.search->getVertexCount(), 5);
            expectWithinAbsoluteError (bench.search->getRangeDb(), 30.0f, 0.001f);
            expectEquals (bench.search->getNumStructuredPlanes(), 13, "4 of (C, C next), 5 of (C, D), 4 of (D, D next)");
            expectEquals (bench.search->getPassSize(), 13, "a pass is every plane once");

            // Left ear's five gains, then the right's. C is both ears; D is left up, right down.
            const auto& planes = bench.search->getStructuredPlanes();
            expect (planes[0].u == GuidedSearch::Vector { 0, 0, 0, 1, 0,  0, 0, 0, 1, 0 }, "first: both ears at the fourth vertex...");
            expect (planes[0].v == GuidedSearch::Vector { 0, 0, 0, 0, 1,  0, 0, 0, 0, 1 }, "...with both ears at the fifth, the highest pair");
            expect (planes[3].u == GuidedSearch::Vector { 1, 0, 0, 0, 0,  1, 0, 0, 0, 0 }, "down to the lowest pair");
            expect (planes[4].u == GuidedSearch::Vector { 0, 0, 0, 0, 1,  0, 0, 0, 0, 1 }, "then each vertex's level...");
            expect (planes[4].v == GuidedSearch::Vector { 0, 0, 0, 0, 1,  0, 0, 0, 0, -1 }, "...with its difference between the ears, from the highest");
            expect (planes[9].u == GuidedSearch::Vector { 0, 0, 0, 1, 0,  0, 0, 0, -1, 0 }, "then neighbouring differences");
            expect (planes[9].v == GuidedSearch::Vector { 0, 0, 0, 0, 1,  0, 0, 0, 0, -1 });

            expectEquals (bench.search->getPlane().structuredIndex, 0);
            const auto& arrangement = bench.search->getArrangement();
            expectEquals (arrangement.size(), 8, "what you judge is all three dimensions at once: two layers of each");
            expect (! arrangement.middleDimension().has_value());
            expect (hasEveryCorner (arrangement), "left and right, low and high, far and near");
            expectEquals ((int) bench.played.size(), 1, "and it's playing");
        }

        beginTest ("An arrangement's read like a book: the near side first, each side along its rows from the top, each row from the left");
        {
            const Arrangement box;
            const std::vector<Position> expected { { -1, 1, 1 }, { 1, 1, 1 }, { -1, -1, 1 }, { 1, -1, 1 },         // pan, height, level: the near side...
                                                   { -1, 1, -1 }, { 1, 1, -1 }, { -1, -1, -1 }, { 1, -1, -1 } };   // ...then the far one
            expect (box.positions() == expected);

            // A layer between low and high is a row between: six to a side
            const std::vector<Position> withRow { { -1, 1, 1 }, { 1, 1, 1 }, { -1, 0, 1 }, { 1, 0, 1 }, { -1, -1, 1 }, { 1, -1, 1 },
                                                  { -1, 1, -1 }, { 1, 1, -1 }, { -1, 0, -1 }, { 1, 0, -1 }, { -1, -1, -1 }, { 1, -1, -1 } };
            expect (withLayerBetween (Dimension::height, 0.0f).positions() == withRow);
            // One between left and right makes each row three long
            const auto withColumn = withLayerBetween (Dimension::width, 0.5f).positions();
            expect (withColumn[0] == Position { -1, 1, 1 } && withColumn[1] == Position { 0.5f, 1, 1 } && withColumn[2] == Position { 1, 1, 1 }
                    && withColumn[3] == Position { -1, -1, 1 });
            // And one between far and near is a whole side between them
            const auto withSide = withLayerBetween (Dimension::depth, 0.0f).positions();
            expect (withSide[3] == Position { 1, -1, 1 } && withSide[4] == Position { -1, 1, 0 } && withSide[8] == Position { -1, 1, -1 });

            // Every arrangement there is: the corners, and a layer between in each dimension, wherever it can be
            std::vector<Arrangement> all { box };
            for (auto dimension : { Dimension::width, Dimension::height, Dimension::depth })
                for (float at : { 0.0f, -0.5f, 0.5f })
                    all.push_back (withLayerBetween (dimension, at));
            for (const auto& arrangement : all)
            {
                const auto positions = arrangement.positions();
                expectEquals ((int) positions.size(), arrangement.middleDimension().has_value() ? 12 : 8);
                expectEquals (arrangement.size(), (int) positions.size());
                expect (hasEveryCorner (arrangement), "the corners are always there");
                for (size_t i = 0; i + 1 < positions.size(); ++i)
                {
                    const auto& from = positions[i];
                    const auto& to = positions[i + 1];
                    expect (to.level < from.level
                            || (to.level == from.level && (to.height < from.height || (to.height == from.height && to.pan > from.pan))),
                            "reading order: on to the right, else down a row, else back a side");
                }

                // Another order is the same sounds, down each side's columns, and still a side at a time
                const auto other = arrangement.reordered();
                expect (sameSounds (arrangement, other) && ! (other.positions() == positions));
                expect (other.reordered() == arrangement);
                const auto columns = other.positions();
                expect (columns[0] == positions[0], "from the same corner");
                expect (columns[1].pan == columns[0].pan && columns[1].height < columns[0].height, "then the one under it");
                for (size_t i = 0; i + 1 < columns.size(); ++i)
                    expect (columns[i + 1].level <= columns[i].level);
            }

            // Each sound as many times as asked before the next
            const auto bursts = box.bursts (4);
            expectEquals ((int) bursts.size(), 32);
            for (int i = 0; i < 32; ++i)
                expect (bursts[(size_t) i] == expected[(size_t) (i / 4)], "burst " + juce::String (i));
            expectEquals ((int) box.bursts (2).size(), 16);
            expectLessOrEqual ((int) withLayerBetween (Dimension::height, 0.0f).bursts (8).size(), CalibrationPlayer::maxSequenceLength,
                               "the longest there is, twelve sounds eight times each, fits in what the player can hold");
        }

        beginTest ("The order's the same every turn, and all through a turn");
        {
            Bench bench;
            bench.search->begin();
            bench.listenFirst();
            const auto first = bench.search->getArrangement();
            expect (first == Arrangement(), "the box, in reading order");

            // Dragging, letting go, hearing where it started: always the same sounds in the same order
            bench.search->padMoved ({ 0.2f, 0.1f });
            bench.search->padReleased();
            bench.search->setHearingStart (true);
            bench.search->setHearingStart (false);
            bench.search->framePlayed();
            for (const auto& played : bench.played)
                expect (played == first);

            for (int turn = 0; turn < 4; ++turn)
            {
                bench.skip();
                expect (bench.search->getArrangement() == first, "so you always know where you are in it");
            }
        }

        beginTest ("The arrangement plays once through before the pad does anything, the first time it comes up");
        {
            Bench bench;
            bench.search->begin();
            expect (bench.search->getPhase() == Phase::introducing);
            expect (! bench.search->canExplore());
            bench.search->padMoved ({ 0.5f, 0.5f });
            expect (bench.heard.empty(), "the pad does nothing yet");
            bench.search->framePlayed();
            expect (bench.search->getPhase() == Phase::exploring && bench.search->canExplore(), "once it's played through, it's yours");
            bench.search->padMoved ({ 0.5f, 0.0f });
            expectWithinAbsoluteError (bench.heard[3], 15.0f, 0.001f);

            bench.skip();
            expect (bench.search->getPhase() == Phase::exploring, "you know these sounds now, in whatever order");
        }

        beginTest ("The pad previews from the turn's starting curve, by the range along each axis");
        {
            Bench bench;
            bench.search->begin();
            bench.curve = { 1, 2, 3, 4, 5,  1, 2, 3, 4, 5 };
            bench.skip(); // so the next turn starts from that curve
            bench.listenFirst();
            // The second plane: both ears at the third vertex across, at the fourth up
            bench.search->padMoved ({ 0.5f, -1.0f });
            expect (bench.heard == GuidedSearch::Vector { 1, 2, 18, -26, 5,  1, 2, 18, -26, 5 }, "half the range up one axis, all of it down the other");
            bench.search->padMoved ({ 0.1f, 0.0f });
            expect (bench.heard == GuidedSearch::Vector { 1, 2, 6, 4, 5,  1, 2, 6, 4, 5 }, "from the start each time, not from where the pad was");
            expect (bench.curve == GuidedSearch::Vector { 1, 2, 3, 4, 5,  1, 2, 3, 4, 5 }, "and nothing's kept yet");
        }

        beginTest ("A choice has to be heard out, and then hold up in another order and with more positions, to be kept");
        {
            Bench bench;
            bench.search->begin();
            bench.listenFirst();
            const auto turn = bench.search->getArrangement();

            bench.search->padMoved ({ 0.5f, 0.0f });
            expect (! bench.search->canChoose(), "not while you're still dragging");
            bench.search->padReleased();
            expect (bench.search->getPhase() == Phase::settling);
            expect (! bench.search->canChoose(), "nor until it's all played once through with it standing still");
            bench.search->framePlayed();
            expect (bench.search->canChoose());

            bench.search->choose (true);
            expect (bench.search->getPhase() == Phase::validatingBefore, "first the starting curve...");
            expect (bench.heard == bench.search->getStart());
            const auto firstCheck = bench.search->getArrangement();
            expect (sameSounds (firstCheck, turn) && firstCheck.readsDownColumns, "...on the same sounds in another order, down the columns: still every dimension at once");
            expect (bench.search->getTurnArrangement() == turn);
            expect (! bench.search->canRespond(), "no answering before the change has been heard against it");
            bench.search->framePlayed();
            expect (bench.search->getPhase() == Phase::validatingAfter, "then the change...");
            expect (bench.search->getArrangement() == firstCheck, "...on exactly the same sounds, in the same order");
            expectWithinAbsoluteError (bench.heard[3], 15.0f, 0.001f);
            expect (bench.search->canRespond());
            bench.search->framePlayed();
            expect (bench.search->getPhase() == Phase::validatingBefore && bench.search->canRespond(), "and round again until you answer");

            bench.search->respond (Response::same);
            expect (bench.search->getPhase() == Phase::validatingBefore, "a second check...");
            const auto secondCheck = bench.search->getArrangement();
            expect (secondCheck.middleDimension().has_value() && secondCheck.size() == 12, "...with positions the choice wasn't made on: a layer between");
            expect (hasEveryCorner (secondCheck), "as well as the corners, not instead of them");
            expectEquals (bench.search->getValidationIndex(), 1);
            expectEquals (bench.kept, 0);
            bench.check (Response::better);
            expectEquals (bench.kept, 1, "worse on neither: kept");
            expectWithinAbsoluteError (bench.curve[3], 15.0f, 0.001f);
        }

        beginTest ("Worse on either check, or no better to begin with, and it's dropped for the next structured plane");
        {
            Bench bench;
            bench.search->begin();
            bench.choose (0.5f, 0.5f, true);
            bench.check (Response::better);
            bench.check (Response::worse);
            expectEquals (bench.kept, 0);
            expectEquals (bench.reverted, 1, "back to the curve it started from");
            expect (bench.curve == GuidedSearch::Vector (10, 0.0f));
            expectEquals (bench.search->getPlane().structuredIndex, 1, "on to the next structured plane");
            expect (bench.search->getPhase() == Phase::exploring);

            bench.choose (0.3f, 0.0f, false);
            expectEquals (bench.search->getPlane().structuredIndex, 2);
            bench.skip(); // skipped without even moving
            expectEquals (bench.search->getPlane().structuredIndex, 3);
            expectEquals (bench.kept, 0);
        }

        beginTest ("A kept choice that touched the pad's edge gets the same plane and the same sounds again, recentred");
        {
            Bench bench;
            bench.search->begin();
            const auto arrangement = bench.search->getArrangement();
            bench.keep (1.0f, 0.2f);
            expectEquals (bench.search->getPlane().structuredIndex, 0, "the same plane");
            expect (! bench.search->getPlane().isAdaptive);
            expect (bench.search->getArrangement() == arrangement, "with the same sounds in the same order");
            expectWithinAbsoluteError (bench.search->getStart()[3], 30.0f, 0.001f, "from where it got to");
            expectWithinAbsoluteError (bench.search->getRangeDb(), 30.0f, 0.001f, "at the same range");
            expect (bench.search->getPad() == juce::Point<float>(), "with the pad back in the middle");
            bench.search->padMoved ({ 1.0f, 0.0f });
            expectWithinAbsoluteError (bench.heard[3], 60.0f, 0.001f, "so it can go on past the range");
        }

        beginTest ("A kept choice inside the pad makes an adaptive plane: the movement, and the least-used direction apart from it");
        {
            Bench bench;
            bench.search->begin();
            bench.keep (0.5f, 0.25f); // 15 dB at the fourth vertex and 7.5 at the fifth, in both ears
            const auto& plane = bench.search->getPlane();
            expect (plane.isAdaptive);
            expect (plane.u == GuidedSearch::Vector { 0, 0, 0, 1, 0.5f,  0, 0, 0, 1, 0.5f }, "across is that movement, its largest entry 1");
            expectWithinAbsoluteError (GuidedSearch::dot (plane.u, plane.v), 0.0f, 1.0e-4f, "up has nothing of it left in");
            expectWithinAbsoluteError (GuidedSearch::largest (plane.v), 1.0f, 1.0e-5f);
            // Used so far: both ears at the fourth and fifth (the first plane). Of the rest, the next in the queue is the third.
            expect (plane.v == GuidedSearch::Vector { 0, 0, 1, 0, 0,  0, 0, 1, 0, 0 }, "the least-used direction, by the queue's order: both ears at the third vertex");
            expectEquals (bench.search->getArrangement().size(), 8, "still judged on the whole arrangement");

            // Continue the movement: left undoes it, right goes further
            bench.search->padMoved ({ -0.5f, 0.0f });
            expectWithinAbsoluteError (bench.heard[3], 0.0f, 0.001f, "left on the pad undoes it");

            bench.keep (0.2f, 0.4f);
            expect (bench.search->getPlane().isAdaptive, "a second adaptive turn");
            bench.keep (0.2f, 0.4f);
            expect (! bench.search->getPlane().isAdaptive, "after two running, a structured one");
            expectEquals (bench.search->getPlane().structuredIndex, 1, "the next in the queue");
        }

        beginTest ("After two adaptive turns running the next is structured, even if the last touched the edge");
        {
            Bench bench;
            bench.search->begin();
            bench.keep (0.5f, 0.25f);
            expect (bench.search->getPlane().isAdaptive);
            bench.keep (1.0f, 0.0f); // at the edge: the same adaptive plane again, which is the second running
            expect (bench.search->getPlane().isAdaptive);
            bench.keep (1.0f, 0.0f); // at the edge again, but that's two
            expect (! bench.search->getPlane().isAdaptive);
            expectEquals (bench.search->getPlane().structuredIndex, 1);
        }

        beginTest ("The other axis: least used first, then the queue's order, and never one nearly parallel to the movement");
        {
            using Direction = GuidedSearch::Direction;
            const GuidedSearch::Vector movement { 1.0f, 0.5f, 0.0f };
            std::vector<Direction> pool { { { 1.0f, 0.55f, 0.0f }, "nearly the movement", 0, 0 },
                                          { { 0.0f, 1.0f, 0.0f }, "second", 1, 1 },
                                          { { 0.0f, 0.0f, 1.0f }, "third", 0, 3 },
                                          { { 0.0f, 1.0f, 1.0f }, "fourth", 0, 2 } };
            expectGreaterThan (GuidedSearch::cosine (movement, pool[0].vector), 0.95f);
            expectEquals (GuidedSearch::leastUsedIndependent (movement, pool, 0.95f), 3, "not the nearly parallel one; of the unused, the earlier in the queue");
            pool[3].uses = 1;
            expectEquals (GuidedSearch::leastUsedIndependent (movement, pool, 0.95f), 2, "fewer uses comes first");
            pool[2].uses = 2;
            expectEquals (GuidedSearch::leastUsedIndependent (movement, pool, 0.95f), 1, "equally used: the queue's order");
            expectEquals (GuidedSearch::leastUsedIndependent (movement, { pool[0] }, 0.95f), -1, "none, if they're all nearly parallel");

            // Its part along the movement is taken out, and what's left has a largest entry of 1
            const auto apart = GuidedSearch::apartFrom (pool[1].vector, movement);
            expectWithinAbsoluteError (GuidedSearch::dot (apart, movement), 0.0f, 1.0e-5f);
            expectWithinAbsoluteError (GuidedSearch::largest (apart), 1.0f, 1.0e-5f);
            expect (apart == GuidedSearch::Vector { -0.5f, 1.0f, 0.0f });
            expect (GuidedSearch::apartFrom (movement, movement).empty(), "nothing's left of the movement itself");
        }

        beginTest ("Hear start plays the curve the turn began with, and the choice then gets its whole time through again");
        {
            Bench bench;
            bench.search->begin();
            bench.search->setHearingStart (true);
            expect (! bench.search->isHearingStart(), "not while the arrangement's being introduced");
            bench.listenFirst();

            bench.search->padMoved ({ 0.5f, 0.0f });
            bench.search->padReleased();
            bench.search->setHearingStart (true);
            expect (bench.search->isHearingStart());
            expect (bench.heard == bench.search->getStart(), "you hear where it started");
            expect (bench.search->getPad() == juce::Point<float> (0.5f, 0.0f), "and the pad's where you left it");
            bench.search->framePlayed();
            expect (! bench.search->canChoose(), "what played through wasn't your choice, so it can't be called better yet");

            bench.search->setHearingStart (false);
            expectWithinAbsoluteError (bench.heard[3], 15.0f, 0.001f, "back to your change");
            expect (bench.search->getPhase() == Phase::settling, "which plays once through again");
            bench.search->framePlayed();
            expect (bench.search->canChoose());

            bench.search->setHearingStart (true);
            bench.search->padMoved ({ 0.2f, 0.0f });
            expect (! bench.search->isHearingStart(), "dragging goes back to hearing the change");
            expectWithinAbsoluteError (bench.heard[3], 6.0f, 0.001f);

            bench.search->padReleased();
            bench.search->framePlayed();
            bench.search->choose (true);
            bench.search->setHearingStart (true);
            expect (! bench.search->isHearingStart(), "the checks play before and after by themselves");
        }

        beginTest ("A pass is every plane once; with nothing kept, a layer between, then nearer each side, then half the range, then more vertices");
        {
            Bench bench;
            bench.search->begin();

            // Say "no better" to everything
            using Stage = std::tuple<int, float, int>; // vertices, range, how many positions the arrangement's up to
            std::vector<std::pair<Stage, int>> stages;
            auto key = [&bench] { return Stage { bench.search->getVertexCount(), bench.search->getRangeDb(), bench.search->getCoverageLevel() }; };
            auto last = key();
            int turns = 0, guard = 0;
            std::set<int> firstPass;
            while (bench.search->getPhase() != Phase::finished && ++guard < 20000)
            {
                if (key() != last)
                {
                    stages.push_back ({ last, turns });
                    last = key();
                    turns = 0;
                }
                ++turns;
                if (stages.empty())
                    firstPass.insert (bench.search->getPlane().structuredIndex);
                bench.skip();
            }
            stages.push_back ({ last, turns });

            expectEquals ((int) firstPass.size(), 13, "the first pass had every plane, once each");
            const std::vector<std::pair<Stage, int>> expected {
                { { 5, 30.0f, 0 }, 13 }, { { 5, 30.0f, 1 }, 13 }, { { 5, 30.0f, 2 }, 13 }, // more positions before a smaller range
                { { 5, 15.0f, 2 }, 13 }, { { 5, 7.5f, 2 }, 13 }, { { 5, 3.75f, 2 }, 13 },
                { { 9, 15.0f, 2 }, 25 }, { { 9, 7.5f, 2 }, 25 }, { { 9, 3.75f, 2 }, 25 },
                { { 17, 15.0f, 2 }, 49 }, { { 17, 7.5f, 2 }, 49 }, { { 17, 3.75f, 2 }, 49 } };
            expectEquals ((int) stages.size(), (int) expected.size());
            for (size_t i = 0; i < std::min (stages.size(), expected.size()); ++i)
                expect (stages[i] == expected[i], "stage " + juce::String ((int) i) + ": " + juce::String (std::get<0> (stages[i].first)) + " vertices, +/-"
                                                    + juce::String (std::get<1> (stages[i].first)) + " dB, coverage " + juce::String (std::get<2> (stages[i].first))
                                                    + ", " + juce::String (stages[i].second) + " turns");
            expect (bench.refinedTo == std::vector<int> { 5, 9, 17 });
            expect (bench.search->getPhase() == Phase::finished);
            expectEquals (bench.kept, 0);
        }

        beginTest ("Something kept in a pass keeps the arrangement and the range as they are for another pass");
        {
            Bench bench;
            bench.search->begin();
            bench.keep (0.3f, 0.0f); // one improvement, on the first plane
            int structuredTurns = 0, guard = 0;
            auto skipStructured = [&] (int upTo)
            {
                while (structuredTurns < upTo && ++guard < 2000)
                {
                    if (! bench.search->getPlane().isAdaptive)
                        ++structuredTurns;
                    bench.skip();
                }
            };
            skipStructured (20); // the rest of that pass, and well into the next
            expectEquals (bench.search->getCoverageLevel(), 0, "nothing's changed");
            expectWithinAbsoluteError (bench.search->getRangeDb(), 30.0f, 0.001f);
            skipStructured (27);
            expectEquals (bench.search->getCoverageLevel(), 1, "that pass kept nothing: now there's a layer between");
            expectWithinAbsoluteError (bench.search->getRangeDb(), 30.0f, 0.001f, "before the range gets smaller");
        }

        beginTest ("A layer between: each dimension has it in turn, the corners stay, and later it's nearer one side or the other too");
        {
            Bench bench;
            bench.search->begin();
            int guard = 0;
            while (bench.search->getCoverageLevel() == 0 && ++guard < 500)
                bench.skip();
            expect (bench.search->getPhase() == Phase::introducing, "twelve sounds are new: they play once through first");
            bench.listenFirst();

            std::set<int> dimensions;
            for (int turn = 0; turn < 3; ++turn)
            {
                const auto arrangement = bench.search->getArrangement();
                expectEquals (arrangement.size(), 12, "three layers of one dimension, two of the others");
                expect (hasEveryCorner (arrangement), "the box is still all there round it");
                if (const auto middle = arrangement.middleDimension())
                {
                    dimensions.insert ((int) *middle);
                    expect (arrangement.layersOf (*middle) == std::vector<float> { -1.0f, 0.0f, 1.0f }, "halfway between");
                    expect (! arrangement.readsDownColumns, "still in reading order");
                }
                expect (bench.search->getPhase() == Phase::exploring);
                bench.skip();
            }
            expectEquals ((int) dimensions.size(), 3, "width, height and depth each had the layer between");

            while (bench.search->getCoverageLevel() == 1 && ++guard < 1000)
                bench.skip();
            expectEquals (bench.search->getCoverageLevel(), 2);
            expectWithinAbsoluteError (bench.search->getRangeDb(), 30.0f, 0.001f, "all before the range is touched");
            std::set<std::pair<int, float>> layers;
            for (int turn = 0; turn < 9; ++turn)
            {
                const auto arrangement = bench.search->getArrangement();
                if (const auto middle = arrangement.middleDimension())
                    layers.insert ({ (int) *middle, arrangement.layersOf (*middle)[1] });
                expect (hasEveryCorner (arrangement));
                bench.skip();
            }
            expectEquals ((int) layers.size(), 9, "each dimension's had it halfway, nearer its low side, and nearer its high side");
            expect (layers.count ({ (int) Dimension::height, -0.5f }) == 1 && layers.count ({ (int) Dimension::depth, 0.5f }) == 1);
        }

        beginTest ("With a layer between already, a choice is checked in another order, and with the layer in another dimension");
        {
            Bench bench;
            bench.search->begin();
            int guard = 0;
            while (bench.search->getCoverageLevel() == 0 && ++guard < 500)
                bench.skip();
            const auto turn = bench.search->getArrangement();
            bench.choose (0.4f, 0.0f, true);

            const auto firstCheck = bench.search->getArrangement();
            expect (sameSounds (firstCheck, turn) && ! (firstCheck == turn), "the same twelve, in another order");
            expect (firstCheck.middleDimension() == turn.middleDimension());
            bench.check (Response::same);
            const auto secondCheck = bench.search->getArrangement();
            expect (secondCheck.middleDimension().has_value() && secondCheck.middleDimension() != turn.middleDimension(),
                    "then positions it wasn't made on: the layer between is in another dimension");
            expect (hasEveryCorner (secondCheck));
            bench.check (Response::better);
            expectEquals (bench.kept, 1);
        }

        beginTest ("Broad directions carry over to finer vertices, and everything's logged");
        {
            Bench bench;
            bench.search->begin();
            int guard = 0;
            while (bench.search->getVertexCount() == 5 && ++guard < 5000)
                bench.skip();
            expectEquals (bench.search->getVertexCount(), 9);

            // "Both ears at the lowest of five" is now a slope down over the first three of nine
            bool found = false;
            for (const auto& direction : bench.search->getDirections())
                found |= direction.vector == GuidedSearch::Vector { 1, 0.5f, 0, 0, 0, 0, 0, 0, 0,  1, 0.5f, 0, 0, 0, 0, 0, 0, 0 };
            expect (found, "an earlier direction, as the coordinated change to the finer vertices it now is");
            expectEquals (bench.search->getNumStructuredPlanes(), 8 + 9 + 8);

            expect (bench.events.contains ("begin") && bench.events.contains ("turn") && bench.events.contains ("pass")
                    && bench.events.contains ("coverage") && bench.events.contains ("range") && bench.events.contains ("refined"));
        }

        beginTest ("The high-frequency bias bunches the points towards the top, and doubling them keeps the ones there were");
        {
            auto at = [] (int vertex, int count, float bias) { return GuidedCalibrationView::vertexFrequency (vertex, count, bias); };
            expectWithinAbsoluteError (at (0, 5, 1.5f), 20.0f, 0.01f);
            expectWithinAbsoluteError (at (4, 5, 1.5f), 20000.0f, 1.0f);
            expectWithinAbsoluteError (at (2, 5, 1.0f), 632.5f, 1.0f, "a bias of 1 is evenly spaced in octaves");
            expectWithinAbsoluteError (at (1, 5, 1.5f), 225.0f, 2.0f);
            expectWithinAbsoluteError (at (2, 5, 1.5f), 1739.0f, 10.0f, "1.5 moves the middle point up from 632 Hz to about 1.7 kHz");
            expectWithinAbsoluteError (at (3, 5, 1.5f), 8434.0f, 40.0f);
            expectGreaterThan (at (2, 5, 2.0f), at (2, 5, 1.5f), "and 2 further still");
            for (float bias : { 1.0f, 1.5f, 2.0f })
                for (int i = 0; i < 5; ++i)
                {
                    expectWithinAbsoluteError (at (2 * i, 9, bias), at (i, 5, bias), at (i, 5, bias) * 1.0e-4f, "nine points include the five");
                    expectWithinAbsoluteError (at (4 * i, 17, bias), at (i, 5, bias), at (i, 5, bias) * 1.0e-4f, "and seventeen too");
                }
        }

        beginTest ("In the app: it redraws the curve through five points, plays the arrangement, and a preview is heard but not kept");
        {
            CabinEqAudioProcessor processor;
            processor.setPlayConfigDetails (2, 2, sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);
            auto profile = processor.getSelectedProfile();
            profile.setBandsOn (false), profile.setCurveOn (true);
            profile.setPoints ({ { 0, 100.0f, 4.0f }, { 1, 1000.0f, 0.0f, 0.0f, 6.0f }, { 2, 9000.0f, -3.0f } });
            const auto before = profile.getBandProfile();

            GuidedCalibrationView view (processor);
            view.setBounds (0, 0, 560, 212);
            expectWithinAbsoluteError (view.getBias(), 1.5f, 0.001f, "the bias starts at 1.5");
            expectEquals (view.getRepetitions(), 4, "and each sound plays four times");
            view.start();

            const auto points = profile.getBandProfile().getPoints();
            expectEquals ((int) points.size(), 5);
            if (points.size() == 5)
            {
                expectWithinAbsoluteError (points[0].freq, 20.0f, 0.01f);
                expectWithinAbsoluteError (points[2].freq, 1739.0f, 10.0f, "bunched towards the top");
                expectWithinAbsoluteError (points[4].freq, 20000.0f, 1.0f);
                for (const auto& point : points)
                {
                    const auto ears = profile.getBandProfile();
                    expectWithinAbsoluteError (ears.sharedDbAt (point.freq, 0), before.sharedDbAt (point.freq, 0), 0.01f, "each ear's curve is where it was, at the vertices");
                    expectWithinAbsoluteError (ears.sharedDbAt (point.freq, 1), before.sharedDbAt (point.freq, 1), 0.01f);
                }
            }

            auto& player = processor.getCalibration();
            expect (player.isPlaying() && player.getMode() == CalibrationPlayer::Mode::sequence);
            player.setRate (CalibrationPlayer::maxRate); // so it doesn't take long to play through

            // Plays sound until this many more of the arrangement's sounds have started
            auto playBursts = [&] (int count)
            {
                const int target = player.getSequenceBurstsPlayed() + count;
                juce::AudioBuffer<float> buffer (2, blockSize);
                for (int guard = 0; guard < 20000 && player.getSequenceBurstsPlayed() < target; ++guard)
                {
                    buffer.clear();
                    player.process (buffer);
                }
            };
            auto press = [&view] (const juce::String& text)
            {
                for (auto* child : view.getChildren())
                    if (auto* button = dynamic_cast<juce::TextButton*> (child))
                        if (button->getButtonText() == text && button->isEnabled() && button->isVisible())
                        {
                            if (button->getClickingTogglesState()) // as a real click would, before its handler runs
                                button->setToggleState (! button->getToggleState(), juce::dontSendNotification);
                            button->onClick();
                            return true;
                        }
                return false;
            };
            XYPad* pad = nullptr;
            for (auto* child : view.getChildren())
                if (auto* found = dynamic_cast<XYPad*> (child))
                    pad = found;
            expect (pad != nullptr && view.getSearch() != nullptr);
            if (pad == nullptr || view.getSearch() == nullptr || points.size() != 5)
                return;
            const auto* search = view.getSearch();

            // The arrangement plays once through before the pad does anything: eight sounds, four times each
            expect (search->getPhase() == GuidedSearch::Phase::introducing);
            expect (! pad->isEnabled(), "the pad's locked while you listen");
            playBursts (32);
            view.poll();
            expect (search->getPhase() == GuidedSearch::Phase::introducing, "thirty-two sounds started isn't the last one finished");
            playBursts (1);
            view.poll();
            expect (search->getPhase() == GuidedSearch::Phase::exploring, "once it's all played through, the pad's yours");
            expect (pad->isEnabled());

            // Drag the pad: the first plane's across is both ears at the fourth vertex
            const float startGain = points[3].gain;
            pad->onChange ({ 0.75f, 0.5f }); // halfway to the right: +15 dB
            expectWithinAbsoluteError (profile.getBandProfile().getPoints()[3].gain, startGain + 15.0f, 0.01f, "you hear (and see) the preview");

            // Hear start, and back
            expect (press ("Hear start"));
            expectWithinAbsoluteError (profile.getBandProfile().getPoints()[3].gain, startGain, 0.01f, "the starting setting");
            expect (search->isHearingStart());
            pad->onChange ({ 0.75f, 0.5f });
            expect (! search->isHearingStart());
            expectWithinAbsoluteError (profile.getBandProfile().getPoints()[3].gain, startGain + 15.0f, 0.01f);

            // More repetitions: the same sounds, each eight times
            view.setRepetitions (8);
            expectEquals (view.getRepetitions(), 8);
            pad->onGestureEnd();
            expect (search->getPhase() == GuidedSearch::Phase::settling);
            playBursts (33);
            view.poll();
            expect (search->getPhase() == GuidedSearch::Phase::settling, "it's twice as long now");
            playBursts (32);
            view.poll();
            expect (search->getPhase() == GuidedSearch::Phase::deciding);
            view.setRepetitions (4);

            // Skip to the fifth plane: both ears at the top vertex, with its difference between the ears
            for (int skipped = 0; skipped < 4; ++skipped)
                expect (press (skipped == 0 ? "No better" : "Skip"), "a turn can be skipped");
            expectWithinAbsoluteError (profile.getBandProfile().getPoints()[3].gain, startGain, 0.01f, "what wasn't kept is gone");
            expect (search->getPhase() == GuidedSearch::Phase::exploring, "the sounds are known by now");

            // All the way up: 30 dB more in the left ear and 30 less in the right, with nothing clipped
            pad->onChange ({ 0.5f, 1.0f });
            auto top = profile.getBandProfile().getPoints()[4];
            expectWithinAbsoluteError (top.gainSplit, 60.0f, 0.01f, "the ears can be the whole range apart, each way");
            expectWithinAbsoluteError (top.gain, points[4].gain, 0.01f, "with the level between them where it was");

            // Spacing the heights another way starts the same sounds again with their new low cuts
            const int playedSoFar = player.getSequenceBurstsPlayed();
            playBursts (3);
            expectGreaterThan (player.getSequenceBurstsPlayed(), playedSoFar);
            player.setHeightSpacing (CalibrationPlayer::HeightSpacing::hertz);
            view.poll();
            expectEquals (player.getSequenceBurstsPlayed(), 0, "from the first of them");
            player.setHeightSpacing (CalibrationPlayer::HeightSpacing::octaves);
            view.poll();

            // Leaving partway through a turn (another mode, or hiding the panel) puts the curve back
            view.leave();
            expectWithinAbsoluteError (profile.getBandProfile().getPoints()[4].gainSplit, points[4].gainSplit, 0.01f, "what was being tried isn't kept");
            expect (! player.isPlaying());
            view.start();
            expect (player.isPlaying() && view.getSearch() == search, "and the search carries on from that turn");

            // Starting over ends the search; a different bias then puts the points somewhere else
            pad->onChange ({ 0.5f, 1.0f });
            view.startOver();
            expect (view.getSearch() == nullptr && ! player.isPlaying());
            expectWithinAbsoluteError (profile.getBandProfile().getPoints()[4].gainSplit, points[4].gainSplit, 0.01f);
            view.setBias (1.0f);
            view.start();
            expectWithinAbsoluteError (profile.getBandProfile().getPoints()[2].freq, 632.5f, 1.0f, "a bias of 1: evenly spaced");
            view.setBias (1.5f);
            view.startOver();
        }
    }
};

static GuidedSearchTests guidedSearchTests;
static FilterResponseTests filterResponseTests;
static CurveTests curveTests;
static CalibrationPanelTests calibrationPanelTests;
static CalibrationTests calibrationTests;
static GraphInteractionTests graphInteractionTests;
static SmoothingTests smoothingTests;
static ProcessorStateTests processorStateTests;
static ProcessorAudioTests processorAudioTests;
static PresetFileTests presetFileTests;

//==============================================================================
/// Renders the editor with a demo profile to a PNG, to check the UI without clicking around.
static int writeSnapshot (const juce::File& file, int width, int height, bool channelSpecific, bool showCalibration, bool spotsMode, bool zoomed, bool curveMode, bool split, bool bothLayers, bool editBands)
{
    GuidedCalibrationView::shouldWriteLog = false;
    CabinEqAudioProcessor processor;
    auto profile = processor.getSelectedProfile();
    profile.setBands ({ Band::withQ (0, 32.0f, 0.0f, 0.71f, Band::Type::both, Band::Shape::lowCut),
                        Band::withQ (0, 105.0f, 5.5f, 0.7f, Band::Type::both, Band::Shape::lowShelf),
                        Band::withQ (0, 2300.0f, -3.2f, 1.9f, channelSpecific ? Band::Type::left : Band::Type::both),
                        Band::withQ (0, 5400.0f, 4.0f, 3.0f, Band::Type::both),
                        Band::withQ (0, 9800.0f, -2.5f, 0.7f, Band::Type::both, Band::Shape::highShelf) });
    profile.setVolume (-6.0f);
    profile.setBandsOn (! curveMode || bothLayers), profile.setCurveOn (curveMode);
    processor.setEditingCurve (! editBands);
    if (curveMode)
    {
        BandEqCurve bands;
        bands.updateWithBands (profile.getBandProfile().getBands());
        if (bothLayers)
            profile.setPoints ({ { 0, 60.0f, 0.0f }, { 1, 300.0f, -2.0f }, { 2, 1200.0f, 1.5f }, { 3, 7000.0f, -3.0f }, { 4, 14000.0f, 1.0f } });
        else
            profile.setPoints (CurveResponse::tracing ([&bands] (float f) { return bands.dbAtFrequency (f); }));
        if (split)
        {
            profile.setCurveSplit (true);
            profile.setPoints ({ { 0, 1500.0f, 0.0f }, { 1, 3000.0f, -2.5f }, { 2, 12000.0f, -2.0f } }, BandProfile::rightTweak);
            profile.setPoints ({ { 0, 4000.0f, 0.0f }, { 1, 6500.0f, 1.5f }, { 2, 9000.0f, 0.0f } }, BandProfile::leftTweak);
            processor.parameters.state.setProperty (CabinPeqGraph::idCurveLayer, (int) BandProfile::rightTweak, nullptr);
        }
    }
    processor.getProfiles().addProfile ("HD 600 (AutoEQ)");
    processor.parameters.state.setProperty ("showCalibration", showCalibration, nullptr);
    if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_FULL_GRID", {}).isNotEmpty())
    {
        processor.parameters.state.setProperty ("calibrationRows", CalibrationPlayer::maxRows, nullptr);
        processor.parameters.state.setProperty ("calibrationColumns", CalibrationPlayer::maxColumns, nullptr);
    }
    if (const auto mode = juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_MODE", {}); mode.isNotEmpty())
        processor.parameters.state.setProperty ("calibrationMode", mode.getIntValue(), nullptr);
    if (const auto spacing = juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_SPACING", {}); spacing.isNotEmpty())
        processor.parameters.state.setProperty (CalibrationSettings::idHeightSpacing, spacing.getIntValue(), nullptr); // 0 octaves, 1 mels, 2 Hz
    if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_PINNED", {}).isNotEmpty())
        processor.parameters.state.setProperty (CalibrationSettings::idHeightsPinned, true, nullptr);
    if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_GRID_CELLS", {}).isNotEmpty())
        processor.parameters.state.setProperty (CalibrationSettings::idGridCellsOn, true, nullptr);
    if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_SYMMETRY", {}).isNotEmpty())
    {
        processor.parameters.state.setProperty (CalibrationSettings::idSymmetryOn, true, nullptr);
        processor.parameters.state.setProperty (CalibrationSettings::idSymmetryWidth, 0.6f, nullptr);
        processor.parameters.state.setProperty (CalibrationSettings::idSymmetryHeight, 0.4f, nullptr);
        if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_SYMMETRY", {}).getIntValue() == 4)
        {
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineAcross, true, nullptr);
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineLow, 0.32f, nullptr);
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineHigh, 0.68f, nullptr);
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryCentre, 0, nullptr);
        }
        if (const auto groups = juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_SYMMETRY", {}).getIntValue(); groups > 1)
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryGroups, groups, nullptr);
        processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineOn, true, nullptr);
        processor.parameters.state.setProperty (CalibrationSettings::idSymmetryCentre, 1, nullptr);
        if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_LINE_RECT", {}).isNotEmpty())
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineRect, true, nullptr);
        if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_LINE_WAVE", {}).isNotEmpty())
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineWave, true, nullptr);
        if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_LINE_CIRCLE", {}).isNotEmpty())
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineCircle, true, nullptr);
        if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_BOX_BACK", {}).isNotEmpty())
        {
            processor.parameters.state.setProperty (CalibrationSettings::idBoxBackOn, true, nullptr);
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryShapeDb, 3.0f, nullptr);
            processor.parameters.state.setProperty (CalibrationSettings::idBackBoxX, 0.55f, nullptr);
            processor.parameters.state.setProperty (CalibrationSettings::idBackBoxY, 0.55f, nullptr);
        }
        if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_MIRROR", {}).isNotEmpty())
        {
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineMirror, true, nullptr);
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineOffset, 0.3f, nullptr);
        }
        if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_CIRCLE_TILT", {}).isNotEmpty())
        {
            processor.parameters.state.setProperty (CalibrationSettings::idCircleTiltX, 0.9f, nullptr);
            processor.parameters.state.setProperty (CalibrationSettings::idCircleTiltY, 0.5f, nullptr);
        }
        if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_LINE_ACROSS", {}).isNotEmpty())
            processor.parameters.state.setProperty (CalibrationSettings::idSymmetryLineAcross, true, nullptr);
    }
    if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_GRID_BACK", {}).isNotEmpty())
        processor.parameters.state.setProperty (CalibrationSettings::idGridBackOn, true, nullptr);
    if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_SQUARE_PATH", {}).isNotEmpty())
    {
        auto& state = processor.parameters.state;
        state.setProperty (CalibrationSettings::idSquareSize, 2, nullptr);
        state.setProperty (CalibrationSettings::idSquareWidth, 0.25f, nullptr);
        state.setProperty (CalibrationSettings::idSquareHeight, 0.25f, nullptr);
        state.setProperty (CalibrationSettings::idSquarePathOn, true, nullptr);
        state.setProperty (CalibrationSettings::idSquarePathX1, 0.2f, nullptr);
        state.setProperty (CalibrationSettings::idSquarePathY1, 0.25f, nullptr);
        state.setProperty (CalibrationSettings::idSquarePathX2, 0.8f, nullptr);
        state.setProperty (CalibrationSettings::idSquarePathY2, 0.7f, nullptr);
        state.setProperty (CalibrationSettings::idSquarePathStartDb, -9.0f, nullptr);
        state.setProperty (CalibrationSettings::idSquarePathEndDb, 4.0f, nullptr);
    }
    if (const auto steps = juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_LINE_STEPS", {}); steps.isNotEmpty())
    {
        processor.parameters.state.setProperty (CalibrationSettings::idLineStepped, true, nullptr);
        processor.parameters.state.setProperty (CalibrationSettings::idLineSteps, steps.getIntValue(), nullptr);
        processor.parameters.state.setProperty (CalibrationSettings::idLineStartDb, -9.0f, nullptr);
        processor.parameters.state.setProperty (CalibrationSettings::idLineEndDb, 4.0f, nullptr);
    }
    if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_LINE3D", {}).isNotEmpty())
    {
        // Drag mode's 3D line, turned partly toward you
        auto& state = processor.parameters.state;
        state.setProperty (CalibrationSettings::idSquareLine, true, nullptr);
        state.setProperty (CalibrationSettings::idSquareLength, 0.7f, nullptr);
        state.setProperty (CalibrationSettings::idSquareDirX, 0.75f, nullptr);
        state.setProperty (CalibrationSettings::idSquareDirY, 0.35f, nullptr);
        state.setProperty (CalibrationSettings::idSquareDirZ, 0.56f, nullptr);
    }
    if (const auto noise = juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_NOISE", {}); noise.isNotEmpty())
        processor.parameters.state.setProperty ("calibrationNoise", noise.getIntValue(), nullptr);
    if (zoomed)
    {
        processor.parameters.state.setProperty ("graphLowFrequency", 800.0f, nullptr);
        processor.parameters.state.setProperty ("graphHighFrequency", 1500.0f, nullptr);
    }
    if (spotsMode)
    {
        processor.parameters.state.setProperty ("calibrationMode", 1, nullptr);
        processor.parameters.state.setProperty ("calibrationSpots", 3, nullptr);
        processor.parameters.state.setProperty ("calibrationSpot0Pan", -0.6f, nullptr);
    }
    processor.getProfiles().addProfile ("Studio monitors");
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    if (const auto ear = juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_BAND_EAR", {}); ear.isNotEmpty())
    {
        processor.parameters.state.setProperty (CabinPeqGraph::idBandEar, ear.getIntValue(), nullptr);
        auto profile = processor.getSelectedProfile();
        auto bands = profile.getBandProfile().getBands();
        if (bands.size() > 3)
        {
            bands[3].type = Band::Type::right;
            profile.updateBand (bands[3]);
        }
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setSize (width, height);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    // Select the third band so the inspector has something to show
    std::function<juce::Component* (juce::Component&)> findGraph = [&] (juce::Component& parent) -> juce::Component*
    {
        for (auto* child : parent.getChildren())
        {
            if (child->getComponentID() == "graph")
                return child;
            if (auto* found = findGraph (*child))
                return found;
        }
        return nullptr;
    };
    if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_MODE", {}) == "3")
    {
        // Guided mode, a turn in, with the pad moved
        std::function<GuidedCalibrationView* (juce::Component&)> findGuided = [&] (juce::Component& parent) -> GuidedCalibrationView*
        {
            for (auto* child : parent.getChildren())
            {
                if (auto* view = dynamic_cast<GuidedCalibrationView*> (child))
                    return view;
                if (auto* found = findGuided (*child))
                    return found;
            }
            return nullptr;
        };
        const auto stage = juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_GUIDED", "explore");
        if (auto* view = findGuided (*editor); view != nullptr && stage != "setup")
        {
            view->start();
            auto& player = processor.getCalibration();
            auto playBursts = [&player] (int count)
            {
                const int target = player.getSequenceBurstsPlayed() + count;
                juce::AudioBuffer<float> buffer (2, 256);
                player.setRate (CalibrationPlayer::maxRate);
                for (int guard = 0; guard < 40000 && player.getSequenceBurstsPlayed() < target; ++guard)
                {
                    buffer.clear();
                    player.process (buffer);
                }
            };
            XYPad* pad = nullptr;
            for (auto* child : view->getChildren())
                if (auto* found = dynamic_cast<XYPad*> (child))
                    pad = found;

            auto click = [view] (const juce::String& text)
            {
                for (auto* child : view->getChildren())
                    if (auto* button = dynamic_cast<juce::TextButton*> (child); button != nullptr && button->getButtonText() == text)
                    {
                        button->onClick();
                        return;
                    }
            };

            // "middle" skips on a pass, to where the arrangement has a layer between two of its sides
            for (int skips = stage == "middle" ? 13 : 0; skips > 0; --skips)
                click ("Skip");

            playBursts (stage == "intro" ? 6 : stage == "middle" ? 22 : 33); // partway through, or right through it
            view->poll();
            if (stage != "intro" && stage != "middle" && pad != nullptr)
            {
                pad->onChange ({ 0.7f, 0.35f });
                playBursts (10);
                view->poll();
                if (stage == "check" || stage == "check2")
                {
                    pad->onGestureEnd();
                    playBursts (33);
                    view->poll();
                    click ("Better");
                    playBursts (38); // before has played; now after
                    view->poll();
                    if (stage == "check2")
                    {
                        click ("Same");
                        playBursts (14); // the second check's before
                        view->poll();
                    }
                }
            }
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        }
    }
    if (auto* graph = dynamic_cast<CabinPeqGraph*> (findGraph (*editor)))
    {
        if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_SHAPE", {}).isNotEmpty())
        {
            // Three points, the middle one different in each ear, all selected: the shape pads
            processor.getSelectedProfile().setPoints ({ { 0, 300.0f, 0.0f }, { 1, 1500.0f, 6.0f, 0.5f, 4.0f }, { 2, 6000.0f, -1.0f } });
            graph->refresh();
            graph->keyPressed (juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0));
        }
        else
        {
            graph->focusBand (2);
        }
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);

    if (juce::SystemStats::getEnvironmentVariable ("CABINEQ_SNAPSHOT_GRID_CELLS", {}) == "playing")
    {
        // One dot held, to show its corners
        auto& calibration = processor.getCalibration();
        calibration.prepare (48000.0);
        calibration.setSelection ({ 7 });
        calibration.setConstant (true);
        calibration.setPlaying (true);
        juce::AudioBuffer<float> block (2, 480);
        block.clear();
        calibration.process (block);
        editor->repaint();
    }
    auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::PNGImageFormat png;
    file.deleteFile();
    juce::FileOutputStream stream (file);
    return png.writeImageToStream (image, stream) ? 0 : 1;
}

/// Loads a real CabinEQ.settings (from the standalone app) and reports what came through.
static int checkImport (const juce::File& settingsFile)
{
    CabinEqProfileManager::shouldBackUpOldState = false;
    juce::PropertiesFile settings (settingsFile, {});
    juce::MemoryBlock state;
    if (! state.fromBase64Encoding (settings.getValue ("filterState")))
    {
        std::cout << "No filterState in " << settingsFile.getFullPathName() << std::endl;
        return 1;
    }

    // How many bands each old profile had, counting every step
    auto oldXml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    std::map<juce::String, int> oldCounts;
    for (auto* profile : oldXml->getChildWithTagNameIterator ("Profile"))
    {
        int count = 0;
        for (auto* amplTree : profile->getChildWithTagNameIterator ("AmplTree"))
            for (auto* step : amplTree->getChildWithTagNameIterator ("MultiBandStep"))
                count += step->getNumChildElements();
        oldCounts[profile->getStringAttribute ("ProfileName")] = count;
    }

    CabinEqAudioProcessor processor;
    const auto start = juce::Time::getMillisecondCounterHiRes();
    processor.setStateInformation (state.getData(), (int) state.getSize());
    const auto loadMs = juce::Time::getMillisecondCounterHiRes() - start;

    auto& profiles = processor.getProfiles();
    int mismatches = 0;
    for (const auto& [name, count] : oldCounts)
    {
        auto profile = profiles.getProfileNamed (name);
        if (! profile.has_value() || profile->getNumBands() != count)
        {
            std::cout << "  MISMATCH " << name << ": had " << count << ", now "
                      << (profile.has_value() ? juce::String (profile->getNumBands()) : juce::String ("missing")) << std::endl;
            ++mismatches;
        }
    }

    juce::MemoryBlock saved;
    const auto saveStart = juce::Time::getMillisecondCounterHiRes();
    processor.getStateInformation (saved);
    const auto saveMs = juce::Time::getMillisecondCounterHiRes() - saveStart;

    std::cout << oldCounts.size() << " old profiles, " << profiles.getProfileNames().size() << " after loading, "
              << mismatches << " with a different number of bands. Selected: " << profiles.getSelectedProfileName() << "\n"
              << "Loading took " << juce::String (loadMs, 1) << " ms, saving " << juce::String (saveMs, 1) << " ms ("
              << (int) saved.getSize() / 1024 << " KB)" << std::endl;
    return mismatches == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;

    if (argc >= 3 && juce::String (argv[1]) == "--check-import")
        return checkImport (juce::File (juce::String (argv[2])));

    if (argc >= 2 && juce::String (argv[1]) == "--bench-calibration")
    {
        // How long the calibration player takes, as a share of real time, playing as hard as it can
        using Edge = CalibrationPlayer::TopEdge;
        for (auto [name, mode, edge, slope, bandPass] : { std::tuple { "grid fixed", CalibrationPlayer::Mode::grid, Edge::fixed, 4.5f, false },
                                                          std::tuple { "grid fixed pink", CalibrationPlayer::Mode::grid, Edge::fixed, 3.0f, false },
                                                          std::tuple { "grid auto", CalibrationPlayer::Mode::grid, Edge::segments, 4.5f, false },
                                                          std::tuple { "grid oct", CalibrationPlayer::Mode::grid, Edge::octaves, 4.5f, false },
                                                          std::tuple { "grid auto + band pass", CalibrationPlayer::Mode::grid, Edge::segments, 4.5f, true },
                                                          std::tuple { "range", CalibrationPlayer::Mode::range, Edge::fixed, 4.5f, false },
                                                          std::tuple { "grid slide", CalibrationPlayer::Mode::grid, Edge::window, 4.5f, false },
                                                          std::tuple { "grid tilt", CalibrationPlayer::Mode::grid, Edge::tilt, 4.5f, false },
                                                          std::tuple { "constant 3x5", CalibrationPlayer::Mode::grid, Edge::window, 4.5f, false },
                                                          std::tuple { "constant 12x18", CalibrationPlayer::Mode::grid, Edge::window, 4.5f, false } })
        {
            const bool constant = juce::String (name).startsWith ("constant");
            for (float rate : { 2.5f, 64.0f })
            {
                if (constant && rate > 2.5f)
                    continue; // it has no rate
                CalibrationPlayer player;
                player.setSlope (slope);
                player.setTopLine (slope);
                player.prepare (48000.0);
                player.setMode (mode);
                player.setTopEdge (edge);
                player.setGrid (juce::String (name).contains ("12x18") ? 12 : 3, juce::String (name).contains ("12x18") ? 18 : 5);
                player.setConstant (constant);
                player.setRate (rate);
                player.setReleaseMs (1500.0f);
                if (bandPass) { player.setHighPass (200.0f); player.setLowPass (8000.0f); }
                player.setPlaying (true);
                juce::AudioBuffer<float> buffer (2, 512);
                for (int i = 0; i < 200; ++i) { buffer.clear(); player.process (buffer); } // warm up and fill the voices
                const int blocks = 940; // 10 s
                const auto start = juce::Time::getHighResolutionTicks();
                for (int i = 0; i < blocks; ++i) { buffer.clear(); player.process (buffer); }
                const double seconds = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - start);
                std::cout << name << " @" << rate << "/s: " << juce::String (100.0 * seconds / 10.0, 2) << "% of real time" << std::endl;
            }
        }
        return 0;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--snapshot")
        return writeSnapshot (juce::File (argv[2]), argc >= 5 ? juce::String (argv[3]).getIntValue() : 1080,
                              argc >= 5 ? juce::String (argv[4]).getIntValue() : 680,
                              argc >= 6 && juce::String (argv[5]).contains ("lr"), argc >= 6 && juce::String (argv[5]).contains ("calibration"),
                              argc >= 6 && juce::String (argv[5]).contains ("spots"),
                              argc >= 6 && juce::String (argv[5]).contains ("zoom"),
                              argc >= 6 && juce::String (argv[5]).contains ("curve"),
                              argc >= 6 && juce::String (argv[5]).contains ("split"),
                              argc >= 6 && juce::String (argv[5]).contains ("both"),
                              argc >= 6 && juce::String (argv[5]).contains ("editbands"));

    CabinEqProfileManager::shouldBackUpOldState = false;
    GuidedCalibrationView::shouldWriteLog = false;

    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("CabinEQ");

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        failures += runner.getResult (i)->failures;

    std::cout << (failures == 0 ? "All tests passed" : juce::String (failures) + " failures") << std::endl;
    return failures == 0 ? 0 : 1;
}
