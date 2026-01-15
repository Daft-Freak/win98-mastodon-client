#pragma once

#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _WIN32
#ifdef BUILDING_LIB
#define LIB_FUNC __declspec(dllexport)
#else
#define LIB_FUNC __declspec(dllimport)
#endif
#else
#define LIB_FUNC
#endif

typedef struct HTTPSClient HTTPSClient;

typedef void (*HTTPSHeaderCallback)(HTTPSClient *client, const char *key, const char *value, void *userData);
typedef void (*HTTPSDataCallback)(HTTPSClient *client, const char *data, size_t len, void *userData);

LIB_FUNC HTTPSClient *HTTPSClient_create();
LIB_FUNC void HTTPSClient_destroy(HTTPSClient *client);

LIB_FUNC bool HTTPSClient_open(HTTPSClient *client, const char *host, int port);
LIB_FUNC bool HTTPSClient_close(HTTPSClient *client);

LIB_FUNC void HTTPSClient_setCallbackUserData(HTTPSClient *client, void *userData);
LIB_FUNC void HTTPSClient_setHeaderCallback(HTTPSClient *client, HTTPSHeaderCallback cb);
LIB_FUNC void HTTPSClient_setDataCallback(HTTPSClient *client, HTTPSDataCallback cb);

LIB_FUNC bool HTTPSClient_get(HTTPSClient *client, const char *path, const char *headers);
LIB_FUNC bool HTTPSClient_post(HTTPSClient *client, const char *path, const char *headers, const void *data, size_t dataSize);

LIB_FUNC int HTTPSClient_getStatus(HTTPSClient *client);

#ifdef __cplusplus
}
#endif