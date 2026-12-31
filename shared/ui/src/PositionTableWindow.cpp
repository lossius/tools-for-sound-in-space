// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PositionTableWindow.cpp
    @brief Editable tables of source, speaker and virtual speaker positions, and the windows that hold them. */

#include "tlos/PositionTableWindow.h"
#include "tlos/FieldComponent.h"
#include "tlos/Parameters.h"
#include "tlos/Polar.h"

#include <cmath>
#include <functional>

namespace tlos
{

namespace
{
constexpr int kIndexColumnWidth = 44;   ///< Width of the row number column in pixels.
constexpr int kSetupWidth = 230;        ///< Width of the setup button in the top row.
constexpr int kLabelColumnWidth = 52;   ///< Width of the channel label column in pixels.
constexpr int kValueColumnWidth = 90;   ///< Width of a column of numbers in pixels.
constexpr int kDialColumnWidth = 106;   ///< Width of a column with a dial or a pattern drawing before the number.
constexpr int kChoiceColumnWidth = 110; ///< Width of a column that shows one of a few names.
constexpr int kArrowInset = 20;         ///< Space right of a number for the up and down arrows.
constexpr int kMenuInset = 24;          ///< Space for the chevron of a menu.
constexpr int kGap = 12;                ///< Space between two tables in pixels.
constexpr int kMaxRowsAtStart = 12;     ///< A newly opened window shows at most this many rows.

/** A number cell: it is changed by dragging it up or down (Shift: ten times finer), edited by a double-click, and can show a small dial
    (the direction of a yaw or an azimuth, the tilt of a pitch) and carry a menu of named values (a chevron at its right end, or a right-click). */
class EditableCell final : public juce::Label
{
public:
    /** What the small dial at the left of the number shows. */
    enum class Dial
    {
        None,        ///< No dial.
        Direction,   ///< A direction in degrees, counter-clockwise from the front (up the screen): yaw, azimuth.
        Elevation,   ///< A tilt in degrees, positive up, from the horizontal (to the right): pitch.
        Pattern      ///< A small top view of a pattern.
    };

    /** Makes the label editable by a double-click; a single press is for scrubbing. */
    EditableCell()
    {
        setEditable (false, true, false);
        setJustificationType (juce::Justification::centredRight);
        setBorderSize ({ 0, 8, 0, kArrowInset });
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    /** Shows `text`, unless the user is typing in the cell. */
    void showValue (const juce::String& text)
    {
        if (! isBeingEdited())
            setText (text, juce::dontSendNotification);
    }

    /** Sets what the dial shows and the number it is drawn for. @param kind  The kind of dial. @param degrees  The angle. */
    void setDial (Dial kind, double degrees)
    {
        if (kind != dial || ! juce::approximatelyEqual (degrees, angle))
        {
            dial = kind;
            angle = degrees;
            repaint();
        }
    }

    /** Draws this pattern before the number (empty = none). @param path  The outline, a gain of 1 at distance 1. */
    void setPattern (const juce::Path& path)
    {
        if (path != outline)
        {
            outline = path;
            repaint();
        }
    }

    /** Locks the cell (View) or unlocks it. @param shouldBeEditable  Whether it can be changed. */
    void setUnlocked (bool shouldBeEditable)
    {
        if (shouldBeEditable != isEnabled())
        {
            setEnabled (shouldBeEditable);
            setMouseCursor (shouldBeEditable ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
            setColour (juce::Label::textColourId, shouldBeEditable ? colours::text : colours::muted);
            repaint();
        }
    }

    /** Gives the cell a menu (a chevron at its right end) or takes it away. @param hasMenu  Whether it has one. */
    void setHasMenu (bool hasMenu)
    {
        if (hasMenu != menu)
        {
            menu = hasMenu;
            setBorderSize ({ 0, 8, 0, menu ? kArrowInset + kMenuInset : kArrowInset });
            repaint();
        }
    }

    /** Called with the cell and what was typed, after the user pressed Return or left the cell. */
    std::function<void (EditableCell&)> onEdited;
    /** Called at the first step of a drag. */
    std::function<void (EditableCell&)> onBegin;
    /** Called for every step of a drag with the distance up from the press in pixels (Shift steps count a tenth). */
    std::function<void (EditableCell&, double)> onScrub;
    /** Called when a drag that began ends. */
    std::function<void (EditableCell&)> onEnd;
    /** Called when the menu is asked for (the chevron or a right-click). */
    std::function<void (EditableCell&)> onMenu;

    int row = 0;      ///< Zero-based row of the cell.
    int column = 0;   ///< Column ID of the cell.

    /** Draws the number and the dial, and the chevron of the menu. */
    void paint (juce::Graphics& g) override
    {
        juce::Label::paint (g);

        if (dial == Dial::Pattern)
        {
            const auto box = juce::Rectangle<float> (8.0f, ((float) getHeight() - 32.0f) * 0.5f, 32.0f, 32.0f);
            const auto c = box.getCentre();
            g.setColour (colours::inset);
            g.fillEllipse (box);
            auto path = outline;
            path.applyTransform (juce::AffineTransform::scale (14.0f).translated (c.x, c.y));
            g.setColour (colours::pattern.withAlpha (0.3f));
            g.fillPath (path);
            g.setColour (colours::pattern);
            g.strokePath (path, juce::PathStrokeType (1.2f));
        }
        else if (dial != Dial::None)
        {
            const auto box = juce::Rectangle<float> (8.0f, ((float) getHeight() - 32.0f) * 0.5f, 32.0f, 32.0f);
            const auto c = box.getCentre();
            g.setColour (colours::inset);
            g.fillEllipse (box);
            g.setColour (colours::line);
            g.drawEllipse (box.reduced (0.5f), 1.0f);
            const double a = juce::degreesToRadians (angle);
            const float r = 12.5f;
            // Direction: up the screen is the front, counter-clockwise is to the left. Elevation: to the right is level, up is positive.
            const auto tip = dial == Dial::Direction ? juce::Point<float> (c.x - r * (float) std::sin (a), c.y - r * (float) std::cos (a))
                                                      : juce::Point<float> (c.x + r * (float) std::cos (a), c.y - r * (float) std::sin (a));
            g.setColour (colours::text);
            g.drawLine (c.x, c.y, tip.x, tip.y, 2.5f);
            g.setColour (colours::muted);
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (c));
        }

        if (! isEnabled() || isBeingEdited())
            return;   // a locked cell only shows its value

        // Two small arrows say that the number can be dragged up and down.
        const float x = (float) getWidth() - (menu ? (float) kMenuInset : 0.0f) - 10.0f, middle = (float) getHeight() * 0.5f;
        juce::Path arrows;
        arrows.addTriangle (x, middle - 8.0f, x + 4.0f, middle - 2.0f, x - 4.0f, middle - 2.0f);
        arrows.addTriangle (x, middle + 8.0f, x + 4.0f, middle + 2.0f, x - 4.0f, middle + 2.0f);
        g.setColour (colours::speakerRim);
        g.fillPath (arrows);

        if (menu)
        {
            const auto chevron = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ (float) getWidth() - 14.0f, (float) getHeight() * 0.5f });
            juce::Path v;
            v.startNewSubPath (chevron.getX(), chevron.getY() + 2.0f);
            v.lineTo (chevron.getCentreX(), chevron.getBottom() - 2.0f);
            v.lineTo (chevron.getRight(), chevron.getY() + 2.0f);
            g.setColour (colours::muted);
            g.strokePath (v, juce::PathStrokeType (1.5f));
        }
    }

    /** Starts a press: a right-click or a click on the chevron asks for the menu, anything else may become a drag. */
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isBeingEdited() || ! isEnabled())
            return;

        pressed = false;
        if (menu && onMenu && (e.mods.isPopupMenu() || e.position.x > (float) getWidth() - 28.0f))
        {
            onMenu (*this);
            return;
        }

        pressed = ! e.mods.isPopupMenu();
        started = false;
        lastY = e.position.y;
        travelled = 0.0;
    }

    /** Scrubs. @param e  The mouse event. */
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! pressed || isBeingEdited())
            return;

        if (! started)
        {
            if (std::abs (e.getDistanceFromDragStartY()) < 2)
                return;   // a click that wobbles is not a drag
            started = true;
            if (onBegin)
                onBegin (*this);
        }

        travelled += (double) (lastY - e.position.y) * (e.mods.isShiftDown() ? 0.1 : 1.0);
        lastY = e.position.y;
        if (onScrub)
            onScrub (*this, travelled);
    }

    /** Ends a drag. */
    void mouseUp (const juce::MouseEvent&) override
    {
        if (started && onEnd)
            onEnd (*this);
        started = false;
        pressed = false;
    }

private:
    /** Passes the typed text on. */
    void textWasEdited() override
    {
        if (onEdited)
            onEdited (*this);
    }

    Dial dial = Dial::None;    ///< What the dial shows.
    double angle = 0.0;        ///< The angle it shows.
    juce::Path outline;        ///< The pattern it shows.
    bool menu = false;         ///< Whether the cell has a menu of named values.
    bool pressed = false;      ///< A press that may become a drag.
    bool started = false;      ///< Whether the drag has begun.
    float lastY = 0.0f;        ///< Mouse y at the previous step.
    double travelled = 0.0;    ///< Pixels up since the press.
};

/** A cell with a channel label, edited as text. */
class LabelCell final : public juce::Label
{
public:
    /** Makes a cell that is edited by a double click. */
    LabelCell()
    {
        setEditable (false, true, false);
        setJustificationType (juce::Justification::centredRight);
        setFont (uiFont (13.0f));
        setColour (juce::Label::textColourId, colours::text);
    }

    int row = 0;  ///< The row the cell shows.
};

/** A check box in a table cell (mute, solo, exclude). */
class SwitchCell final : public juce::ToggleButton
{
public:
    /** Makes a small toggle that shows a letter. */
    SwitchCell() { setClickingTogglesState (true); }

    /** Draws the letter of the column on a small surface: raised and light while on, quiet while off. */
    void paintButton (juce::Graphics& g, bool isMouseOver, bool) override
    {
        const auto area = getLocalBounds().toFloat().withSizeKeepingCentre (26.0f, 22.0f);
        const float alpha = isEnabled() ? 1.0f : 0.45f;
        const auto on = column == PositionTable::muteColumn ? colours::muteOn : column == PositionTable::soloColumn ? colours::soloOn
                      : column == PositionTable::testColumn ? colours::testOn : colours::selected;
        g.setColour ((getToggleState() ? on : isMouseOver && isEnabled() ? colours::line : colours::inset).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (area, 5.0f);
        g.setColour ((getToggleState() ? (column == PositionTable::excludeColumn ? colours::text : colours::background) : colours::muted.withAlpha (0.6f)).withMultipliedAlpha (alpha));
        g.setFont (uiFont (11.0f, true));
        g.drawText (column == PositionTable::muteColumn ? "M" : column == PositionTable::soloColumn ? "S" : column == PositionTable::testColumn ? "T" : "X",
                    area, juce::Justification::centred);
    }

    int row = 0;      ///< Zero-based row of the cell.
    int column = 0;   ///< Column ID of the cell.
};

/** Sets a parameter to a real value inside a change gesture, so that hosts record it. */
void setParameter (SpatialProcessor& processor, const juce::String& id, float value, bool ownGesture = true)
{
    if (auto* parameter = processor.getValueTreeState().getParameter (id))
    {
        if (ownGesture)
            parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        if (ownGesture)
            parameter->endChangeGesture();
    }
}

/** Sets several parameters to real values, all inside change gestures begun together and ended together (unless `ownGesture` is false: a drag holds them open). */
void setParameters (SpatialProcessor& processor, std::initializer_list<std::pair<juce::String, float>> changes, bool ownGesture = true)
{
    std::vector<juce::RangedAudioParameter*> touched;
    if (ownGesture)
        for (const auto& change : changes)
            if (auto* parameter = processor.getValueTreeState().getParameter (change.first))
                touched.push_back (parameter);

    for (auto* parameter : touched)
        parameter->beginChangeGesture();

    for (const auto& change : changes)
        if (auto* parameter = processor.getValueTreeState().getParameter (change.first))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (change.second));

    for (auto* parameter : touched)
        parameter->endChangeGesture();
}

/** Parses a plain decimal number (no letters other than an exponent, no empty text). */
bool parseNumber (const juce::String& text, double& out)
{
    const auto t = text.trim();
    if (t.isEmpty() || ! t.containsAnyOf ("0123456789") || ! t.containsOnly ("+-.0123456789eE"))
        return false;

    out = t.getDoubleValue();
    return std::isfinite (out);
}

/** @return `value` wrapped round into `low..high` (an angle). */
double wrapInto (double value, double low, double high)
{
    const double span = high - low;
    if (! (span > 0.0) || ! std::isfinite (value))
        return low;

    value = std::fmod (value - low, span);
    return (value < 0.0 ? value + span : value) + low;
}

/** Folds `value` into the running hash `seed`. */
void hashCombine (size_t& seed, double value)
{
    seed ^= std::hash<double> {} (value) + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
}
}

//==============================================================================
PositionTable::PositionTable (SpatialProcessor& p, Content c)
    : processor (p), content (c), table ("positions", nullptr)
{
    caption.setText (content == Content::Sources ? "Sources" : content == Content::Speakers ? processor.getOutputNoun() + "s" : "Virtual speakers (manual)",
                     juce::dontSendNotification);
    caption.setFont (uiFont (13.0f, true));
    addChildComponent (caption);
    caption.setVisible (content == Content::VirtualSpeakers); // the main table is titled by the window's top row

    table.setModel (this);
    table.setRowHeight (kRowHeight);
    table.setHeaderHeight (kHeaderHeight);
    table.setMultipleSelectionEnabled (false);
    table.setClickingTogglesRowSelection (false);
    table.setOutlineThickness (0);
    table.getViewport()->setScrollBarThickness (kScrollBarWidth);
    table.getHeader().setStretchToFitActive (false);
    table.getHeader().getProperties().set ("centredColumns", juce::Array<juce::var> { (int) muteColumn, (int) soloColumn, (int) excludeColumn, (int) testColumn });   // headers are right-aligned like the numbers, the check boxes are centred

    // Fixed columns that can be neither resized, moved nor sorted.
    const auto flags = juce::TableHeaderComponent::visible;
    table.getHeader().addColumn ("#", indexColumn, kIndexColumnWidth, kIndexColumnWidth, kIndexColumnWidth, flags);
    if (content != Content::VirtualSpeakers)
        table.getHeader().addColumn ("Label", labelColumn, kLabelColumnWidth, kLabelColumnWidth, kLabelColumnWidth, flags);
    const auto add = [this, flags] (const juce::String& title, int id)
    {
        const int w = widthOf (id);
        table.getHeader().addColumn (title, id, w, w, w, flags);
        const auto presets = getPresets (id);
        table.getHeader().getProperties().set ("inset" + juce::String (id), presets.empty() ? kArrowInset : kArrowInset + kMenuInset);   // headers end where the numbers end
    };
    add ("X (m)", xColumn);
    add ("Y (m)", yColumn);
    if (content == Content::Sources && processor.usesSpread())
        add ("Spread (m)", spreadColumn);
    // After the position: the plugin's own columns (height, yaw, pitch, pattern ...), then trim, exclude, mute, solo and the group.
    for (int k = 0; k < (int) extraColumns().size(); ++k)
        add (extraColumns()[(size_t) k].title, extraColumn + k);
    if (content != Content::VirtualSpeakers)
        add ("Trim (dB)", trimColumn);
    if (content == Content::Speakers)
        table.getHeader().addColumn ("Excl.", excludeColumn, kSwitchColumnWidth, kSwitchColumnWidth, kSwitchColumnWidth, flags);
    if (content != Content::VirtualSpeakers)
    {
        table.getHeader().addColumn ("Test", testColumn, kSwitchColumnWidth, kSwitchColumnWidth, kSwitchColumnWidth, flags);
        table.getHeader().addColumn ("Mute", muteColumn, kSwitchColumnWidth, kSwitchColumnWidth, kSwitchColumnWidth, flags);
        table.getHeader().addColumn ("Solo", soloColumn, kSwitchColumnWidth, kSwitchColumnWidth, kSwitchColumnWidth, flags);
    }
    if (content != Content::VirtualSpeakers)
        table.getHeader().addColumn ("Group", groupColumn, kGroupColumnWidth, kGroupColumnWidth, kGroupColumnWidth, flags);

    addAndMakeVisible (table);

    updateCoordinateHeaders();
    lastSignature = signature();
}

PositionTable::~PositionTable()
{
    table.setModel (nullptr);
}

int PositionTable::widthOf (int columnId) const
{
    if (columnId == xColumn)
        return kDialColumnWidth;   // the azimuth has a dial
    if (columnId >= extraColumn)
        if (const auto columns = extraColumns(); columnId - extraColumn < (int) columns.size())
        {
            const auto& c = columns[(size_t) (columnId - extraColumn)];
            if (processor.usesHeight() && c.attribute == "z")
                return kDialColumnWidth;   // the elevation has a dial
            if (c.isChoice)
                return kChoiceColumnWidth;
            if (c.isAngle || c.isElevation)
                return kDialColumnWidth;
            if (! c.presets.empty())
                return kDialColumnWidth + kMenuInset;   // a drawing, a number and a chevron
        }
    return kValueColumnWidth;
}

int PositionTable::getPreferredWidth() const noexcept
{
    int width = kScrollBarWidth + 2;
    const auto& header = table.getHeader();
    for (int i = 0; i < header.getNumColumns (true); ++i)
        width += header.getColumnWidth (header.getColumnIdOfIndex (i, true));
    return width;
}

bool PositionTable::isEditable() const
{
    return content == Content::Sources ? processor.canEditSources() : content == Content::Speakers ? processor.canEditSpeakers() : true;
}

int PositionTable::getRowCount() const
{
    switch (content)
    {
        case Content::Sources:         return processor.getActiveSources();
        case Content::Speakers:        return processor.getActiveSpeakers();
        case Content::VirtualSpeakers: return (int) processor.getManualVirtualSpeakers().size();
    }

    return 0;
}

std::vector<SpeakerColumn> PositionTable::extraColumns() const
{
    switch (content)
    {
        case Content::Sources:         return processor.getSourceColumns();
        case Content::Speakers:        return processor.getSpeakerColumns();
        case Content::VirtualSpeakers: break;
    }

    return {};
}

int PositionTable::heightColumnId() const
{
    if (! processor.usesHeight())
        return 0;

    const auto columns = extraColumns();
    for (int k = 0; k < (int) columns.size(); ++k)
        if (columns[(size_t) k].attribute == "z")
            return extraColumn + k;
    return 0;
}

Point3 PositionTable::positionOf3 (int row) const
{
    const auto flat = positionOf (row);
    const bool speakers = content != Content::Sources;
    return { flat.x, flat.y, content == Content::VirtualSpeakers ? 0.0 : processor.getHeight (speakers, row) };
}

bool PositionTable::isSpherical (int column) const
{
    const int height = heightColumnId();
    return height != 0 && processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar
        && (column == xColumn || column == yColumn || column == height);
}

void PositionTable::updateCoordinateHeaders()
{
    shownMode = processor.getCoordinateMode();
    const bool polar = shownMode == SpatialProcessor::CoordinateMode::Polar;
    table.getHeader().setColumnName (xColumn, polar ? juce::String ("Azimuth (") + juce::String::charToString (0xb0) + ")" : juce::String ("X (m)"));
    table.getHeader().setColumnName (yColumn, polar ? juce::String ("Distance (m)") : juce::String ("Y (m)"));

    // With heights, the third position column stands with the other two: X, Y, Height, or Azimuth, Elevation, Distance.
    if (const int height = heightColumnId(); height != 0)
    {
        table.getHeader().setColumnName (height, polar ? juce::String ("Elevation (") + juce::String::charToString (0xb0) + ")" : juce::String ("Z (m)"));
        const int first = table.getHeader().getIndexOfColumnId (xColumn, true);
        table.getHeader().moveColumn (height, first + (polar ? 1 : 2));
    }
}

Vec2 PositionTable::positionOf (int row) const
{
    if (content == Content::VirtualSpeakers)
    {
        const auto list = processor.getManualVirtualSpeakers();
        return row >= 0 && row < (int) list.size() ? Vec2 { list[(size_t) row].x, list[(size_t) row].y } : Vec2 {};
    }

    const auto read = [this] (const juce::String& id) { return (double) processor.getValueTreeState().getRawParameterValue (id)->load(); };
    const bool sources = content == Content::Sources;
    return { read (sources ? params::sourceId (row, 'x') : params::speakerId (row, 'x')),
             read (sources ? params::sourceId (row, 'y') : params::speakerId (row, 'y')) };
}

double PositionTable::getValue (int row, int column) const
{
    if (row < 0 || row >= getRowCount())
        return 0.0;

    if (isSpherical (column))
    {
        const auto s = toSpherical (positionOf3 (row), lastAzimuth[(size_t) row]);
        if (s.distance > 1e-9)
            lastAzimuth[(size_t) row] = s.azimuthDegrees;
        return column == xColumn ? s.azimuthDegrees : column == yColumn ? s.distance : s.elevationDegrees;
    }

    if ((column == xColumn || column == yColumn) && processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar)
    {
        const auto polar = toPolar (positionOf (row), lastAzimuth[(size_t) row]);
        if (polar.distance > 1e-9)
            lastAzimuth[(size_t) row] = polar.azimuthDegrees;
        return column == xColumn ? polar.azimuthDegrees : polar.distance;
    }

    if (column == testColumn)
        return content != Content::VirtualSpeakers
                   && processor.getTestSignal() == TestTarget { content == Content::Sources ? TestTarget::Kind::Source : TestTarget::Kind::Speaker, row } ? 1.0 : 0.0;

    const auto read = [this] (const juce::String& id) { return (double) processor.getValueTreeState().getRawParameterValue (id)->load(); };

    switch (content)
    {
        case Content::Sources:
            if (column == xColumn)      return read (params::sourceId (row, 'x'));
            if (column == yColumn)      return read (params::sourceId (row, 'y'));
            if (column == spreadColumn) return read (params::spreadId (row));
            if (column == trimColumn)   return read (params::sourceTrimId (row));
            if (column == muteColumn)   return read (params::sourceMuteId (row)) >= 0.5 ? 1.0 : 0.0;
            if (column == soloColumn)   return read (params::sourceSoloId (row)) >= 0.5 ? 1.0 : 0.0;
            if (column >= extraColumn)
                if (const auto columns = extraColumns(); column - extraColumn < (int) columns.size())
                    return read (columns[(size_t) (column - extraColumn)].idFor (row));
            break;

        case Content::Speakers:
            if (column == xColumn)      return read (params::speakerId (row, 'x'));
            if (column == yColumn)      return read (params::speakerId (row, 'y'));
            if (column == trimColumn)   return read (params::speakerTrimId (row));
            if (column == muteColumn)   return read (params::speakerMuteId (row)) >= 0.5 ? 1.0 : 0.0;
            if (column == soloColumn)   return read (params::speakerSoloId (row)) >= 0.5 ? 1.0 : 0.0;
            if (column == excludeColumn) return processor.isSpeakerExcluded (row) ? 1.0 : 0.0;
            if (column >= extraColumn)
                if (const auto columns = extraColumns(); column - extraColumn < (int) columns.size())
                    return read (columns[(size_t) (column - extraColumn)].idFor (row));
            break;

        case Content::VirtualSpeakers:
        {
            const auto list = processor.getManualVirtualSpeakers();
            if (column == xColumn)      return list[(size_t) row].x;
            if (column == yColumn)      return list[(size_t) row].y;
            break;
        }
    }

    return 0.0;
}

juce::String PositionTable::format (double metres)
{
    if (std::abs (metres) < 0.0005)
        metres = 0.0; // no "-0.000"

    return juce::String (metres, 3);
}

juce::String PositionTable::formatCell (int column, double value) const
{
    if (column != yColumn && isSpherical (column))
        return juce::String (std::abs (value) < 0.05 ? 0.0 : value, 1);   // degrees

    if (column >= extraColumn)
    {
        const auto columns = extraColumns();
        if (column - extraColumn < (int) columns.size() && columns[(size_t) (column - extraColumn)].isChoice)
            for (const auto& preset : columns[(size_t) (column - extraColumn)].presets)
                if (std::abs (value - preset.value) < 0.5)
                    return preset.name;
        return juce::String (value, column - extraColumn < (int) columns.size() ? columns[(size_t) (column - extraColumn)].decimals : 2);
    }

    if (column == xColumn && shownMode == SpatialProcessor::CoordinateMode::Polar)
        return juce::String (std::abs (value) < 0.05 ? 0.0 : value, 1);   // degrees: one decimal, no "-0.0"

    if (column != trimColumn)
        return format (value);

    return juce::String (std::abs (value) < 0.05 ? 0.0 : value, 1); // no "-0.0"
}

void PositionTable::setSwitch (int row, int column, bool on)
{
    if (row < 0 || row >= getRowCount())
        return;

    const bool sources = content == Content::Sources;

    // Testing changes nothing, so it works while the table is locked.
    if (column == testColumn && content != Content::VirtualSpeakers)
    {
        if (on)
            processor.setTestSignal ({ sources ? TestTarget::Kind::Source : TestTarget::Kind::Speaker, row });
        else
            processor.stopTestSignal();
        table.updateContent();
        table.repaint();
        return;
    }

    if (! isEditable())
        return;

    if (column == muteColumn) setParameter (processor, sources ? params::sourceMuteId (row) : params::speakerMuteId (row), on ? 1.0f : 0.0f);
    if (column == soloColumn) setParameter (processor, sources ? params::sourceSoloId (row) : params::speakerSoloId (row), on ? 1.0f : 0.0f);
    if (column == excludeColumn && content == Content::Speakers) processor.setSpeakerExcluded (row, on);
}

juce::String PositionTable::setValueFromText (int row, int column, const juce::String& text)
{
    double typed = 0.0;
    if (row < 0 || row >= getRowCount() || ! parseNumber (text, typed))
        return formatCell (column, getValue (row, column));

    writeValue (row, column, typed, true);
    return formatCell (column, getValue (row, column));
}

void PositionTable::writeValue (int row, int column, double typed, bool ownGesture)
{
    if (! isEditable())
        return;

    // Spherical polar mode: the typed value replaces that part of the position; x, y and z are written together.
    if (isSpherical (column) && content != Content::VirtualSpeakers)
    {
        auto s = toSpherical (positionOf3 (row), lastAzimuth[(size_t) row]);
        if (column == xColumn)      s.azimuthDegrees = typed;
        else if (column == yColumn) s.distance = std::max (0.0, typed);
        else                        s.elevationDegrees = juce::jlimit (-90.0, 90.0, typed);
        const auto p = fromSpherical (s);
        const double limit = params::kCoordRange;
        const auto held = [limit] (double v) { return (float) juce::jlimit (-limit, limit, v); };
        lastAzimuth[(size_t) row] = wrapAzimuth (s.azimuthDegrees);
        const bool sources = content == Content::Sources;
        setParameters (processor, { { sources ? params::sourceId (row, 'x') : params::speakerId (row, 'x'), held (p.x) },
                                    { sources ? params::sourceId (row, 'y') : params::speakerId (row, 'y'), held (p.y) },
                                    { sources ? params::sourceId (row, 'z') : params::speakerId (row, 'z'), held (p.z) } }, ownGesture);
        return;
    }

    // Polar mode: the typed azimuth or distance replaces that part of the current position, which is then
    // written as x and y (one undo step).
    if ((column == xColumn || column == yColumn) && processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar)
    {
        const auto current = toPolar (positionOf (row), lastAzimuth[(size_t) row]);
        const double azimuth = column == xColumn ? typed : current.azimuthDegrees;
        const double distance = column == yColumn ? std::max (0.0, typed) : current.distance;
        const auto p = fromPolar (azimuth, distance);
        const double limit = params::kCoordRange;
        const double nx = juce::jlimit (-limit, limit, p.x), ny = juce::jlimit (-limit, limit, p.y);
        lastAzimuth[(size_t) row] = wrapAzimuth (azimuth);

        switch (content)
        {
            case Content::Sources:
                setParameters (processor, { { params::sourceId (row, 'x'), (float) nx }, { params::sourceId (row, 'y'), (float) ny } }, ownGesture);
                break;
            case Content::Speakers:
                setParameters (processor, { { params::speakerId (row, 'x'), (float) nx }, { params::speakerId (row, 'y'), (float) ny } }, ownGesture);
                break;
            case Content::VirtualSpeakers:
            {
                auto list = processor.getManualVirtualSpeakers();
                list[(size_t) row].x = nx;
                list[(size_t) row].y = ny;
                processor.setManualVirtualSpeakers (list);
                break;
            }
        }

        return;
    }

    const bool isSpread = content == Content::Sources && column == spreadColumn;
    const bool isTrim = column == trimColumn && content != Content::VirtualSpeakers;
    std::optional<SpeakerColumn> extra;
    if (column >= extraColumn)
        if (const auto columns = extraColumns(); column - extraColumn < (int) columns.size())
            extra = columns[(size_t) (column - extraColumn)];
    const float limit = params::kCoordRange;
    const double value = extra && extra->isAngle ? wrapInto (typed, extra->minimum, extra->maximum)
                       : isSpread ? juce::jlimit (0.0, (double) params::kMaxSpread, typed)
                       : isTrim   ? juce::jlimit ((double) params::kMinTrimDb, (double) params::kMaxTrimDb, typed)
                       : extra    ? juce::jlimit (extra->minimum, extra->maximum, typed)
                                  : juce::jlimit (-(double) limit, (double) limit, typed);

    switch (content)
    {
        case Content::Sources:
            if (column == xColumn)      setParameter (processor, params::sourceId (row, 'x'), (float) value, ownGesture);
            if (column == yColumn)      setParameter (processor, params::sourceId (row, 'y'), (float) value, ownGesture);
            if (column == spreadColumn) setParameter (processor, params::spreadId (row), (float) value, ownGesture);
            if (column == trimColumn)   setParameter (processor, params::sourceTrimId (row), (float) value, ownGesture);
            if (extra)                  setParameter (processor, extra->idFor (row), (float) value, ownGesture);
            break;

        case Content::Speakers:
            if (column == xColumn)      setParameter (processor, params::speakerId (row, 'x'), (float) value, ownGesture);
            if (column == yColumn)      setParameter (processor, params::speakerId (row, 'y'), (float) value, ownGesture);
            if (column == trimColumn)   setParameter (processor, params::speakerTrimId (row), (float) value, ownGesture);
            if (extra)                  setParameter (processor, extra->idFor (row), (float) value, ownGesture);
            break;

        case Content::VirtualSpeakers:
        {
            auto list = processor.getManualVirtualSpeakers();
            if (column == xColumn)      list[(size_t) row].x = value;
            if (column == yColumn)      list[(size_t) row].y = value;
            processor.setManualVirtualSpeakers (list);
            break;
        }
    }

}

std::vector<juce::RangedAudioParameter*> PositionTable::parametersOf (int row, int column) const
{
    std::vector<juce::String> ids;
    const bool sources = content == Content::Sources;
    const bool polar = processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar;

    if (content != Content::VirtualSpeakers && isSpherical (column))
    {
        for (const char axis : { 'x', 'y', 'z' })
            ids.push_back (sources ? params::sourceId (row, axis) : params::speakerId (row, axis));
    }
    else if (content != Content::VirtualSpeakers)
    {
        if (column == xColumn || column == yColumn)
        {
            if (polar || column == xColumn)
                ids.push_back (sources ? params::sourceId (row, 'x') : params::speakerId (row, 'x'));
            if (polar || column == yColumn)
                ids.push_back (sources ? params::sourceId (row, 'y') : params::speakerId (row, 'y'));
        }
        else if (column == spreadColumn && sources)
            ids.push_back (params::spreadId (row));
        else if (column == trimColumn)
            ids.push_back (sources ? params::sourceTrimId (row) : params::speakerTrimId (row));
        else if (column >= extraColumn)
            if (const auto columns = extraColumns(); column - extraColumn < (int) columns.size())
                ids.push_back (columns[(size_t) (column - extraColumn)].idFor (row));
    }

    std::vector<juce::RangedAudioParameter*> out;
    for (const auto& id : ids)
        if (auto* parameter = processor.getValueTreeState().getParameter (id))
            out.push_back (parameter);
    return out;
}

double PositionTable::getScrubStep (int column) const
{
    if (column != yColumn && isSpherical (column))
        return 1.0;   // degrees
    if (column == xColumn && processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar)
        return 1.0;   // degrees
    if (column == xColumn || column == yColumn || column == spreadColumn)
        return 0.05;  // metres
    if (column == trimColumn)
        return 0.1;   // dB
    if (column >= extraColumn)
        if (const auto columns = extraColumns(); column - extraColumn < (int) columns.size())
            return (columns[(size_t) (column - extraColumn)].maximum - columns[(size_t) (column - extraColumn)].minimum) / 200.0;
    return 0.0;
}

std::vector<SpeakerColumn::Preset> PositionTable::getPresets (int column) const
{
    if (column >= extraColumn)
        if (const auto columns = extraColumns(); column - extraColumn < (int) columns.size())
            return columns[(size_t) (column - extraColumn)].presets;
    return {};
}

void PositionTable::setPreset (int row, int column, double value)
{
    if (row >= 0 && row < getRowCount())
        writeValue (row, column, value, true);
}

void PositionTable::beginScrub (int row, int column)
{
    endScrub();
    if (! isEditable() || row < 0 || row >= getRowCount() || getScrubStep (column) <= 0.0)
        return;

    scrub.row = row;
    scrub.column = column;
    scrub.start = getValue (row, column);
    scrub.touched = parametersOf (row, column);
    for (auto* parameter : scrub.touched)
        parameter->beginChangeGesture();
}

void PositionTable::scrubTo (double pixelsUp)
{
    if (scrub.row >= 0)
        writeValue (scrub.row, scrub.column, scrub.start + pixelsUp * getScrubStep (scrub.column), false);
}

void PositionTable::endScrub()
{
    for (auto* parameter : scrub.touched)
        parameter->endChangeGesture();
    scrub = {};
}

int PositionTable::dialOf (int row, int column, double& degrees) const
{
    degrees = 0.0;
    if (column == xColumn && processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar)
    {
        degrees = getValue (row, column);
        return 1;
    }

    if (column >= extraColumn)
        if (const auto columns = extraColumns(); column - extraColumn < (int) columns.size())
        {
            const auto& c = columns[(size_t) (column - extraColumn)];
            degrees = getValue (row, column);
            if (column == heightColumnId())
                return isSpherical (column) ? 2 : 0;
            return c.isAngle ? 1 : c.isElevation ? 2 : 0;
        }
    return 0;
}

void PositionTable::showPresetMenu (int row, int column, juce::Component& cell)
{
    const auto presets = getPresets (column);
    if (presets.empty() || ! isEditable())
        return;

    const bool choice = column >= extraColumn && column - extraColumn < (int) extraColumns().size() && extraColumns()[(size_t) (column - extraColumn)].isChoice;
    const double current = getValue (row, column);
    const int decimals = column >= extraColumn && column - extraColumn < (int) extraColumns().size() ? extraColumns()[(size_t) (column - extraColumn)].decimals : 2;
    juce::PopupMenu menu;
    for (size_t k = 0; k < presets.size(); ++k)
        menu.addItem ((int) k + 1, choice ? presets[k].name : presets[k].name + "   " + juce::String (presets[k].value, 2), true, juce::String (current, decimals) == juce::String (presets[k].value, decimals));

    menu.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<PositionTable> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&cell), [safe, row, column, presets] (int chosen)
    {
        if (safe != nullptr && chosen > 0 && (size_t) chosen <= presets.size())
            safe->setPreset (row, column, presets[(size_t) chosen - 1].value);
    });
}

void PositionTable::setLabelText (int row, const juce::String& text)
{
    if (! isEditable())
        return;

    const bool speakers = content == Content::Speakers;
    juce::StringArray labels;
    for (int i = 0; i < kMaxChannels; ++i)
        labels.add (i == row ? text : processor.getLabel (speakers, i));
    processor.setLabels (speakers, labels);
}

size_t PositionTable::signature() const
{
    const int rows = getRowCount();
    size_t seed = (size_t) rows + (processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar ? 1000003u : 0u) + (isEditable() ? 500009u : 0u);
    const auto test = processor.getTestSignal();
    hashCombine (seed, (double) test.kind * 100.0 + test.index);   // the row of the test signal is tinted

    for (int row = 0; row < rows; ++row)
    {
        for (int column : { (int) xColumn, (int) yColumn, (int) spreadColumn, (int) trimColumn, (int) muteColumn, (int) soloColumn, (int) excludeColumn })
            hashCombine (seed, getValue (row, column));
        for (int k = 0; k < SpatialProcessor::kMaxSpeakerColumns; ++k)
            hashCombine (seed, getValue (row, extraColumn + k));
    }

    if (content != Content::VirtualSpeakers)
    {
        for (int row = 0; row < rows; ++row)
            hashCombine (seed, (double) processor.getLabel (content == Content::Speakers, row).hashCode());

        const auto groups = content == Content::Sources ? processor.getSourceGroups() : processor.getSpeakerGroups();
        for (int row = 0; row < rows; ++row)
            hashCombine (seed, (double) groups.groupOf (row));
    }

    return seed;
}

void PositionTable::refresh()
{
    if (processor.getCoordinateMode() != shownMode)
        updateCoordinateHeaders();

    const auto current = signature();
    if (current == lastSignature)
        return;

    lastSignature = current;
    table.updateContent();
    table.repaint();
}

void PositionTable::resized()
{
    auto area = getLocalBounds();
    caption.setBounds (area.removeFromTop (kCaptionHeight));
    table.setBounds (area);
}

Help PositionTable::helpAt (juce::Point<int> position)
{
    if (! table.getBounds().contains (position))
        return {};

    const int id = table.getHeader().getColumnIdAtX (position.x - table.getX() + table.getViewport()->getViewPositionX());
    if (id == 0)
        return {};

    const bool speakers = content != Content::Sources;
    const auto noun = speakers ? processor.getOutputNoun().toLowerCase() : juce::String ("source");
    const bool polar = shownMode == SpatialProcessor::CoordinateMode::Polar;

    juce::String text;
    switch (id)
    {
        case indexColumn:   text = "The number of the " + noun + ": the track channel it is."; break;
        case labelColumn:   text = "A short name of the channel, shown on the pad. Click it to type another."; break;
        case xColumn:       text = polar ? "Direction from the listener in degrees, counter-clockwise from the front." : "Position across the room in metres: positive is to the right."; break;
        case yColumn:       text = polar ? "Distance from the listener in metres." : "Position front to back in metres: positive is to the front."; break;
        case spreadColumn:  text = "How wide the source is, in metres: it is panned as if it filled a circle of this radius."; break;
        case trimColumn:    text = "Level of the " + noun + " in decibels, on top of the panning."; break;
        case excludeColumn: text = "Leaves the " + noun + " out of the panning: the others take over its share."; break;
        case testColumn:    text = "Noise bursts to check the " + noun + ". Click again to stop."; break;
        case muteColumn:    text = "Silences the " + noun + ". The others keep their levels."; break;
        case soloColumn:    text = "Only the soloed " + noun + "s are heard."; break;
        case groupColumn:   text = "The group the " + noun + " belongs to. Groups are made on the pad."; break;
        default:
        {
            const auto columns = extraColumns();
            if (const int k = id - extraColumn; k >= 0 && k < (int) columns.size())
                text = columns[(size_t) k].help;
            break;
        }
    }

    auto name = id == excludeColumn ? juce::String ("Exclude") : table.getHeader().getColumnName (id);
    if (id == indexColumn)
        name = "Number";
    return { this, table.getBounds(), name, text };
}

void PositionTableContent::explain (juce::Component& component, juce::Point<int> position)
{
    helpBar.show (findHelp (component, position, this));
}

void PositionTableContent::mouseEnter (const juce::MouseEvent& e)
{
    if (helpBar.isOn() && e.eventComponent != nullptr)
        explain (*e.eventComponent, e.getPosition());
}

void PositionTableContent::mouseMove (const juce::MouseEvent& e)
{
    mouseEnter (e);
}

void PositionTable::paintRowBackground (juce::Graphics& g, int row, int width, int height, bool selected)
{
    g.fillAll (selected ? colours::selected : colours::panel);
    g.setColour (colours::line);
    g.fillRect (0, height - 1, width, 1);

    const auto test = processor.getTestSignal();
    if (content != Content::VirtualSpeakers && test.index == row
        && test.kind == (content == Content::Sources ? TestTarget::Kind::Source : TestTarget::Kind::Speaker))
    {
        g.setColour (colours::testOn.withAlpha (0.28f));
        g.fillRect (0, 0, width, height);
    }
}

void PositionTable::paintCell (juce::Graphics& g, int row, int column, int width, int height, bool)
{
    const auto dot = [&] (juce::Colour colour) { g.setColour (colour); g.fillEllipse (10.0f, ((float) height - 10.0f) * 0.5f, 10.0f, 10.0f); };
    g.setFont (uiFont (13.0f));

    if (column == groupColumn)
    {
        // The group's colour and number, or a dash for a source or speaker that is in no group (speaker groups have a neutral colour).
        const auto groups = content == Content::Sources ? processor.getSourceGroups() : processor.getSpeakerGroups();
        const int id = groups.groupOf (row);
        if (id > 0)
            dot (content == Content::Sources ? FieldComponent::sourceColour (row, groups) : colours::output);
        g.setColour (id > 0 ? colours::text : colours::muted);
        g.drawText (id > 0 ? juce::String (id) : juce::String ("-"), 0, 0, width - 8, height, juce::Justification::centredRight);
        return;
    }

    if (column != indexColumn)
        return;

    if (content == Content::Sources)
        dot (FieldComponent::sourceColour (row, processor.getSourceGroups()));

    g.setColour (colours::muted);
    g.drawText (juce::String (row + 1), 0, 0, width - 8, height, juce::Justification::centredRight);
}

juce::Component* PositionTable::refreshComponentForCell (int row, int column, bool, juce::Component* existing)
{
    if (column == indexColumn || column == groupColumn || row >= getRowCount())
    {
        delete existing;
        return nullptr;
    }

    if (column == labelColumn)
    {
        auto* text = dynamic_cast<LabelCell*> (existing);
        if (text == nullptr)
        {
            delete existing;
            text = new LabelCell();
            text->onTextChange = [this, text]
            {
                setLabelText (text->row, text->getText());
                text->setText (processor.getLabel (content == Content::Speakers, text->row), juce::dontSendNotification);
            };
        }

        text->row = row;
        text->setEnabled (isEditable());
        text->setColour (juce::Label::textColourId, isEditable() ? colours::text : colours::muted);
        if (! text->isBeingEdited())
            text->setText (processor.getLabel (content == Content::Speakers, row), juce::dontSendNotification);
        return text;
    }

    if (column == muteColumn || column == soloColumn || column == excludeColumn || column == testColumn)
    {
        auto* box = dynamic_cast<SwitchCell*> (existing);
        if (box == nullptr)
        {
            delete existing;
            box = new SwitchCell();
            box->onClick = [this, box] { setSwitch (box->row, box->column, box->getToggleState()); };
        }

        box->row = row;
        box->column = column;
        box->setEnabled (column == testColumn || isEditable());
        box->setToggleState (getValue (row, column) >= 0.5, juce::dontSendNotification);
        return box;
    }

    auto* cell = dynamic_cast<EditableCell*> (existing);
    if (cell == nullptr)
    {
        delete existing;
        cell = new EditableCell();
        cell->onEdited = [this] (EditableCell& edited)
        {
            edited.setText (setValueFromText (edited.row, edited.column, edited.getText()), juce::dontSendNotification);
        };
        cell->onBegin = [this] (EditableCell& c) { beginScrub (c.row, c.column); };
        cell->onScrub = [this] (EditableCell&, double pixelsUp) { scrubTo (pixelsUp); };
        cell->onEnd = [this] (EditableCell&) { endScrub(); };
        cell->onMenu = [this] (EditableCell& c) { showPresetMenu (c.row, c.column, c); };
    }

    cell->row = row;
    cell->column = column;
    cell->setUnlocked (isEditable());
    cell->showValue (formatCell (column, getValue (row, column)));
    cell->setHasMenu (! getPresets (column).empty());
    double degrees = 0.0;
    const int dial = dialOf (row, column, degrees);
    juce::Path pattern;
    if (column >= extraColumn && column - extraColumn < (int) extraColumns().size() && extraColumns()[(size_t) (column - extraColumn)].attribute == "pattern")
        pattern = processor.getPatternOutline (content == Content::Speakers, row);
    cell->setPattern (pattern);
    cell->setDial (! pattern.isEmpty() ? EditableCell::Dial::Pattern : dial == 1 ? EditableCell::Dial::Direction : dial == 2 ? EditableCell::Dial::Elevation : EditableCell::Dial::None, degrees);
    return cell;
}

//==============================================================================
PositionTableContent::PositionTableContent (SpatialProcessor& p, io::Kind k)
    : processor (p), kind (k)
{
    const bool sources = kind == io::Kind::Sources;

    countLabel.setText (sources ? juce::String ("Sources") : processor.getOutputNoun() + "s", juce::dontSendNotification);
    countLabel.setFont (uiFont (18.0f, true));
    countLabel.setBorderSize ({});
    addAndMakeVisible (countLabel);

    countBox = std::make_unique<CountMenu> (*processor.getValueTreeState().getParameter (countParameterId()));
    countBox->setTitle (sources ? juce::String ("Number of sources") : "Number of " + processor.getOutputNoun().toLowerCase() + "s");
    countBox->setTooltip (sources ? juce::String ("How many of the track's input channels are sources. The others stay silent.")
                                  : "How many of the track's output channels are " + processor.getOutputNoun().toLowerCase() + "s. The others get no signal.");
    countBox->onCountChanged = [this]
    {
        processor.refreshLayout();
        refresh();
    };
    addAndMakeVisible (*countBox);

    setupButton.setTooltip ("Choose a setup for the " + (sources ? juce::String ("sources") : processor.getOutputNoun().toLowerCase() + "s"));
    setHelpTitle (setupButton, "Setup");
    setupButton.onClick = [this] { if (onSetupMenu) onSetupMenu (setupButton); };
    addAndMakeVisible (setupButton);

    testAllButton.onClick = [this]
    {
        if (processor.isTestingAll())
            processor.stopTestSignal();
        else
            processor.testAll (kind == io::Kind::Sources ? TestTarget::Kind::Source : TestTarget::Kind::Speaker);
        refresh();
    };
    testAllButton.setTooltip (sources ? juce::String ("Test signal: one burst in place of each source's input, in number order, then it stops.")
                                      : "Test signal: one burst to each " + processor.getOutputNoun().toLowerCase() + " output, in number order, then it stops.");
    setHelpTitle (testAllButton, "Test all");
    addAndMakeVisible (testAllButton);

    hasVirtualMenu = ! sources && processor.supportsVirtualSpeakers();
    if (hasVirtualMenu)
    {
        virtualLabel.setJustificationType (juce::Justification::centredRight);
        virtualLabel.setColour (juce::Label::textColourId, colours::muted);
        addAndMakeVisible (virtualLabel);

        virtualModeBox.addItem ("Auto", (int) VirtualMode::Auto);
        virtualModeBox.addItem ("Manual", (int) VirtualMode::Manual);
        virtualModeBox.addItem ("Off", (int) VirtualMode::Off);
        virtualModeBox.setTooltip ("Auto: virtual speakers are added where the layout needs them. Manual: you place them; "
                                   "they get their own table here while the speakers are set to Edit. Off: real speakers only.");
        virtualModeBox.onChange = [this]
        {
            if (! syncing)
            {
                processor.setVirtualMode ((VirtualMode) virtualModeBox.getSelectedId());
                refresh();
            }
        };
        setHelpTitle (virtualModeBox, "Virtual speakers");
        virtualLabel.setTooltip (virtualModeBox.getTooltip());
        setHelpTitle (virtualLabel, "Virtual speakers");
        addAndMakeVisible (virtualModeBox);
    }

    // How positions are shown and typed, the same setting as in the main window.
    setHelpTitle (coordinateSwitch, "Coordinates");
    coordinateSwitch.addItem ("x, y", 1);
    coordinateSwitch.addItem ("Polar", 2);
    coordinateSwitch.setTooltip ("How positions are shown and edited: x and y in metres, or azimuth in degrees "
                                 "(counter-clockwise from the front) and distance in metres.");
    coordinateSwitch.setSelectedId (processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar ? 2 : 1, juce::dontSendNotification);
    coordinateSwitch.onChange = [this]
    {
        if (! syncing)
        {
            processor.setCoordinateMode (coordinateSwitch.getSelectedId() == 2 ? SpatialProcessor::CoordinateMode::Polar
                                                                               : SpatialProcessor::CoordinateMode::Cartesian);
            refresh();
        }
    };
    addAndMakeVisible (coordinateSwitch);

    setHelpTitle (editSwitch, "Edit or View");
    editSwitch.addItem ("Edit", 1);
    editSwitch.addItem ("View", 2);
    editSwitch.setTooltip ("Edit: the positions and values can be changed. View: they are locked (the same setting as in the main window).");
    editSwitch.onChange = [this]
    {
        if (syncing)
            return;
        const bool editable = editSwitch.getSelectedId() == 1;
        if (kind == io::Kind::Sources)
            processor.setSourcesEditable (editable);
        else
            processor.setSpeakersEditable (editable);
        refresh();
    };
    addAndMakeVisible (editSwitch);

    // The plugin's action on all speakers (VecPan: place them on the reference circle), in the speakers window.
    if (! sources)
        if (const auto action = processor.getSpeakerAction())
        {
            actionButton = std::make_unique<juce::TextButton> (action->title);
            actionButton->setTooltip (action->tooltip);
            actionButton->onClick = [this, run = action->run]
            {
                run();
                refresh();
            };
            addAndMakeVisible (*actionButton);
        }

    mainTable = std::make_unique<PositionTable> (processor, sources ? PositionTable::Content::Sources : PositionTable::Content::Speakers);
    addAndMakeVisible (*mainTable);

    helpBar.onSwitch = [this] (bool on)
    {
        processor.setShowHints (on, kind == io::Kind::Sources ? SpatialProcessor::HintsWindow::SourcesTable : SpatialProcessor::HintsWindow::SpeakersTable);
        refresh();
    };
    addAndMakeVisible (helpBar);
    addMouseListener (this, true);

    refresh();
    startTimerHz (10);
}

PositionTableContent::~PositionTableContent()
{
    stopTimer();
}

const juce::String& PositionTableContent::countParameterId() const
{
    return kind == io::Kind::Sources ? params::kNumSourcesId : params::kNumSpeakersId;
}

int PositionTableContent::oneRowWidth() const
{
    return 110 + 96 + 12 + kSetupWidth + 8 + kTestWidth + (hasVirtualMenu ? 16 + 110 + 90 : 0) + 16 + 2 * kCoordinateSwitchWidth + 12;   // title, count, (virtual), edit or view, coordinates
}

bool PositionTableContent::hasSecondRow() const
{
    return oneRowWidth() > mainTable->getPreferredWidth();
}

int PositionTableContent::getPreferredWidth() const
{
    // The controls never make the window wider than the table: where one row of them does not fit, they take two.
    const int secondRow = (hasVirtualMenu ? 110 + 90 + 16 : 0) + 2 * kCoordinateSwitchWidth + 12;
    const int bar = hasSecondRow() ? std::max (110 + 96 + 12 + kSetupWidth + 8 + kTestWidth, secondRow) : oneRowWidth();
    const int topBar = std::max (bar, actionButton != nullptr ? kActionButtonWidth : 0);
    int tables = mainTable->getPreferredWidth();
    if (virtualTable != nullptr)
        tables += kGap + virtualTable->getPreferredWidth();

    return 2 * kMargin + std::max (topBar, tables);
}

int PositionTableContent::getHeightForRows (int rows) const
{
    return kMargin + kTopBarHeight + (hasSecondRow() ? kTopBarHeight + 6 : 0) + (actionButton != nullptr ? kTopBarHeight + 6 : 0) + PositionTable::kCaptionHeight
         + PositionTable::kHeaderHeight + rows * PositionTable::kRowHeight + 2 + 8 + kHelpHeight + kMargin;
}

void PositionTableContent::refresh()
{
    testAllButton.setButtonText (processor.isTestingAll() && processor.getTestSignal().kind == (kind == io::Kind::Sources ? TestTarget::Kind::Source : TestTarget::Kind::Speaker)
                                     ? "Stop" : "Test all");
    helpBar.setOn (processor.getShowHints (kind == io::Kind::Sources ? SpatialProcessor::HintsWindow::SourcesTable
                                                                     : SpatialProcessor::HintsWindow::SpeakersTable));

    const juce::ScopedValueSetter<bool> guard (syncing, true);
    bool layoutChanged = false;

    const bool sources = kind == io::Kind::Sources;
    const int channels = std::min (sources ? processor.getTotalNumInputChannels() : processor.getTotalNumOutputChannels(), tlos::kMaxChannels);
    countBox->sync (sources ? processor.getActiveSources() : processor.getActiveSpeakers(), channels);

    setupButton.setButtonText (processor.getSetupName (! sources));
    coordinateSwitch.setSelectedId (processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar ? 2 : 1, juce::dontSendNotification);

    editSwitch.setSelectedId ((sources ? processor.canEditSources() : processor.canEditSpeakers()) ? 1 : 2, juce::dontSendNotification);

    if (hasVirtualMenu && virtualModeBox.getSelectedId() != (int) processor.getVirtualMode())
        virtualModeBox.setSelectedId ((int) processor.getVirtualMode(), juce::dontSendNotification);

    // The virtual speaker table exists exactly while the virtual speakers can be edited by hand.
    const bool wantVirtualTable = ! sources && processor.canEditVirtualSpeakers();
    if (wantVirtualTable && virtualTable == nullptr)
    {
        virtualTable = std::make_unique<PositionTable> (processor, PositionTable::Content::VirtualSpeakers);
        addAndMakeVisible (*virtualTable);
        layoutChanged = true;
    }
    else if (! wantVirtualTable && virtualTable != nullptr)
    {
        virtualTable.reset();
        layoutChanged = true;
    }

    mainTable->refresh();
    if (virtualTable != nullptr)
        virtualTable->refresh();

    const int rows = std::max (mainTable->getRowCount(), virtualTable != nullptr ? virtualTable->getRowCount() : 0);
    if (rows != lastRows)
    {
        lastRows = rows;
        layoutChanged = true;
    }

    if (layoutChanged)
    {
        resized();
        if (onLayoutChanged)
            onLayoutChanged();
    }
}

void PositionTableContent::resized()
{
    auto area = getLocalBounds().reduced (kMargin);

    auto bar = area.removeFromTop (kTopBarHeight);
    countLabel.setBounds (bar.removeFromLeft (110));
    countBox->setBounds (bar.removeFromLeft (96).reduced (0, 1));
    bar.removeFromLeft (12);
    setupButton.setBounds (bar.removeFromLeft (kSetupWidth).reduced (0, 1));
    bar.removeFromLeft (8);
    testAllButton.setBounds (bar.removeFromLeft (kTestWidth).reduced (0, 1));
    if (hasSecondRow())
    {
        area.removeFromTop (6);
        bar = area.removeFromTop (kTopBarHeight);
    }
    if (hasVirtualMenu)
    {
        if (! hasSecondRow())
            bar.removeFromLeft (16);
        virtualLabel.setBounds (bar.removeFromLeft (110));
        virtualModeBox.setBounds (bar.removeFromLeft (90).reduced (0, 1));
    }
    coordinateSwitch.setBounds (bar.removeFromRight (kCoordinateSwitchWidth).reduced (0, 1));
    bar.removeFromRight (12);
    editSwitch.setBounds (bar.removeFromRight (kCoordinateSwitchWidth).reduced (0, 1));

    if (actionButton != nullptr)
    {
        area.removeFromTop (6);
        actionButton->setBounds (area.removeFromTop (kTopBarHeight).removeFromLeft (kActionButtonWidth).reduced (0, 2));
    }

    helpBar.setBounds (area.removeFromBottom (kHelpHeight));
    area.removeFromBottom (8);

    mainTable->setBounds (area.removeFromLeft (mainTable->getPreferredWidth()));
    if (virtualTable != nullptr)
    {
        area.removeFromLeft (kGap);
        virtualTable->setBounds (area.removeFromLeft (virtualTable->getPreferredWidth()));
    }
}

void PositionTableContent::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    g.setColour (colours::inset);
    g.fillRoundedRectangle (setupButton.getBounds().toFloat(), 8.0f);

    // A visible edge: over the plug-in window the dark table would otherwise melt into it.
    g.setColour (colours::speakerRim);
    g.drawRect (getLocalBounds(), 1);
}

//==============================================================================
PositionTableWindow::PositionTableWindow (SpatialProcessor& processor, io::Kind kind)
    : juce::DocumentWindow (processor.getName() + (kind == io::Kind::Sources ? juce::String (" - Sources") : " - " + processor.getOutputNoun() + "s"),
                            colours::background, juce::DocumentWindow::closeButton)
{
    setUsingNativeTitleBar (true);

    // Plug-in windows are usually floating windows of the host; an ordinary window would open behind them.
    setAlwaysOnTop (true);

    content = new PositionTableContent (processor, kind);
    setContentOwned (content, false);
    setResizable (true, false);

    content->onLayoutChanged = [this] { applyLimits(); };
    applyLimits (true);
}

void PositionTableWindow::applyLimits (bool initial)
{
    // Never taller than the screen (the title bar is outside the content).
    int cap = 100000;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        cap = std::max (200, juce::roundToInt (display->userBounds.getHeight()) - 80);

    const int width = content->getPreferredWidth();
    const int minHeight = std::min (content->getMinimumHeight(), cap);
    const int maxHeight = std::max (minHeight, std::min (content->getMaximumHeight(), cap));

    // The limits apply to the whole window, including a native title bar and frame.
    juce::BorderSize<int> frame;
    if (auto* peer = getPeer())
        frame = peer->getFrameSize();

    setResizeLimits (width + frame.getLeftAndRight(), minHeight + frame.getTopAndBottom(),
                     width + frame.getLeftAndRight(), maxHeight + frame.getTopAndBottom());

    const int wanted = initial ? content->getHeightForRows (std::min (content->getRowCount(), kMaxRowsAtStart)) : getHeight();
    setSize (width, juce::jlimit (minHeight, maxHeight, wanted));
}

std::optional<juce::Point<int>> PositionTableWindow::chooseBesidePosition (juce::Rectangle<int> mainWindow, juce::Rectangle<int> available,
                                                                          juce::Rectangle<int> size, juce::BorderSize<int> frame, int gap)
{
    const int totalWidth = size.getWidth() + frame.getLeftAndRight();
    const int totalHeight = size.getHeight() + frame.getTopAndBottom();

    // Level with the top of the main window, moved as little as needed to stay on the screen.
    const int minY = available.getY() + frame.getTop();
    const int maxY = available.getBottom() - size.getHeight() - frame.getBottom();
    if (maxY < minY || totalWidth > available.getWidth() || totalHeight > available.getHeight())
        return std::nullopt;

    const int y = juce::jlimit (minY, maxY, mainWindow.getY());

    const int rightX = mainWindow.getRight() + gap + frame.getLeft();
    if (rightX + size.getWidth() + frame.getRight() <= available.getRight())
        return juce::Point<int> (rightX, y);

    const int leftX = mainWindow.getX() - gap - frame.getRight() - size.getWidth();
    if (leftX - frame.getLeft() >= available.getX())
        return juce::Point<int> (leftX, y);

    return std::nullopt;
}

void PositionTableWindow::show (juce::Component* around)
{
    if (! isVisible() && around != nullptr)
    {
        // Beside the plug-in window if the screen has room, otherwise over it.
        const auto mainBounds = around->getTopLevelComponent()->getScreenBounds();
        juce::Rectangle<int> available = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                                             ? juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userBounds.toNearestInt()
                                             : juce::Rectangle<int>();
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (mainBounds))
            available = display->userBounds.toNearestInt();

        juce::BorderSize<int> frame;
        if (auto* peer = getPeer())
            frame = peer->getFrameSize();

        if (const auto position = chooseBesidePosition (mainBounds, available, getLocalBounds(), frame, 8))
            setTopLeftPosition (*position);
        else
            centreAroundComponent (around, getWidth(), getHeight());
    }

    setAlwaysOnTop (true);
    setVisible (true);
    applyLimits(); // the native frame size is known once the window is shown
    toFront (true);
}
}
