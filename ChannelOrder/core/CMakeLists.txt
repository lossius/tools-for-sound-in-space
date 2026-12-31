# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# ChannelOrderCore: speaker orders, the permutations between them and the list of Befores, in pure C++.
# Must never depend on JUCE.
add_library(ChannelOrderCore STATIC
    src/Orders.cpp
    src/Link.cpp)

file(GLOB CHANNELORDER_CORE_HEADERS CONFIGURE_DEPENDS include/channelorder/*.h)
target_sources(ChannelOrderCore PRIVATE ${CHANNELORDER_CORE_HEADERS})
source_group("Core/include" FILES ${CHANNELORDER_CORE_HEADERS})
source_group("Core/src" REGULAR_EXPRESSION "ChannelOrder/core/src/.*")

target_include_directories(ChannelOrderCore PUBLIC include)
target_link_libraries(ChannelOrderCore PUBLIC TlosCore)
set_target_properties(ChannelOrderCore PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
