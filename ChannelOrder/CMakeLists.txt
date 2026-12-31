# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# ChannelOrder: a utility that puts a track's channels into the order a plug-in wants, and back again.
add_subdirectory(core)
add_subdirectory(tests)

# No AAX: Pro Tools tracks have named formats with a fixed order, and JUCE reorders AAX channels in a way
# Source/TrackChannels does not undo.
set(formats ${TLOS_PLUGIN_FORMATS})
list(REMOVE_ITEM formats AAX)

juce_add_plugin(ChannelOrder
    PRODUCT_NAME "ChannelOrder"
    COMPANY_NAME "Trond Lossius"
    BUNDLE_ID no.trondlossius.channelorder
    PLUGIN_MANUFACTURER_CODE Tlos
    PLUGIN_CODE ChOr
    FORMATS ${formats}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "The ChannelOrder standalone app needs audio input to reorder it."
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Tools
    AU_MAIN_TYPE kAudioUnitType_Effect)

# Headers are listed too, so that they show up in the IDE's project navigator.
target_sources(ChannelOrder PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/TrackChannels.cpp
    Source/TrackChannels.h)
# In the IDE, sources and headers sit in separate subfolders.
source_group("Sources/src" FILES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/TrackChannels.cpp)
source_group("Sources/include" FILES Source/PluginProcessor.h Source/PluginEditor.h Source/TrackChannels.h)

tlos_finish_plugin(ChannelOrder)
target_link_libraries(ChannelOrder PUBLIC ChannelOrderCore)

# Offline processor and editor tests (no DAW needed).
foreach(test ProcessorTests EditorTests)
    add_executable(ChannelOrder${test} tests/${test}.cpp)
    target_include_directories(ChannelOrder${test} PRIVATE Source)
    target_link_libraries(ChannelOrder${test}
        PRIVATE
            ChannelOrder
            juce::juce_audio_utils
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME ChannelOrder${test} COMMAND ChannelOrder${test})
endforeach()
