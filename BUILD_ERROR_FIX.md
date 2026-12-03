# Build error fix: sampling worker declarations

The MainWindow class now declares the background sampling methods implemented in `coretemp.cpp`:

- `startSamplingThread()`
- `stopSamplingThread() noexcept`
- `samplingLoop() noexcept`
- `onSamplesReady()`
- `sampleSynchronously()`

The previous compiler output reported these definitions/references as undeclared because their member declarations were missing from the `MainWindow` class. The methods are declared in the private periodic-work section of `MainWindow` now.

## Apply the fix

1. Close the current project in Qt Creator.
2. Extract this ZIP into a new folder (do not merge it over the old build directory).
3. Open `CoreTempCpp_Final/CMakeLists.txt` in Qt Creator.
4. Select the same Windows Qt kit/compiler as before.
5. Run **Build > Clean All**, then **Build > Reconfigure**, then **Build > Build All**.
6. If CMake still shows cached results from the old folder, remove the `build` directory from the extracted project and configure again.

The portable telemetry unit tests were run after this change and passed. The full Windows/Qt application still needs to be built on a Windows machine with the matching Qt 6 Quick 3D kit.
