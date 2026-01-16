#include "post_dialog.hpp"

#include "app.hpp"
#include "resource.h"

PostDialog::PostDialog(HWND parent) : parentHandle(parent)
{
}

int PostDialog::show()
{
    auto instHandle = App::get()->getInstanceHandle();
    return DialogBoxParam(instHandle, MAKEINTRESOURCE(IDD_NEW_STATUS), parentHandle, staticDlgProc, (LPARAM)this);
}

BOOL PostDialog::staticDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // route to control instance through userdata
    PostDialog *window = nullptr;

    if(msg == WM_INITDIALOG)
    {
        window = reinterpret_cast<PostDialog *>(lParam);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
    }
    else
    {
        window = reinterpret_cast<PostDialog *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
        if(!window)
            return FALSE;
    }

    return window->dlgProc(hwnd, msg, wParam, lParam);
}

BOOL PostDialog::dlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch(msg)
    {
        case WM_INITDIALOG:
        {
            windowHandle = hwnd;

            return TRUE;
        }

        case WM_COMMAND:
        {
            switch(LOWORD(wParam))
            {
                case IDOK:
                {
                    auto editWnd = GetDlgItem(hwnd, IDC_POST_EDIT);
                    int len = GetWindowTextLength(editWnd) + 1;
                    text.resize(len);
                    GetWindowText(editWnd, text.data(), len);

                    EndDialog(hwnd, IDOK);
                    break;
                }
                case IDCANCEL:
                    EndDialog(hwnd, IDCANCEL);
                    break;
            }
            break;
        }
        default:
            return FALSE;
    }
    return TRUE;
}
