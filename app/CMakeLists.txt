find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 Svg)
qt_standard_project_setup(REQUIRES 6.8)
get_target_property(qt_type Qt6::Core TYPE)
if(NOT qt_type STREQUAL "SHARED_LIBRARY")
    message(FATAL_ERROR "Use a shared Qt distribution")
endif()
add_library(thickmarks_ui STATIC src/cadsync.cpp src/orbit.cpp src/cad.cpp src/cad.hpp src/workshop.cpp src/grid.cpp src/grid.hpp src/pad.cpp src/pad.hpp src/documents.cpp src/documents.hpp
    src/shortcuts.cpp src/shortcuts.hpp)
target_include_directories(thickmarks_ui PUBLIC src)
target_link_libraries(thickmarks_ui PUBLIC thickmarks_core Qt6::Quick Qt6::QuickControls2 Qt6::Svg)
if(NOT THICKMARKS_APP_ENTRY)
    set(THICKMARKS_APP_ENTRY src/main.cpp)
endif()
qt_add_executable(thickmarks_app WIN32 MACOSX_BUNDLE "${THICKMARKS_APP_ENTRY}")
option(THICKMARKS_UPDATES "Enable Velopack in managed desktop distributions" OFF)
if(THICKMARKS_UPDATES)
    include(Updates.cmake)
endif()
if(WIN32)
    target_sources(thickmarks_app PRIVATE resources/ThickMarks.rc)
    target_include_directories(thickmarks_app PRIVATE resources)
endif()
thickmarks_release_metadata(thickmarks_app)
set_target_properties(thickmarks_app PROPERTIES OUTPUT_NAME ThickMarks MACOSX_BUNDLE_GUI_IDENTIFIER org.thickmarks.app)
target_link_libraries(thickmarks_app PRIVATE thickmarks_ui)
set(qml_files qml/Inspection.qml qml/Section.qml qml/Main.qml qml/FilePane.qml qml/Spreadsheet.qml qml/Workshop.qml qml/Inspector.qml qml/Tool.qml qml/Tape.qml
    qml/VariablePicker.qml qml/ShortcutSettings.qml)
if(THICKMARKS_SKETCH)
    include(Sketch.cmake)
endif()
foreach(file IN LISTS qml_files)
    get_filename_component(base ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${base})
endforeach()
# The default module directory collides with the extensionless Linux executable.
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml_modules")
qt_add_qml_module(thickmarks_app URI ThickMarks QML_FILES ${qml_files})
set(icons resources/mark.svg resources/new.svg resources/open.svg resources/save.svg
    resources/export.svg resources/settings.svg resources/copy.svg)
set(plans ../examples/WorkbenchPullout.thickmarks ../examples/ButtBox.thickmarks
    ../examples/PocketBox.thickmarks ../examples/DeepRecess.thickmarks ../examples/QuarterJoint.thickmarks)
set(cad_scripts ../cad/pullout.json ../cad/adapter.py ../cad/pullout.py)
qt_add_resources(thickmarks_app cad PREFIX "/cad" BASE ../cad FILES ${cad_scripts})
qt_add_resources(thickmarks_app plans PREFIX "/plans" BASE ../examples FILES ${plans})
qt_add_resources(thickmarks_app icons PREFIX "/icons" BASE resources FILES ${icons})
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(thickmarks_ui_tests ../tests/ui.cpp)
    set_target_properties(thickmarks_ui_tests PROPERTIES WIN32_EXECUTABLE OFF MACOSX_BUNDLE OFF)
    qt_add_resources(thickmarks_ui_tests cad PREFIX "/cad" BASE ../cad FILES ${cad_scripts})
    qt_add_resources(thickmarks_ui_tests plans PREFIX "/plans" BASE ../examples FILES ${plans})
    qt_add_resources(thickmarks_ui_tests icons PREFIX "/icons" BASE resources FILES ${icons})
    target_link_libraries(thickmarks_ui_tests PRIVATE thickmarks_ui Qt6::Test)
    target_compile_definitions(thickmarks_ui_tests PRIVATE
        QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
        VISUAL_ROOT="${PROJECT_BINARY_DIR}/visual"
        VISUAL_BUILD="$<CONFIG>")
    if(THICKMARKS_SKETCH)
        add_dependencies(thickmarks_ui_tests sketch_bundle)
    endif()
    add_test(NAME desktop COMMAND thickmarks_ui_tests)
    add_test(NAME open_project COMMAND thickmarks_app --smoke-test "${PROJECT_SOURCE_DIR}/examples/Workbench.thickmarks")
    set_tests_properties(desktop open_project PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()

include(GNUInstallDirs)
install(TARGETS thickmarks_app BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
set(notices "${CMAKE_INSTALL_DATADIR}/ThickMarks")
if(APPLE)
    set(notices "ThickMarks.app/Contents/Resources")
endif()
install(FILES "${PROJECT_SOURCE_DIR}/build/sources/QtNotices.txt"
              "${PROJECT_SOURCE_DIR}/build/sources/QtSources-${Qt6_VERSION}.txt"
        DESTINATION ${notices} OPTIONAL)
install(FILES ../LICENSE ../docs/THIRD_PARTY.md DESTINATION ${notices})
install(DIRECTORY ../docs/licenses DESTINATION ${notices})
if(WIN32)
    # Do not bundle the optional Mesa software OpenGL renderer from the Windows kit.
    set(deploy_options DEPLOY_TOOL_OPTIONS "--no-opengl-sw")
endif()
qt_generate_deploy_qml_app_script(TARGET thickmarks_app OUTPUT_SCRIPT deploy_script ${deploy_options})
install(SCRIPT ${deploy_script})

# Run the opt-in check at build time, including builds where the exe didn't change.
if(WIN32 AND NOT CMAKE_CROSSCOMPILING AND PROJECT_IS_TOP_LEVEL)
    add_custom_target(thickmarks_dev_install ALL
        COMMAND "${CMAKE_COMMAND}" "-Dconfig=$<CONFIG>" "-Dbuild_dir=${PROJECT_BINARY_DIR}"
                -P "${PROJECT_SOURCE_DIR}/cmake/WindowsDev.cmake"
        DEPENDS thickmarks_app
        VERBATIM)
endif()
