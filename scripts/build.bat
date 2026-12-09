@echo off
setlocal

rem Always build from the repository root (this script lives in scripts\).
cd /d "%~dp0.."

rem Use the selected Qt kit automatically when QTDIR is configured.
if defined QTDIR (
    cmake -S . -B build -DCMAKE_PREFIX_PATH="%QTDIR%"
) else (
    cmake -S . -B build
)
if errorlevel 1 goto failed

cmake --build build --config Release --parallel
if errorlevel 1 goto failed

ctest --test-dir build -C Release --output-on-failure
if errorlevel 1 goto failed

echo.
if exist "build\bin\coretemp.exe" (
    echo Main monitor: build\bin\coretemp.exe
) else (
    echo WARNING: coretemp.exe was not found in build\bin.
)
if exist "build\bin\coretemp3d_viewer.exe" (
    echo 3D viewer:    build\bin\coretemp3d_viewer.exe
    echo Qt deployment should have run automatically if windeployqt was found.
) else (
    echo WARNING: coretemp3d_viewer.exe was not built.
    echo Install Qt 6 with Widgets, QML, Quick and Quick 3D and configure CMAKE_PREFIX_PATH.
)
echo.
echo Start coretemp.exe from build\bin. The 3D viewer is launched from the same folder.
goto end

:failed
echo Build or tests failed. Read the CMake/compiler output above.
:end
pause
endlocal
