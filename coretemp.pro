# Legacy qmake alternative builds the native monitor only. Use CMakeLists.txt for the full monitor + Qt Quick 3D viewer + tests.
TEMPLATE = app
TARGET   = coretemp
CONFIG  += c++17 windows console_off
CONFIG  -= qt
SOURCES += coretemp.cpp
RC_FILE  = coretemp.rc
LIBS    += -lpdh -lpowrprof -lgdi32 -luser32 -ldxgi -ldxguid -lpsapi -lshell32
win32-g++: QMAKE_LFLAGS += -static
EXTRA   = AMDFamily17.bin

HEADERS += PcTelemetryShared.h TelemetryLogging.h
