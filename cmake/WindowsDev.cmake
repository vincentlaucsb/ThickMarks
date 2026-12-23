cmake_minimum_required(VERSION 3.25)

if(NOT CMAKE_HOST_WIN32 OR NOT config STREQUAL "Release" OR DEFINED ENV{CI} OR DEFINED ENV{GITHUB_ACTIONS})
    return()
endif()

# IDEs and terminals opened before the user variable was set may lack it.
# An explicit process setting (including 0) always wins.
if(DEFINED ENV{THICKMARKS_DEV})
    set(enabled "$ENV{THICKMARKS_DEV}")
else()
    cmake_host_system_information(RESULT enabled QUERY WINDOWS_REGISTRY
        "HKCU/Environment" VALUE THICKMARKS_DEV)
endif()
if(NOT enabled STREQUAL "1")
    return()
endif()

execute_process(
    COMMAND "$ENV{SystemRoot}/System32/WindowsPowerShell/v1.0/powershell.exe"
            -NoProfile -NonInteractive -File "${CMAKE_CURRENT_LIST_DIR}/../scripts/windows-dev.ps1"
            -BuildDir "${build_dir}" -CMake "${CMAKE_COMMAND}"
    COMMAND_ERROR_IS_FATAL ANY)
