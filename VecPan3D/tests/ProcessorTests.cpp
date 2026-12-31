// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file ProcessorTests.cpp
    @brief Offline tests of the VecPan3D processor (no DAW): panning in all three dimensions, constant power, the built-in layouts
    and their defaults, position files and the IEM/SPARTA JSON format, "Place speakers on sphere", the state, 64x64, track order. */

#include "../Source/PluginProcessor.h"
#include "../Source/VecPan3DParameters.h"
#include "../../shared/tests/TrackOrderChecks.h"
#include "tlos/Parameters.h"
#include "tlos/PositionIO.h"
#include "tlos/Setups.h"

#include <cmath>
#include <cstdio>
#include <random>

/** Number of failed checks so far; the exit code of main(). */
static int failures = 0;

/** Counts and prints a failed condition, and carries on with the next check. */
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (! (cond)) {                                                      \
            std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                      \
        }                                                                    \
    } while (false)

namespace
{
/** Sets a parameter to a real value (as a host would). */
void setParam (VecPan3DAudioProcessor& p, const juce::String& id, float value)
{
    auto* prm = p.getValueTreeState().getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

/** Current real value of a parameter. */
float getParam (VecPan3DAudioProcessor& p, const juce::String& id)
{
    return p.getValueTreeState().getRawParameterValue (id)->load();
}

/** Places a source or a speaker. */
void place (VecPan3DAudioProcessor& p, bool speaker, int index, float x, float y, float z)
{
    const auto id = [speaker, index] (char axis) { return speaker ? tlos::params::speakerId (index, axis) : tlos::params::sourceId (index, axis); };
    setParam (p, id ('x'), x);
    setParam (p, id ('y'), y);
    setParam (p, id ('z'), z);
}

/** Configures the processor for n inputs and m outputs and prepares it. */
bool configure (VecPan3DAudioProcessor& p, int n, int m, int blockSize = 512)
{
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (n));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (m));
    if (! p.setBusesLayout (layout))
        return false;
    p.setPlayConfigDetails (n, m, 48000.0, blockSize);
    p.prepareToPlay (48000.0, blockSize);
    return true;
}

/** @return The energy of each output, per unit of input energy, for noise on input `source` once the ramps have settled. */
std::vector<double> energies (VecPan3DAudioProcessor& p, int inputs, int outputs, int source)
{
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    juce::AudioBuffer<float> buffer (std::max (inputs, outputs), 512);
    juce::MidiBuffer midi;
    double in = 0.0;
    p.refreshLayout();

    for (int block = 0; block < 3; ++block)
    {
        buffer.clear();
        in = 0.0;
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float v = u (rng);
            buffer.setSample (source, i, v);
            in += (double) v * v;
        }
        p.processBlock (buffer, midi);
    }

    std::vector<double> result;
    for (int ch = 0; ch < outputs; ++ch)
    {
        double e = 0.0;
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            e += (double) buffer.getSample (ch, i) * buffer.getSample (ch, i);
        result.push_back (e / in);
    }
    return result;
}

/** Sum of a vector. */
double sumOf (const std::vector<double>& v)
{
    double s = 0.0;
    for (const double x : v)
        s += x;
    return s;
}

/** The setup called `name`, or an empty one. */
tlos::setups::Setup setupCalled (VecPan3DAudioProcessor& p, bool speakers, const juce::String& name)
{
    for (const auto& s : p.getSetups (speakers))
        if (s.name == name)
            return s;
    return {};
}
}

/** The height parameters are there, with the coordinates in polar mode and no virtual speakers. */
static void testParameters()
{
    VecPan3DAudioProcessor p;
    CHECK (p.usesHeight() && ! p.supportsVirtualSpeakers());
    CHECK (p.getValueTreeState().getParameter ("src1z") != nullptr && p.getValueTreeState().getParameter ("spk64z") != nullptr);
    CHECK (p.getSourceColumns().size() == 1 && p.getSpeakerColumns().size() == 1);
    CHECK (p.getCoordinateMode() == tlos::SpatialProcessor::CoordinateMode::Polar);
    CHECK (std::abs (getParam (p, vecpan3d::params::kCentreRadiusId) - vecpan3d::params::kDefaultCentreRadius) < 1e-6f);
}

/** A new instance starts with the layout of the track's channel count. */
static void testDefaults()
{
    const std::pair<int, const char*> expected[] { { 2, "Stereo" }, { 4, "Quad" }, { 6, "5.1 (SMPTE order)" }, { 8, "Cube" },
                                                   { 10, "Atmos 5.1.4" }, { 12, "Atmos 7.1.4" }, { 16, "Atmos 9.1.6" },
                                                   { 24, "Dome 24" }, { 60, "60 channels symmetric" } };
    for (const auto& [channels, name] : expected)
    {
        VecPan3DAudioProcessor p;
        CHECK (configure (p, 2, channels));
        CHECK (p.getSetupName (true) == name);
    }

    VecPan3DAudioProcessor cube;
    CHECK (configure (cube, 1, 8));
    CHECK (cube.getHeight (true, 0) < -2.0 && cube.getHeight (true, 4) > 2.0);
}

/** A source on a speaker feeds that speaker alone, in any direction; height matters. */
static void testPanningInSpace()
{
    VecPan3DAudioProcessor p;
    CHECK (configure (p, 1, 8));

    for (int speaker = 0; speaker < 8; ++speaker)
    {
        place (p, false, 0, getParam (p, tlos::params::speakerId (speaker, 'x')), getParam (p, tlos::params::speakerId (speaker, 'y')),
               getParam (p, tlos::params::speakerId (speaker, 'z')));
        const auto e = energies (p, 1, 8, 0);
        CHECK (e[(size_t) speaker] > 0.999);
        CHECK (std::abs (sumOf (e) - 1.0) < 1e-3);
    }

    // Straight above the listener: the four upper speakers, equally (the face centre of the top side).
    place (p, false, 0, 0.0f, 0.0f, 3.0f);
    const auto up = energies (p, 1, 8, 0);
    for (int ch = 0; ch < 4; ++ch)
        CHECK (up[(size_t) ch] < 1e-6 && std::abs (up[(size_t) ch + 4] - 0.25) < 1e-3);
}

/** Every built-in layout loads, and keeps constant power for sources all around. */
static void testLayouts()
{
    VecPan3DAudioProcessor p;
    CHECK (configure (p, 1, 64));
    setParam (p, tlos::params::kOutsideRolloffId, 0.0f);

    const auto setups = p.getSetups (true);
    CHECK (setups.size() > 80);
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> u (-6.0f, 6.0f);

    int withHeight = 0;
    for (const auto& setup : setups)
    {
        tlos::io::ImportReport report;
        const auto result = p.applySetup (true, setup, report);
        CHECK (result.wasOk());
        if (result.failed())
        {
            std::printf ("  in %s: %s\n", setup.name.toRawUTF8(), result.getErrorMessage().toRawUTF8());
            continue;
        }

        for (int ch = 0; ch < setup.channels; ++ch)
            withHeight += std::abs (p.getHeight (true, ch)) > 0.1 ? 1 : 0;

        for (int i = 0; i < 4; ++i)
        {
            place (p, false, 0, u (rng), u (rng), u (rng));
            const auto e = energies (p, 1, 64, 0);
            CHECK (std::abs (sumOf (e) - 1.0) < 1e-3);
            if (std::abs (sumOf (e) - 1.0) >= 1e-3)
                std::printf ("  power %f in %s\n", sumOf (e), setup.name.toRawUTF8());
        }
    }
    CHECK (withHeight > 1000);
    CHECK (setupCalled (p, true, "7.1.4 bed").name.isEmpty()); // the flat beds are replaced by the real layouts
}

/** A JSON layout and a flat position file can be read; the latter puts everything at ear height. */
static void testFiles (const juce::File& layoutFolder)
{
    VecPan3DAudioProcessor p;
    CHECK (configure (p, 2, 64));

    tlos::io::ImportReport report;
    const auto json = layoutFolder.getChildFile ("vecpan3d/60 channels symmetric.json");
    CHECK (json.existsAsFile());
    CHECK (tlos::io::load (p, tlos::io::Kind::Speakers, json, report).wasOk());
    CHECK (p.getActiveSpeakers() == 60);
    // Channel 1: straight ahead, 10.25 degrees down, at 5 m.
    CHECK (std::abs (getParam (p, tlos::params::speakerId (0, 'x'))) < 1e-3f);
    CHECK (std::abs (getParam (p, tlos::params::speakerId (0, 'y')) - 5.0f * std::cos (juce::degreesToRadians (10.25f))) < 1e-2f);
    CHECK (std::abs (p.getHeight (true, 0) + 5.0 * std::sin (juce::degreesToRadians (10.25))) < 1e-2);

    CHECK (p.getHeight (true, 0) < -0.5);
    CHECK (tlos::io::load (p, tlos::io::Kind::Speakers, layoutFolder.getChildFile ("speakers/Quad.xml"), report).wasOk());
    for (int i = 0; i < 4; ++i)
        CHECK (std::abs (p.getHeight (true, i)) < 1e-6);
}

/** "Place speakers on sphere" keeps directions. */
static void testSphere()
{
    VecPan3DAudioProcessor p;
    CHECK (configure (p, 1, 8));
    place (p, true, 0, 0.0f, 1.0f, 1.0f);
    CHECK (p.placeSpeakersOnSphere());
    const double radius = std::sqrt (3.0) * 5.0 / std::sqrt (3.0);
    CHECK (std::abs (p.getHeight (true, 0) - radius / std::sqrt (2.0)) < 1e-2);
    CHECK (std::abs (getParam (p, tlos::params::speakerId (0, 'y')) - (float) (radius / std::sqrt (2.0))) < 1e-2f);
    CHECK (! p.placeSpeakersOnSphere());
}

/** Heights come back with the state. */
static void testState()
{
    juce::MemoryBlock saved;
    {
        VecPan3DAudioProcessor p;
        CHECK (configure (p, 2, 8));
        place (p, false, 1, 1.0f, 2.0f, 3.0f);
        place (p, true, 2, -1.0f, -2.0f, -3.0f);
        p.getStateInformation (saved);
    }
    VecPan3DAudioProcessor p;
    p.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (configure (p, 2, 8));
    CHECK (std::abs (p.getHeight (false, 1) - 3.0) < 1e-4 && std::abs (p.getHeight (true, 2) + 3.0) < 1e-4);
}

/** 64 sources on 64 speakers, moving, stays finite. */
static void testStress()
{
    VecPan3DAudioProcessor p;
    CHECK (configure (p, 64, 64, 256));
    std::mt19937 rng (5);
    std::uniform_real_distribution<float> u (-8.0f, 8.0f);
    tlos::io::ImportReport report;
    CHECK (p.applySetup (true, setupCalled (p, true, "Covering 64"), report).wasOk());

    juce::AudioBuffer<float> buffer (64, 256);
    juce::MidiBuffer midi;
    const auto start = juce::Time::getMillisecondCounterHiRes();
    for (int block = 0; block < 50; ++block)
    {
        for (int s = 0; s < 64; ++s)
            place (p, false, s, u (rng), u (rng), u (rng));
        p.refreshLayout();
        for (int ch = 0; ch < 64; ++ch)
            for (int i = 0; i < 256; ++i)
                buffer.setSample (ch, i, 0.1f);
        p.processBlock (buffer, midi);
        for (int ch = 0; ch < 64; ++ch)
            CHECK (std::isfinite (buffer.getMagnitude (ch, 0, 256)));
    }
    std::printf ("64 x 64 moving: %.2f ms per block (with the parameter writes)\n", (juce::Time::getMillisecondCounterHiRes() - start) / 50.0);
}

/** Runs the tests. argv[1]: the layouts folder. @return 0 if every check passed. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    if (argc < 2)
    {
        std::printf ("usage: ProcessorTests <layouts folder>\n");
        return 2;
    }

    testParameters();
    testDefaults();
    testPanningInSpace();
    testLayouts();
    testFiles (juce::File (argv[1]));
    testSphere();
    testState();
    testStress();
    failures += tlos::test::checkTrackChannels<VecPan3DAudioProcessor>();

    if (failures == 0)
        std::printf ("All processor tests passed\n");
    return failures == 0 ? 0 : 1;
}
