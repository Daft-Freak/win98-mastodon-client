#include <windows.h>
#include <objbase.h>

#include "app.hpp"

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    CoInitialize(NULL);

    auto app = App::create(hInstance, lpCmdLine);

    app->createMainWindow(nCmdShow);
    
    int res = app->loop();

    App::destroy();

    CoUninitialize();

    return res;
}