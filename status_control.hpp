#pragma once

#include "image_loader.hpp"
#include "mastodon_api.hpp"

class StatusControl final
{
public:
    StatusControl(MastodonAPI &api, ImageLoader &imageLoader, const MastodonAPI::Status &status, HWND parent, int x, int y, int width);
    ~StatusControl();

    void setWidth(int width);
    void setPosition(int x, int y);

    int getHeight() const {return height;}

private:
    static LRESULT CALLBACK staticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void convertStatusContent();
    void getAccountInfo();
    void loadMediaImage();

    static constexpr char className[] = "StatusControl";

    static bool classRegistered;
    static HFONT defaultFont, boldFont;

    MastodonAPI &api;
    ImageLoader &imageLoader;

    MastodonAPI::Status status;

    // first image attachment for now
    IPicture *image = nullptr;
    int imageX = 0, imageY = 0;
    int imageWidth = 0, imageHeight = 0; // displayed size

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