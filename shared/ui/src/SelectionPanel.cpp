// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file SelectionPanel.cpp
    @brief The Selection card. */

#include "tlos/SelectionPanel.h"

#include "tlos/Groups.h"
#include "tlos/Parameters.h"

#include <cmath>

namespace tlos
{
namespace
{
constexpr int kPadding = 12;     ///< Space inside the card.
constexpr int kFieldGap = 6;     ///< Space between fields.
constexpr int kTitleHeight = 20; ///< Height of the title row.
constexpr int kNarrowColumn = 96; ///< Width of the column with the level (and a choice) beside the picture.
constexpr double kPadPixels = 700.0; ///< Side of the pad in pixels at the base size of the editor.

/** @return The text of `value` with `decimals` decimals and `unit`; a tiny negative number is shown as zero. */
juce::String format (double value, int decimals, const juce::String& unit)
{
    const double rounded = std::pow (10.0, -decimals) * 0.5;
    return juce::String (std::abs (value) < rounded ? 0.0 : value, decimals) + unit;
}

/** @return The dash that stands for values that differ. */
juce::String dash()
{
    return juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93"));
}
}

SelectionPanel::SelectionPanel (SpatialProcessor& owner, FieldComponent& pad)
    : processor (owner), field (pad)
{
    setInterceptsMouseClicks (true, true);
    for (auto* b : { &muteButton, &soloButton, &testButton })
    {
        b->setClickingTogglesState (false);
        b->setVisible (false);
        addChildComponent (*b);
    }
    muteButton.setTooltip ("Mute the selection (its share of the sound is lost; the others keep their levels)");
    soloButton.setTooltip ("Solo the selection");
    muteButton.onClick = [this] { toggleSwitch (false); };
    soloButton.onClick = [this] { toggleSwitch (true); };
    testButton.onClick = [this] { toggleTest(); };
}

void SelectionPanel::toggleTest()
{
    if (members().size() != 1)
        return;

    const TestTarget target { field.selectionHoldsSpeakers() ? TestTarget::Kind::Speaker : TestTarget::Kind::Source, members().front() };
    if (processor.getTestSignal() == target && ! processor.isTestingAll())
        processor.stopTestSignal();
    else
        processor.setTestSignal (target);
    refresh();
}

bool SelectionPanel::allSwitched (bool solo) const
{
    const bool forSpeakers = field.selectionHoldsSpeakers();
    if (members().empty())
        return false;

    for (const int m : members())
    {
        const auto id = forSpeakers ? (solo ? params::speakerSoloId (m) : params::speakerMuteId (m))
                                    : (solo ? params::sourceSoloId (m) : params::sourceMuteId (m));
        auto* prm = processor.getValueTreeState().getParameter (id);
        if (prm == nullptr || prm->getValue() < 0.5f)
            return false;
    }
    return true;
}

bool SelectionPanel::isReadOnly() const
{
    return field.selectionHoldsSpeakers() ? ! processor.canEditSpeakers() : ! processor.canEditSources();
}

void SelectionPanel::toggleSwitch (bool solo)
{
    if (isReadOnly())
        return;

    const bool forSpeakers = field.selectionHoldsSpeakers();
    const float target = allSwitched (solo) ? 0.0f : 1.0f;
    std::vector<juce::RangedAudioParameter*> targets;
    for (const int m : members())
    {
        const auto id = forSpeakers ? (solo ? params::speakerSoloId (m) : params::speakerMuteId (m))
                                    : (solo ? params::sourceSoloId (m) : params::sourceMuteId (m));
        if (auto* prm = processor.getValueTreeState().getParameter (id))
            targets.push_back (prm);
    }
    for (auto* prm : targets)
        prm->beginChangeGesture();
    for (auto* prm : targets)
        prm->setValueNotifyingHost (target);
    for (auto* prm : targets)
        prm->endChangeGesture();
    refresh();
}

ScrubField* SelectionPanel::findField (const juce::String& title) const
{
    for (const auto& f : fields)
        if (f->getName() == title)
            return f.get();

    return nullptr;
}

juce::RangedAudioParameter* SelectionPanel::parameterFor (const Def& d, bool forSpeakers, int member) const
{
    juce::String id;
    switch (d.kind)
    {
        case Def::Kind::Elevation:
        case Def::Kind::Azimuth:    // made of the coordinates, see beginEdit() and textFor()
        case Def::Kind::Distance:   return nullptr;
        case Def::Kind::X:      id = forSpeakers ? params::speakerId (member, 'x') : params::sourceId (member, 'x'); break;
        case Def::Kind::Y:      id = forSpeakers ? params::speakerId (member, 'y') : params::sourceId (member, 'y'); break;
        case Def::Kind::Spread: id = params::spreadId (member); break;
        case Def::Kind::Trim:   id = forSpeakers ? params::speakerTrimId (member) : params::sourceTrimId (member); break;
        case Def::Kind::Column:
        {
            const auto columns = forSpeakers ? processor.getSpeakerColumns() : processor.getSourceColumns();
            if (d.column < 0 || d.column >= (int) columns.size())
                return nullptr;
            id = columns[(size_t) d.column].idFor (member);
            break;
        }
    }
    return processor.getValueTreeState().getParameter (id);
}

void SelectionPanel::build (bool forSpeakers)
{
    fields.clear();
    defs.clear();
    builtForSpeakers = forSpeakers;
    built = true;

    const double room = processor.getRoomHalfExtent();
    const double padPerPixel = 2.0 * room / kPadPixels;   // one pixel of dragging is one pixel on the pad

    builtPolar = processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar;
    if (builtPolar)
    {
        Def a;  a.kind = Def::Kind::Azimuth;   a.title = "Azimuth";   a.unit = juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));  a.decimals = 1;  a.perPixel = 1.0;  defs.push_back (a);
        if (processor.usesHeight())
        {
            Def e;  e.kind = Def::Kind::Elevation;  e.title = "Elevation";  e.unit = a.unit;  e.decimals = 1;  e.perPixel = 0.5;  defs.push_back (e);
        }
        Def r;  r.kind = Def::Kind::Distance;  r.title = "Distance";  r.unit = " m";  r.perPixel = padPerPixel;  defs.push_back (r);
    }
    else
    {
        Def x;  x.kind = Def::Kind::X;  x.title = "X";  x.unit = " m";  x.perPixel = padPerPixel;  defs.push_back (x);
        Def y;  y.kind = Def::Kind::Y;  y.title = "Y";  y.unit = " m";  y.perPixel = padPerPixel;  defs.push_back (y);
    }
    // The row of the position is the two coordinates and the height (a column with the attribute "z"); the rest follows in rows of three (or one row if there are fewer).
    const auto columns = forSpeakers ? processor.getSpeakerColumns() : processor.getSourceColumns();
    const auto makeColumn = [&] (int k)
    {
        const auto& c = columns[(size_t) k];
        Def d;
        d.kind = Def::Kind::Column;
        d.column = k;
        d.title = c.title.upToFirstOccurrenceOf (" (", false, false);
        d.unit = c.title.contains (" (") ? " " + c.title.fromFirstOccurrenceOf (" (", false, false).upToLastOccurrenceOf (")", false, false) : juce::String();
        d.decimals = c.decimals;
        d.minimum = c.minimum;
        d.maximum = c.maximum;
        d.perPixel = (c.maximum - c.minimum) / 250.0;
        d.isAngle = c.isAngle;
        d.presets = c.presets;
        d.isChoice = c.isChoice;
        d.help = c.help;
        if (d.unit == juce::String (juce::CharPointer_UTF8 (" \xc2\xb0")))
            d.unit = d.unit.trimStart();
        if (d.isChoice)
            d.perPixel = (c.maximum - c.minimum) / 40.0;
        return d;
    };
    int heightColumn = -1;
    for (int k = 0; k < (int) columns.size(); ++k)
        if (columns[(size_t) k].attribute == "z")
            heightColumn = k;
    if (heightColumn >= 0 && ! (builtPolar && processor.usesHeight()))   // in polar mode the elevation stands for the height
    {
        auto d = makeColumn (heightColumn);
        if (processor.usesHeight())
        {
            d.title = "Z";
            d.perPixel = padPerPixel;
        }
        defs.push_back (d);
    }
    if (! forSpeakers && processor.usesSpread())
    {
        Def s;  s.kind = Def::Kind::Spread;  s.title = "Spread";  s.unit = " m";  s.minimum = 0.0;  s.maximum = params::kMaxSpread;  s.perPixel = padPerPixel;
        defs.push_back (s);
    }

    // With patterns to draw, the plugin's columns describe the pattern (and a choice stands under the trim); otherwise they are levels, beside the trim.
    const bool patterns = field.hasPatternPictures();
    for (int k = 0; k < (int) columns.size(); ++k)
        if (k != heightColumn && ! columns[(size_t) k].isChoice)
        {
            auto d = makeColumn (k);
            d.group = patterns ? Def::Group::Pattern : Def::Group::Level;
            defs.push_back (d);
        }

    Def trim;  trim.kind = Def::Kind::Trim;  trim.title = "Trim";  trim.unit = " dB";  trim.decimals = 1;
    trim.minimum = params::kMinTrimDb;  trim.maximum = params::kMaxTrimDb;  trim.perPixel = 0.1;  trim.group = Def::Group::Level;
    defs.push_back (trim);

    for (int k = 0; k < (int) columns.size(); ++k)
        if (columns[(size_t) k].isChoice)
        {
            auto d = makeColumn (k);
            d.group = Def::Group::Choice;
            defs.push_back (d);
        }

    // What each value means; the plugin explains its own columns.
    for (auto& d : defs)
    {
        const auto whom = forSpeakers ? processor.getOutputNoun().toLowerCase() : juce::String ("source");
        switch (d.kind)
        {
            case Def::Kind::X:        d.help = "Position across the room in metres: positive is to the right. For several, their centre."; break;
            case Def::Kind::Y:        d.help = "Position front to back in metres: positive is to the front. For several, their centre."; break;
            case Def::Kind::Elevation: d.help = "Angle above (positive) or below the listener's ears in degrees. For several, that of their centre."; break;
            case Def::Kind::Azimuth:  d.help = "Direction from the listener in degrees, counter-clockwise from the front. For several, that of their centre."; break;
            case Def::Kind::Distance: d.help = "Distance from the listener in metres. For several, that of their centre."; break;
            case Def::Kind::Spread:   d.help = "How wide the source is, in metres: it is panned as if it filled a circle of this radius."; break;
            case Def::Kind::Trim:     d.help = "Level of the " + whom + " in decibels, on top of the panning."; break;
            case Def::Kind::Column:   break;
        }
    }

    for (size_t i = 0; i < defs.size(); ++i)
    {
        auto f = std::make_unique<ScrubField> (defs[i].title);
        f->onBegin = [this, i] { beginEdit (defs[i]); };
        f->onScrub = [this, i] (double pixelsUp) { scrub (defs[i], pixelsUp); };
        f->onEnd = [this] { endEdit(); };
        f->onTyped = [this, i] (const juce::String& text) { type (defs[i], text); };
        if (! defs[i].presets.empty())
            f->onMenu = [this, i] { showPresetMenu (i); };
        f->setTooltip (defs[i].help);
        setHelpTitle (*f, defs[i].title);
        addAndMakeVisible (*f);
        fields.push_back (std::move (f));
    }
    resized();
}

Vec2 SelectionPanel::centreOf (const std::vector<Vec2>& points) noexcept
{
    Vec2 sum;
    for (const auto& p : points)
    {
        sum.x += p.x;
        sum.y += p.y;
    }

    const double n = points.empty() ? 1.0 : (double) points.size();
    return { sum.x / n, sum.y / n };
}

juce::String SelectionPanel::textFor (const Def& d)
{
    const bool forSpeakers = field.selectionHoldsSpeakers();

    if (isPolarField (d.kind) && processor.usesHeight())
    {
        Point3 centre;
        const auto all = members();
        if (all.empty())
            return dash();
        for (const int m : all)
        {
            const auto read = [&] (char axis)
            {
                const auto* p = processor.getValueTreeState().getParameter (forSpeakers ? params::speakerId (m, axis) : params::sourceId (m, axis));
                return p != nullptr ? (double) p->convertFrom0to1 (p->getValue()) / (double) all.size() : 0.0;
            };
            centre.x += read ('x');
            centre.y += read ('y');
            centre.z += read ('z');
        }
        if (std::hypot (centre.x, centre.y, centre.z) < 1e-4)
            centre = {};
        const auto s = toSpherical (centre, lastAzimuth);
        lastAzimuth = s.azimuthDegrees;
        return format (d.kind == Def::Kind::Azimuth ? s.azimuthDegrees : d.kind == Def::Kind::Elevation ? s.elevationDegrees : s.distance, d.decimals, d.unit);
    }

    if (isPolarField (d.kind))
    {
        std::vector<Vec2> points;
        for (const int m : members())
        {
            const auto* px = processor.getValueTreeState().getParameter (forSpeakers ? params::speakerId (m, 'x') : params::sourceId (m, 'x'));
            const auto* py = processor.getValueTreeState().getParameter (forSpeakers ? params::speakerId (m, 'y') : params::sourceId (m, 'y'));
            if (px != nullptr && py != nullptr)
                points.push_back ({ (double) px->convertFrom0to1 (px->getValue()), (double) py->convertFrom0to1 (py->getValue()) });
        }
        if (points.empty())
            return dash();

        // Parameters are floats, so a point put at the listener can come back a hair off it: treat that as the listener itself.
        auto centre = centreOf (points);
        if (std::hypot (centre.x, centre.y) < 1e-4)
            centre = {};

        const auto polar = toPolar (centre, lastAzimuth);
        lastAzimuth = polar.azimuthDegrees;
        return format (d.kind == Def::Kind::Azimuth ? polar.azimuthDegrees : polar.distance, d.decimals, d.unit);
    }

    std::vector<double> values;
    for (const int m : members())
        if (auto* prm = parameterFor (d, forSpeakers, m))
            values.push_back ((double) prm->convertFrom0to1 (prm->getValue()));

    if (values.empty())
        return dash();

    double sum = 0.0, lowest = values.front(), highest = values.front();
    for (const double v : values)
    {
        sum += v;
        lowest = std::min (lowest, v);
        highest = std::max (highest, v);
    }

    if (d.kind == Def::Kind::X || d.kind == Def::Kind::Y)
        return format (sum / (double) values.size(), d.decimals, d.unit);   // the centre of gravity

    if (d.isChoice)
    {
        for (const auto& preset : d.presets)
            if (std::abs (lowest - preset.value) < 0.5 && std::abs (highest - preset.value) < 0.5)
                return preset.name;
        return dash();
    }

    return highest - lowest > std::pow (10.0, -d.decimals) * 0.5 ? dash() : format (lowest, d.decimals, d.unit);
}

void SelectionPanel::refresh()
{
    const auto& selected = members();
    const bool forSpeakers = field.selectionHoldsSpeakers();

    if (selected.empty())
    {
        if (! fields.empty())
        {
            fields.clear();
            defs.clear();
            built = false;
        }
        muteButton.setVisible (false);
        soloButton.setVisible (false);
        testButton.setVisible (false);
        picture.reset();
        areas.clear();
        pictureArea = {};
        subject = "Nothing selected";
        subjectColour = juce::Colours::transparentBlack;
        repaint();
        return;
    }

    const bool polar = processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar;
    if (! built || builtForSpeakers != forSpeakers || builtPolar != polar)
        build (forSpeakers);

    for (size_t i = 0; i < fields.size(); ++i)
        if (! fields[i]->isTyping())
        {
            fields[i]->setValueText (textFor (defs[i]));

            // A value that is one of the named ones shows the name after the title.
            juce::String name;
            if (! defs[i].presets.empty() && ! defs[i].isChoice)
            {
                const auto text = fields[i]->getValueText();
                for (const auto& preset : defs[i].presets)
                    if (text == juce::String (preset.value, defs[i].decimals) + defs[i].unit)
                        name = preset.name;
            }
            fields[i]->setTitleSuffix (name);
        }
    muteButton.setVisible (true);
    soloButton.setVisible (true);
    muteButton.setToggleState (allSwitched (false), juce::dontSendNotification);
    soloButton.setToggleState (allSwitched (true), juce::dontSendNotification);

    // Testing changes nothing, so it works in View too; it needs one channel.
    const bool one = selected.size() == 1;
    const TestTarget target { forSpeakers ? TestTarget::Kind::Speaker : TestTarget::Kind::Source, selected.front() };
    testButton.setVisible (true);
    testButton.setEnabled (one);
    testButton.setToggleState (one && processor.getTestSignal() == target, juce::dontSendNotification);
    testButton.setTooltip (! one ? "Test signal: select one source or speaker to test it."
                                 : forSpeakers ? "Test signal: noise bursts to this output only, even if it is muted or excluded. Click again to stop."
                                               : "Test signal: noise bursts in place of this source's input, panned as usual. Click again to stop.");

    const bool editable = ! isReadOnly();
    for (auto& f : fields)
    {
        if (! editable && f->isTyping())
            f->cancelTyping();
        f->setEnabled (editable);
    }
    muteButton.setEnabled (editable);
    soloButton.setEnabled (editable);
    picture = field.getPatternPicture (forSpeakers, selected);

    // The line at the top right.
    const auto noun = forSpeakers ? processor.getOutputNoun().toLowerCase() : juce::String ("source");
    juce::String text;
    subjectColour = juce::Colours::transparentBlack;
    const auto groups = forSpeakers ? processor.getSpeakerGroups() : processor.getSourceGroups();
    const int count = (int) selected.size();
    const int id = groups.groupOf (selected.front());
    bool oneGroup = id > 0;
    for (const int m : selected)
        oneGroup = oneGroup && groups.groupOf (m) == id;

    if (count == 1)
    {
        text = (forSpeakers ? processor.getOutputNoun() : juce::String ("Source")) + " " + juce::String (selected.front() + 1);
        if (const auto label = processor.getLabel (forSpeakers, selected.front()); label.isNotEmpty())
            text << juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) << label;
        if (! forSpeakers)
            subjectColour = FieldComponent::sourceColour (selected.front(), groups);
    }
    else if (oneGroup && groups.sizeOf (id, forSpeakers ? processor.getActiveSpeakers() : processor.getActiveSources()) == count)
        text = "Group G" + juce::String (id) + ", " + juce::String (count) + " " + noun + "s";
    else
        text = juce::String (count) + " " + noun + "s";

    if (! editable)
        text << juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 View only"));

    if (text != subject)
    {
        subject = text;
        repaint();
    }
    repaint();
}

void SelectionPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (colours::helpLine);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 12.0f, 1.0f);

    auto area = getLocalBounds().reduced (kPadding).removeFromTop (kTitleHeight);
    g.setColour (colours::muted);
    g.setFont (uiFont (12.0f).withExtraKerningFactor (0.12f));
    g.drawText ("SELECTION", area, juce::Justification::centredLeft);

    auto right = area;
    if (! fields.empty())
        right.removeFromRight (3 * LetterButton::kWidth + 2 * 4 + 8);   // Test, Mute and Solo
    g.setFont (uiFont (12.0f));
    const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (uiFont (12.0f), subject)) + 2;
    g.setColour (fields.empty() ? colours::muted : colours::text);
    g.drawText (subject, right.removeFromRight (width), juce::Justification::centredRight);
    if (! subjectColour.isTransparent())
    {
        g.setColour (subjectColour);
        g.fillEllipse (right.removeFromRight (16).toFloat().withSizeKeepingCentre (10.0f, 10.0f));
    }

    g.setColour (colours::inset);
    for (const auto& a : areas)
        g.fillRoundedRectangle (a.toFloat(), 8.0f);

    if (! pictureArea.isEmpty())
    {
        g.setColour (colours::inset);
        g.fillRoundedRectangle (pictureArea.toFloat(), 8.0f);
        g.setColour (colours::muted);
        g.setFont (uiFont (11.0f));
        g.drawText ("Top view", pictureArea.reduced (8, 5), juce::Justification::topLeft);
        if (! isReadOnly())
            g.drawText ("drag to turn", pictureArea.reduced (8, 5), juce::Justification::bottomRight);
    }

    if (picture && ! pictureArea.isEmpty())
    {
        // A top view with the front up: a circle for a gain of 1, crossed lines, the pattern and where it points.
        const auto box = pictureArea.toFloat();
        const auto centre = box.getCentre();
        const float radius = 0.5f * std::min (box.getWidth(), box.getHeight()) - 7.0f;
        g.setColour (colours::geometry);
        g.drawEllipse (juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (centre), 1.0f);
        g.drawLine (centre.x - radius, centre.y, centre.x + radius, centre.y, 1.0f);
        g.drawLine (centre.x, centre.y - radius, centre.x, centre.y + radius, 1.0f);

        const auto place = juce::AffineTransform::scale (radius).translated (centre.x, centre.y);
        auto outline = picture->outline;
        outline.applyTransform (place);
        g.setColour (picture->colour.withAlpha (0.16f));
        g.fillPath (outline);
        g.setColour (picture->colour);
        g.strokePath (outline, juce::PathStrokeType (1.2f));
        if (picture->hasAxis)
        {
            auto end = picture->axis;
            place.transformPoint (end.x, end.y);
            g.drawLine ({ centre, end }, 1.5f);
        }
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (centre));
    }
}

Help SelectionPanel::helpAt (juce::Point<int> position)
{
    if (! picture.has_value() || ! pictureArea.contains (position))
        return {};

    return { this, pictureArea, "Top view", "The pattern and its direction, seen from above. Drag round the middle to turn the selection." };
}

void SelectionPanel::resized()
{
    auto area = getLocalBounds().reduced (kPadding);
    auto title = area.removeFromTop (kTitleHeight);
    soloButton.setBounds (title.removeFromRight (LetterButton::kWidth));
    title.removeFromRight (4);
    muteButton.setBounds (title.removeFromRight (LetterButton::kWidth));
    title.removeFromRight (4);
    testButton.setBounds (title.removeFromRight (LetterButton::kWidth));
    area.removeFromTop (8);

    areas.clear();
    pictureArea = {};
    if (fields.empty())
        return;

    const auto indicesOf = [this] (Def::Group group)
    {
        std::vector<size_t> found;
        for (size_t i = 0; i < defs.size() && i < fields.size(); ++i)
            if (defs[i].group == group)
                found.push_back (i);
        return found;
    };

    // A row of fields in one grey area: each a third of the card wide, or less if more than three share it.
    const int third = area.getWidth() / 3;
    const auto placeRow = [this, &area, third] (const std::vector<size_t>& row)
    {
        if (row.empty())
            return;
        const int count = (int) row.size();
        const int width = count > 3 ? area.getWidth() / count : third;
        auto strip = area.removeFromTop (ScrubField::kHeight);
        area.removeFromTop (kFieldGap);
        areas.push_back (strip.withWidth (count >= 3 ? area.getWidth() : width * count));
        for (const size_t i : row)
            fields[i]->setBounds (strip.removeFromLeft (width));
    };

    placeRow (indicesOf (Def::Group::Position));
    placeRow (indicesOf (Def::Group::Pattern));

    if (! field.hasPatternPictures())
    {
        placeRow (indicesOf (Def::Group::Level));
        return;
    }

    // The trim (and under it a choice) in a narrow column, the picture beside them.
    auto column = area.removeFromLeft (kNarrowColumn);
    area.removeFromLeft (kFieldGap);
    pictureArea = area;
    const int height = (column.getHeight() - kFieldGap) / 2;
    auto below = indicesOf (Def::Group::Level);
    for (const size_t i : indicesOf (Def::Group::Choice))
        below.push_back (i);
    for (const size_t i : below)
    {
        auto box = column.removeFromTop (height);
        column.removeFromTop (kFieldGap);
        areas.push_back (box);
        fields[i]->setBounds (box.withSizeKeepingCentre (box.getWidth(), ScrubField::kHeight));
    }
}

int SelectionPanel::yawField() const noexcept
{
    const auto columns = builtForSpeakers ? processor.getSpeakerColumns() : processor.getSourceColumns();
    for (size_t i = 0; i < defs.size(); ++i)
        if (defs[i].kind == Def::Kind::Column && defs[i].isAngle && defs[i].column < (int) columns.size() && columns[(size_t) defs[i].column].attribute == "yaw")
            return (int) i;
    return -1;
}

double SelectionPanel::angleRound (juce::Point<float> position) const noexcept
{
    const auto centre = pictureArea.toFloat().getCentre();
    return std::atan2 ((double) (centre.y - position.y), (double) (position.x - centre.x));
}

void SelectionPanel::mouseDown (const juce::MouseEvent& e)
{
    const int yaw = yawField();
    if (yaw < 0 || isReadOnly() || e.mods.isPopupMenu() || ! pictureArea.contains (e.getPosition()))
        return;

    turning = true;
    turned = 0.0;
    turnAngle = angleRound (e.position);
    beginEdit (defs[(size_t) yaw]);
}

void SelectionPanel::mouseDrag (const juce::MouseEvent& e)
{
    const int yaw = yawField();
    if (! turning || yaw < 0)
        return;

    const double now = angleRound (e.position);
    turned += juce::radiansToDegrees (std::remainder (now - turnAngle, juce::MathConstants<double>::twoPi));
    turnAngle = now;
    scrub (defs[(size_t) yaw], turned / defs[(size_t) yaw].perPixel);
    refresh();
}

void SelectionPanel::mouseUp (const juce::MouseEvent&)
{
    if (! turning)
        return;

    turning = false;
    endEdit();
}

void SelectionPanel::mouseMove (const juce::MouseEvent& e)
{
    const bool turnable = yawField() >= 0 && ! isReadOnly() && pictureArea.contains (e.getPosition());
    setMouseCursor (turnable ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void SelectionPanel::showPresetMenu (size_t fieldIndex)
{
    if (fieldIndex >= defs.size() || isReadOnly())
        return;

    const auto& d = defs[fieldIndex];
    const auto current = fields[fieldIndex]->getTitleSuffix();
    juce::PopupMenu menu;
    for (size_t k = 0; k < d.presets.size(); ++k)
        menu.addItem ((int) k + 1, d.isChoice ? d.presets[k].name : d.presets[k].name + "   " + juce::String (d.presets[k].value, 2), true,
                      d.presets[k].name == (d.isChoice ? fields[fieldIndex]->getValueText() : current));

    menu.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<SelectionPanel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (fields[fieldIndex].get()), [safe, fieldIndex] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || fieldIndex >= safe->defs.size() || (size_t) chosen > safe->defs[fieldIndex].presets.size())
            return;

        const auto& d2 = safe->defs[fieldIndex];
        safe->type (d2, juce::String (d2.presets[(size_t) chosen - 1].value));
    });
}

void SelectionPanel::beginEdit (const Def& d)
{
    edit = {};
    edit.startAzimuth = lastAzimuth;
    if (isReadOnly())
        return;   // nothing to change: scrub() and type() then find no parameters

    const bool forSpeakers = field.selectionHoldsSpeakers();
    if (isPolarField (d.kind)) // all coordinates of every member change
    {
        for (const int m : members())
        {
            auto* px = processor.getValueTreeState().getParameter (forSpeakers ? params::speakerId (m, 'x') : params::sourceId (m, 'x'));
            auto* py = processor.getValueTreeState().getParameter (forSpeakers ? params::speakerId (m, 'y') : params::sourceId (m, 'y'));
            if (px == nullptr || py == nullptr)
                continue;

            edit.parameters.push_back (px);
            edit.yParameters.push_back (py);
            edit.startPoints.push_back ({ (double) px->convertFrom0to1 (px->getValue()), (double) py->convertFrom0to1 (py->getValue()) });
            px->beginChangeGesture();
            py->beginChangeGesture();
            if (processor.usesHeight())
                if (auto* pz = processor.getValueTreeState().getParameter (forSpeakers ? params::speakerId (m, 'z') : params::sourceId (m, 'z')))
                {
                    edit.zParameters.push_back (pz);
                    edit.startHeights.push_back ((double) pz->convertFrom0to1 (pz->getValue()));
                    pz->beginChangeGesture();
                }
        }
        return;
    }

    for (const int m : members())
        if (auto* prm = parameterFor (d, forSpeakers, m))
        {
            edit.parameters.push_back (prm);
            edit.start.push_back ((double) prm->convertFrom0to1 (prm->getValue()));
            prm->beginChangeGesture();
        }

    if (d.kind == Def::Kind::X || d.kind == Def::Kind::Y) // the group moves as one: remember both coordinates for the limit at the room's edge
        for (const int m : members())
        {
            const auto* px = processor.getValueTreeState().getParameter (forSpeakers ? params::speakerId (m, 'x') : params::sourceId (m, 'x'));
            const auto* py = processor.getValueTreeState().getParameter (forSpeakers ? params::speakerId (m, 'y') : params::sourceId (m, 'y'));
            if (px != nullptr && py != nullptr)
                edit.startPoints.push_back ({ (double) px->convertFrom0to1 (px->getValue()), (double) py->convertFrom0to1 (py->getValue()) });
        }
}

void SelectionPanel::write (const std::vector<double>& values)
{
    for (size_t i = 0; i < edit.parameters.size() && i < values.size(); ++i)
        edit.parameters[i]->setValueNotifyingHost (edit.parameters[i]->convertTo0to1 ((float) values[i]));
}

void SelectionPanel::moveCentreTo (Polar wanted)
{
    lastAzimuth = wrapAzimuth (wanted.azimuthDegrees);
    const auto centre = centreOf (edit.startPoints);
    const auto target = fromPolar (lastAzimuth, wanted.distance);
    const auto t = clampTranslation (edit.startPoints, { target.x - centre.x, target.y - centre.y }, processor.getRoomHalfExtent());

    for (size_t i = 0; i < edit.startPoints.size(); ++i)
    {
        edit.parameters[i]->setValueNotifyingHost (edit.parameters[i]->convertTo0to1 ((float) (edit.startPoints[i].x + t.x)));
        edit.yParameters[i]->setValueNotifyingHost (edit.yParameters[i]->convertTo0to1 ((float) (edit.startPoints[i].y + t.y)));
    }
}

Point3 SelectionPanel::startCentre() const noexcept
{
    const auto flat = centreOf (edit.startPoints);
    double height = 0.0;
    for (const double z : edit.startHeights)
        height += z / (double) edit.startHeights.size();
    return { flat.x, flat.y, height };
}

void SelectionPanel::moveCentreTo (Spherical wanted)
{
    lastAzimuth = wrapAzimuth (wanted.azimuthDegrees);
    const auto centre = startCentre();
    const auto target = fromSpherical (wanted);
    const double room = processor.getRoomHalfExtent();
    const auto t = clampTranslation (edit.startPoints, { target.x - centre.x, target.y - centre.y }, room);

    // The height moves as one too, as far as the highest and lowest member can.
    double dz = target.z - centre.z;
    for (const double z : edit.startHeights)
        dz = z + dz > room ? std::max (0.0, room - z) : z + dz < -room ? std::min (0.0, -room - z) : dz;

    for (size_t i = 0; i < edit.startPoints.size() && i < edit.zParameters.size(); ++i)
    {
        edit.parameters[i]->setValueNotifyingHost (edit.parameters[i]->convertTo0to1 ((float) (edit.startPoints[i].x + t.x)));
        edit.yParameters[i]->setValueNotifyingHost (edit.yParameters[i]->convertTo0to1 ((float) (edit.startPoints[i].y + t.y)));
        edit.zParameters[i]->setValueNotifyingHost (edit.zParameters[i]->convertTo0to1 ((float) (edit.startHeights[i] + dz)));
    }
}

void SelectionPanel::scrub (const Def& d, double pixelsUp)
{
    if (edit.parameters.empty())
        return;

    const double delta = pixelsUp * d.perPixel;
    std::vector<double> values;

    if (isPolarField (d.kind) && processor.usesHeight())
    {
        auto s = toSpherical (startCentre(), edit.startAzimuth);
        if (d.kind == Def::Kind::Azimuth)        s.azimuthDegrees += delta;
        else if (d.kind == Def::Kind::Elevation) s.elevationDegrees = juce::jlimit (-90.0, 90.0, s.elevationDegrees + delta);
        else                                     s.distance = std::max (0.0, s.distance + delta);
        moveCentreTo (s);
        return;
    }

    if (isPolarField (d.kind))
    {
        // Relative to the press, so that a drag down to the listener and up again keeps the direction.
        auto polar = toPolar (centreOf (edit.startPoints), edit.startAzimuth);
        if (d.kind == Def::Kind::Azimuth)
            polar.azimuthDegrees += delta;
        else
            polar.distance = std::max (0.0, polar.distance + delta);
        moveCentreTo (polar);
        return;
    }

    if (d.kind == Def::Kind::X || d.kind == Def::Kind::Y)
    {
        const auto t = clampTranslation (edit.startPoints, d.kind == Def::Kind::X ? Vec2 { delta, 0.0 } : Vec2 { 0.0, delta }, processor.getRoomHalfExtent());
        for (size_t i = 0; i < edit.start.size(); ++i)
            values.push_back (edit.start[i] + (d.kind == Def::Kind::X ? t.x : t.y));
    }
    else
    {
        for (const double s : edit.start)
        {
            double v = s + delta;
            if (d.isAngle) // an orientation wraps round
            {
                const double turn = d.maximum - d.minimum;
                while (v > d.maximum) v -= turn;
                while (v < d.minimum) v += turn;
            }
            values.push_back (juce::jlimit (d.minimum, d.maximum, d.isChoice ? std::round (v) : v));
        }
    }

    write (values);
}

void SelectionPanel::endEdit()
{
    for (auto* prm : edit.parameters)
        prm->endChangeGesture();
    for (auto* prm : edit.yParameters)
        prm->endChangeGesture();
    for (auto* prm : edit.zParameters)
        prm->endChangeGesture();
    edit = {};
    refresh();
}

void SelectionPanel::type (const Def& d, const juce::String& text)
{
    const auto trimmed = text.trim();
    if (trimmed.isEmpty() || ! trimmed.containsOnly ("0123456789.,-+eE "))
        return;   // not a number

    if (isReadOnly())
        return;

    const double typed = trimmed.replaceCharacter (',', '.').getDoubleValue();
    beginEdit (d);
    std::vector<double> values;
    if (isPolarField (d.kind) && processor.usesHeight())
    {
        auto s = toSpherical (startCentre(), edit.startAzimuth);
        if (d.kind == Def::Kind::Azimuth)        s.azimuthDegrees = typed;
        else if (d.kind == Def::Kind::Elevation) s.elevationDegrees = juce::jlimit (-90.0, 90.0, typed);
        else                                     s.distance = std::max (0.0, typed);
        if (! edit.parameters.empty())
            moveCentreTo (s);
        endEdit();
        return;
    }
    if (isPolarField (d.kind))
    {
        auto polar = toPolar (centreOf (edit.startPoints), edit.startAzimuth);
        (d.kind == Def::Kind::Azimuth ? polar.azimuthDegrees : polar.distance) = d.kind == Def::Kind::Azimuth ? typed : std::max (0.0, typed);
        if (! edit.parameters.empty())
            moveCentreTo (polar);
        endEdit();
        return;
    }
    if (d.kind == Def::Kind::X || d.kind == Def::Kind::Y)
    {
        const double centre = [&]
        {
            double sum = 0.0;
            for (const auto& p : edit.startPoints)
                sum += d.kind == Def::Kind::X ? p.x : p.y;
            return edit.startPoints.empty() ? 0.0 : sum / (double) edit.startPoints.size();
        }();
        const double wanted = typed - centre;
        const auto t = clampTranslation (edit.startPoints, d.kind == Def::Kind::X ? Vec2 { wanted, 0.0 } : Vec2 { 0.0, wanted }, processor.getRoomHalfExtent());
        for (const double s : edit.start)
            values.push_back (s + (d.kind == Def::Kind::X ? t.x : t.y));
    }
    else
    {
        for (size_t i = 0; i < edit.start.size(); ++i)
            values.push_back (juce::jlimit (d.minimum, d.maximum, typed));
    }
    write (values);
    endEdit();
}
}
