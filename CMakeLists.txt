cmake_minimum_required(VERSION 3.25)
include(cmake/Release.cmake)
project(ThickMarks VERSION "${THICKMARKS_CALVER}" LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)
include(CTest)
option(THICKMARKS_APP "Build the Qt desktop application" ON)
option(THICKMARKS_SKETCH "Windows Ink and local Excalidraw sheet views" OFF)
if(THICKMARKS_SKETCH AND (NOT THICKMARKS_APP OR NOT WIN32 OR NOT MSVC OR MSVC_VERSION LESS 1940))
    message(FATAL_ERROR "Sketch needs THICKMARKS_APP=ON, Windows and MSVC 2022 17.10+ with the Windows 10/11 SDK")
endif()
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
find_package(glaze CONFIG REQUIRED)
include(FetchContent)
FetchContent_Declare(miniz
    URL https://codeload.github.com/richgel999/miniz/tar.gz/refs/tags/3.1.2
    URL_HASH SHA256=98468f8924934b723276680f85238b6c78bf1f8b49b4459cc9b7214a20e2e9fb)
FetchContent_MakeAvailable(miniz)
set(THICKMARKS_CSV_SOURCE_DIR "" CACHE PATH "csv-parser checkout for optional C++26 CSV tests")
set(CSV_ENABLE_THREADS OFF CACHE BOOL "")
set(CSV_USE_FAST_FLOAT OFF CACHE BOOL "")
set(CSV_NO_SIMD ON CACHE BOOL "")
# ThickMarks requires exceptions in both the parser and its callers. The pinned
# parser's executable probe can fail to link under Clang instrumentation and
# would then export -fno-exceptions to every consumer, including the fuzzer.
set(CSV_ENABLE_EXCEPTIONS ON)
set(CSV_COMPILER_HAS_EXCEPTIONS ON)
if(THICKMARKS_CSV_SOURCE_DIR)
    set(CSV_ENABLE_READER_MODULE ON CACHE BOOL "")
    add_subdirectory("${THICKMARKS_CSV_SOURCE_DIR}" csv-parser EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(csv_parser
        URL https://codeload.github.com/vincentlaucsb/csv-parser/tar.gz/508bd863fa89f216f6fdcbcf694d72eea8b71796
        URL_HASH SHA256=50c2687e05fefadb6721d8fd7bdef8cac0eaa133ecf25e2ebed904b99612994f)
    FetchContent_MakeAvailable(csv_parser)
endif()
add_library(thickmarks_core
    core/src/project.cpp
    core/src/sheet.cpp
    core/src/book.cpp
    core/src/references.cpp
    core/src/views.cpp
    core/src/number.cpp
    core/src/lexer.cpp
    core/src/parser.cpp
    core/src/functions.cpp
    core/src/units.cpp
    core/src/format.cpp
    core/src/scratchpad.cpp
    core/src/markdown.cpp
)
target_include_directories(thickmarks_core PUBLIC core/include)
target_compile_features(thickmarks_core PUBLIC cxx_std_23)
target_link_libraries(thickmarks_core PUBLIC Boost::multiprecision PRIVATE glaze::glaze miniz csv)
if(BUILD_TESTING)
    add_executable(thickmarks_authoring EXCLUDE_FROM_ALL tests/authoring.cpp)
    target_link_libraries(thickmarks_authoring PRIVATE thickmarks_core)
    add_executable(thickmarks_example examples/workbench.cpp)
    target_link_libraries(thickmarks_example PRIVATE thickmarks_core)
    find_package(Catch2 3 CONFIG REQUIRED)
    add_executable(thickmarks_tests tests/drawer.cpp tests/core.cpp tests/project.cpp tests/book.cpp tests/views.cpp tests/math.cpp tests/scratch.cpp tests/markdown.cpp)
    target_link_libraries(thickmarks_tests PRIVATE thickmarks_core miniz Catch2::Catch2WithMain)
    target_compile_definitions(thickmarks_tests PRIVATE EXAMPLES_DIR="${PROJECT_SOURCE_DIR}/examples")
    add_test(NAME core COMMAND thickmarks_tests)
    if(THICKMARKS_CSV_SOURCE_DIR)
        add_subdirectory(tests/csv)
    endif()
endif()
if(THICKMARKS_APP)
    add_subdirectory(app)
endif()

if(THICKMARKS_BENCHMARKS)
    add_executable(thickmarks_sheet_benchmarks benchmarks/sheets.cpp)
    target_link_libraries(thickmarks_sheet_benchmarks PRIVATE thickmarks_core)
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
