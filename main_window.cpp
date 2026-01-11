#include "main_window.hpp"

#include "app.hpp"
#include "resource.h"
#include "status_control.hpp"

MainWindow::MainWindow()
{}

void MainWindow::create()
{
    auto instHandle = App::get()->getInstanceHandle();

    // create class (there should only be one main window)
    WNDCLASSEX wc = {};

    wc.cbSize        = sizeof(WNDCLASSEX);
    wc.lpfnWndProc   = App::wndProc;
    wc.hInstance     = instHandle;
    wc.hIcon         = LoadIcon(nullptr, IDI_APPLICATION);
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszMenuName  = MAKEINTRESOURCE(IDR_MAINMENU);
    wc.lpszClassName = className;
    wc.hIconSm       = LoadIcon(nullptr, IDI_APPLICATION);

    if(!RegisterClassEx(&wc))
    {
        MessageBox(NULL, "RegisterClassEx Failed!", "Error!", MB_ICONEXCLAMATION | MB_OK);
        ExitProcess(1);
    }

    // create window
    windowHandle = CreateWindowEx(0, className, "Window", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 400, 300, nullptr, nullptr, instHandle, nullptr);

    if(!windowHandle)
    {
        MessageBox(NULL, "CreateWindowEx Failed!", "Error!", MB_ICONEXCLAMATION | MB_OK);
        ExitProcess(1);
    }

    loadConfig();

    // attempt to display a status
    auto status = api.getStatus("115860558642813135");

    if(status)
    {
        RECT r;
        GetClientRect(windowHandle, &r);
        statusControl = new StatusControl(api, *status, windowHandle, r.left, r.top, r.right - r.left);
    }
}

MainWindow::~MainWindow()
{
    delete statusControl;

    UnregisterClass(className, App::get()->getInstanceHandle());
}

LRESULT MainWindow::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch(msg)
    {
        case WM_CLOSE:
            DestroyWindow(hwnd);
            break;

        // menu items
        case WM_COMMAND:
        {
            switch(LOWORD(wParam))
            {
                case ID_FILE_EXIT:
                    PostMessage(hwnd, WM_CLOSE, 0, 0);
                    break;

                case ID_HELP_ABOUT:
                    MessageBox(hwnd, "A program!", "About", MB_ICONINFORMATION | MB_OK);
                    break;
            }
            break;
        }

        case WM_DESTROY:
            PostQuitMessage(0);
            break;

        case WM_SIZE:
        {
            UINT width = LOWORD(lParam);
            if(statusControl)
                statusControl->setWidth(width);

            break;
        }
        default:
            return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

void MainWindow::show(int cmd)
{
    ShowWindow(windowHandle, cmd);
    UpdateWindow(windowHandle);
}

void MainWindow::loadConfig()
{
    auto path = App::get()->getExeDirectory();
    path.append("\\config.ini");

    char buf[100];

    if(GetPrivateProfileString("config", "host", "", buf, sizeof(buf), path.c_str()) > 0)
    {
        if(!api.setHost(buf))
            MessageBox(windowHandle, "Setting API host failed!", "Error", MB_ICONERROR | MB_OK);
    }

    if(GetPrivateProfileString("config", "token", "", buf, sizeof(buf), path.c_str()) > 0)
        api.setToken(buf);
}