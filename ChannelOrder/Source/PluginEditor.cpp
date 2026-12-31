// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.cpp
    @brief ChannelOrder's window. */

#include "PluginEditor.h"

namespace colours = tlos::colours;
using Role = ChannelOrderAudioProcessor::Role;   ///< What an instance does in a pair.

OrderRow::OrderRow (int index) : channel (index), input (index)
{
    const auto number = juce::String (index + 1);
    menu.setTitle ("Input of output " + number);
    menu.setTooltip ("The input that goes out on channel " + number + ". The output that had it takes this one's old input.");
    addChildComponent (menu);
}

void OrderRow::refresh (int newInput, const juce::String& label, bool inFormat, int menuInputs)
{
    if (menu.getNumItems() != menuInputs && ! menu.isPopupActive())
    {
        menu.clear (juce::dontSendNotification);
        for (int i = 1; i <= menuInputs; ++i)
            menu.addItem ("input " + juce::String (i), i);
    }
    menu.setVisible (menuInputs > 0);
    menu.setSelectedId (newInput + 1, juce::dontSendNotification);

    if (newInput != input || label != speaker || inFormat != part)
    {
        input = newInput;
        speaker = label;
        part = inFormat;
        repaint();
    }
}

juce::String OrderRow::getText() const
{
    auto text = juce::String (input + 1) + "  ";
    if (speaker.isNotEmpty())
        text << speaker << " ";
    return text + juce::String::fromUTF8 ("\xe2\x86\x92 ") + juce::String (channel + 1);
}

void OrderRow::paint (juce::Graphics& g)
{
    const bool moved = input != channel;
    g.setFont (tlos::uiFont (12.5f, moved));
    g.setColour (moved ? colours::text : colours::muted);
    if (! menu.isVisible())
        g.drawText (juce::String (input + 1), 0, 0, 40, getHeight(), juce::Justification::centredRight);
    g.drawText (part ? speaker : juce::String ("passes through"), 110, 0, 130, getHeight(), juce::Justification::centredLeft);
    if (moved)
        g.drawText (juce::String::fromUTF8 ("\xe2\x94\x80\xe2\x94\x80\xe2\x96\xb6"), 250, 0, 50, getHeight(), juce::Justification::centred);
    g.drawText (juce::String (channel + 1), 310, 0, 40, getHeight(), juce::Justification::centredRight);
}

void OrderRow::resized()
{
    menu.setBounds (8, 2, kMenuWidth, getHeight() - 4);
}

ChannelOrderAudioProcessorEditor::ChannelOrderAudioProcessorEditor (ChannelOrderAudioProcessor& owner)
    : juce::AudioProcessorEditor (owner), order (owner)
{
    int id = 1;
    for (const auto& format : channelorder::formats())
        formatMenu.addItem (format.name, id++);
    formatMenu.addItem ("Custom", id);
    formatMenu.setTitle ("Format");
    formatMenu.setTooltip ("The speaker format on this track, or Custom to route channel by channel.");
    formatMenu.setTextWhenNothingSelected ("Follows the Before");
    formatMenu.onChange = [this]
    {
        order.setFormat (formatMenu.getSelectedId() - 1);
        refresh();
    };
    addAndMakeVisible (formatMenu);

    fromMenu.setTitle ("Order in");
    fromMenu.setTooltip ("The order the channels arrive in. Speakers are matched by their labels.");
    toMenu.setTitle ("Order out");
    toMenu.setTooltip ("The order the channels leave in: the one the next plug-in expects.");
    for (auto* menu : { &fromMenu, &toMenu })
    {
        menu->setTextWhenNothingSelected ("Follows the Before");
        addAndMakeVisible (*menu);
    }
    fromMenu.onChange = [this]
    {
        setParameter (ChannelOrderAudioProcessor::fromId(), fromMenu.getSelectedId() - 1);
        refresh();
    };
    toMenu.onChange = [this]
    {
        setParameter (ChannelOrderAudioProcessor::toId(), toMenu.getSelectedId() - 1);
        refresh();
    };

    swap.setTooltip ("Exchanges the order in and the order out, which undoes the reordering.");
    tlos::setHelpTitle (swap, "Swap");
    swap.onClick = [this]
    {
        order.swapOrders();
        refresh();
    };
    addAndMakeVisible (swap);

    roleSwitch.addItem ("Alone", 1);
    roleSwitch.addItem ("Before", 2);
    roleSwitch.addItem ("After", 3);
    roleSwitch.setTooltip ("Alone: as set here. Before: the same, and an After can follow it. After: does the opposite of a Before, "
                           "on the other side of the plug-in in between.");
    tlos::setHelpTitle (roleSwitch, "Link");
    roleSwitch.onChange = [this]
    {
        order.setRole ((Role) (roleSwitch.getSelectedId() - 1));
        refresh();
        resized();
    };
    addAndMakeVisible (roleSwitch);

    beforeMenu.setTitle ("Before");
    beforeMenu.setTooltip ("The Before this instance follows, named by its track.");
    beforeMenu.setTextWhenNothingSelected ("Choose a Before");
    beforeMenu.setTextWhenNoChoicesAvailable ("No instance is set to Before");
    beforeMenu.onChange = [this]
    {
        const int index = beforeMenu.getSelectedId() - 1;
        if (index >= 0 && index < (int) beforeIds.size())
            order.setChosenBefore (beforeIds[(size_t) index]);
        refresh();
    };
    addChildComponent (beforeMenu);

    for (int i = 0; i < channelorder::kChannels; ++i)
    {
        rows.push_back (std::make_unique<OrderRow> (i));
        rows.back()->getMenu().onChange = [this, i]
        {
            order.assignCustom (i, rows[(size_t) i]->getMenu().getSelectedId() - 1);
            refresh();
        };
        list.addChildComponent (*rows.back());
    }
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);

    helpBar.onSwitch = [this] (bool on)
    {
        order.setShowHints (on);
        refresh();
    };
    addAndMakeVisible (helpBar);
    addMouseListener (this, true);

    setResizable (true, false);
    setResizeLimits (kWidth, heightFor (2), kWidth, heightFor (channelorder::kChannels));
    setSize (kWidth, heightFor (juce::jlimit (2, kRowsAtStart, order.getTotalNumInputChannels())));
    refresh();
    startTimerHz (15);
}

ChannelOrderAudioProcessorEditor::~ChannelOrderAudioProcessorEditor()
{
    stopTimer();
}

int ChannelOrderAudioProcessorEditor::heightFor (int rowCount) noexcept
{
    return kHeaderHeight + rowCount * kRowHeight + 8 + kHelpHeight + kMargin;
}

void ChannelOrderAudioProcessorEditor::setParameter (const juce::String& id, int value)
{
    if (auto* parameter = order.getValueTreeState().getParameter (id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) value));
        parameter->endChangeGesture();
    }
}

juce::String ChannelOrderAudioProcessorEditor::noticeText() const
{
    const int width = order.getTotalNumInputChannels();
    juce::StringArray lines;
    if (order.getRole() == Role::After)
    {
        const auto followed = order.getFollowed();
        juce::String name;
        for (const auto& before : order.getBefores())
            if (before.id == followed)
                name = before.name;
        if (followed != 0)
            lines.add ("Follows " + name + " and does the opposite.");
        else if (! order.getBefores().empty())
            lines.add (order.getMapping() != channelorder::identity() ? "Choose a Before. Until then: what the last one asked for."
                                                                        : "Choose a Before.");
        else if (order.getMapping() != channelorder::identity())
            lines.add ("The Before is missing: doing what it last asked for.");
        else
            lines.add ("No Before to follow: nothing is changed.");
        if (order.isFollowedBypassed())
            lines.add ("The Before is bypassed, so this passes through too.");
        if (order.channelCountsDiffer())
            lines.add ("The Before's track has another number of channels.");
    }
    if (order.isTooNarrow())
    {
        const int format = formatMenu.getSelectedId() - 1;
        const bool named = order.getRole() != Role::After && format >= 0 && format < ChannelOrderAudioProcessor::customFormat();
        lines.add ("The track has " + juce::String (width) + " channels; "
                   + (named ? formatMenu.getText() + " needs " + juce::String ((int) channelorder::formats()[(size_t) format].orders[0].speakers.size())
                            : juce::String ("this order needs more"))
                   + ". Everything passes through.");
    }
    return lines.joinIntoString ("\n");
}

void ChannelOrderAudioProcessorEditor::refresh()
{
    auto& state = order.getValueTreeState();
    const auto value = [&state] (const juce::String& id) { return juce::roundToInt (state.getRawParameterValue (id)->load()); };
    const auto role = order.getRole();
    const bool following = role == Role::After;
    const int format = value (ChannelOrderAudioProcessor::formatId());
    const bool custom = format >= ChannelOrderAudioProcessor::customFormat();
    const int width = std::min (order.getTotalNumInputChannels(), channelorder::kChannels);

    if (roleSwitch.getSelectedId() != (int) role + 1)
        roleSwitch.setSelectedId ((int) role + 1, juce::dontSendNotification);
    helpBar.setOn (order.getShowHints());

    const channelorder::Order* to = nullptr;
    if (! custom)
    {
        const auto orders = channelorder::formats()[(size_t) format].orders;
        if (listedFormat != format)
        {
            listedFormat = format;
            for (auto* menu : { &fromMenu, &toMenu })
            {
                menu->clear (juce::dontSendNotification);
                for (size_t i = 0; i < orders.size(); ++i)
                    menu->addItem (juce::String::fromUTF8 (orders[i].name), (int) i + 1);
            }
        }
        to = &orders[(size_t) juce::jlimit (0, (int) orders.size() - 1, value (ChannelOrderAudioProcessor::toId()))];
    }

    const int last = fromMenu.getNumItems() - 1;
    formatMenu.setSelectedId (following ? 0 : format + 1, juce::dontSendNotification);
    fromMenu.setSelectedId (following ? 0 : juce::jlimit (0, std::max (last, 0), value (ChannelOrderAudioProcessor::fromId())) + 1, juce::dontSendNotification);
    toMenu.setSelectedId (following ? 0 : juce::jlimit (0, std::max (last, 0), value (ChannelOrderAudioProcessor::toId())) + 1, juce::dontSendNotification);
    fromMenu.setVisible (following || ! custom);
    toMenu.setVisible (following || ! custom);
    swap.setVisible (following || ! custom);
    for (juce::Component* control : { (juce::Component*) &formatMenu, (juce::Component*) &fromMenu, (juce::Component*) &toMenu, (juce::Component*) &swap })
        control->setEnabled (! following);

    beforeMenu.setVisible (following);
    if (following)
    {
        const auto befores = order.getBefores();
        juce::String names;
        for (const auto& b : befores)
            names << juce::String (b.id) << b.name << "\n";
        if (names != beforeNames && ! beforeMenu.isPopupActive())
        {
            beforeNames = names;
            beforeIds.clear();
            beforeMenu.clear (juce::dontSendNotification);
            for (const auto& b : befores)
            {
                beforeIds.push_back (b.id);
                beforeMenu.addItem (b.name, (int) beforeIds.size());
            }
        }
        const auto followed = order.getFollowed();
        int selected = 0;
        for (int i = 0; i < (int) beforeIds.size(); ++i)
            if (beforeIds[(size_t) i] == followed)
                selected = i + 1;
        beforeMenu.setSelectedId (selected, juce::dontSendNotification);
    }

    if (width != shownRows)
    {
        shownRows = width;
        for (int i = 0; i < channelorder::kChannels; ++i)
            rows[(size_t) i]->setVisible (i < width);
        // The window follows the track, whatever size it was dragged to.
        setSize (kWidth, heightFor (juce::jlimit (2, kRowsAtStart, width)));
        resized();
    }

    const auto mapping = order.getMapping();
    const bool narrow = order.isTooNarrow();
    for (int i = 0; i < width; ++i)
    {
        const bool inFormat = following || custom || narrow || i < (int) to->speakers.size();
        juce::String label;
        if (! following && ! custom && ! narrow && inFormat)
            label = channelorder::labelOf (to->speakers[(size_t) i]);
        rows[(size_t) i]->refresh (mapping[(size_t) i], label, inFormat, custom && ! following ? width : 0);
    }

    if (const auto text = noticeText(); text != notice)
    {
        notice = text;
        repaint();
    }
}

void ChannelOrderAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    auto area = getLocalBounds().reduced (kMargin, 0);
    g.setColour (colours::text);
    g.setFont (tlos::uiFont (18.0f, true));
    g.drawText ("ChannelOrder", area.withTrimmedTop (8).removeFromTop (30), juce::Justification::centredLeft);

    g.setFont (tlos::uiFont (12.0f));
    g.setColour (colours::muted);
    g.drawText (juce::String (shownRows) + " channels", area.withTrimmedTop (8).removeFromTop (30).withTrimmedLeft (140), juce::Justification::centredLeft);
    int y = 46;
    for (const auto* caption : { "Format", "From", "To" })
    {
        if (y == 46 || fromMenu.isVisible())
            g.drawText (caption, kMargin, y, 56, 26, juce::Justification::centredLeft);
        y += 30;
    }
    g.drawText ("in", kMargin, kHeaderHeight - 16, 40, 14, juce::Justification::centredRight);
    g.drawText ("out", kMargin + 310, kHeaderHeight - 16, 40, 14, juce::Justification::centredRight);

    g.setColour (colours::soloOn);
    g.setFont (tlos::uiFont (11.5f));
    g.drawFittedText (notice, area.withTrimmedTop (134).removeFromTop (32), juce::Justification::centredLeft, 2);
}

void ChannelOrderAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (kMargin, 0);
    auto top = area.withTrimmedTop (8).removeFromTop (30);
    roleSwitch.setBounds (top.removeFromRight (210).reduced (0, 1));
    formatMenu.setBounds (kMargin + 60, 46, 130, 26);
    beforeMenu.setBounds (getWidth() - kMargin - 210, 46, 210, 26);
    fromMenu.setBounds (kMargin + 60, 76, getWidth() - 2 * kMargin - 60, 26);
    toMenu.setBounds (kMargin + 60, 106, getWidth() - 2 * kMargin - 60 - 74, 26);
    swap.setBounds (getWidth() - kMargin - 66, 106, 66, 26);

    area.removeFromTop (kHeaderHeight);
    area.removeFromBottom (kMargin);
    helpBar.setBounds (area.removeFromBottom (kHelpHeight));
    area.removeFromBottom (8);
    viewport.setBounds (area);

    const int width = area.getWidth() - 10;
    list.setSize (width, shownRows * kRowHeight);
    for (int i = 0; i < channelorder::kChannels; ++i)
        rows[(size_t) i]->setBounds (0, i * kRowHeight, width, kRowHeight);
}

void ChannelOrderAudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    if (helpBar.isOn() && e.eventComponent != nullptr)
        helpBar.show (tlos::findHelp (*e.eventComponent, e.getPosition(), this));
}
