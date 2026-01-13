#include "status_control.hpp"

#include "app.hpp"
#include "html_parser.hpp"
#include "image_loader.hpp"


#define IDC_DISPLAY_NAME_STATIC 101
#define IDC_HANDLE_STATIC       102
#define IDC_DATE_STATIC         103
#define IDC_CONTENT_STATIC      104
#define IDC_AVATAR_STATIC       105

bool StatusControl::classRegistered = false;

StatusControl::StatusControl(MastodonAPI &api, const MastodonAPI::Status &status, HWND parent, int x, int y, int width) : api(api), status(status)
{
    auto instHandle = App::get()->getInstanceHandle();
    if(!classRegistered)
    {
        // TODO: leaky
        WNDCLASSEX wc = {};

        wc.cbSize        = sizeof(WNDCLASSEX);
        wc.lpfnWndProc   = StatusControl::staticWndProc;
        wc.hInstance     = instHandle;
        wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_3DFACE + 1);
        wc.lpszClassName = className;

        if(!RegisterClassEx(&wc))
        {
            MessageBox(NULL, "RegisterClassEx Failed!", "Error!", MB_ICONEXCLAMATION | MB_OK);
            ExitProcess(1);
        }

        classRegistered = true;
    }

    // create window
    windowHandle = CreateWindowEx(0, className, "Status", WS_CHILD | WS_VISIBLE, x, y, width, 300, parent, nullptr, instHandle, this);

    if(!windowHandle)
    {
        MessageBox(NULL, "CreateWindowEx Failed!", "Error!", MB_ICONEXCLAMATION | MB_OK);
        ExitProcess(1);
    }

    // create children
    auto dateTime = status.createdAt.formatDate() + " " + status.createdAt.formatTime();
    convertStatusContent();
    getAccountInfo();

    displayNameControl = CreateWindow("STATIC", accountDisplayName.c_str(), WS_CHILD | WS_VISIBLE, 0, 0, 150, 20, windowHandle, (HMENU)IDC_DISPLAY_NAME_STATIC, instHandle, nullptr);
    handleControl      = CreateWindow("STATIC", accountHandle.c_str()     , WS_CHILD | WS_VISIBLE, 0, 0, 150, 20, windowHandle, (HMENU)IDC_HANDLE_STATIC      , instHandle, nullptr);
    dateControl        = CreateWindow("STATIC", dateTime.c_str()          , WS_CHILD | WS_VISIBLE, 0, 0, 150, 20, windowHandle, (HMENU)IDC_DATE_STATIC        , instHandle, nullptr);
    contentControl     = CreateWindow("STATIC", contentText.c_str()       , WS_CHILD | WS_VISIBLE, 0, 0, 150, 20, windowHandle, (HMENU)IDC_CONTENT_STATIC     , instHandle, nullptr);

    avatarControl      = CreateWindow("STATIC", "avatar", WS_CHILD | WS_VISIBLE | SS_BITMAP, 0, 0, 40, 40, windowHandle, (HMENU)IDC_AVATAR_STATIC, instHandle, nullptr);
    SendDlgItemMessage(windowHandle, IDC_AVATAR_STATIC, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)avatarBitmap);

    // set width to calculate layout
    setWidth(width);
}

void StatusControl::setWidth(int width)
{
    auto measureText = [](HWND window, int width)
    {
        // get window text
        std::string text;
        text.resize(GetWindowTextLength(window) + 1);
        GetWindowText(window, text.data(), text.length());

        // draw text using the window's DC
        // use DT_CALCRECT to not actually draw it
        auto dc = GetDC(window);
        RECT r = {};
        r.right = width;
        DrawText(dc, text.c_str(), text.size(), &r, DT_CALCRECT | DT_WORDBREAK | DT_LEFT);
        ReleaseDC(window, dc);

        return r;
    };

    // measure size of text
    int margin = 8;
    int avatarSize = 40;
    int avatarPadding = 8;

    int contentWidth = width - margin * 2;
    int nameWidth = contentWidth - (avatarSize + avatarPadding);

    auto displayNameHeight = measureText(displayNameControl, nameWidth).bottom;
    auto handleHeight = measureText(handleControl, nameWidth).bottom;
    auto dateHeight = measureText(dateControl, nameWidth).bottom;

    auto contentRect = measureText(contentControl, contentWidth);

    // spacing between account info and content
    int contentPadding = 8;

    // calc total height
    height = displayNameHeight + handleHeight + dateHeight + contentRect.bottom + contentPadding + margin;
    
    // resize ourself
    SetWindowPos(windowHandle, nullptr, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER);

    // reposition children
    int nameX = margin + avatarSize + avatarPadding;
    int y = margin;
    SetWindowPos(avatarControl     , nullptr, margin, y, 0           , 0         , SWP_NOZORDER | SWP_NOSIZE);
    SetWindowPos(displayNameControl, nullptr, nameX , y, nameWidth   , dateHeight, SWP_NOZORDER);
    y += displayNameHeight;
    SetWindowPos(handleControl     , nullptr, nameX , y, nameWidth   , dateHeight, SWP_NOZORDER);
    y += handleHeight;
    SetWindowPos(dateControl       , nullptr, nameX , y, nameWidth   , dateHeight, SWP_NOZORDER);
    y += dateHeight + contentPadding;
    SetWindowPos(contentControl    , nullptr, margin, y, contentWidth, contentRect.bottom, SWP_NOZORDER);

    // force redraw
    InvalidateRect(windowHandle, nullptr, TRUE);
}

LRESULT StatusControl::staticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // route to control instance through userdata
    StatusControl *window = nullptr;

    if(msg == WM_CREATE)
    {
        window = reinterpret_cast<StatusControl *>(reinterpret_cast<LPCREATESTRUCT>(lParam)->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
    }
    else
    {
        window = reinterpret_cast<StatusControl *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
        if(!window)
            return DefWindowProc(hwnd, msg, wParam, lParam);
    }

    return window->wndProc(hwnd, msg, wParam, lParam);
}

LRESULT StatusControl::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch(msg)
    {
        default:
            return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

void StatusControl::convertStatusContent()
{
    // parse content from HTML
    HTMLParser parser;
    auto contentTextW = parser.parseToText(status.content);

    // no "unicode" api so convert text back
    int len = WideCharToMultiByte(CP_ACP, 0, contentTextW.c_str(), -1, nullptr, 0, nullptr, nullptr);
    contentText.resize(len);
    WideCharToMultiByte(CP_ACP, 0, contentTextW.c_str(), -1, contentText.data(), len, nullptr, nullptr);

    // remove the null
    contentText.pop_back();
}

void StatusControl::getAccountInfo()
{
    auto account = api.getAccount(status.accountId);
    if(!account)
    {
        accountHandle = accountDisplayName = "unknown";
        return;
    }

    ImageLoader loader;

    accountHandle = "@" + account->acct;
    accountDisplayName = account->displayName;
    avatarBitmap = loader.loadScaledBitmap(account->avatarStatic, 40, 40);
}