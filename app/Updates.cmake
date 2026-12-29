# Keep the SDK out of the core, ordinary developer builds, and UI tests.
FetchContent_Declare(velopack
    URL https://github.com/velopack/velopack/releases/download/1.2.161/velopack_libc_1.2.161.zip
    URL_HASH SHA256=31de8f2cf05a47bd5328a9f98b0c41aec1582156f6075f1058b26941f7f17c20)
FetchContent_MakeAvailable(velopack)
set(sdk "${velopack_SOURCE_DIR}/lib-static/velopack_libc")
if(WIN32 AND MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_link_libraries(thickmarks_app PRIVATE "${sdk}_win_x64_msvc.lib"
        userenv ws2_32 ntdll bcrypt crypt32 secur32 ncrypt windowsapp)
elseif(APPLE)
    target_link_libraries(thickmarks_app PRIVATE "${sdk}_osx_arm64_gnu.a"
        "-framework Security" "-framework CoreFoundation" "-framework SystemConfiguration")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
    target_link_libraries(thickmarks_app PRIVATE "${sdk}_linux_x64_gnu.a" ${CMAKE_DL_LIBS})
else()
    message(FATAL_ERROR "Updates require the Windows x64, macOS arm64 or Linux x64 release kit")
endif()
target_include_directories(thickmarks_app SYSTEM PRIVATE "${velopack_SOURCE_DIR}/include")
target_compile_definitions(thickmarks_app PRIVATE THICKMARKS_UPDATES)
target_sources(thickmarks_app PRIVATE src/updates.cpp src/updates.hpp)
