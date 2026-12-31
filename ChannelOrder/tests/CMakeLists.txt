# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

add_executable(ChannelOrderCoreTests CoreTests.cpp)
target_link_libraries(ChannelOrderCoreTests PRIVATE ChannelOrderCore)
add_test(NAME ChannelOrderCoreTests COMMAND ChannelOrderCoreTests)

source_group("Tests" REGULAR_EXPRESSION "/tests/")
