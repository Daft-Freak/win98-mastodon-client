#pragma once

#include <windows.h>

#include "image_loader.hpp"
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

    void createStatusControls(const std::vector<MastodonAPI::Status> &statuses);

    static constexpr char className[] = "MainWindow";

    HWND windowHandle = nullptr;

    MastodonAPI api;
    ImageLoader imageLoader;

    std::vector<StatusControl *> statusControls;

    int scrollLineSize = 0;
};