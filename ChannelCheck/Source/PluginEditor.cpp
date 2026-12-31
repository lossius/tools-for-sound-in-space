// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.cpp
    @brief ChannelCheck's window. */

#include "PluginEditor.h"

namespace colours = tlos::colours;
using Role = ChannelCheckAudioProcessor::Role;   ///< What an instance does.

ChannelRow::ChannelRow (ChannelCheckAudioProcessor& owner, int index) : processor (owner), channel (index)
{
    const auto number = juce::String (index + 1);
    test.setTooltip ("Noise bursts on channel " + number + ", with the others silenced. Click again to stop; it stops by itself after 30 s.");
    mute.setTooltip ("Silences channel " + number + " after this point.");
    solo.setTooltip ("Only the soloed channels pass.");
    tlos::setHelpTitle (test, "Test signal");
    tlos::setHelpTitle (mute, "Mute");
    tlos::setHelpTitle (solo, "Solo");
    test.onClick = [this]
    {
        processor.setTestChannel (processor.getTestChannel() == channel && ! processor.isTestingAll() ? -1 : channel);
        test.setToggleState (! test.getToggleState(), juce::dontSendNotification);
    };
    mute.onClick = [this] { toggle (ChannelCheckAudioProcessor::muteId (channel)); };
    solo.onClick = [this] { toggle (ChannelCheckAudioProcessor::soloId (channel)); };
    for (auto* b : { &test, &mute, &solo })
        addAndMakeVisible (*b);
}

void ChannelRow::toggle (const juce::String& id)
{
    if (auto* parameter = processor.getValueTreeState().getParameter (id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->getValue() < 0.5f ? 1.0f : 0.0f);
        parameter->endChangeGesture();
        refresh (map, came, active);
    }
}

void ChannelRow::refresh (bool showMap, const juce::String& cameFrom, bool sounding)
{
    const float peak = processor.takePeak (channel);
    const float now = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak, -kRangeDb) + kRangeDb) / kRangeDb);
    const float shown = std::max (now, level - 0.05f);

    test.setToggleState (sounding, juce::dontSendNotification);
    const auto value = [this] (const juce::String& id) { return processor.getValueTreeState().getRawParameterValue (id)->load() >= 0.5f; };
    mute.setToggleState (value (ChannelCheckAudioProcessor::muteId (channel)), juce::dontSendNotification);
    solo.setToggleState (value (ChannelCheckAudioProcessor::soloId (channel)), juce::dontSendNotification);

    if (! juce::exactlyEqual (shown, level) || showMap != map || cameFrom != came || sounding != active)
    {
        level = shown;
        map = showMap;
        came = cameFrom;
        active = sounding;
        repaint();
    }
}

void ChannelRow::paint (juce::Graphics& g)
{
    if (active)
    {
        g.setColour (colours::testOn.withAlpha (0.28f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.0f, 1.0f), 5.0f);
    }

    auto area = getLocalBounds();
    g.setFont (tlos::uiFont (12.0f));
    g.setColour (colours::muted);
    g.drawText (juce::String (channel + 1), area.removeFromLeft (kNumberWidth).reduced (6, 0), juce::Justification::centredRight);

    area.removeFromRight (3 * tlos::LetterButton::kWidth + 16);
    if (map)
    {
        g.setColour (colours::text);
        g.drawText (came, area.removeFromRight (kCameWidth).withTrimmedLeft (10), juce::Justification::centredLeft);
    }

    const auto track = area.toFloat().withSizeKeepingCentre ((float) area.getWidth() - 8.0f, 6.0f);
    g.setColour (colours::inset);
    g.fillRoundedRectangle (track, 3.0f);
    if (level > 0.0f)
    {
        const float db = level * kRangeDb - kRangeDb;
        g.setColour (db > -3.0f ? colours::muteOn : db > -12.0f ? colours::soloOn : juce::Colour (0xff5fd38d));
        g.fillRoundedRectangle (track.withWidth (track.getWidth() * level), 3.0f);
    }
}

void ChannelRow::resized()
{
    auto area = getLocalBounds().reduced (4, 3);
    for (auto* b : { &solo, &mute, &test })
    {
        b->setBounds (area.removeFromRight (tlos::LetterButton::kWidth));
        area.removeFromRight (4);
    }
}

ChannelCheckAudioProcessorEditor::ChannelCheckAudioProcessorEditor (ChannelCheckAudioProcessor& owner)
    : juce::AudioProcessorEditor (owner), checker (owner)
{
    countMenu = std::make_unique<tlos::CountMenu> (*checker.getValueTreeState().getParameter (ChannelCheckAudioProcessor::countId()));
    countMenu->setTitle ("Channels");
    countMenu->setTooltip ("How many of the track's channels are checked. The others pass through untouched.");
    countMenu->onCountChanged = [this] { refresh(); };
    addAndMakeVisible (*countMenu);

    roleSwitch.addItem ("Alone", 1);
    roleSwitch.addItem ("Send", 2);
    roleSwitch.addItem ("Return", 3);
    roleSwitch.setTooltip ("Alone: meters and tests. Send: returning instances can follow its tests. Return: shows on which channel "
                           "each channel of a Send arrives here.");
    tlos::setHelpTitle (roleSwitch, "Role");
    roleSwitch.onChange = [this]
    {
        checker.setRole ((Role) (roleSwitch.getSelectedId() - 1));
        refresh();
        resized();
    };
    addAndMakeVisible (roleSwitch);

    testAll.setTooltip ("One burst on each channel in number order, then it stops. In a Return this asks its Send to do it.");
    testAll.onClick = [this]
    {
        checker.toggleTestAll();
        refresh();
    };
    addAndMakeVisible (testAll);

    senderMenu.setTitle ("Send");
    senderMenu.setTooltip ("The sending instance this one follows, named by its track.");
    senderMenu.setTextWhenNothingSelected ("Choose a Send");
    senderMenu.setTextWhenNoChoicesAvailable ("No instance is set to Send");
    senderMenu.onChange = [this]
    {
        const int index = senderMenu.getSelectedId() - 1;
        if (index >= 0 && index < (int) senderIds.size())
            checker.setChosenSender (senderIds[(size_t) index]);
    };
    addChildComponent (senderMenu);

    hostLayout.setFont (tlos::uiFont (12.0f));
    hostLayout.setColour (juce::Label::textColourId, colours::muted);
    hostLayout.setBorderSize ({});
    hostLayout.setMinimumHorizontalScale (0.8f);
    tlos::setHelpTitle (hostLayout, "Host layout");
    addAndMakeVisible (hostLayout);

    for (int i = 0; i < tlos::kMaxChannels; ++i)
    {
        rows.push_back (std::make_unique<ChannelRow> (checker, i));
        list.addChildComponent (*rows.back());
    }
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);

    helpBar.onSwitch = [this] (bool on)
    {
        checker.setShowHints (on);
        refresh();
    };
    addAndMakeVisible (helpBar);
    addMouseListener (this, true);

    setResizable (true, false);
    setResizeLimits (kWidth, heightFor (2), kWidth, heightFor (tlos::kMaxChannels));
    setSize (kWidth, heightFor (juce::jlimit (2, kRowsAtStart, checker.getActiveChannels())));
    refresh();
    startTimerHz (30);
}

ChannelCheckAudioProcessorEditor::~ChannelCheckAudioProcessorEditor()
{
    stopTimer();   // the test goes on: hosts destroy this window when another effect is selected
}

int ChannelCheckAudioProcessorEditor::heightFor (int rowCount) noexcept
{
    return kHeaderHeight + rowCount * ChannelRow::kHeight + 8 + kHelpHeight + kMargin;
}

juce::String ChannelCheckAudioProcessorEditor::cameFrom (int channel) const
{
    const auto& map = checker.getDetector();
    juce::StringArray from;
    for (int sent = 0; sent < tlos::kMaxChannels; ++sent)
        if (map.isTested (sent) && map.cameBack (sent, channel))
        {
            auto text = juce::String (sent + 1);
            if (const float db = map.level (sent, channel); db < -0.5f)
                text << " (" << juce::String (juce::roundToInt (db)) << " dB)";
            from.add (text);
        }
    return from.joinIntoString (", ");
}

void ChannelCheckAudioProcessorEditor::refresh()
{
    const auto role = checker.getRole();
    const bool returning = role == Role::Return;
    const int count = checker.getActiveChannels();
    countMenu->sync (count, std::max (checker.getTotalNumInputChannels(), checker.getTotalNumOutputChannels()));
    if (roleSwitch.getSelectedId() != (int) role + 1)
        roleSwitch.setSelectedId ((int) role + 1, juce::dontSendNotification);
    testAll.setButtonText (checker.isTestingAll() ? "Stop" : "Test all");
    helpBar.setOn (checker.getShowHints());
    // The host can change the layout while the window is open.
    hostLayout.setText (checker.getHostLayoutText(), juce::dontSendNotification);
    hostLayout.setTooltip (checker.getHostLayoutExplanation());

    senderMenu.setVisible (returning);
    testAll.setEnabled (! returning || checker.getLinkedSender() != 0);
    if (returning)
    {
        const auto senders = checker.getSenders();
        juce::String names;
        for (const auto& s : senders)
            names << juce::String (s.id) << s.name << "\n";
        if (names != senderNames && ! senderMenu.isPopupActive())
        {
            senderNames = names;
            senderIds.clear();
            senderMenu.clear (juce::dontSendNotification);
            for (const auto& s : senders)
            {
                senderIds.push_back (s.id);
                senderMenu.addItem (s.name, (int) senderIds.size());
            }
        }
        const auto linked = checker.getLinkedSender();
        for (int i = 0; i < (int) senderIds.size(); ++i)
            if (senderIds[(size_t) i] == linked)
                senderMenu.setSelectedId (i + 1, juce::dontSendNotification);
    }

    if (count != shownRows)
    {
        shownRows = count;
        for (int i = 0; i < tlos::kMaxChannels; ++i)
            rows[(size_t) i]->setVisible (i < count);
        // The window follows the count (the track's channels, or the setting), whatever size it was dragged to.
        setSize (kWidth, heightFor (juce::jlimit (2, kRowsAtStart, count)));
        resized();
    }

    int muted = 0, soloed = 0;
    for (int i = 0; i < count; ++i)
    {
        muted += checker.getValueTreeState().getRawParameterValue (ChannelCheckAudioProcessor::muteId (i))->load() >= 0.5f ? 1 : 0;
        soloed += checker.getValueTreeState().getRawParameterValue (ChannelCheckAudioProcessor::soloId (i))->load() >= 0.5f ? 1 : 0;
        rows[(size_t) i]->refresh (returning, returning ? cameFrom (i) : juce::String(), checker.getTestChannel() == i);
    }

    juce::StringArray lines;
    if (muted > 0 || soloed > 0)
        lines.add (juce::String (muted) + " muted, " + juce::String (soloed) + " soloed: the audio after this point is changed");
    if (returning)
    {
        const auto& map = checker.getDetector();
        if (map.hearsOtherSound())
            lines.add ("Other sound is arriving: the map would be wrong");
        juce::StringArray nowhere;
        for (int sent = 0; sent < tlos::kMaxChannels; ++sent)
        {
            bool any = false;
            for (int ch = 0; ch < tlos::kMaxChannels && ! any; ++ch)
                any = map.cameBack (sent, ch);
            if (map.isTested (sent) && ! any)
                nowhere.add (juce::String (sent + 1));
        }
        if (! nowhere.isEmpty())
            lines.add ("Came back nowhere: " + nowhere.joinIntoString (", "));
    }
    const auto text = lines.joinIntoString ("\n");
    if (text != notice)
    {
        notice = text;
        repaint();
    }
}

void ChannelCheckAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    auto area = getLocalBounds().reduced (kMargin, 0);
    g.setColour (colours::text);
    g.setFont (tlos::uiFont (18.0f, true));
    g.drawText ("ChannelCheck", area.withTrimmedTop (8).removeFromTop (30), juce::Justification::centredLeft);

    g.setColour (colours::soloOn);
    g.setFont (tlos::uiFont (11.5f));
    g.drawFittedText (notice, area.withTrimmedTop (76).removeFromTop (kHeaderHeight - 78), juce::Justification::centredLeft, 2);

    if (checker.getRole() == Role::Return)
    {
        g.setColour (colours::muted);
        g.drawText ("Came from", juce::Rectangle<int> (viewport.getRight() - 10 - 3 * tlos::LetterButton::kWidth - 16 - ChannelRow::kCameWidth + 10,
                                                       kHeaderHeight - 16, ChannelRow::kCameWidth, 14),
                    juce::Justification::centredLeft);
    }
}

void ChannelCheckAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (kMargin, 0);
    auto top = area.withTrimmedTop (8).removeFromTop (30);
    testAll.setBounds (top.removeFromRight (80).reduced (0, 1));
    top.removeFromRight (8);
    roleSwitch.setBounds (top.removeFromRight (190).reduced (0, 1));
    top.removeFromRight (8);
    countMenu->setBounds (top.removeFromRight (70).reduced (0, 1));
    auto second = area.withTrimmedTop (44).removeFromTop (28);
    senderMenu.setBounds (second.removeFromRight (278));
    second.removeFromRight (8);
    hostLayout.setBounds (second);

    area.removeFromTop (kHeaderHeight);
    area.removeFromBottom (kMargin);
    helpBar.setBounds (area.removeFromBottom (kHelpHeight));
    area.removeFromBottom (8);
    viewport.setBounds (area);

    const int width = area.getWidth() - 10;
    list.setSize (width, shownRows * ChannelRow::kHeight);
    for (int i = 0; i < tlos::kMaxChannels; ++i)
        rows[(size_t) i]->setBounds (0, i * ChannelRow::kHeight, width, ChannelRow::kHeight);
}

void ChannelCheckAudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    if (helpBar.isOn() && e.eventComponent != nullptr)
        helpBar.show (tlos::findHelp (*e.eventComponent, e.getPosition(), this));
}
