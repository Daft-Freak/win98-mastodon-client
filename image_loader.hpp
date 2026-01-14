#pragma once

#include <string>
#include <vector>

#include <olectl.h>

#include "https.h"

class ImageLoader final
{
public:
    ~ImageLoader();

    IPicture *load(std::string_view url);

    HBITMAP loadScaledBitmap(std::string_view url, int w, int h);

private:
    static void staticHeaderCallback(HTTPSClient *, const char *key, const char *value, void *userData);
    static void staticDataCallback(HTTPSClient *, const char *data, size_t len, void *userData);

    static bool initGDIPlus();

    void headerCallback(const char *key, const char *value);
    void dataCallback(const char *data, size_t len);

    static HMODULE gdiPlusModule;
    // not using real types to avoid pulling the header in here
    static FARPROC GdiplusStartup;
    static FARPROC GdipCreateBitmapFromStream;
    static FARPROC GdipCreateHBITMAPFromBitmap;
    static FARPROC GdipDisposeImage;

    HTTPSClient *client = nullptr;
    std::string token;

    // request buffer
    std::vector<char> responseData;
    IStream *stream;
    int status;
};