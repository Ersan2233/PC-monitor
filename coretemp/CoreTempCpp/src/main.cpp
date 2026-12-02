// main.cpp - entry point: only creates the window object and runs it
#include "MainWindow.h"

int main(int, char**)
{
    coretemp::MainWindow window(GetModuleHandleW(nullptr));
    return window.run(SW_SHOWNORMAL);
}
