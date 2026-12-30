# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# ChannelCheckCore: how instances find each other and how a channel map is made, in pure C++. Must never depend on JUCE.
add_library(ChannelCheckCore STATIC
    src/LinkRegistry.cpp
    src/Detector.cpp)

file(GLOB CHANNELCHECK_CORE_HEADERS CONFIGURE_DEPENDS include/channelcheck/*.h)
target_sources(ChannelCheckCore PRIVATE ${CHANNELCHECK_CORE_HEADERS})
source_group("Core/include" FILES ${CHANNELCHECK_CORE_HEADERS})
source_group("Core/src" REGULAR_EXPRESSION "ChannelCheck/core/src/.*")

target_include_directories(ChannelCheckCore PUBLIC include)
target_link_libraries(ChannelCheckCore PUBLIC TlosCore)
set_target_properties(ChannelCheckCore PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
