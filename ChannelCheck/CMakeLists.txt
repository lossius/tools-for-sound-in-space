# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# ChannelCheck: a utility that sends test signals and maps where they come back. The plugin, its core and its tests.
add_subdirectory(core)
add_subdirectory(tests)

juce_add_plugin(ChannelCheck
    PRODUCT_NAME "ChannelCheck"
    COMPANY_NAME "Trond Lossius"
    BUNDLE_ID no.trondlossius.channelcheck
    PLUGIN_MANUFACTURER_CODE Tlos
    PLUGIN_CODE ChCk
    FORMATS ${TLOS_PLUGIN_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "The ChannelCheck standalone app needs audio input to show what arrives."
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Tools
    AU_MAIN_TYPE kAudioUnitType_Effect
    AAX_CATEGORY AAX_ePlugInCategory_Effect)

# Headers are listed too, so that they show up in the IDE's project navigator.
target_sources(ChannelCheck PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h)
# In the IDE, sources and headers sit in separate subfolders.
source_group("Sources/src" FILES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
source_group("Sources/include" FILES Source/PluginProcessor.h Source/PluginEditor.h)

tlos_finish_plugin(ChannelCheck)
target_link_libraries(ChannelCheck PUBLIC ChannelCheckCore)

# Offline processor and editor tests (no DAW needed); the editor test writes a PNG when given a path.
foreach(test ProcessorTests EditorTests)
    add_executable(ChannelCheck${test} tests/${test}.cpp)
    target_include_directories(ChannelCheck${test} PRIVATE Source)
    target_link_libraries(ChannelCheck${test}
        PRIVATE
            ChannelCheck
            juce::juce_audio_utils
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME ChannelCheck${test} COMMAND ChannelCheck${test})
endforeach()
