// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.cpp
    @brief ChannelCheck's window. */

#include "PluginEditor.h"

namespace colours = tlos::colours;
using Role = ChannelCheckAudioProcessor::Role;   ///< What an instance does.

namespace
{
/** @return The meter's gradient over a strip: fixed to the scale, so a height always has the same colour. */
juce::ColourGradient meterGradient()
{
    const juce::Colour green (0xff5fd38d), yellow (0xfff0d04b), orange (0xfff08c3c);
    juce::ColourGradient gradient (green, 0.0f, ChannelStrip::yFor (-ChannelStrip::kRangeDb), colours::muteOn, 0.0f,
                                   ChannelStrip::yFor (0.0f), false);
    const auto at = [] (float db) { return (double) ((db + ChannelStrip::kRangeDb) / ChannelStrip::kRangeDb); };
    gradient.addColour (at (-24.0f), green);
    gradient.addColour (at (-12.0f), yellow);
    gradient.addColour (at (-6.0f), orange);
    gradient.addColour (at (-3.0f), colours::muteOn);
    return gradient;
}
} // namespace

float ChannelStrip::yFor (float db) noexcept
{
    return (float) (kNumberHeight + 4) - db / kRangeDb * (float) kMeterHeight;
}

juce::Colour ChannelStrip::colourAt (float db) noexcept
{
    return meterGradient().getColourAtPosition (juce::jlimit (0.0, 1.0, (double) ((db + kRangeDb) / kRangeDb)));
}

ChannelStrip::ChannelStrip (ChannelCheckAudioProcessor& owner, int index) : processor (owner), channel (index)
{
    const auto number = juce::String (index + 1);
    mute.setTooltip ("Silences channel " + number + " after this point.");
    solo.setTooltip ("Only the soloed channels pass.");
    test.setTooltip ("Noise bursts on channel " + number + ", with the others silenced. Click again to stop; it stops by itself after 30 s.");
    tlos::setHelpTitle (mute, "Mute");
    tlos::setHelpTitle (solo, "Solo");
    tlos::setHelpTitle (test, "Test signal");
    test.onClick = [this]
    {
        processor.setTestChannel (processor.getTestChannel() == channel && ! processor.isTestingAll() ? -1 : channel);
        test.setToggleState (! test.getToggleState(), juce::dontSendNotification);
    };
    mute.onClick = [this] { toggle (ChannelCheckAudioProcessor::muteId (channel)); };
    solo.onClick = [this] { toggle (ChannelCheckAudioProcessor::soloId (channel)); };
    for (auto* b : { &mute, &solo, &test })
        addAndMakeVisible (*b);
}

void ChannelStrip::toggle (const juce::String& id)
{
    if (auto* parameter = processor.getValueTreeState().getParameter (id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->getValue() < 0.5f ? 1.0f : 0.0f);
        parameter->endChangeGesture();
        refresh (withSource, came, sources, active);
    }
}

void ChannelStrip::refresh (bool showSource, const juce::String& cameFrom, const juce::String& sourceList, bool sounding)
{
    const float peak = processor.takePeak (channel);
    const float now = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak, -kRangeDb) + kRangeDb) / kRangeDb);
    const float shown = std::max (now, level - 0.05f);

    test.setToggleState (sounding, juce::dontSendNotification);
    const auto value = [this] (const juce::String& id) { return processor.getValueTreeState().getRawParameterValue (id)->load() >= 0.5f; };
    mute.setToggleState (value (ChannelCheckAudioProcessor::muteId (channel)), juce::dontSendNotification);
    solo.setToggleState (value (ChannelCheckAudioProcessor::soloId (channel)), juce::dontSendNotification);

    sources = sourceList;
    if (! juce::exactlyEqual (shown, level) || showSource != withSource || cameFrom != came || sounding != active)
    {
        const bool moveButtons = showSource != withSource;
        level = shown;
        withSource = showSource;
        came = cameFrom;
        active = sounding;
        if (moveButtons)
            resized();
        repaint();
    }
}

void ChannelStrip::paint (juce::Graphics& g)
{
    if (active)
    {
        g.setColour (colours::testOn.withAlpha (0.28f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f, 0.0f), 5.0f);
    }

    g.setFont (tlos::uiFont (11.0f));
    g.setColour (colours::muted);
    g.drawText (juce::String (channel + 1), 0, 0, getWidth(), kNumberHeight, juce::Justification::centred);

    const auto middle = (float) getWidth() * 0.5f;
    const juce::Rectangle<float> track (middle - 4.0f, yFor (0.0f), 8.0f, (float) kMeterHeight);
    g.setColour (colours::inset);
    g.fillRoundedRectangle (track, 2.0f);
    if (level > 0.0f)
    {
        g.setGradientFill (meterGradient());
        g.fillRect (track.withTop (track.getBottom() - track.getHeight() * level));
    }
    g.setColour (colours::muted.withAlpha (0.6f));
    for (const float db : { -12.0f, -3.0f })
        g.fillRect (middle - 7.0f, yFor (db), 14.0f, 1.0f);

    if (withSource)
    {
        // Amber where it is not simply this channel's own.
        g.setColour (came == juce::String (channel + 1) ? colours::muted : colours::soloOn);
        g.drawText (came, 0, juce::roundToInt (track.getBottom()) + 2, getWidth(), kCameHeight, juce::Justification::centred);
    }
}

void ChannelStrip::resized()
{
    int y = kNumberHeight + 4 + kMeterHeight + (withSource ? kCameHeight : 0) + 6;
    for (auto* b : { &mute, &solo, &test })
    {
        if (b == &test)
            y += kTestGap;
        b->setBounds (2, y, getWidth() - 4, kButtonHeight);
        y += kButtonHeight + 3;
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
        strips.push_back (std::make_unique<ChannelStrip> (checker, i));
        addChildComponent (*strips.back());
    }

    helpBar.onSwitch = [this] (bool on)
    {
        checker.setShowHints (on);
        refresh();
    };
    addAndMakeVisible (helpBar);
    addAndMakeVisible (authorLink);
    addMouseListener (this, true);

    addChildComponent (sourcesCard);
    setResizable (false, false);
    refresh();
    startTimerHz (30);
}

ChannelCheckAudioProcessorEditor::~ChannelCheckAudioProcessorEditor()
{
    stopTimer();   // the test goes on: hosts destroy this window when another effect is selected
}

void ChannelCheckAudioProcessorEditor::fitWindow()
{
    const int perRow = juce::jlimit (1, kPerRow, shownChannels);
    const int rows = (std::max (1, shownChannels) + kPerRow - 1) / kPerRow;
    const int width = 2 * kMargin + kScaleWidth + perRow * ChannelStrip::kWidth + (perRow - 1) / kGroupSize * kGroupGap;
    const int height = kHeaderHeight + rows * ChannelStrip::heightFor (shownSources) + (rows - 1) * kBankGap + 8 + kHelpHeight + tlos::AuthorLink::kHeight + kMargin / 2;
    setSize (std::max (kMinWidth, width), height);
    resized();   // the size may be unchanged
    repaint();
}

juce::String ChannelCheckAudioProcessorEditor::sourcesOf (int channel) const
{
    const auto& map = checker.getDetector();
    juce::StringArray lines;
    for (int sent = 0; sent < tlos::kMaxChannels; ++sent)
        if (map.isTested (sent) && map.cameBack (sent, channel))
            lines.add (juce::String (sent + 1) + "  (" + juce::String (juce::roundToInt (map.level (sent, channel))) + " dB)");
    return lines.joinIntoString ("\n");
}

juce::String ChannelCheckAudioProcessorEditor::cameFrom (int channel) const
{
    const auto& map = checker.getDetector();
    int loudest = -1, count = 0;
    for (int sent = 0; sent < tlos::kMaxChannels; ++sent)
        if (map.isTested (sent) && map.cameBack (sent, channel))
        {
            ++count;
            if (loudest < 0 || map.level (sent, channel) > map.level (loudest, channel))
                loudest = sent;
        }
    if (loudest < 0)
        return {};
    return juce::String (loudest + 1) + (count > 1 ? "+" : "");
}

void ChannelCheckAudioProcessorEditor::showSources (int channel)
{
    const auto text = channel >= 0 && shownSources ? strips[(size_t) channel]->getSources() : juce::String();
    if (text.isEmpty())
    {
        cardChannel = -1;
        sourcesCard.clear();
        sourcesCard.setVisible (false);
        return;
    }
    cardChannel = channel;
    const auto strip = strips[(size_t) channel]->getBounds();
    const juce::Rectangle<int> meter (strip.getX(), strip.getY(), strip.getWidth(),
                                      ChannelStrip::kNumberHeight + 4 + ChannelStrip::kMeterHeight + ChannelStrip::kCameHeight);
    constexpr int cardWidth = 190;
    const int height = tlos::HelpOverlay::cardHeight (text);
    const int x = meter.getRight() + 8 + cardWidth <= getWidth() ? meter.getRight() + 8 : meter.getX() - 8 - cardWidth;
    const juce::Rectangle<int> card (x, juce::jlimit (4, std::max (4, getHeight() - height - 4), meter.getCentreY() - height / 2),
                                     cardWidth, height);
    sourcesCard.setVisible (true);
    sourcesCard.toFront (false);
    sourcesCard.show (meter, card, tlos::HelpOverlay::Arrow::None, "Channel " + juce::String (channel + 1) + " came from", text);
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

    if (count != shownChannels || returning != shownSources)
    {
        shownChannels = count;
        shownSources = returning;
        for (int i = 0; i < tlos::kMaxChannels; ++i)
            strips[(size_t) i]->setVisible (i < count);
        fitWindow();
    }

    int muted = 0, soloed = 0;
    for (int i = 0; i < count; ++i)
    {
        muted += checker.getValueTreeState().getRawParameterValue (ChannelCheckAudioProcessor::muteId (i))->load() >= 0.5f ? 1 : 0;
        soloed += checker.getValueTreeState().getRawParameterValue (ChannelCheckAudioProcessor::soloId (i))->load() >= 0.5f ? 1 : 0;
        strips[(size_t) i]->refresh (returning, returning ? cameFrom (i) : juce::String(), returning ? sourcesOf (i) : juce::String(),
                                     checker.getTestChannel() == i);
    }
    if (cardChannel >= 0)
        showSources (cardChannel < count ? cardChannel : -1);   // levels change while it is up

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
    g.drawFittedText (notice, area.withTrimmedTop (90).removeFromTop (kHeaderHeight - 90), juce::Justification::centredLeft, 2);

    g.setColour (colours::muted);
    g.setFont (tlos::uiFont (11.0f));
    const int rows = (std::max (1, shownChannels) + kPerRow - 1) / kPerRow;
    for (int row = 0; row < rows; ++row)
    {
        const int top = kHeaderHeight + row * (ChannelStrip::heightFor (shownSources) + kBankGap);
        const auto mark = [&] (const juce::String& what, float y)
        {
            g.drawText (what, kMargin, top + juce::roundToInt (y) - 7, kScaleWidth - 4, 14, juce::Justification::centredRight);
        };
        mark ("-3", ChannelStrip::yFor (-3.0f));
        mark ("-12", ChannelStrip::yFor (-12.0f));
        if (shownSources)
            mark ("From", ChannelStrip::yFor (-ChannelStrip::kRangeDb) + 2.0f + ChannelStrip::kCameHeight * 0.5f);
    }
}

void ChannelCheckAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (kMargin, 0);
    auto top = area.withTrimmedTop (8).removeFromTop (30);
    testAll.setBounds (top.removeFromRight (80).reduced (0, 1));
    top.removeFromRight (8);
    countMenu->setBounds (top.removeFromRight (70).reduced (0, 1));
    auto second = area.withTrimmedTop (44).removeFromTop (26);
    roleSwitch.setBounds (second.removeFromLeft (190));
    second.removeFromLeft (8);
    senderMenu.setBounds (second.removeFromLeft (std::min (278, second.getWidth())));
    hostLayout.setBounds (area.withTrimmedTop (74).removeFromTop (16));

    sourcesCard.setBounds (getLocalBounds());
    authorLink.setBounds (kMargin, getHeight() - kMargin / 2 - tlos::AuthorLink::kHeight, tlos::AuthorLink::kWidth, tlos::AuthorLink::kHeight);
    helpBar.setBounds (area.getX(), authorLink.getY() - kHelpHeight, area.getWidth(), kHelpHeight);
    for (int i = 0; i < tlos::kMaxChannels; ++i)
        strips[(size_t) i]->setBounds (kMargin + kScaleWidth + (i % kPerRow) * ChannelStrip::kWidth + (i % kPerRow) / kGroupSize * kGroupGap,
                                       kHeaderHeight + (i / kPerRow) * (ChannelStrip::heightFor (shownSources) + kBankGap),
                                       ChannelStrip::kWidth, ChannelStrip::heightFor (shownSources));
}

void ChannelCheckAudioProcessorEditor::mouseMove (const juce::MouseEvent& e)
{
    // The sources of a channel show with or without Hints: they are a reading, not an explanation.
    int over = -1;
    if (auto* strip = dynamic_cast<ChannelStrip*> (e.eventComponent))
        if (e.getPosition().y < ChannelStrip::kNumberHeight + 4 + ChannelStrip::kMeterHeight + ChannelStrip::kCameHeight)
            for (int i = 0; i < shownChannels; ++i)
                if (strips[(size_t) i].get() == strip)
                    over = i;
    showSources (over);
    if (helpBar.isOn() && e.eventComponent != nullptr)
        helpBar.show (tlos::findHelp (*e.eventComponent, e.getPosition(), this));
}

void ChannelCheckAudioProcessorEditor::mouseExit (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition()))
        showSources (-1);
}
