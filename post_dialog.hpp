#pragma once

#include <string>

#include <windows.h>

class PostDialog final
{
public:
    PostDialog(HWND parent);

    int show();

    const std::string &getText() const {return text;}

private:
    static BOOL CALLBACK staticDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    BOOL dlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    HWND parentHandle;
    HWND windowHandle;

    std::string text;
};