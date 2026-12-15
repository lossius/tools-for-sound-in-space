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
constexpr int kTitleHeight = 18; ///< Height of the title row.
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
    setInterceptsMouseClicks (false, true);
    for (auto* b : { &muteButton, &soloButton })
    {
        b->setClickingTogglesState (false);
        b->setVisible (false);
        addChildComponent (*b);
    }
    muteButton.setTooltip ("Mute the selection (its share of the sound is lost; the others keep their levels)");
    soloButton.setTooltip ("Solo the selection");
    muteButton.onClick = [this] { toggleSwitch (false); };
    soloButton.onClick = [this] { toggleSwitch (true); };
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

void SelectionPanel::toggleSwitch (bool solo)
{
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

    Def x;  x.kind = Def::Kind::X;  x.title = "X";  x.unit = " m";  x.perPixel = padPerPixel;  defs.push_back (x);
    Def y;  y.kind = Def::Kind::Y;  y.title = "Y";  y.unit = " m";  y.perPixel = padPerPixel;  defs.push_back (y);
    // The row of the position is X, Y and the height (a column with the attribute "z"); the rest follows in rows of three (or one row if there are fewer).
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
        return d;
    };
    int heightColumn = -1;
    for (int k = 0; k < (int) columns.size(); ++k)
        if (columns[(size_t) k].attribute == "z")
            heightColumn = k;
    if (heightColumn >= 0)
        defs.push_back (makeColumn (heightColumn));
    const size_t firstRowSize = defs.size();

    if (! forSpeakers && processor.usesSpread())
    {
        Def s;  s.kind = Def::Kind::Spread;  s.title = "Spread";  s.unit = " m";  s.minimum = 0.0;  s.maximum = params::kMaxSpread;  s.perPixel = padPerPixel;
        defs.push_back (s);
    }
    for (int k = 0; k < (int) columns.size(); ++k)
        if (k != heightColumn)
            defs.push_back (makeColumn (k));

    Def trim;  trim.kind = Def::Kind::Trim;  trim.title = "Trim";  trim.unit = " dB";  trim.decimals = 1;
    trim.minimum = params::kMinTrimDb;  trim.maximum = params::kMaxTrimDb;  trim.perPixel = 0.1;
    defs.push_back (trim);

    rowSizes.assign (1, (int) firstRowSize);
    const int rest = (int) (defs.size() - firstRowSize);
    for (int left = rest; left > 0;)
    {
        const int inRow = rest >= 3 ? std::min (3, left) : left;
        rowSizes.push_back (inRow);
        left -= inRow;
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
        f->onHover = [this] (bool inside) { if (onFieldHover) onFieldHover (inside); };
        addAndMakeVisible (*f);
        fields.push_back (std::move (f));
    }
    toggleAttachments.clear();
    toggles.clear();
    for (const auto& t : processor.getSelectionToggles (forSpeakers))
        if (auto* prm = processor.getValueTreeState().getParameter (t.parameterId))
        {
            auto box = std::make_unique<juce::ToggleButton> (t.title);
            box->setTooltip (t.tooltip);
            toggleAttachments.push_back (std::make_unique<juce::ButtonParameterAttachment> (*prm, *box, nullptr));
            addAndMakeVisible (*box);
            toggles.push_back (std::move (box));
        }
    resized();
}

juce::String SelectionPanel::textFor (const Def& d) const
{
    const bool forSpeakers = field.selectionHoldsSpeakers();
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
            toggleAttachments.clear();
            toggles.clear();
            fields.clear();
            defs.clear();
            built = false;
        }
        muteButton.setVisible (false);
        soloButton.setVisible (false);
        subject = "Nothing selected";
        subjectColour = juce::Colours::transparentBlack;
        repaint();
        return;
    }

    if (! built || builtForSpeakers != forSpeakers)
        build (forSpeakers);

    for (size_t i = 0; i < fields.size(); ++i)
        if (! fields[i]->isTyping())
        {
            fields[i]->setValueText (textFor (defs[i]));

            // A value that is one of the named ones shows the name after the title.
            juce::String name;
            if (! defs[i].presets.empty())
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
        if (! forSpeakers)
            subjectColour = FieldComponent::sourceColour (selected.front(), groups);
    }
    else if (oneGroup && groups.sizeOf (id, forSpeakers ? processor.getActiveSpeakers() : processor.getActiveSources()) == count)
        text = "Group G" + juce::String (id) + ", " + juce::String (count) + " " + noun + "s";
    else
        text = juce::String (count) + " " + noun + "s";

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
    g.setFont (uiFont (12.0f));
    const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (uiFont (12.0f), subject)) + 2;
    g.setColour (fields.empty() ? colours::muted : colours::text);
    g.drawText (subject, right.removeFromRight (width), juce::Justification::centredRight);
    if (! subjectColour.isTransparent())
    {
        g.setColour (subjectColour);
        g.fillEllipse (right.removeFromRight (16).toFloat().withSizeKeepingCentre (10.0f, 10.0f));
    }
}

void SelectionPanel::resized()
{
    auto area = getLocalBounds().reduced (kPadding);
    area.removeFromTop (kTitleHeight + 8);
    size_t next = 0;
    for (size_t row = 0; row < rowSizes.size() && next < fields.size(); ++row)
    {
        const int inRow = rowSizes[row];
        const int width = (area.getWidth() - (inRow - 1) * kFieldGap) / std::max (1, inRow);
        for (int col = 0; col < inRow && next < fields.size(); ++col)
            fields[next++]->setBounds (area.getX() + col * (width + kFieldGap), area.getY() + (int) row * (ScrubField::kHeight + kFieldGap), width, ScrubField::kHeight);
    }

    // Mute and Solo at the bottom of the card.
    auto buttons = area.removeFromBottom (30);
    area.removeFromBottom (kFieldGap);
    for (auto& box : toggles)
    {
        box->setBounds (area.removeFromBottom (24));
        area.removeFromBottom (2);
    }
    const int half = (buttons.getWidth() - kFieldGap) / 2;
    muteButton.setBounds (buttons.removeFromLeft (half));
    buttons.removeFromLeft (kFieldGap);
    soloButton.setBounds (buttons.removeFromLeft (half));
}

void SelectionPanel::showPresetMenu (size_t fieldIndex)
{
    if (fieldIndex >= defs.size())
        return;

    const auto& d = defs[fieldIndex];
    const auto current = fields[fieldIndex]->getTitleSuffix();
    juce::PopupMenu menu;
    for (size_t k = 0; k < d.presets.size(); ++k)
        menu.addItem ((int) k + 1, d.presets[k].name + "   " + juce::String (d.presets[k].value, 2), true, d.presets[k].name == current);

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
    const bool forSpeakers = field.selectionHoldsSpeakers();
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

void SelectionPanel::scrub (const Def& d, double pixelsUp)
{
    if (edit.parameters.empty())
        return;

    const double delta = pixelsUp * d.perPixel;
    std::vector<double> values;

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
            values.push_back (juce::jlimit (d.minimum, d.maximum, v));
        }
    }

    write (values);
}

void SelectionPanel::endEdit()
{
    for (auto* prm : edit.parameters)
        prm->endChangeGesture();
    edit = {};
    refresh();
}

void SelectionPanel::type (const Def& d, const juce::String& text)
{
    const auto trimmed = text.trim();
    if (trimmed.isEmpty() || ! trimmed.containsOnly ("0123456789.,-+eE "))
        return;   // not a number

    const double typed = trimmed.replaceCharacter (',', '.').getDoubleValue();
    beginEdit (d);
    std::vector<double> values;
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
