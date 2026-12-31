# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# ChannelMeter: a utility that shows the level of every channel of a track. It passes the audio through untouched.

# No AAX: Pro Tools has its own meters, and tlos::trackChannels does not undo JUCE's AAX channel order.
set(formats ${TLOS_PLUGIN_FORMATS})
list(REMOVE_ITEM formats AAX)

juce_add_plugin(ChannelMeter
    PRODUCT_NAME "ChannelMeter"
    COMPANY_NAME "Trond Lossius"
    BUNDLE_ID no.trondlossius.channelmeter
    PLUGIN_MANUFACTURER_CODE Tlos
    PLUGIN_CODE ChMt
    FORMATS ${formats}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "The ChannelMeter standalone app needs audio input to measure it."
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer
    AU_MAIN_TYPE kAudioUnitType_Effect)

# Headers are listed too, so that they show up in the IDE's project navigator.
target_sources(ChannelMeter PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h)
# In the IDE, sources and headers sit in separate subfolders.
source_group("Sources/src" FILES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
source_group("Sources/include" FILES Source/PluginProcessor.h Source/PluginEditor.h)

tlos_finish_plugin(ChannelMeter)

# Offline processor and editor tests (no DAW needed).
foreach(test ProcessorTests EditorTests)
    add_executable(ChannelMeter${test} tests/${test}.cpp)
    target_include_directories(ChannelMeter${test} PRIVATE Source)
    target_link_libraries(ChannelMeter${test}
        PRIVATE
            ChannelMeter
            juce::juce_audio_utils
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME ChannelMeter${test} COMMAND ChannelMeter${test})
endforeach()
