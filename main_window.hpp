#pragma once

#include <windows.h>

class MainWindow final
{
public:
    MainWindow();
    ~MainWindow();

    void create();
    void show(int cmd);

    LRESULT wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

private:
    static constexpr char className[] = "MainWindow";

    HWND windowHandle = nullptr;
};