# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# Offline processor tests (no DAW needed).
add_executable(VecPan3DProcessorTests ProcessorTests.cpp)
target_include_directories(VecPan3DProcessorTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Source)
target_link_libraries(VecPan3DProcessorTests
    PRIVATE
        VecPan3D
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
add_test(NAME VecPan3DProcessorTests COMMAND VecPan3DProcessorTests "${CMAKE_SOURCE_DIR}/layouts")

# Editor interaction test; with a folder argument it also writes PNG snapshots of the four views.
add_executable(VecPan3DEditorTests EditorTests.cpp)
target_include_directories(VecPan3DEditorTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Source)
target_link_libraries(VecPan3DEditorTests
    PRIVATE
        VecPan3D
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
add_test(NAME VecPan3DEditorTests COMMAND VecPan3DEditorTests)
