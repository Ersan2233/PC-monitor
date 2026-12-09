// WinMain.cpp - Program entry point of coretemp.exe.

#include "core/Platform.h"
#include "ui/MainWindow.h"

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show)
{
    ct::MainWindow window(inst);
    return window.run(show);
}
