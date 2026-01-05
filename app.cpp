#include <shlwapi.h>

#include "app.hpp"

App *App::instance = nullptr;

App::App(HINSTANCE instance, LPSTR cmdLine) : instanceHandle(instance)
{
    char filename[MAX_PATH];
    GetModuleFileName(nullptr, filename, MAX_PATH);
    PathRemoveFileSpec(filename);

    exeDir = filename;
}

App::~App()
{
}

void App::createMainWindow(int cmdShow)
{
    mainWindow.create();
    mainWindow.show(cmdShow);
}

int App::loop()
{
    MSG msg;
    while(GetMessage(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return msg.wParam;
}

App *App::create(HINSTANCE instance, LPSTR cmdLine)
{
    App::instance = new App(instance, cmdLine);
    return App::instance;
}

void App::destroy()
{
    delete App::instance;
    App::instance = nullptr;
}

App *App::get()
{
    return App::instance;
}

LRESULT CALLBACK App::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // so far there is only one window (use get/setwindowlong to store pointer in future?)
    // we have to pass hwnd through for initial creation to work
    return App::get()->mainWindow.wndProc(hwnd, msg, wParam, lParam);
}

