#pragma once

#include <windows.h>

#include "mastodon_api.hpp"

class StatusControl;

class MainWindow final
{
public:
    MainWindow();
    ~MainWindow();

    void create();
    void show(int cmd);

    LRESULT wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

private:
    void loadConfig();

    void updateScrollPos(int newPos);

    static constexpr char className[] = "MainWindow";

    HWND windowHandle = nullptr;

    MastodonAPI api;

    StatusControl *statusControl = nullptr;

    int scrollLineSize = 0;
};