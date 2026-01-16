#include "status_control.hpp"

#include "app.hpp"
#include "html_parser.hpp"
#include "image_loader.hpp"
#include "post_dialog.hpp"

#define IDC_DISPLAY_NAME_STATIC 101
#define IDC_HANDLE_STATIC       102
#define IDC_DATE_STATIC         103
#define IDC_CONTENT_STATIC      104
#define IDC_AVATAR_STATIC       105
#define IDC_REPLY_BUTTON        106

bool StatusControl::classRegistered = false;

HFONT StatusControl::defaultFont = nullptr;
HFONT StatusControl::boldFont = nullptr;

StatusControl::StatusControl(MastodonAPI &api, ImageLoader &imageLoader, const MastodonAPI::Status &status, HWND parent, int x, int y, int width) : api(api), imageLoader(imageLoader), status(status)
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
    loadMediaImage();

    // all the text
    displayNameControl = CreateWindow("STATIC", accountDisplayName.c_str(), WS_CHILD | WS_VISIBLE, 0, 0, 150, 20, windowHandle, (HMENU)IDC_DISPLAY_NAME_STATIC, instHandle, nullptr);
    handleControl      = CreateWindow("STATIC", accountHandle.c_str()     , WS_CHILD | WS_VISIBLE, 0, 0, 150, 20, windowHandle, (HMENU)IDC_HANDLE_STATIC      , instHandle, nullptr);
    dateControl        = CreateWindow("STATIC", dateTime.c_str()          , WS_CHILD | WS_VISIBLE, 0, 0, 150, 20, windowHandle, (HMENU)IDC_DATE_STATIC        , instHandle, nullptr);
    contentControl     = CreateWindow("STATIC", contentText.c_str()       , WS_CHILD | WS_VISIBLE, 0, 0, 150, 20, windowHandle, (HMENU)IDC_CONTENT_STATIC     , instHandle, nullptr);

    // avatar
    avatarControl      = CreateWindow("STATIC", "avatar", WS_CHILD | WS_VISIBLE | SS_BITMAP, 0, 0, 40, 40, windowHandle, (HMENU)IDC_AVATAR_STATIC, instHandle, nullptr);
    SendDlgItemMessage(windowHandle, IDC_AVATAR_STATIC, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)avatarBitmap);

    CreateWindow("BUTTON", "Reply", WS_CHILD | WS_VISIBLE, 0, 0, 50, 25, windowHandle, (HMENU)IDC_REPLY_BUTTON, instHandle, nullptr);

    // create fonts if not already there
    // FIXME: another thing we technically leak...
    if(!defaultFont)
    {
        NONCLIENTMETRICS ncMetrics;
        ncMetrics.cbSize = sizeof(NONCLIENTMETRICS);
        SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICS), &ncMetrics, 0 );
        defaultFont = CreateFontIndirect(&ncMetrics.lfMessageFont);

        // create bold font
        auto logFont = ncMetrics.lfMessageFont;
        logFont.lfWeight = FW_BOLD;
        boldFont = CreateFontIndirect(&logFont);
    }

    // set fonts
    SendDlgItemMessage(windowHandle, IDC_DISPLAY_NAME_STATIC, WM_SETFONT, (WPARAM)boldFont   , TRUE);
    SendDlgItemMessage(windowHandle, IDC_HANDLE_STATIC      , WM_SETFONT, (WPARAM)defaultFont, TRUE);
    SendDlgItemMessage(windowHandle, IDC_DATE_STATIC        , WM_SETFONT, (WPARAM)defaultFont, TRUE);
    SendDlgItemMessage(windowHandle, IDC_CONTENT_STATIC     , WM_SETFONT, (WPARAM)defaultFont, TRUE);

    // set width to calculate layout
    setWidth(width);
}

StatusControl::~StatusControl()
{
    if(image)
        image->Release();

    if(avatarBitmap)
        DeleteObject(avatarBitmap);

    if(windowHandle)
    {
        DestroyWindow(displayNameControl);
        DestroyWindow(handleControl);
        DestroyWindow(dateControl);
        DestroyWindow(contentControl);
        DestroyWindow(avatarControl);

        DestroyWindow(windowHandle);
    }
}

void StatusControl::setWidth(int width)
{
    auto measureText = [](HWND window, int width, HFONT font = defaultFont)
    {
        // get window text
        std::string text;
        text.resize(GetWindowTextLength(window) + 1);
        GetWindowText(window, text.data(), text.length());

        // draw text using the window's DC
        // use DT_CALCRECT to not actually draw it
        auto dc = GetDC(window);
        auto oldFont = SelectObject(dc, font);
        RECT r = {};
        r.right = width;
        DrawText(dc, text.c_str(), text.size(), &r, DT_CALCRECT | DT_WORDBREAK | DT_LEFT);
        
        SelectObject(dc, oldFont);
        ReleaseDC(window, dc);

        return r;
    };

    int margin = 8;
    int avatarSize = 40;
    int avatarPadding = 8;
    int buttonMarginTop = 5;

    int contentWidth = width - margin * 2;
    int nameWidth = contentWidth - (avatarSize + avatarPadding);

    // update image size if needed
    if(image)
    {
        const int maxHeight = 300; // this is half of my display...

        // get values for unit conversion
        auto dc = GetDC(windowHandle);
        auto logPixelsX = GetDeviceCaps(dc, LOGPIXELSX);
        auto logPixelsY = GetDeviceCaps(dc, LOGPIXELSY);
        ReleaseDC(windowHandle, dc);

        // get image size in pixels
        OLE_XSIZE_HIMETRIC w, h;
        image->get_Width(&w);
        image->get_Height(&h);
        imageWidth = MulDiv(w, logPixelsX, 2540);
        imageHeight = MulDiv(h, logPixelsY, 2540);

        // clamp to post width
        if(imageWidth > contentWidth)
        {
            imageHeight = contentWidth * imageHeight / imageWidth;
            imageWidth = contentWidth;
        }

        // limit height
        if(imageHeight > maxHeight)
        {
            imageWidth = maxHeight * imageWidth / imageHeight;
            imageHeight = maxHeight;
        }
    }

    // measure size of text
    auto displayNameHeight = measureText(displayNameControl, nameWidth, boldFont).bottom;
    auto handleHeight = measureText(handleControl, nameWidth).bottom;
    auto dateHeight = measureText(dateControl, nameWidth).bottom;

    auto contentRect = measureText(contentControl, contentWidth);

    // spacing between account info and content
    int contentPadding = 8;

    // calc total height
    height = displayNameHeight
           + handleHeight
           + dateHeight
           + contentRect.bottom
           + contentPadding
           + margin * 2
           + 30 /*buttons*/; 

    // add extra padding between text and image
    if(image)
        height += imageHeight + margin;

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
    y += contentRect.bottom;

    if(image)
    {
        y += margin;

        // save image pos for paint
        imageX = margin + (contentWidth - imageWidth) / 2;
        imageY = y;

        y += imageHeight;
    }

    y += buttonMarginTop;

    // buttons
    auto buttonHandle = GetDlgItem(windowHandle, IDC_REPLY_BUTTON);
    SetWindowPos(buttonHandle, nullptr, margin, y, 0, 0, SWP_NOZORDER | SWP_NOSIZE);

    // force redraw
    InvalidateRect(windowHandle, nullptr, TRUE);
}

void StatusControl::setPosition(int x, int y)
{
    SetWindowPos(windowHandle, nullptr, x, y, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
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
        case WM_COMMAND:
        {
            switch(LOWORD(wParam))
            {
                case IDC_REPLY_BUTTON:
                {
                    PostDialog dialog(windowHandle);
                    if(dialog.show() == IDOK)
                        api.createStatus(dialog.getText(), status.id);
                    break;
                }
            }
            break;
        }

        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            auto dc = BeginPaint(hwnd, &ps);

            // render image
            if(image)
            {
                SetStretchBltMode(dc, HALFTONE);
                SetBrushOrgEx(dc, 0, 0, nullptr);

                OLE_XSIZE_HIMETRIC srcW, srcH;
                image->get_Width(&srcW);
                image->get_Height(&srcH);
                // need to flip vertically
                image->Render(dc, imageX, imageY, imageWidth, imageHeight, 0, srcH, srcW, -srcH, nullptr);
            }

            EndPaint(hwnd, &ps);
        }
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

    // trim final newlines
    while(!contentText.empty() && contentText.back() == '\n')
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

    accountHandle = "@" + account->acct;
    accountDisplayName = account->displayName;
    avatarBitmap = imageLoader.loadScaledBitmap(account->avatarStatic, 40, 40);
}

void StatusControl::loadMediaImage()
{
    if(!status.mediaAttachments.empty() && status.mediaAttachments.front().type == MastodonAPI::MediaAttachmentType::Image)
    {
        auto &firstImage = status.mediaAttachments.front();

        image = imageLoader.load(firstImage.previewUrl);
    }
}