find_package(Qt6 6.8 QUIET COMPONENTS WebEngineQuick WebChannel WebChannelQuick Concurrent)
if(NOT Qt6_FOUND)
    message(FATAL_ERROR "Install matching Qt 6.8+ WebEngine, WebChannel and Positioning modules. ${Qt6_NOT_FOUND_MESSAGE}")
endif()
find_path(INK_SDK winrt/Windows.UI.Input.Inking.h PATHS ENV INCLUDE)
if(NOT INK_SDK)
    message(FATAL_ERROR "Windows Ink headers missing. Use an x64 developer shell with the Windows SDK C++/WinRT component.")
endif()
find_program(NODE node REQUIRED)
find_program(NPM npm.cmd REQUIRED)
execute_process(COMMAND "${NODE}" -p "process.versions.node" OUTPUT_VARIABLE node_version OUTPUT_STRIP_TRAILING_WHITESPACE)
if(node_version VERSION_LESS 22.13)
    message(FATAL_ERROR "Install Node 22.13+ and npm for the local sketch bundle.")
endif()

set(front "${PROJECT_SOURCE_DIR}/sketch")
set(web "${CMAKE_CURRENT_BINARY_DIR}/frontend")
set(resource "${CMAKE_CURRENT_BINARY_DIR}/sketch.rcc")
file(MAKE_DIRECTORY "${web}")
add_custom_command(OUTPUT "${web}/installed"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${front}/package.json" "${front}/package-lock.json" "${web}"
    COMMAND "${NPM}" ci --ignore-scripts --no-audit --no-fund
    COMMAND "${CMAKE_COMMAND}" -E touch installed
    DEPENDS "${front}/package.json" "${front}/package-lock.json"
    WORKING_DIRECTORY "${web}" VERBATIM)
set(inputs bundle.mjs index.html bootstrap.ts editor.tsx geometry.ts geometry.test.mjs style.css tsconfig.json)
list(TRANSFORM inputs PREPEND "${front}/")
add_custom_command(OUTPUT "${resource}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${inputs} "${web}"
    COMMAND "${NPM}" run build
    COMMAND Qt6::rcc --binary --no-compress dist/sketch.qrc -o "${resource}"
    DEPENDS ${inputs} "${web}/installed"
    WORKING_DIRECTORY "${web}" VERBATIM)
add_custom_target(sketch_bundle DEPENDS "${resource}")
add_dependencies(thickmarks_app sketch_bundle)
install(FILES "${resource}" DESTINATION bin)
install(FILES "${web}/dist/ThirdParty.txt" DESTINATION share/ThickMarks RENAME SketchNotices.txt)
target_sources(thickmarks_ui PRIVATE src/sketch.hpp src/sketch.cpp src/ink.cpp)
target_compile_definitions(thickmarks_ui PUBLIC THICKMARKS_SKETCH)
target_link_libraries(thickmarks_ui PUBLIC Qt6::WebEngineQuick Qt6::WebChannelQuick Qt6::Concurrent windowsapp)
set_source_files_properties("${front}/Sketch.qml" PROPERTIES QT_QML_SKIP_CACHEGEN TRUE)
list(APPEND qml_files "${front}/Sketch.qml")
if(BUILD_TESTING)
    add_executable(ink_probe ../tests/ink_probe.cpp src/ink.cpp)
    target_include_directories(ink_probe PRIVATE src)
    target_compile_features(ink_probe PRIVATE cxx_std_23)
    target_link_libraries(ink_probe PRIVATE Qt6::Core windowsapp)
    add_test(NAME windows_ink COMMAND ink_probe "${PROJECT_SOURCE_DIR}/tests/ink-fixture.json")
    set_tests_properties(windows_ink PROPERTIES SKIP_RETURN_CODE 77)
    add_test(NAME lasso_geometry COMMAND "${NPM}" test WORKING_DIRECTORY "${web}")
endif()
