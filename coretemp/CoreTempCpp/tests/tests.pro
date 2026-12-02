# tests.pro - unit tests (console program, exit code 0 = all tests passed)
TEMPLATE = app
TARGET   = tests
CONFIG  += c++17 console
CONFIG  -= app_bundle qt

INCLUDEPATH += ../src .

HEADERS += tests_common.h

SOURCES += \
    tests.cpp \
    tests_logic.cpp \
    ../src/CpuMonitor.cpp \
    ../src/CsvLogger.cpp \
    ../src/GpuBackend.cpp \
    ../src/GpuMonitor.cpp \
    ../src/HardwareAccess.cpp \
    ../src/Monitor.cpp \
    ../src/MonitorHub.cpp \
    ../src/PdhQuery.cpp \
    ../src/PowerPlan.cpp \
    ../src/ProcessManager.cpp \
    ../src/Settings.cpp \
    ../src/SmbiosInfo.cpp \
    ../src/StorageMonitor.cpp \
    ../src/StringUtil.cpp \
    ../src/SystemCleaner.cpp \
    ../src/SystemMonitor.cpp \
    ../src/TemperatureReading.cpp \
    ../src/TemperatureSource.cpp \
    ../src/Theme.cpp \
    ../src/ThermalGuard.cpp \
    ../src/WinUtil.cpp

LIBS += -lpdh -lpowrprof -lgdi32 -luser32 -ldxgi -ldxguid -lpsapi -lshell32 -lole32

win32-g++ {
    QMAKE_CXXFLAGS += -Wall -Wextra
    QMAKE_LFLAGS   += -static
}
