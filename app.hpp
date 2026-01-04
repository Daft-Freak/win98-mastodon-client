#pragma once

#include <windows.h>

#include "main_window.hpp"

class App final
{
public:
    App(HINSTANCE instance, LPSTR cmdLine);
    ~App();

    void createMainWindow(int cmdShow);

    int loop();

    HINSTANCE getInstanceHandle() {return instanceHandle;}

    static App *create(HINSTANCE instance, LPSTR cmdLine);
    static void destroy();

    static App *get();

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

private:
    HINSTANCE instanceHandle;

    MainWindow mainWindow;

    static App *instance;
};