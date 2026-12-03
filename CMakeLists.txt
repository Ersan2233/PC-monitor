cmake_minimum_required(VERSION 3.21)
project(CoreTempCpp LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
find_package(Threads REQUIRED)

if(BUILD_TESTING)
    add_executable(coretemp_telemetry_tests tests/telemetry_logging_tests.cpp TelemetryLogging.h)
    target_include_directories(coretemp_telemetry_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(coretemp_telemetry_tests PRIVATE Threads::Threads)
    add_test(NAME telemetry_logging_tests COMMAND coretemp_telemetry_tests)
endif()

# Main CoreTemp application: native Win32 dashboard and real sensor backends.
add_executable(coretemp WIN32
    coretemp.cpp
    coretemp.rc
    PcTelemetryShared.h
    TelemetryLogging.h
)

target_include_directories(coretemp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(coretemp PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(coretemp PRIVATE
    Threads::Threads
    pdh powrprof gdi32 user32 dxgi dxguid psapi shell32
)

# Place the monitor and its required 3D companion in one predictable folder.
# This is required because the monitor launches coretemp3d_viewer.exe by path.
function(coretemp_set_runtime_output target)
    set(_runtime_dir "${CMAKE_BINARY_DIR}/bin")
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${_runtime_dir}")
    foreach(_config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set_target_properties(${target} PROPERTIES "RUNTIME_OUTPUT_DIRECTORY_${_config}" "${_runtime_dir}")
    endforeach()
endfunction()

coretemp_set_runtime_output(coretemp)

if(MINGW)
    target_link_options(coretemp PRIVATE -static)
    target_compile_options(coretemp PRIVATE -Wall -Wextra)
endif()

if(MSVC)
    target_link_options(coretemp PRIVATE /MANIFEST:NO)
endif()

set_source_files_properties(coretemp.rc PROPERTIES OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/coretemp.manifest")

# PawnIO AMD module is copied beside the main executable.
add_custom_command(TARGET coretemp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/AMDFamily17.bin"
            "$<TARGET_FILE_DIR:coretemp>"
)

# Qt Quick 3D is a required part of this assignment (requirement 57).
# Fail during configuration instead of silently building a monitor without its 3D viewer.
find_package(Qt6 REQUIRED COMPONENTS Widgets Qml Quick Quick3D)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

qt_add_executable(coretemp3d_viewer WIN32
    main.cpp
    Pc3DViewerWindow.cpp
    Pc3DViewerWindow.h
    PcStatsBridge.h
    PcTelemetryShared.h
    ProceduralMeshes.h
)

qt_add_resources(coretemp3d_viewer "pc3d_qml_resources"
    PREFIX "/"
    FILES PcCase3D.qml
)

target_compile_definitions(coretemp3d_viewer PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(coretemp3d_viewer PRIVATE
    Qt6::Widgets
    Qt6::Qml
    Qt6::Quick
    Qt6::Quick3D
)

coretemp_set_runtime_output(coretemp3d_viewer)
message(STATUS "Qt Quick 3D viewer target enabled: coretemp3d_viewer")

# Deploy Qt DLLs, platform plugins and Qt Quick 3D QML imports beside the
# viewer so the main monitor can launch it without a separate manual step.
get_filename_component(_qt_kit_root "${Qt6Core_DIR}/../../.." ABSOLUTE)
find_program(QT_WINDEPLOYQT_EXECUTABLE
    NAMES windeployqt windeployqt6
    HINTS "$ENV{QTDIR}/bin" "${_qt_kit_root}/bin"
)
if(QT_WINDEPLOYQT_EXECUTABLE)
    add_custom_command(TARGET coretemp3d_viewer POST_BUILD
        COMMAND "${QT_WINDEPLOYQT_EXECUTABLE}"
                --compiler-runtime
                --no-translations
                --qmldir "${CMAKE_CURRENT_SOURCE_DIR}"
                "$<TARGET_FILE:coretemp3d_viewer>"
        WORKING_DIRECTORY "$<TARGET_FILE_DIR:coretemp3d_viewer>"
        COMMENT "Deploying Qt and Qt Quick 3D runtime dependencies"
        VERBATIM
    )
else()
    message(WARNING
        "windeployqt was not found. The 3D viewer target is still built, but "
        "Qt runtime DLLs, platform plugins and Qt Quick 3D QML modules were "
        "not deployed automatically. Add the matching Qt kit bin directory "
        "to PATH/QTDIR or run windeployqt manually; see README.md.")
endif()
