# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# VecPan3DCore: VecPan3D's pure C++ gain law (3D vector base amplitude panning). Must never depend on JUCE.
add_library(VecPan3DCore STATIC src/Vbap3d.cpp)

# Headers are listed so that they show up in the IDE's project navigator.
file(GLOB VECPAN3D_CORE_HEADERS CONFIGURE_DEPENDS include/vecpan3d/*.h)
target_sources(VecPan3DCore PRIVATE ${VECPAN3D_CORE_HEADERS})
source_group("Core/include" FILES ${VECPAN3D_CORE_HEADERS})
source_group("Core/src" REGULAR_EXPRESSION "VecPan3D/core/src/.*")

target_link_libraries(VecPan3DCore PUBLIC TlosCore)
target_include_directories(VecPan3DCore PUBLIC include)
target_compile_features(VecPan3DCore PUBLIC cxx_std_20)

add_executable(VecPan3DCoreTests tests/CoreTests.cpp)
target_link_libraries(VecPan3DCoreTests PRIVATE VecPan3DCore)
add_test(NAME VecPan3DCoreTests COMMAND VecPan3DCoreTests)
