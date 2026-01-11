#pragma once

#include "mastodon_api.hpp"

class StatusControl final
{
public:
    StatusControl(MastodonAPI &api, const MastodonAPI::Status &status, HWND parent, int x, int y, int width);

    void setWidth(int width);

    int getHeight() const {return height;}

private:
    static LRESULT CALLBACK staticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void convertStatusContent();

    static constexpr char className[] = "StatusControl";

    static bool classRegistered;

    MastodonAPI &api;
    MastodonAPI::Status status;

    std::string contentText;

    HWND windowHandle;
    HWND dateControl = nullptr, contentControl = nullptr;

    int height = 0;
};