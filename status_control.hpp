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
    void getAccountInfo();

    static constexpr char className[] = "StatusControl";

    static bool classRegistered;

    MastodonAPI &api;
    MastodonAPI::Status status;

    std::string contentText;

    // minimal user info
    std::string accountDisplayName;
    std::string accountHandle;
    HBITMAP avatarBitmap = nullptr;

    HWND windowHandle;
    HWND displayNameControl = nullptr, handleControl = nullptr, dateControl = nullptr,
         contentControl = nullptr, avatarControl = nullptr;

    int height = 0;
};