cmake_minimum_required(VERSION 3.28)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16)
    message(FATAL_ERROR "The optional CSV tests require GCC 16+ with -freflection")
endif()
if(NOT EXISTS "${THICKMARKS_CSV_SOURCE_DIR}/src/modules/csv.reader.cppm")
    message(FATAL_ERROR "Set THICKMARKS_CSV_SOURCE_DIR to a csv-parser checkout with csv.reader")
endif()

# Keep the module and consumer in the same reflection mode, scoped to this directory.
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-freflection)
set_target_properties(csv_reader_module PROPERTIES CXX_STANDARD 26)
target_compile_options(csv_reader_module PRIVATE -freflection)

add_executable(thickmarks_csv_tests cases.cpp)
set_target_properties(thickmarks_csv_tests PROPERTIES CXX_SCAN_FOR_MODULES ON)
target_link_libraries(thickmarks_csv_tests PRIVATE thickmarks_core Catch2::Catch2WithMain csv::reader_module)
add_test(NAME csv COMMAND thickmarks_csv_tests WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
