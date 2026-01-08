#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "https.h"

class MastodonAPI final
{
public:
    ~MastodonAPI();

    bool setHost(const char *host, int port = 443);

    void setToken(std::string_view token);

    // should be more of an internal helper...
    nlohmann::json jsonGet(const char *path);

    int getStatusCode() const {return status;}

private:
    static void staticHeaderCallback(HTTPSClient *, const char *key, const char *value, void *userData);
    static void staticDataCallback(HTTPSClient *, const char *data, size_t len, void *userData);

    void headerCallback(const char *key, const char *value);
    void dataCallback(const char *data, size_t len);

    HTTPSClient *client = nullptr;
    std::string token;

    // request buffer
    std::vector<char> responseData;
    int status;
};