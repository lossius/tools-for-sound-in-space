// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file SelectionPanel.h
    @brief The Selection card: the values of the selected sources or speakers, changed by dragging them up and down or by typing. */

#pragma once

#include "tlos/Controls.h"
#include "tlos/FieldComponent.h"
#include "tlos/Help.h"
#include "tlos/Polar.h"
#include "tlos/SpatialProcessor.h"

#include <memory>
#include <vector>

namespace tlos
{
/** The Selection card of the editor. It shows the selected sources or speakers (what the pad has selected): the position, the spread of a source,
    the trim and the plugin's own columns (ViMiC: height, yaw, pitch and pattern). For one source or speaker these are its values; for several
    (a group or a selection) the position is that of the centre of gravity and the others are the common value, or a dash where the members differ.

    A value is changed by dragging it up or down (Shift: ten times finer) or by typing it after a double-click. The position fields move all the members
    together (the shape is kept, and the group stops at the edge of the room); the others change every member by the same amount when dragged
    and set every member to the typed value. Every change goes through the parameters inside change gestures, so one drag is one undo step.
    The position is X and Y, or Azimuth and Distance while the processor's coordinate mode is Polar (the parameters are always x and y). The fields and the picture carry explanations, which the editor shows while Hints is on. Message thread only. */
class SelectionPanel final : public juce::Component,
                             public HelpProvider
{
public:
    /** Creates the card. @param owner  The processor. @param pad  The pad whose selection is shown; it must outlive the card. */
    SelectionPanel (SpatialProcessor& owner, FieldComponent& pad);

    /** Reads the selection and the parameters again and updates the fields. Called by the editor's timer and when the selection changes. */
    void refresh();

    /** @return The fields, in the order they are shown (empty while nothing is selected). */
    const std::vector<std::unique_ptr<ScrubField>>& getFields() const noexcept { return fields; }

    /** @return The field with the given title ("X", "Y", "Spread", "Trim", "Height", ...), or nullptr. @param title  The title of the field. */
    ScrubField* findField (const juce::String& title) const;

    /** @return The line at the top right of the card: "Source 1", "Group G1, 3 sources", "Nothing selected". */
    const juce::String& getSubject() const noexcept { return subject; }

    /** @return The Mute button (lit when every selected one is muted; a click mutes them all, or unmutes them if they all were). */
    juce::TextButton& getMuteButton() noexcept { return muteButton; }
    /** @return The Solo button (as the Mute button). */
    juce::TextButton& getSoloButton() noexcept { return soloButton; }
    /** @return The test signal button (on while the signal is on the selection). */
    juce::TextButton& getTestButton() noexcept { return testButton; }

    /** @return Whether the selected kind is set to View: values are shown but nothing can be changed. */
    bool isReadOnly() const;

    /** @return Whether the picture of the pattern is shown. */
    bool hasPicture() const noexcept { return picture.has_value(); }

    /** @return The explanation of the picture of the pattern, if `position` is in it. @param position  In the card's coordinates. */
    Help helpAt (juce::Point<int> position) override;

    /** Draws the card. */
    void paint (juce::Graphics& g) override;

    /** Places the fields: values that belong together share a grey area (position, pattern, level). */
    void resized() override;

    /** Starts turning the selection by its picture. @param e  The mouse event. */
    void mouseDown (const juce::MouseEvent& e) override;
    /** Turns the selection by the angle the mouse has moved round the picture. @param e  The mouse event. */
    void mouseDrag (const juce::MouseEvent& e) override;
    /** Ends the turn. @param e  The mouse event. */
    void mouseUp (const juce::MouseEvent& e) override;
    /** Shows a hand over a picture that can be turned. @param e  The mouse event. */
    void mouseMove (const juce::MouseEvent& e) override;

    /** @return Where the picture of the pattern is (empty if there is none). */
    juce::Rectangle<int> getPictureArea() const noexcept { return pictureArea; }

private:
    /** What a field is. */
    struct Def
    {
        /** Which value a field shows. */
        enum class Kind { X, Y, Azimuth, Elevation, Distance, Spread, Trim, Column };
        /** Which grey area it stands in. */
        enum class Group { Position, Pattern, Level, Choice };
        Group group = Group::Position;       ///< Its grey area.
        bool isChoice = false;               ///< One of the presets, shown by name.
        Kind kind = Kind::X;                 ///< Which value.
        juce::String title;                  ///< "X", "Spread", "Height", ...
        juce::String help;                   ///< What the value means.
        juce::String unit;                   ///< " m", " dB", "" ...
        int decimals = 2;                    ///< Decimals shown.
        int column = 0;                      ///< Index into the plugin's columns for Kind::Column.
        double minimum = 0.0;                ///< Smallest value (X and Y: the room edge, set when used).
        double maximum = 1.0;                ///< Largest value.
        double perPixel = 0.01;              ///< Change of the value for one pixel of dragging.
        bool isAngle = false;                ///< Whether the value is an orientation in degrees.
        std::vector<SpeakerColumn::Preset> presets;   ///< Named values offered in a menu (ViMiC: the common microphone patterns).
    };

    SpatialProcessor& processor;                  ///< The processor.
    FieldComponent& field;                        ///< The pad.
    std::vector<Def> defs;                        ///< What the fields are.
    std::vector<juce::Rectangle<int>> areas;      ///< The grey areas behind the fields.
    std::vector<std::unique_ptr<ScrubField>> fields;   ///< One per def.
    bool builtForSpeakers = false;                ///< Which kind the fields were made for.
    bool built = false;                           ///< Whether the fields exist.
    bool builtPolar = false;                      ///< Whether the position fields were made as Azimuth and Distance.
    double lastAzimuth = 0.0;                     ///< The azimuth last shown, kept for a position at the listener, which has none.
    juce::String subject;                         ///< The line at the top right.
    juce::Colour subjectColour;                   ///< The colour of a single source; transparent otherwise.
    std::optional<PatternPicture> picture;        ///< The pattern of the selection, if the plugin draws one and the members share it.
    juce::Rectangle<int> pictureArea;             ///< Where the picture goes; empty if the plugin draws none.

    /// What a drag in progress changes.
    struct Edit
    {
        std::vector<juce::RangedAudioParameter*> parameters;   ///< One per member, in the order of `members`.
        std::vector<double> start;                             ///< Their values at the press.
        double startAzimuth = 0.0;                             ///< The azimuth shown at the press (for a centre at the listener).
        std::vector<Vec2> startPoints;                         ///< X and Y values at the press, as points (for the group's translation).
        std::vector<juce::RangedAudioParameter*> yParameters;  ///< For Azimuth and Distance, which change both coordinates: the y parameters (`parameters` holds x).
        std::vector<juce::RangedAudioParameter*> zParameters;  ///< With heights, the same for the heights.
        std::vector<double> startHeights;                      ///< Their heights at the press.
    };
    Edit edit;                                    ///< The drag in progress.
    LetterButton muteButton { "M", colours::muteOn };   ///< Mutes the selection.
    LetterButton soloButton { "S", colours::soloOn };   ///< Solos the selection.
    LetterButton testButton { "T", colours::testOn };   ///< Sends the test signal to the selected channel.

    /** Starts the test signal on the one selected channel, or stops it. */
    void toggleTest();
    bool turning = false;                               ///< Whether the picture is being dragged.
    double turnAngle = 0.0;                             ///< The angle of the mouse round the picture at the last step (radians, counter-clockwise).
    double turned = 0.0;                                ///< Degrees turned since the press.

    /** @return The index of the field of the yaw, or -1. */
    int yawField() const noexcept;
    /** @return The angle of `position` round the middle of the picture, in radians, counter-clockwise. */
    double angleRound (juce::Point<float> position) const noexcept;

    /** Sets a switch of every selected one: all on, or all off if they all were on. @param solo  Solo (else mute). */
    void toggleSwitch (bool solo);
    /** @return Whether every selected one has its mute (or solo) switch on. @param solo  Solo (else mute). */
    bool allSwitched (bool solo) const;

    /** @return The selected sources or speakers. */
    const std::vector<int>& members() const { return field.getSelection(); }
    /** (Re)creates the fields for sources or speakers and lays them out. */
    void build (bool forSpeakers);
    /** @return The parameter of member `index` for field `d`, or nullptr. */
    juce::RangedAudioParameter* parameterFor (const Def& d, bool forSpeakers, int member) const;
    /** @return The text of field `d` for the members as they are now. */
    juce::String textFor (const Def& d);
    /** @return The centre of gravity of `points` (the origin if there are none). */
    static Vec2 centreOf (const std::vector<Vec2>& points) noexcept;
    /** For Azimuth and Distance: moves the members together so that their centre of gravity comes to `wanted`, within the room. */
    void moveCentreTo (Polar wanted);
    /** The same in space, for a plug-in with heights. */
    void moveCentreTo (Spherical wanted);
    /** @return Whether the field is one of the polar position (azimuth, elevation, distance). */
    static bool isPolarField (Def::Kind kind) noexcept { return kind == Def::Kind::Azimuth || kind == Def::Kind::Elevation || kind == Def::Kind::Distance; }
    /** @return The centre of gravity in space of the start positions of the edit. */
    Point3 startCentre() const noexcept;
    /** Shows the menu of named values of field `d` and sets every member to the one chosen (one undo step). */
    void showPresetMenu (size_t fieldIndex);
    /** Starts an edit of field `d`: collects the parameters and begins their gestures. */
    void beginEdit (const Def& d);
    /** Applies a drag of `pixelsUp` pixels to field `d`. */
    void scrub (const Def& d, double pixelsUp);
    /** Ends the edit (ends the gestures). */
    void endEdit();
    /** Sets field `d` to a typed value (position fields: moves the centre there). */
    void type (const Def& d, const juce::String& text);
    /** Writes `values` to the edit's parameters. */
    void write (const std::vector<double>& values);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SelectionPanel)
};
}
