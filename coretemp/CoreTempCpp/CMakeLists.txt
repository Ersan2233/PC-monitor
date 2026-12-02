cmake_minimum_required(VERSION 3.16)
project(CoreTemp LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(CORETEMP_USE_QT "Use the Qt signals/slots layer (needs Qt 6 Core)" ON)

set(WIN_LIBS pdh powrprof gdi32 user32 dxgi dxguid psapi shell32 ole32)

# ---- everything that does not need the GUI (also used by the unit tests) ----
add_library(coretemp_core STATIC
    src/CpuMonitor.cpp
    src/CsvLogger.cpp
    src/GpuBackend.cpp
    src/GpuMonitor.cpp
    src/HardwareAccess.cpp
    src/Monitor.cpp
    src/MonitorHub.cpp
    src/PdhQuery.cpp
    src/PowerPlan.cpp
    src/ProcessManager.cpp
    src/Settings.cpp
    src/SmbiosInfo.cpp
    src/StorageMonitor.cpp
    src/StringUtil.cpp
    src/SystemCleaner.cpp
    src/SystemMonitor.cpp
    src/TemperatureReading.cpp
    src/TemperatureSource.cpp
    src/Theme.cpp
    src/ThermalGuard.cpp
    src/WinUtil.cpp)
target_include_directories(coretemp_core PUBLIC src)
target_link_libraries(coretemp_core PUBLIC ${WIN_LIBS})
if(MINGW)
    target_compile_options(coretemp_core PRIVATE -Wall -Wextra)
endif()

# ---- the program ----
set(CMAKE_AUTOMOC ON)
add_executable(coretemp WIN32
    src/GlassRenderer.cpp
    src/MainWindow.cpp
    src/MainWindowLayout.cpp
    src/MainWindowUpdate.cpp
    src/QtBridge.cpp
    src/Surface.cpp
    src/main.cpp
    src/QtBridge.h
    coretemp.rc)
target_link_libraries(coretemp PRIVATE coretemp_core)
if(CORETEMP_USE_QT)
    find_package(Qt6 REQUIRED COMPONENTS Core)
    target_compile_definitions(coretemp PRIVATE CORETEMP_WITH_QT)
    target_link_libraries(coretemp PRIVATE Qt6::Core)
elseif(MINGW)
    target_link_options(coretemp PRIVATE -static)   # runs on other PCs without MinGW DLLs
endif()
if(MSVC)
    target_link_options(coretemp PRIVATE /MANIFEST:NO)   # coretemp.rc embeds our manifest
endif()
set_source_files_properties(coretemp.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/coretemp.manifest")

# PawnIO module next to the exe (Intel CPUs: also put IntelMSR.bin there)
add_custom_command(TARGET coretemp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/AMDFamily17.bin" "$<TARGET_FILE_DIR:coretemp>")

# ---- unit tests ----
enable_testing()
add_executable(tests tests/tests.cpp tests/tests_logic.cpp)
target_link_libraries(tests PRIVATE coretemp_core)
if(MINGW)
    target_link_options(tests PRIVATE -static)
endif()
add_test(NAME unit_tests COMMAND tests)
