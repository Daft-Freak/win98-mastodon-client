#include <windows.h>

#include "app.hpp"

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    auto app = App::create(hInstance, lpCmdLine);

    app->createMainWindow(nCmdShow);
    
    int res = app->loop();

    App::destroy();

    return res;
}