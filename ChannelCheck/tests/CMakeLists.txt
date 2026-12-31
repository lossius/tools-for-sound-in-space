# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

add_executable(ChannelCheckCoreTests CoreTests.cpp)
target_link_libraries(ChannelCheckCoreTests PRIVATE ChannelCheckCore)
add_test(NAME ChannelCheckCoreTests COMMAND ChannelCheckCoreTests)

source_group("Tests" REGULAR_EXPRESSION "/tests/")
