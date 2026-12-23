cmake_minimum_required(VERSION 3.25)
include(cmake/Release.cmake)
project(ThickMarks VERSION "${THICKMARKS_CALVER}" LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)
include(CTest)
option(THICKMARKS_APP "Build the Qt desktop application" ON)
option(THICKMARKS_BENCHMARKS "Build microbenchmarks" OFF)
option(THICKMARKS_SANITIZE "Enable address and undefined behavior sanitizers" OFF)
option(THICKMARKS_FUZZ "Build with Clang libFuzzer" OFF)

if(MSVC)
    add_compile_options(/utf-8 /permissive- /bigobj)
    if(THICKMARKS_SANITIZE)
        # The MSVC AddressSanitizer runtime is incompatible with /RTC1.
        string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
        # Match the STL ABI of prebuilt, uninstrumented Catch2 and Qt.
        add_compile_definitions(_DISABLE_VECTOR_ANNOTATION _DISABLE_STRING_ANNOTATION
                                _DISABLE_OPTIONAL_ANNOTATION)
        add_compile_options(/fsanitize=address /Zi)
        add_link_options(/INCREMENTAL:NO /DEBUG)
    endif()
elseif(THICKMARKS_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()
find_package(boost_multiprecision CONFIG REQUIRED)
add_library(thickmarks_core
    core/src/number.cpp
    core/src/lexer.cpp
    core/src/parser.cpp
    core/src/units.cpp
    core/src/format.cpp
    core/src/scratchpad.cpp
    core/src/markdown.cpp
)
target_include_directories(thickmarks_core PUBLIC core/include)
target_compile_features(thickmarks_core PUBLIC cxx_std_23)
target_link_libraries(thickmarks_core PUBLIC Boost::multiprecision)
if(BUILD_TESTING)
    find_package(Catch2 3 CONFIG REQUIRED)
    add_executable(thickmarks_tests tests/core.cpp tests/math.cpp tests/scratch.cpp tests/markdown.cpp)
    target_link_libraries(thickmarks_tests PRIVATE thickmarks_core Catch2::Catch2WithMain)
    add_test(NAME core COMMAND thickmarks_tests)
    set(THICKMARKS_CSV_SOURCE_DIR "" CACHE PATH "csv-parser checkout for optional C++26 CSV tests")
    if(THICKMARKS_CSV_SOURCE_DIR)
        add_subdirectory(tests/csv)
    endif()
endif()
if(THICKMARKS_APP)
    add_subdirectory(app)
endif()

if(THICKMARKS_BENCHMARKS)
    add_executable(thickmarks_benchmarks benchmarks/main.cpp)
    target_link_libraries(thickmarks_benchmarks PRIVATE thickmarks_core)
endif()
if(THICKMARKS_FUZZ)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR MSVC)
        message(FATAL_ERROR "Use upstream Clang with libFuzzer")
    endif()
    target_compile_options(thickmarks_core PRIVATE -fsanitize=fuzzer-no-link)
    target_link_options(thickmarks_core INTERFACE -fsanitize=fuzzer-no-link)
    add_executable(thickmarks_fuzz tests/fuzz.cpp)
    target_link_libraries(thickmarks_fuzz PRIVATE thickmarks_core)
    target_link_options(thickmarks_fuzz PRIVATE -fsanitize=fuzzer)
endif()
