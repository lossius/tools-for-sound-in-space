# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later

# Run after a plug-in is built: replaces DESTINATION with a copy of BUNDLE.
#     cmake -DCONFIG=<config> -DINSTALL_DEBUG=<bool> -DBUNDLE=<path> -DDESTINATION=<path> -DSIGN=<bool>
#           -P InstallPlugin.cmake
#
# A Debug build is too slow to play audio through, so it is left out unless INSTALL_DEBUG is on: otherwise running
# the Debug tests would put a plug-in that glitches in place of the one in use.

if(CONFIG STREQUAL "Debug" AND NOT INSTALL_DEBUG)
    message(STATUS "Debug build: ${DESTINATION} is left as it is (TLOS_INSTALL_DEBUG=ON installs it)")
    return()
endif()

file(REMOVE_RECURSE "${DESTINATION}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_directory "${BUNDLE}" "${DESTINATION}" COMMAND_ERROR_IS_FATAL ANY)

# On macOS the copy is signed ad hoc: this can run before Xcode has signed the bundle, and an unsigned bundle
# cannot be loaded on Apple silicon.
if(SIGN)
    execute_process(COMMAND codesign --force --sign - "${DESTINATION}" COMMAND_ERROR_IS_FATAL ANY)
endif()
