#include <objidl.h>
#include <gdiplus.h>
#include <windows.h>
#include <wininet.h>

#include "image_loader.hpp"

using namespace Gdiplus;

using GdiplusStartupPtr = GpStatus (WINGDIPAPI *)(ULONG_PTR*, GDIPCONST GdiplusStartupInput*, GdiplusStartupOutput*);
using GdipCreateBitmapFromStreamPtr = GpStatus (WINGDIPAPI *)(IStream*,GpBitmap**);
using GdipCreateHBITMAPFromBitmapPtr = GpStatus (WINGDIPAPI *)(GpBitmap*,HBITMAP*,ARGB);
using GdipDisposeImagePtr = GpStatus (WINGDIPAPI *)(GpImage*);

HMODULE ImageLoader::gdiPlusModule = nullptr;
FARPROC ImageLoader::GdiplusStartup = nullptr;
FARPROC ImageLoader::GdipCreateBitmapFromStream = nullptr;
FARPROC ImageLoader::GdipCreateHBITMAPFromBitmap = nullptr;
FARPROC ImageLoader::GdipDisposeImage = nullptr;

ImageLoader::~ImageLoader()
{
    if(client)
    {
        HTTPSClient_close(client);
        HTTPSClient_destroy(client);
    }
}

IPicture *ImageLoader::load(std::string_view url)
{
    // make sure we have the HTTPS client
    if(!client)
    {
        // otherwise create a new client
        client = HTTPSClient_create();
        if(!client)
            return nullptr;

        // setup callbacks
        HTTPSClient_setCallbackUserData(client, this);
        HTTPSClient_setHeaderCallback(client, ImageLoader::staticHeaderCallback);
        HTTPSClient_setDataCallback(client, ImageLoader::staticDataCallback);
    }

    // "crack" url
    char hostName[100];
    std::vector<char> pathBuf(url.length()); // worst case size

    URL_COMPONENTS components = {};
    components.dwStructSize = sizeof(components);
    components.lpszHostName = hostName;
    components.dwHostNameLength = sizeof(hostName);
    components.lpszUrlPath = pathBuf.data();
    components.dwUrlPathLength = pathBuf.size();

    if(!InternetCrackUrl(url.data(), url.length(), 0, &components))
        return nullptr;

    // create stream for data
    if(!SUCCEEDED(CreateStreamOnHGlobal(nullptr, true, &stream)))
        return nullptr;

    // open connection
    if(lastHost != hostName)
    {
        printf("new conn...\n");
        HTTPSClient_close(client);
        if(!HTTPSClient_open(client, hostName, components.nPort))
            return nullptr;

        lastHost = hostName;
    }

    // get file
    bool ok = HTTPSClient_get(client, pathBuf.data(), "");

    if(!ok || HTTPSClient_getStatus(client) != 200)
        return nullptr;

    // get size
    ULARGE_INTEGER size;
    stream->Seek(LARGE_INTEGER{0}, STREAM_SEEK_CUR, &size);

    // return to start
    stream->Seek(LARGE_INTEGER{0}, STREAM_SEEK_SET, nullptr);

    // load image
    IPicture *ret;
    auto res = OleLoadPicture(stream, size.LowPart, FALSE, IID_IPicture, (LPVOID *)&ret);

    if(FAILED(res))
    {
        // gdiplus fallback
        if(initGDIPlus())
        {
            // load from stream
            GpBitmap *gpBitmap;
            auto status = ((GdipCreateBitmapFromStreamPtr)GdipCreateBitmapFromStream)(stream, &gpBitmap);
        
            if(status == GpStatus::Ok)
            {
                // convert to HBITMAP
                HBITMAP bitmap;
                ((GdipCreateHBITMAPFromBitmapPtr)GdipCreateHBITMAPFromBitmap)(gpBitmap, &bitmap, 0);

                // create IPicture
                PICTDESC desc;
                desc.cbSizeofstruct = sizeof(desc);
                desc.picType = PICTYPE_BITMAP;
                desc.bmp.hbitmap = bitmap;
                desc.bmp.hpal = nullptr;
                res = OleCreatePictureIndirect(&desc, IID_IPicture, TRUE, (LPVOID *)&ret);

                ((GdipDisposeImagePtr)GdipDisposeImage)(gpBitmap);
            }
        }
    }

    stream->Release();

    if(!SUCCEEDED(res))
        return nullptr;

    return ret;
}

HBITMAP ImageLoader::loadScaledBitmap(std::string_view url, int w, int h)
{
    auto pic = load(url);

    if(!pic)
        return nullptr;

    // make sure it's a bitmap
    SHORT type;
    pic->get_Type(&type);
    if(type != PICTYPE_BITMAP)
    {
        pic->Release();
        return nullptr;
    }

    // create DCs
    auto picDC = CreateCompatibleDC(nullptr);
    auto scaledPicDC = CreateCompatibleDC(nullptr);

    // get bitmap and select into dc
    OLE_HANDLE handle;
    pic->get_Handle(&handle);

    auto bitmap = reinterpret_cast<HBITMAP>(handle);
    auto oldBitmap = SelectObject(picDC, (HGDIOBJ)handle);

    // create new bitmap and select into dc
    auto scaledBitmap = CreateCompatibleBitmap(picDC, w, h);
    auto oldScaledBitmap = SelectObject(scaledPicDC, scaledBitmap);

    // get info
    BITMAP bmpInfo;
    GetObject(bitmap, sizeof(bmpInfo), &bmpInfo);

    // scale down
    SetStretchBltMode(scaledPicDC, HALFTONE);
    SetBrushOrgEx(scaledPicDC, 0, 0, nullptr);
    StretchBlt(scaledPicDC, 0, 0, w, h, picDC, 0, 0, bmpInfo.bmWidth, bmpInfo.bmHeight, SRCCOPY);

    SelectObject(picDC, oldBitmap);
    DeleteDC(picDC);
    SelectObject(scaledPicDC, oldScaledBitmap);
    DeleteDC(scaledPicDC);

    return scaledBitmap;
}

// forward to class
void ImageLoader::staticHeaderCallback(HTTPSClient *, const char *key, const char *value, void *userData)
{
    reinterpret_cast<ImageLoader *>(userData)->headerCallback(key, value);
}

void ImageLoader::staticDataCallback(HTTPSClient *, const char *data, size_t len, void *userData)
{
    reinterpret_cast<ImageLoader *>(userData)->dataCallback(data, len);
}

// load/startup gdiplus if available
// (not a system component on old enough windows)
bool ImageLoader::initGDIPlus()
{
    // already loaded
    if(gdiPlusModule)
        return true;

    // get module
    gdiPlusModule = LoadLibrary("gdiplus.dll");
    if(!gdiPlusModule)
        return false;

    // get functions
    GdiplusStartup = GetProcAddress(gdiPlusModule, "GdiplusStartup");
    GdipCreateBitmapFromStream = GetProcAddress(gdiPlusModule, "GdipCreateBitmapFromStream");
    GdipCreateHBITMAPFromBitmap = GetProcAddress(gdiPlusModule, "GdipCreateHBITMAPFromBitmap");
    GdipDisposeImage = GetProcAddress(gdiPlusModule, "GdipDisposeImage");

    if(!GdiplusStartup || !GdipCreateBitmapFromStream || !GdipCreateHBITMAPFromBitmap || !GdipDisposeImage)
    {
        FreeLibrary(gdiPlusModule);
        gdiPlusModule = nullptr;
        return false;
    }

    // startup
    GdiplusStartupInput input;
    ULONG_PTR token;

    if(((GdiplusStartupPtr)GdiplusStartup)(&token, &input, nullptr) != GpStatus::Ok)
    {
        FreeLibrary(gdiPlusModule);
        gdiPlusModule = nullptr;
        return false;
    }

    return true;
}

void ImageLoader::headerCallback(const char *key, const char *value)
{
    if(std::string_view(key) == "content-length")
    {
        // resize stream if we know the size
        int length = std::atoi(value);

        ULARGE_INTEGER large = {};
        large.LowPart = length;
        stream->SetSize(large);
    }
}

void ImageLoader::dataCallback(const char *data, size_t len)
{
    stream->Write(data, len, nullptr);
}
