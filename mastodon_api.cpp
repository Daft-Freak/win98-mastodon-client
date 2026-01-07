#include "mastodon_api.hpp"

using json = nlohmann::json;

MastodonAPI::~MastodonAPI()
{
    if(client)
    {
        HTTPSClient_close(client);
        HTTPSClient_destroy(client);
    }
}

bool MastodonAPI::setHost(const char *host, int port)
{
    // if client already exists make sure the connection isn't open
    if(client)
    {
        HTTPSClient_close(client);
    }
    else
    {
        // otherwise create a new client
        client = HTTPSClient_create();
        if(!client)
            return false;

        // setup callbacks
        HTTPSClient_setCallbackUserData(client, this);
        HTTPSClient_setHeaderCallback(client, MastodonAPI::staticHeaderCallback);
        HTTPSClient_setDataCallback(client, MastodonAPI::staticDataCallback);
    }

    return HTTPSClient_open(client, host, port);
}

void MastodonAPI::setToken(std::string_view token)
{
    this->token = token;
}

json MastodonAPI::jsonGet(const char *path)
{
    // prepare auth header
    char headers[512];
    if(token.empty())
        headers[0] = 0;
    else
        snprintf(headers, sizeof(headers), "Authorization: Bearer %s\r\n", token.c_str());

    // make request
    if(!HTTPSClient_get(client, path, headers))
        return json::value_t::discarded;

    // store status for later
    status = HTTPSClient_getStatus(client);

    // parse json
    auto ret = json::parse(responseData, nullptr, false);

    // clear buffer now that we've parsed it
    responseData = {};

    return ret;
}

// forward to class
void MastodonAPI::staticHeaderCallback(HTTPSClient *, const char *key, const char *value, void *userData)
{
    reinterpret_cast<MastodonAPI *>(userData)->headerCallback(key, value);
}

void MastodonAPI::staticDataCallback(HTTPSClient *, const char *data, size_t len, void *userData)
{
    reinterpret_cast<MastodonAPI *>(userData)->dataCallback(data, len);
}

void MastodonAPI::headerCallback(const char *key, const char *value)
{
    if(std::string_view(key) == "content-length")
    {
        // pre-allocate buffer if we know the size
        int length = std::atoi(value);
        responseData.reserve(length);
    }
}

void MastodonAPI::dataCallback(const char *data, size_t len)
{
    // copy data to buffer
    auto off = responseData.size();
    responseData.resize(responseData.size() + len);
    memcpy(responseData.data() + off, data, len);
}
