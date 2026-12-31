# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# TlosUI: the JUCE part that every plugin shares: the processor base class (parameters, state), the XY pad,
# the table windows, position import/export and the editor window.
add_library(TlosUI STATIC
    src/SpatialProcessor.cpp
    src/SpatialProcessorSetups.cpp
    src/Setups.cpp
    src/SpatialEditorSetups.cpp
    src/OscControl.cpp
    src/OscSettingsPanel.cpp
    src/SettingsWindow.cpp
    src/FieldComponent.cpp
    src/PositionIO.cpp
    src/PositionTableWindow.cpp
    src/SpatialEditor.cpp
    src/LookAndFeel.cpp
    src/Controls.cpp
    src/Help.cpp
    src/Meter.cpp
    src/TrackChannels.cpp
    src/Hints.cpp
    src/SelectionPanel.cpp)

# Headers are listed so that they show up in the IDE's project navigator.
file(GLOB TLOS_UI_HEADERS CONFIGURE_DEPENDS include/tlos/*.h)
target_sources(TlosUI PRIVATE ${TLOS_UI_HEADERS})
source_group("Shared UI/include" FILES ${TLOS_UI_HEADERS})
source_group("Shared UI/src" REGULAR_EXPRESSION "shared/ui/src/.*")

target_include_directories(TlosUI PUBLIC include)

# The speaker layouts are compiled in, so that the setup menu needs no files and no installer.
file(GLOB TLOS_SPEAKER_SETUPS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/layouts/speakers/*.xml)
juce_add_binary_data(TlosSpeakerSetups NAMESPACE speaker_setups HEADER_NAME SpeakerSetups.h SOURCES ${TLOS_SPEAKER_SETUPS})
set_target_properties(TlosSpeakerSetups PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
target_link_libraries(TlosUI PRIVATE TlosSpeakerSetups)

# These must be the same in everything that includes JUCE headers (the plugins define them too).
target_compile_definitions(TlosUI PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(TlosUI
    PUBLIC
        TlosCore
        juce::juce_audio_utils
        juce::juce_osc
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
