# app.pro - the Core Temp program
TEMPLATE = app
TARGET   = coretemp
CONFIG  += c++17 windows
CONFIG  -= app_bundle
QT      += core
QT      -= gui

# Qt is only used for the signals/slots layer (src/QtBridge.*).
# To build WITHOUT Qt: remove the "QT += core" line and the CORETEMP_WITH_QT define.
DEFINES += CORETEMP_WITH_QT

INCLUDEPATH += src

HEADERS += \
    src/ComPtr.h \
    src/Config.h \
    src/ControlMeta.h \
    src/CpuMonitor.h \
    src/CsvLogger.h \
    src/Gfx.h \
    src/GlassRenderer.h \
    src/GpuBackend.h \
    src/GpuMonitor.h \
    src/GpuStats.h \
    src/HardwareAccess.h \
    src/HistoryBuffer.h \
    src/MainWindow.h \
    src/MinMaxTracker.h \
    src/Monitor.h \
    src/MonitorHub.h \
    src/PdhQuery.h \
    src/Platform.h \
    src/PowerPlan.h \
    src/ProcessManager.h \
    src/QtBridge.h \
    src/SensorSnapshot.h \
    src/Settings.h \
    src/SmbiosInfo.h \
    src/StorageMonitor.h \
    src/StringUtil.h \
    src/Surface.h \
    src/SystemCleaner.h \
    src/SystemMonitor.h \
    src/TemperatureReading.h \
    src/TemperatureSource.h \
    src/Theme.h \
    src/ThermalGuard.h \
    src/UiModel.h \
    src/WinUtil.h

SOURCES += \
    src/CpuMonitor.cpp \
    src/CsvLogger.cpp \
    src/GlassRenderer.cpp \
    src/GpuBackend.cpp \
    src/GpuMonitor.cpp \
    src/HardwareAccess.cpp \
    src/MainWindow.cpp \
    src/MainWindowLayout.cpp \
    src/MainWindowUpdate.cpp \
    src/Monitor.cpp \
    src/MonitorHub.cpp \
    src/PdhQuery.cpp \
    src/PowerPlan.cpp \
    src/ProcessManager.cpp \
    src/QtBridge.cpp \
    src/Settings.cpp \
    src/SmbiosInfo.cpp \
    src/StorageMonitor.cpp \
    src/StringUtil.cpp \
    src/Surface.cpp \
    src/SystemCleaner.cpp \
    src/SystemMonitor.cpp \
    src/TemperatureReading.cpp \
    src/TemperatureSource.cpp \
    src/Theme.cpp \
    src/ThermalGuard.cpp \
    src/WinUtil.cpp \
    src/main.cpp

# icon-less resource file that embeds coretemp.manifest (asks for administrator rights)
RC_FILE = coretemp.rc

LIBS += -lpdh -lpowrprof -lgdi32 -luser32 -ldxgi -ldxguid -lpsapi -lshell32 -lole32

win32-g++ {
    QMAKE_CXXFLAGS += -Wall -Wextra
    QMAKE_LFLAGS   += -static-libgcc -static-libstdc++
}

# exe + data files end up together in <build folder>/bin
DESTDIR = $$OUT_PWD/bin

# PawnIO module must sit next to the exe (Intel CPUs: also put IntelMSR.bin there)
QMAKE_POST_LINK += $$QMAKE_COPY $$shell_quote($$shell_path($$PWD/AMDFamily17.bin)) $$shell_quote($$shell_path($$DESTDIR/AMDFamily17.bin))
