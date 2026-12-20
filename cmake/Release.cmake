# Keep the build metadata and the GitHub release tag on the same CalVer.
set(_version_file "${CMAKE_CURRENT_LIST_DIR}/../VERSION")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_version_file}")
file(READ "${_version_file}" THICKMARKS_CALVER)
string(STRIP "${THICKMARKS_CALVER}" THICKMARKS_CALVER)
if(NOT THICKMARKS_CALVER MATCHES "^[1-9][0-9][0-9][0-9]\\.([1-9]|1[012])\\.([1-9]|[12][0-9]|3[01])\\.(0|[1-9][0-9]*)$")
    message(FATAL_ERROR "VERSION must use unpadded YYYY.M.D.patch")
endif()

function(thickmarks_release_metadata target)
    target_compile_definitions(${target} PRIVATE THICKMARKS_VERSION="${PROJECT_VERSION}")
    set(destination "share/ThickMarks")
    if(APPLE)
        set(destination "ThickMarks.app/Contents/Resources")
        # Bundle metadata uses three components. Preserve chronological sorting.
        math(EXPR month_day "${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")
        set(bundle_version "${PROJECT_VERSION_MAJOR}.${month_day}.${PROJECT_VERSION_TWEAK}")
        set_target_properties(${target} PROPERTIES
            MACOSX_BUNDLE_BUNDLE_VERSION "${bundle_version}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${bundle_version}")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        include(GNUInstallDirs)
        set_target_properties(${target} PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
    endif()
    install(FILES "${PROJECT_SOURCE_DIR}/VERSION" DESTINATION "${destination}")
endfunction()
