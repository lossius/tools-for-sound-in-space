// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file SpatialProcessor.h
    @brief Base class of the audio processors: parameters, channel counts, edit modes, groups and state. */

#pragma once

#include "tlos/TestSignal.h"
#include "tlos/Setups.h"
#include "tlos/Groups.h"
#include "tlos/Limits.h"
#include "tlos/OscControl.h"
#include "tlos/Parameters.h"
#include "tlos/Polar.h"
#include "tlos/Speakers.h"
#include "tlos/Vec2.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <functional>
#include <optional>
#include <vector>

namespace tlos
{
namespace io
{
struct ImportReport;
}

/** Where the virtual (imaginary) speakers come from.
    Auto: found from the speaker layout by the plugin. Manual: the user's own list.
    Off: none, only the real speakers are used. */
enum class VirtualMode
{
    Auto = 1,   ///< Virtual speakers are found from the speaker layout.
    Manual = 2, ///< The user's own list of virtual speakers is used.
    Off = 3     ///< No virtual speakers.
};

/** The gain of every source and every speaker that comes from its trim, mute and solo (linear, 0 = silent). */
struct ChannelGains
{
    std::array<float, kMaxChannels> sources {};   ///< Gain of each source, applied to its signal before the panning.
    std::array<float, kMaxChannels> speakers {};  ///< Gain of each speaker, applied to its output after the panning.
};

/** A parameter of the panning method that every speaker (DistPan: the weight; ViMiC: the microphone's yaw and pattern) or every source
    (ViMiC: the source's yaw and pattern) has. The table shows it as a column, and the position files carry it in an attribute. */
struct SpeakerColumn
{
    juce::String title;                           ///< Header of the table column, for example "Weight".
    juce::String attribute;                       ///< Name of the attribute in speaker files, for example "weight".
    std::function<juce::String (int)> idFor;      ///< Parameter ID of speaker `index` (zero-based).
    double minimum = 0.0;                         ///< Smallest value.
    double maximum = 1.0;                         ///< Largest value.
    double defaultValue = 1.0;                    ///< The default value of the parameter.
    int decimals = 2;                             ///< Decimals shown in the table.
    bool isAngle = false;                         ///< An orientation in degrees, counter-clockwise from the front (ViMiC's yaw): rotating a group on the pad turns it too.

    /** A named value of the column (ViMiC's pattern: "Cardioid" = 0.5). */
    struct Preset
    {
        juce::String name;   ///< Its name.
        double value = 0.0;  ///< The value.
    };
    std::vector<Preset> presets;                  ///< Named values the Selection card offers in a menu next to the number (which can still be set freely). Empty = none.
    bool isElevation = false;                     ///< An angle of tilt in degrees, positive up (ViMiC's pitch): the table draws a dial for it.
    bool isChoice = false;                        ///< The value is one of the presets and is shown by its name (ViMiC's polarity); a drag steps between them.
    juce::String help;                            ///< What the value means, for the explanation in the window.
};

/** An action of the panning method that works on all speakers (VecPan: "Place speakers on circle"). The speakers window shows it
    as a button next to the room size; the plugin's own editor may offer it as well. */
struct SpeakerAction
{
    juce::String title;             ///< Text of the button.
    juce::String tooltip;           ///< Tooltip of the button.
    std::function<void()> run;      ///< What the button does (called on the message thread).
};

/** What every plugin in this repository has in common, so that they all look and behave alike.

    Sources are the plugin's input channels and speakers its output channels, both placed in one plane.
    This class owns the host parameters (see tlos::params: x and y of every source and speaker, the
    spread of every source and the two channel counts), and what is saved with the state besides them:
    which kinds of positions the editor may change, the source groups, the virtual speaker setting and
    the editor width. A plugin derives from it, adds the panning itself (processBlock()) and decides
    what to do when the layout changes (refreshLayout()).

    Threads: everything that is not marked otherwise is for the message thread. */
class SpatialProcessor : public juce::AudioProcessor,
                         private juce::Timer
{
public:
    /** Creates the processor with one input bus ("Sources") and one output bus ("Speakers"), all
        parameters, and a 30 Hz timer that calls refreshLayout().
        @param buses            The buses (use stereo defaults; hosts change them).
        @param stateType        The tag of the saved state. Keep it unchanged between versions of a plugin: it
                                is how an old session is recognised.
        @param extraParameters  Parameters that belong to the plugin's panning method: global ones (for example a rolloff) are
                                listed with the shared global parameters, before everything for sources and speakers; per-speaker
                                ones (for example a weight) with the speaker's own parameters. See params::createLayout().
        @param virtualSpeakerParameters  Whether the plugin has virtual speakers, and so the parameters for their mode,
                                number and positions. */
    SpatialProcessor (const BusesProperties& buses, const juce::String& stateType,
                      params::PluginParameters extraParameters = {},
                      bool virtualSpeakerParameters = false);

    /** Stops the timer. */
    ~SpatialProcessor() override;

    /** Accepts any layout with equal or different input and output counts, up to 64 channels each:
        discrete, standard, or ambisonic (orders 1-7 are used only as channel-count carriers). */
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    /** Finds out which track channel each channel of the buses is, see tlos::trackChannels(). */
    void processorLayoutsChanged() override;

    /** @return true: the plugin has an editor. */
    bool hasEditor() const override { return true; }

    /** @return false: MIDI is not used. */
    bool acceptsMidi() const override { return false; }
    /** @return false: MIDI is not produced. */
    bool producesMidi() const override { return false; }
    /** @return false: these are audio effects. */
    bool isMidiEffect() const override { return false; }
    /** @return 0: there is no tail. */
    double getTailLengthSeconds() const override { return 0.0; }

    /** @return 1: programs are not used, but hosts expect at least one. */
    int getNumPrograms() override { return 1; }
    /** @return 0 (the only program). */
    int getCurrentProgram() override { return 0; }
    /** Does nothing: there is only one program. */
    void setCurrentProgram (int) override {}
    /** @return An empty name. */
    const juce::String getProgramName (int) override { return {}; }
    /** Does nothing: there is only one program. */
    void changeProgramName (int, const juce::String&) override {}

    /** Saves the parameters and the extra state (edit modes, groups, virtual speakers, editor width). */
    void getStateInformation (juce::MemoryBlock&) override;

    /** Restores what getStateInformation() saved (the pre-release `editMode` property is still read),
        then calls stateRestored(). */
    void setStateInformation (const void*, int) override;

    /** @return The parameter tree (all positions, spreads and counts). */
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }
    /** @return The parameter tree (const). */
    const juce::AudioProcessorValueTreeState& getValueTreeState() const noexcept { return apvts; }

    /** Number of sources / speakers in use: the "Number of ..." parameter clamped to 1..channels of
        the track (0 if the track has no such channels). Safe to call from any thread. */
    int getActiveSources() const noexcept;
    /** @copydoc getActiveSources() */
    int getActiveSpeakers() const noexcept;

    /** @return The outside rolloff in dB (the "Outside Rolloff" parameter): how fast the level falls for a source
        outside the speaker layout, see tlos::outsideFactor(). 0 = no falloff. Safe to call from any thread. */
    double getOutsideRolloff() const noexcept;

    /** @return The positions of the speakers in use, in metres (all of them, also the excluded ones). */
    std::vector<Vec2> getActiveSpeakerPositions() const;

    /** Fills in the gain of every source and speaker from its trim, mute and solo parameters:
        trim in dB as a linear gain; 0 if muted; 0 if some source (or speaker) in use is soloed and this one is not.
        Mute wins over solo. Sources and speakers are soloed separately: a soloed source does not silence speakers.
        Entries beyond the sources or speakers in use are 0. Real-time safe; safe to call from any thread.
        @param gains  Receives the result. */
    void getChannelGains (ChannelGains& gains) const noexcept;

    /// @name Test signal (noise bursts that check an output channel or the panning of a source; never saved)
    /// @{
    /** Message thread. Tests one source or speaker until told otherwise; a target of kind None stops. @param target  The channel. */
    void setTestSignal (TestTarget target) noexcept;
    /** Message thread. Tests every source or speaker in use, one burst each, then stops. @param kind  Sources or speakers. */
    void testAll (TestTarget::Kind kind) noexcept;
    /** Stops the test. */
    void stopTestSignal() noexcept { setTestSignal ({}); }
    /** @return The channel being tested (kind None if none). */
    TestTarget getTestSignal() const noexcept;
    /** @return Whether a pass through all channels is running. */
    bool isTestingAll() const noexcept;
    /// @}

    /** @name The track's channel order
        Source N and speaker N are channel N of the track. Under some named layouts JUCE hands processBlock() the channels in its own order,
        so processBlock() reorders them in place before anything looks at them, and back when it is done. Real-time safe. */
    /// @{
    /** Audio thread. Call before anything reads the input: puts the input channels in the track's order. @param buffer  The block. */
    void inputsToTrackOrder (juce::AudioBuffer<float>& buffer) const noexcept;
    /** Audio thread. Call when the outputs are done: puts them back in JUCE's order. @param buffer  The block. */
    void outputsToHostOrder (juce::AudioBuffer<float>& buffer) const noexcept;
    /// @}

    /** Audio thread. Call first after inputsToTrackOrder(): fades the inputs and adds the noise of a source test. @param buffer  The block. @param numInputs  Input channels. */
    void beginTestSignal (juce::AudioBuffer<float>& buffer, int numInputs) noexcept;

    /** Audio thread. Call when the outputs are done: fades them and adds the noise of a speaker test (with its Trim). @param buffer  The block. @param numOutputs  Output channels. */
    void endTestSignal (juce::AudioBuffer<float>& buffer, int numOutputs) noexcept;

    /** Audio thread. Records the peak level of the first `numChannels` channels of `buffer` as input levels (call before the panning), after the
        trim, mute and solo of each source, so that the source rings show what goes into the panning.
        Real-time safe. */
    void recordInputLevels (const juce::AudioBuffer<float>& buffer, int numChannels) noexcept;

    /** Audio thread. Records the peak level of the first `numChannels` channels of `buffer` as output levels (call after the panning).
        Real-time safe. */
    void recordOutputLevels (const juce::AudioBuffer<float>& buffer, int numChannels) noexcept;

    /** Message thread. The highest absolute sample value of source `index` (zero-based) since the last call, then forgets it. */
    float takeInputPeak (int index) noexcept { return inputPeaks[(size_t) index].exchange (0.0f); }

    /** Message thread. The highest absolute sample value of speaker `index` (zero-based) since the last call, then forgets it. */
    float takeOutputPeak (int index) noexcept { return outputPeaks[(size_t) index].exchange (0.0f); }

    /** Message thread. Whether speaker `index` (zero-based) is excluded from the panning: the panning is
        computed as if it did not exist (use this for an LFE channel or a broken speaker). Unlike mute, the
        others then share its signal. A host parameter ("Speaker N Exclude"), so the host's undo covers it. */
    bool isSpeakerExcluded (int index) const;
    /** Excludes or includes a speaker, and calls refreshLayout(). */
    void setSpeakerExcluded (int index, bool excluded);
    /** Sets the positions of several speakers at once: all x and y parameters that differ are written inside change gestures
        that are begun together and ended together (one step for the host's undo), then refreshLayout() is called. Positions are
        limited to +-params::kCoordRange. Independent of the Edit/View menus, like the tables and imports.
        @param channels   Zero-based speaker numbers.
        @param positions  The new position of each, in metres (same length as `channels`; the rest is ignored). */
    void setSpeakerPositions (const std::vector<int>& channels, const std::vector<Vec2>& positions);
    /** @return The excluded speakers (indexed by zero-based speaker number, also those not in use). */
    std::array<bool, kMaxChannels> getExcludedSpeakers() const;
    /** Replaces all exclusions at once, and calls refreshLayout(). */
    void setExcludedSpeakers (const std::array<bool, kMaxChannels>& excluded);
    /** @return The speakers in use that are not excluded, with the channel of each. */
    IncludedSpeakers getIncludedSpeakers() const;

    /** Message thread. The room: half the width of the square, in metres, that the pad shows and keeps sources
        and speakers in when they are dragged (default 10, so +-10 m). Positions outside it are still possible (the
        parameters, tables and files allow +-100 m) and sound as usual. Saved with the state, not a host parameter. */
    double getRoomHalfExtent() const;
    /** Sets the room half extent, limited to tlos::params::kMinRoomHalf .. kMaxRoomHalf. */
    void setRoomHalfExtent (double metres);

    /** How positions are shown and typed in the tables: x / y in metres, or azimuth (degrees, counter-clockwise
        from the front) and distance (metres). A display preference only: the host parameters are always x and y. */
    enum class CoordinateMode
    {
        Cartesian,   ///< X and Y in metres.
        Polar        ///< Azimuth in degrees and distance in metres.
    };

    /** Message thread. The coordinate mode of the tables. Saved with the state (not a host parameter); until
        the user chooses, it is defaultCoordinateMode(). */
    CoordinateMode getCoordinateMode() const;
    /** Sets the coordinate mode. */
    void setCoordinateMode (CoordinateMode mode);
    /** The windows that have a Hints switch of their own. */
    enum class HintsWindow
    {
        Main,          ///< The plug-in window.
        Settings,      ///< The settings window.
        SourcesTable,  ///< The table of the sources.
        SpeakersTable  ///< The table of the speakers.
    };
    /** Message thread. Whether the Hints switch of a window is on: it then explains what is under the mouse. Saved with the state (not a host
        parameter); off until the user switches it on. @param window  Which window. */
    bool getShowHints (HintsWindow window = HintsWindow::Main) const;
    /** Switches the hints of a window. @param shouldShow  Whether they are on. @param window  Which window. */
    void setShowHints (bool shouldShow, HintsWindow window = HintsWindow::Main);
    /** @return The size of the pad (half the extent in metres) a new instance starts with, until the user sets it. ViMiC fits it to its room. */
    virtual double defaultRoomHalfExtent() const { return params::kDefaultRoomHalf; }
    /** @return The mode a new instance starts in. Plugins whose positions are more naturally angles (VBAP) override it. */
    virtual CoordinateMode defaultCoordinateMode() const { return CoordinateMode::Cartesian; }

    /** Message thread. Places the active sources and/or speakers on rings (speakers on half the room half extent,
        5 m in the default room; sources on a quarter of it; first speaker at front). */
    void resetLayoutToRings (bool resetSources = true, bool resetSpeakers = true);

    /** The longest channel label. */
    static constexpr int kMaxLabelLength = 4;

    /** Message thread. The short name of a channel ("L", "LFE"), or empty. It comes from a setup or a file, is saved with the state and is
        not a host parameter. @param speakers  A speaker's (else a source's). @param index  Zero-based channel. */
    juce::String getLabel (bool speakers, int index) const;
    /** Replaces all labels of a kind (each cut to kMaxLabelLength). @param speakers  Speakers or sources. @param labels  In channel order; empty = none. */
    void setLabels (bool speakers, const juce::StringArray& labels);

    /** @return The setups on offer for speakers (the plug-in's outputs) or sources, by channel count and order. @param speakers  Which. */
    std::vector<setups::Setup> getSetups (bool speakers) const;
    /** Applies a setup (as an import does; see io::loadSetup()) and remembers its name. @param speakers  Speakers or sources.
        @param setup  The setup. @param report  What was done. @return Success, or why nothing changed. */
    juce::Result applySetup (bool speakers, const setups::Setup& setup, io::ImportReport& report);
    /** Places the sources on the ring of a new instance (the "Ring" setup). */
    void applySourceRing();
    /** Places the sources evenly from 60 degrees left to 60 degrees right (the "Front arc" setup). */
    void applyFrontArc();
    /** @return The name of the setup the positions still match, else "Custom". @param speakers  Speakers or sources. */
    juce::String getSetupName (bool speakers) const;
    /** Message thread. While the positions are still the default a new instance was given, makes them follow the track's channel count.
        Called by the timer and when playback is prepared. */
    void followChannelCount();

    /** @return The folder for the user's own setups of a kind (in the user's audio presets on macOS, in Documents on Windows).
        @param speakers  The outputs, else the sources. */
    juce::File getSetupFolder (bool speakers) const;

    /** @return The contents of the setup files offered for the outputs: the speaker layouts, or for ViMiC the microphone setups. */
    virtual juce::StringArray getOutputSetupTexts() const;
    /** @return The name of the setup a new instance with `channels` outputs starts with, or empty for a ring. @param channels  Outputs in use. */
    virtual juce::String getDefaultOutputSetup (int channels) const;
    /** @return The factor on the positions of a setup used for sources (ViMiC: half, to stay inside its room). */
    virtual double getSourceSetupScale() const { return 1.0; }

    /** Message thread. Called at the end of resetLayoutToRings(), also for the first-run layout, so that a plugin can set what belongs to its own
        defaults (ViMiC: the microphones point outwards). The default does nothing.
        @param sources   Whether the sources were reset.
        @param speakers  Whether the speakers were reset. */
    virtual void layoutWasReset (bool sources, bool speakers);

    /** Message thread. Whether the editor lets the user change the source / speaker positions
        (otherwise they are in view mode). Saved with the state. Defaults: sources can be edited,
        speakers are view only. */
    bool canEditSources() const;
    /** @copydoc canEditSources() */
    bool canEditSpeakers() const;
    /** Sets whether source positions can be edited in the editor. Message thread. */
    void setSourcesEditable (bool);
    /** Sets whether speaker positions can be edited in the editor. Message thread. */
    void setSpeakersEditable (bool);

    /** Message thread. Source groups: sources in a group are moved together in the editor. The assignment is kept
        in host parameters ("Source N Group": 0 = none, 1 to 32), so it is saved with the project and the host's undo
        covers it.
        @return Which sources are grouped. */
    SourceGroups getSourceGroups() const;
    /** Replaces the source groups: writes the group parameters that differ, in one gesture. */
    void setSourceGroups (const SourceGroups&);

    /** Message thread. Speaker groups (microphone groups in ViMiC): speakers in a group are moved together in the editor, as for the
        sources, with a numbering of their own. Kept in host parameters ("Speaker N Group": 0 = none, 1 to 32).
        @return Which speakers are grouped (the entry of a speaker is its zero-based number). */
    SourceGroups getSpeakerGroups() const;
    /** Replaces the speaker groups: writes the group parameters that differ, in one gesture. */
    void setSpeakerGroups (const SourceGroups&);

    /** Message thread. Width of the editor window in pixels (0 if never set); saved with the state
        so that the chosen GUI size is restored. */
    int getEditorWidth() const;

    /** Remembers the editor width (saved with the state). Message thread. */
    void setEditorWidth (int width);

    /** The most virtual speakers in the manual list. */
    static constexpr int kMaxVirtualSpeakers = params::kMaxVirtualSpeakers;

    /** Most per-speaker columns a plugin can have. */
    static constexpr int kMaxSpeakerColumns = 6;

    /** @return The per-speaker parameters of the panning method, in column order (DistPan: the weight; ViMiC: the yaw and the pattern of the
        microphone), at most kMaxSpeakerColumns; the default is none. */
    virtual std::vector<SpeakerColumn> getSpeakerColumns() const { return {}; }

    /** @return The per-source parameters of the panning method, in column order (ViMiC: the yaw and the pattern of the source), at most kMaxSpeakerColumns;
        the default is none. The sources table shows them as columns after the group, the source files carry them in attributes, and OSC has
        /source/N/(attribute). */
    virtual std::vector<SpeakerColumn> getSourceColumns() const { return {}; }

    /** @return What the plugin calls its outputs, singular and with a capital: "Speaker" (the default) or for example "Microphone". Used in the
        editor, the table windows, the pad and messages; code, files and parameter IDs keep saying "speaker". */
    virtual juce::String getOutputNoun() const { return "Speaker"; }

    /** @return Whether sources and speakers have a height (a plug-in that pans in three dimensions). Such a plug-in has a per-channel column with the attribute
        "z" for both, with the parameter IDs params::sourceId (i, 'z') and params::speakerId (i, 'z'); the tables, the Selection card, the files and
        OSC then work in three dimensions, the polar mode is spherical (azimuth, elevation, distance) and the pad can show the side and the back. */
    virtual bool usesHeight() const { return false; }

    /** @return The height of a source or speaker in metres above the listener's ears (0 without heights). Safe to call from any thread.
        @param speaker  Speaker (else source). @param index  Zero-based. */
    double getHeight (bool speaker, int index) const noexcept;

    /** As setSpeakerPositions() with heights: one undo step. @param channels  Speakers. @param positions  Their new positions in space. */
    void setSpeakerPositions3 (const std::vector<int>& channels, const std::vector<Point3>& positions);

    /** @return Whether the sources' spread means something to the plugin (the default). If not, the spread column, circle and the Option-drag
        are hidden (the host parameters stay, so that parameter lists and IDs do not change). */
    virtual bool usesSpread() const { return true; }

    /** @return Whether the level outside the speakers (the shared outside rolloff) means something to the plugin (the default). If not, its slider is
        not shown in the settings window (the host parameter stays). */
    virtual bool usesOutsideRolloff() const { return true; }

    /** The pattern of one source or speaker, for the small drawing in the tables (a top view with the front up; a gain of 1 is at distance 1).
        @param forSpeakers  Speaker (else source). @param index  Zero-based. @return The outline, turned by the yaw; empty if the plugin has no patterns. */
    virtual juce::Path getPatternOutline (bool forSpeakers, int index) const { juce::ignoreUnused (forSpeakers, index); return {}; }

    /** @return An action on all speakers that the speakers table window offers as a button, if the plugin has one (the default is none). */
    virtual std::optional<SpeakerAction> getSpeakerAction() { return std::nullopt; }

    /** @return The plugin's own parameters that can be set over OSC, with their addresses (two-part addresses such as "/vimic/temperature", at most 64; the default is
        none). DistPan: /dbap/rolloff and /dbap/blur. */
    virtual std::vector<OscParameter> getOscParameters() const { return {}; }

    /** @return The OSC settings (saved with the state; everything is off in a new session). */
    OscSettings getOscSettings() const;
    /** Applies new OSC settings: opens or closes the port and the sending socket, and saves them with the state. */
    void setOscSettings (const OscSettings& settings);
    /** @return What OSC is doing (see OscControl::getStatus()). */
    juce::String getOscStatus() const;
    /** @return The OSC control (the settings panel and the tests use it). */
    OscControl& getOscControl() noexcept { return *osc; }

    /** @return The title of the settings window's first section, which holds the pad size and the coordinate mode: "Room" (the default). */
    virtual juce::String getDisplaySectionTitle() const { return "Room"; }

    /** @return The caption of the slider for the size of the pad (see getRoomHalfExtent()): "Room size" (the default). A plugin that has a room of its own (ViMiC) calls it something else. */
    virtual juce::String getPadSizeCaption() const { return "Room size"; }

    /** @return The tooltip of that slider. */
    virtual juce::String getPadSizeTooltip() const
    {
        return "Half the width of the room in metres. The pad shows this much on each side of you, and sources and speakers stop at its edge when dragged. "
               "Positions beyond it are still possible (tables, files, host automation, up to 100 m) and sound as usual.";
    }

    /** @return Whether the plugin uses virtual (imaginary) speakers (it was created with their parameters). If not
        (the default), the editor has no menu for them and getVirtualMode() is always Off. */
    virtual bool supportsVirtualSpeakers() const noexcept { return hasVirtualParameters; }

    /** @return The current virtual speaker mode (a host parameter, "Virtual Speakers"). */
    VirtualMode getVirtualMode() const;
    /** @return Whether the user can currently add, move and delete virtual speakers by hand: the mode is
        Manual and the speakers are set to Edit. */
    bool canEditVirtualSpeakers() const;
    /** Changes the virtual speaker mode and calls refreshLayout(). Switching from Auto to Manual with an
        empty manual list starts the list from the automatic speakers that are at least half in effect. */
    void setVirtualMode (VirtualMode);
    /** @return The user's own virtual speaker positions (used in Manual mode), in metres. */
    std::vector<Vec2> getManualVirtualSpeakers() const;
    /** Replaces the manual list (at most #kMaxVirtualSpeakers, coordinates limited to the parameter range): the
        number of virtual speakers and the positions are host parameters, and the ones that differ are written.
        @param list         The new list.
        @param ownGesture   Whether to wrap the change in change gestures (what the host's undo needs). Pass false while a
                            drag is in progress, which has its own gesture (see beginVirtualSpeakerGesture()). */
    void setManualVirtualSpeakers (const std::vector<Vec2>& list, bool ownGesture = true);
    /** Starts a change gesture for the position of manual virtual speaker `index` (zero-based), for a drag. */
    void beginVirtualSpeakerGesture (int index);
    /** Ends the change gesture started by beginVirtualSpeakerGesture(). */
    void endVirtualSpeakerGesture (int index);
    /** Sets the mode and, if `manualList` is given, the manual list in one go (used when a speaker file
        is imported). Unlike setVirtualMode(), it never copies the automatic speakers into the list. */
    void setVirtualLayout (VirtualMode, const std::vector<Vec2>* manualList);

    /** The virtual speakers in effect (according to the mode), for the speakers currently in use. Manual
        ones have strength 1; automatic ones come from findAutomaticVirtualSpeakers(). */
    std::vector<VirtualSpeaker> getVirtualSpeakers() const;

    /** Message thread. Tells the plugin that positions or counts may have changed, so that it can update
        what it hands to the audio thread (for TriPan: the triangulation). Called by a timer, after the
        layout is reset, and by the editor and the import after they changed parameters; call it directly
        after changing parameters when no message loop is running (e.g. in tests). The default does nothing. */
    virtual void refreshLayout() {}

protected:
    /** Called after a saved state has been restored: the default calls refreshLayout(). */
    virtual void stateRestored() { refreshLayout(); }

    /** The virtual speakers the plugin wants in Auto mode, for the given speakers in use. The default is none. */
    virtual std::vector<VirtualSpeaker> findAutomaticVirtualSpeakers (const std::vector<Vec2>& speakers) const;

    /** Call from prepareToPlay(): on the very first run places the active channels on rings (a restored
        session carries the flag in its state and is left untouched), otherwise calls refreshLayout(). */
    void initialiseLayoutIfFirstRun();

    /** Sets a parameter from a real value, inside a change gesture. */
    void setParameterValue (const juce::String& id, float realValue);

    juce::AudioProcessorValueTreeState apvts; ///< All parameters and the saved extra state.

    std::array<std::atomic<float>*, kMaxChannels> srcX {};      ///< Raw values of the source x parameters.
    std::array<std::atomic<float>*, kMaxChannels> srcY {};      ///< Raw values of the source y parameters.
    std::array<std::atomic<float>*, kMaxChannels> srcSpread {}; ///< Raw values of the source spread parameters.
    std::array<std::atomic<float>*, kMaxChannels> spkX {};      ///< Raw values of the speaker x parameters.
    std::array<std::atomic<float>*, kMaxChannels> spkY {};      ///< Raw values of the speaker y parameters.
    std::array<std::atomic<float>*, kMaxChannels> srcTrim {};   ///< Raw values of the source trim parameters (dB).
    std::array<std::atomic<float>*, kMaxChannels> srcMute {};   ///< Raw values of the source mute switches (0 or 1).
    std::array<std::atomic<float>*, kMaxChannels> srcSolo {};   ///< Raw values of the source solo switches (0 or 1).
    std::array<std::atomic<float>*, kMaxChannels> spkTrim {};   ///< Raw values of the speaker trim parameters (dB).
    std::array<std::atomic<float>*, kMaxChannels> spkMute {};   ///< Raw values of the speaker mute switches (0 or 1).
    std::array<std::atomic<float>*, kMaxChannels> spkSolo {};   ///< Raw values of the speaker solo switches (0 or 1).
    std::array<std::atomic<float>*, kMaxChannels> srcGroup {};  ///< Raw values of the source group numbers.
    std::array<std::atomic<float>*, kMaxChannels> spkGroup {};  ///< Raw values of the speaker group numbers.
    std::array<std::atomic<float>*, kMaxChannels> spkExclude {}; ///< Raw values of the speaker exclude switches (0 or 1).
    std::array<std::atomic<float>*, kMaxVirtualSpeakers> virtualX {};  ///< Raw values of the manual virtual speaker x positions (plugins with virtual speakers).
    std::array<std::atomic<float>*, kMaxVirtualSpeakers> virtualY {};  ///< Raw values of the manual virtual speaker y positions.
    std::atomic<float>* virtualModeParam = nullptr;  ///< Raw value of the virtual speaker mode (0 Auto, 1 Manual, 2 Off).
    std::atomic<float>* virtualCountParam = nullptr; ///< Raw value of the number of manual virtual speakers.
    bool hasVirtualParameters = false;               ///< Whether the plugin has virtual speakers.
    std::atomic<float>* numSourcesParam = nullptr;  ///< Raw value of "Number of Sources".
    std::atomic<float>* numSpeakersParam = nullptr; ///< Raw value of "Number of Speakers".
    std::atomic<float>* outsideRolloffParam = nullptr; ///< Raw value of "Outside Rolloff".

private:
    std::array<std::atomic<float>*, kMaxChannels> srcZ {};  ///< Raw values of the source heights (looked up on first use; null without heights).
    std::array<std::atomic<float>*, kMaxChannels> spkZ {};  ///< Raw values of the speaker heights.

    /** The swaps of channels that turn JUCE's order into the track's, when done first to last (and back, last to first). */
    struct Reordering
    {
        std::array<std::pair<int, int>, kMaxChannels> swaps {};  ///< The pairs of channels.
        int count = 0;                                           ///< How many of them are used.
    };
    Reordering inputOrder;   ///< For the input bus.
    Reordering outputOrder;  ///< For the output bus.

    std::array<std::atomic<float>, kMaxChannels> inputPeaks {};   ///< Peak since the last takeInputPeak(), per source.
    std::array<std::atomic<float>, kMaxChannels> outputPeaks {};  ///< Peak since the last takeOutputPeak(), per speaker.

    /** Packs a channel to test into one word: kind, index and whether all channels follow. */
    static std::uint32_t packTest (TestTarget target, bool all) noexcept;

    TestSignal testSignal;                              ///< The generator (audio thread).
    std::atomic<std::uint32_t> testRequest { 0 };       ///< What the message thread asked for: a serial number and packTest().
    std::atomic<std::uint32_t> testSeen { 0 };          ///< The last request the audio thread took up.
    std::atomic<std::uint32_t> testPlaying { 0 };       ///< packTest() of what the generator is on.

    /** Timer callback (30 Hz, message thread): lets a default layout follow the channel count and calls refreshLayout(). */
    void timerCallback() override { followChannelCount(); refreshLayout(); }
    /** @return Text that differs whenever the positions, the plug-in's per-channel values or the exclusions of the first `count` channels differ. */
    juce::String positionSignature (bool speakers, int count) const;
    /** Records what has just been applied, see getSetupName() and followChannelCount(). `defaultFor` is the track's channel count for a default, else 0. */
    void rememberSetup (bool speakers, const juce::String& name, int count, int defaultFor);
    /** Drops the labels, the setup name and the default marker of a kind. */
    void forgetSetup (bool speakers);
    /** Gives a kind the default of the current channel count: a setup, or a ring. */
    void applyDefaultSetup (bool speakers);
    /** Sets parameters to real values: only those that differ are written, and with `gestures` all inside change
        gestures that are begun together and ended together (one step for the host's undo).
        @param changes   Parameter IDs and their new real values.
        @param gestures  Whether to wrap the writes in change gestures. */
    void writeParameters (const std::vector<std::pair<juce::String, float>>& changes, bool gestures = true);
    /** Moves what older versions kept in the saved state (groups, exclusions, virtual speakers) into the parameters. */
    void migrateLegacyState();

    std::unique_ptr<OscControl> osc;   ///< OSC in and out.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpatialProcessor)
};
}
