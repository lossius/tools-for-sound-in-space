# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# VecPan3D: three-dimensional vector base amplitude panning (VBAP). The plugin, its pure C++ core and its tests.
add_subdirectory(core)

juce_add_plugin(VecPan3D
    PRODUCT_NAME "VecPan3D"
    COMPANY_NAME "Trond Lossius"
    BUNDLE_ID no.trondlossius.vecpan3d
    PLUGIN_MANUFACTURER_CODE Tlos
    PLUGIN_CODE Vc3D
    FORMATS ${TLOS_PLUGIN_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "The VecPan3D standalone app needs audio input to process the source channels."
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Spatial
    AU_MAIN_TYPE kAudioUnitType_Effect
    AAX_CATEGORY AAX_ePlugInCategory_Effect)

# Headers are listed too, so that they show up in the IDE's project navigator.
target_sources(VecPan3D PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/VecPan3DField.cpp
    Source/VecPan3DField.h
    Source/VecPan3DParameters.h)
# In the IDE, sources and headers sit in separate subfolders.
source_group("Sources/src" FILES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/VecPan3DField.cpp)
source_group("Sources/include" FILES
    Source/PluginProcessor.h
    Source/PluginEditor.h
    Source/VecPan3DField.h
    Source/VecPan3DParameters.h)

# The 3D speaker layouts are compiled in, like the family's flat ones (see scripts/make_vecpan3d_layouts.py).
file(GLOB VECPAN3D_SETUPS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/layouts/vecpan3d/*.xml)
juce_add_binary_data(VecPan3DSetups NAMESPACE vecpan3d_setups HEADER_NAME VecPan3DSetups.h SOURCES ${VECPAN3D_SETUPS})
set_target_properties(VecPan3DSetups PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

tlos_finish_plugin(VecPan3D)
target_link_libraries(VecPan3D PUBLIC VecPan3DCore PRIVATE VecPan3DSetups)

# Offline processor tests (no DAW needed).
tlos_add_plugin_test(VecPan3DProcessorTests VecPan3D tests/ProcessorTests.cpp)
add_test(NAME VecPan3DProcessorTests COMMAND VecPan3DProcessorTests "${CMAKE_SOURCE_DIR}/layouts")

# Editor interaction test; with a folder argument it also writes PNG snapshots of the four views.
tlos_add_plugin_test(VecPan3DEditorTests VecPan3D tests/EditorTests.cpp)
add_test(NAME VecPan3DEditorTests COMMAND VecPan3DEditorTests)
