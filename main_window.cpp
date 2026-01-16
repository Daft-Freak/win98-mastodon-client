#include "main_window.hpp"

#include "app.hpp"
#include "post_dialog.hpp"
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
    windowHandle = CreateWindowEx(0, className, "Window", WS_OVERLAPPEDWINDOW | WS_VSCROLL, CW_USEDEFAULT, CW_USEDEFAULT, 400, 300, nullptr, nullptr, instHandle, nullptr);

    if(!windowHandle)
    {
        MessageBox(NULL, "CreateWindowEx Failed!", "Error!", MB_ICONEXCLAMATION | MB_OK);
        ExitProcess(1);
    }

    // calc scroll line size from font
    TEXTMETRIC metric;
    auto dc = GetDC(windowHandle);
    GetTextMetrics(dc, &metric);
    ReleaseDC(windowHandle, dc);

    scrollLineSize = metric.tmHeight + metric.tmExternalLeading;

    // read config file
    loadConfig();

    // display home timeline
    auto timeline = api.getHomeTimeline();
    createStatusControls(timeline);
}

MainWindow::~MainWindow()
{
    for(auto &control : statusControls)
        delete control;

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

                case ID_TIMELINE_HOME:
                    createStatusControls(api.getHomeTimeline());
                    break;
                
                case ID_TIMELINE_LOCAL:
                    createStatusControls(api.getPublicTimeline(MastodonAPI::PublicTimeline::Local));
                    break;

                case ID_TIMELINE_REMOTE:
                    createStatusControls(api.getPublicTimeline(MastodonAPI::PublicTimeline::Remote));
                    break;

                case ID_TIMELINE_ALL:
                    createStatusControls(api.getPublicTimeline(MastodonAPI::PublicTimeline::All));
                    break;

                case ID_STATUS_NEW:
                {
                    PostDialog postDialog(windowHandle);

                    if(postDialog.show() == IDOK)
                        api.createStatus(postDialog.getText());
                    break;
                }

                case ID_HELP_ABOUT:
                    MessageBox(hwnd, "A program!", "About", MB_ICONINFORMATION | MB_OK);
                    break;
            }
            break;
        }

        case WM_DESTROY:
            PostQuitMessage(0);
            break;

        case WM_MOUSEWHEEL:
        {
            auto delta = GET_WHEEL_DELTA_WPARAM(wParam);

            SCROLLINFO si;
            si.cbSize = sizeof(si);
            si.fMask = SIF_POS;
            GetScrollInfo(hwnd, SB_VERT, &si);

            si.nPos -= delta * scrollLineSize / WHEEL_DELTA;
            updateScrollPos(si.nPos);
            break;
        }

        case WM_SIZE:
        {
            UINT width = LOWORD(lParam);
            UINT height = HIWORD(lParam);
            unsigned totalStatusHeight = 0;

            // get scroll pos to adjust positions
            SCROLLINFO si;
            si.cbSize = sizeof(si);
            si.fMask = SIF_POS;
            GetScrollInfo(windowHandle, SB_VERT, &si);
            
            // resize and position all statuses
            // also calculate total height while doing this
            for(auto &control : statusControls)
            {
                control->setPosition(0, totalStatusHeight - si.nPos);
                control->setWidth(width);
                totalStatusHeight += control->getHeight();
            }

            // update scroll range
            si.fMask = SIF_PAGE | SIF_RANGE;
            si.nPage = height;
            si.nMin = 0;
            si.nMax = totalStatusHeight;
            
            SetScrollInfo(hwnd, SB_VERT, &si, TRUE);

            break;
        }

        case WM_VSCROLL:
        {
            // get all scroll info
            SCROLLINFO si;
            si.cbSize = sizeof(si);
            si.fMask = SIF_ALL;
            GetScrollInfo(hwnd, SB_VERT, &si);

            int origPos = si.nPos;

            // scroll requests...
            switch(LOWORD(wParam))
            {
                // lines
                case SB_LINEUP:
                    si.nPos -= scrollLineSize;
                    break;

                case SB_LINEDOWN:
                    si.nPos += scrollLineSize;
                    break;

                // pages
                case SB_PAGEUP:
                    si.nPos -= si.nPage;
                    break;

                case SB_PAGEDOWN:
                    si.nPos += si.nPage;
                    break;

                // thumb
                case SB_THUMBTRACK:
                    si.nPos = si.nTrackPos;
                    break;
            }

            // update pos
            updateScrollPos(si.nPos);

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

void MainWindow::updateScrollPos(int newPos)
{
    SCROLLINFO si;
    si.cbSize = sizeof(si);
    si.fMask = SIF_POS;

    // get current pos
    GetScrollInfo(windowHandle, SB_VERT, &si);

    int origPos = si.nPos;

    // set new pos, then read back
    si.nPos = newPos;

    SetScrollInfo(windowHandle, SB_VERT, &si, TRUE);
    GetScrollInfo(windowHandle, SB_VERT, &si);

    // do scroll if pos changed
    if(si.nPos != origPos)
    {
        ScrollWindow(windowHandle, 0, origPos - si.nPos, nullptr, nullptr);
        UpdateWindow(windowHandle);
    }
}

void MainWindow::createStatusControls(const std::vector<MastodonAPI::Status> &timeline)
{
    // get client rect to calc initial size
    RECT r;
    GetClientRect(windowHandle, &r);

    // destroy old controls
    for(auto &control : statusControls)
        delete control;

    statusControls.clear();

    // create the new controls
    int y = 0;
    for(auto &status : timeline)
    {
        statusControls.push_back(new StatusControl(api, imageLoader, status, windowHandle, r.left, y, r.right - r.left));
        y += statusControls.back()->getHeight();
    }

    // reset scroll
    SCROLLINFO si;
    si.cbSize = sizeof(si);
    si.fMask = SIF_POS | SIF_RANGE;
    si.nPos = 0;
    si.nMin = 0;
    si.nMax = y;

    SetScrollInfo(windowHandle, SB_VERT, &si, TRUE);
}