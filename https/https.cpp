#include <algorithm>
#include <charconv>
#include <string>

#include "mbedtls/net_sockets.h"
#include "mbedtls/ssl.h"
#include "mbedtls/private/entropy.h"
#include "mbedtls/private/ctr_drbg.h"
#include "mbedtls/error.h"

#include "https.h"

// older entropy source
#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>

#include "psa/crypto_driver_random.h"

extern "C"
int mbedtls_platform_get_entropy(psa_driver_get_entropy_flags_t flags,
                                 size_t *estimate_bits,
                                 unsigned char *output, size_t output_size)
{
    HCRYPTPROV provider;

    /* We don't implement any flags yet. */
    if(flags != 0)
        return PSA_ERROR_NOT_SUPPORTED;

    if(CryptAcquireContext(&provider, NULL, NULL,
                              PROV_RSA_FULL, CRYPT_VERIFYCONTEXT) == FALSE)
    {
        return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    }

    if(CryptGenRandom(provider, (DWORD) output_size, output) == FALSE)
    {
        CryptReleaseContext(provider, 0);
        return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    }

    CryptReleaseContext(provider, 0);
    *estimate_bits = 8 * output_size;

    return 0;
}
#endif

enum class ParseState
{
    Status,
    Headers,
    Data
};

struct HTTPSClient final
{
    ~HTTPSClient();

    bool init();

    bool open(const char *host, int port);
    bool close();

    void setCallbackUserData(void *userData);
    void setHeaderCallback(HTTPSHeaderCallback cb);
    void setDataCallback(HTTPSDataCallback cb);

    bool get(const char *path, const char *headers);
    bool post(const char *path, const char *headers, const void *data, size_t dataSize);

    int getStatus() const {return status;}

private:
    bool parse(const char *data, size_t len);

    bool openConnection();

    bool makeRequest(const char *method, const char *path, const char *headers, const void *data, size_t dataSize);

    mbedtls_net_context net;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config config;
    mbedtls_x509_crt cacert;
    mbedtls_ctr_drbg_context ctrDrbg;
    mbedtls_entropy_context entropy;

    std::string host;
    int port;

    // callbacks
    void *userData = nullptr;
    HTTPSHeaderCallback headerCb = nullptr;
    HTTPSDataCallback dataCb = nullptr;

    // response parsing
    ParseState parseState = ParseState::Status;
    int status = 0;
    int contentLength = -1;
    size_t contentRead = 0;

    // for parsing large headers
    char headerBuf[4098];
    size_t headerBufOffset = 0;
};

HTTPSClient::~HTTPSClient()
{
    mbedtls_net_free(&net);
    mbedtls_x509_crt_free(&cacert);
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&config);
    mbedtls_ctr_drbg_free(&ctrDrbg);
    mbedtls_entropy_free(&entropy);
}

bool HTTPSClient::init()
{
    // mbedtls init
    mbedtls_net_init(&net);
    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&config);
    mbedtls_x509_crt_init(&cacert);
    mbedtls_ctr_drbg_init(&ctrDrbg);
    mbedtls_entropy_init(&entropy);

    psa_status_t status = psa_crypto_init();
    if(status != PSA_SUCCESS)
    {
        printf("psa_crypto_init failed, status: %i\n", int(status));
        return false;
    }

    int ret = mbedtls_ctr_drbg_seed(&ctrDrbg, mbedtls_entropy_func, &entropy, nullptr, 0);
    if(ret != 0)
    {
        printf("mbedtls_ctr_drbg_seed failed, status: %i\n", ret);
        return false;
    }

    // ssl setup
    ret = mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
    if(ret != 0)
    {
        printf("mbedtls_ssl_config_defaults failed, status: %i\n", ret);
        return false;
    }

    // TODO: verify for actual security?
    mbedtls_ssl_conf_authmode(&config, MBEDTLS_SSL_VERIFY_OPTIONAL);
    mbedtls_ssl_conf_ca_chain(&config, &cacert, nullptr);

    ret = mbedtls_ssl_setup(&ssl, &config);
    if(ret != 0)
    {
        printf("mbedtls_ssl_setup failed, status: %i\n", ret);
        return false;
    }

    // set io
    mbedtls_ssl_set_bio(&ssl, &net, mbedtls_net_send, mbedtls_net_recv, nullptr);

    return true;
}

bool HTTPSClient::open(const char *host, int port)
{
    if(!this->host.empty())
        return false;

    // set hostname
    int ret = mbedtls_ssl_set_hostname(&ssl, host);
    if(ret != 0)
    {
        printf("mbedtls_ssl_set_hostname failed, status: %i\n", ret);
        return false;
    }

    this->host = host;
    this->port = port;

    // connect
    return openConnection();
}

bool HTTPSClient::close()
{
    if(host.empty())
        return false;

    host = "";
    port = 0;

    mbedtls_ssl_close_notify(&ssl);
    mbedtls_net_close(&net);

    return true;
}

void HTTPSClient::setCallbackUserData(void *userData)
{
    this->userData = userData;
}

void HTTPSClient::setHeaderCallback(HTTPSHeaderCallback cb)
{
    headerCb = cb;
}

void HTTPSClient::setDataCallback(HTTPSDataCallback cb)
{
    dataCb = cb;
}

bool HTTPSClient::get(const char *path, const char *headers)
{
    return makeRequest("GET", path, headers, nullptr, 0);
}

bool HTTPSClient::post(const char *path, const char *headers, const void *data, size_t dataSize)
{
    return makeRequest("POST", path, headers, data, dataSize);
}

bool HTTPSClient::parse(const char *data, size_t len)
{
    // pass data to callback
    if(parseState == ParseState::Data)
    {
        if(dataCb)
            dataCb(this, data, len, userData);

        contentRead += len;

        return true;
    }

    // parse header lines
    size_t offset = 0;

    while(true)
    {
        std::string_view str(data + offset, len - offset);

        auto lineEnd = str.find_first_of('\r');

        if(lineEnd == std::string_view::npos)
            break;

        auto line = str.substr(0, lineEnd);
        offset += lineEnd + 2;

        if(headerBufOffset > 0)
        {
            // need to prepend buffered data
            size_t totalSize = headerBufOffset + line.size();
            if(totalSize + line.size() > sizeof(headerBuf))
            {
                // unless the whole thing is too big...
                printf("discarding large header! (%u bytes)\n", totalSize);
                headerBufOffset = 0;
                continue;
            }

            memcpy(headerBuf + headerBufOffset, line.data(), line.size());

            line = std::string_view(headerBuf, totalSize);
            headerBufOffset = 0;
        }

        // end of headers (blank line/"\r\n\r\n")
        if(line.empty())
        {
            parseState = ParseState::Data;

            if(dataCb)
                dataCb(this, data + offset, len - offset, userData);

            contentRead += len - offset;
            return true;
        }

        // parse status
        if(parseState == ParseState::Status)
        {
            if(line.compare(0, 6, "HTTP/1") != 0)
                return false;

            auto space = line.find_first_of(' ');

            if(space == std::string_view::npos)
                return false;

            auto result = std::from_chars(line.data() + space + 1, line.data() + line.size(), status);

            if(result.ec != std::errc{})
                return false;

            parseState = ParseState::Headers;
        }
        else
        {
            // parse header
            auto colon = line.find_first_of(':');

            if(colon == std::string_view::npos)
            {
                printf("bad header %.*s\n", line.size(), line.data());

                return false;
            }
            auto key = line.substr(0, colon);
            auto value = line.substr(colon + 1);

            // trim whitespace
            while(!value.empty() && value.front() == ' ')
                value.remove_prefix(1);

            // have to copy to add terminators for callback...
            std::string keyCopy(key), valueCopy(value);

            // lowercase key
            std::transform(keyCopy.begin(), keyCopy.end(), keyCopy.begin(), ::tolower);

            // parse headers we need to know about
            if(keyCopy == "content-length")
                std::from_chars(value.data(), value.data() + value.size(), contentLength);

            // pass to callback
            if(headerCb)
                headerCb(this, keyCopy.c_str(), valueCopy.c_str(), userData);
        }
    }

    // copy any remaining header data to buffer
    if(offset < len)
    {
        auto remainingLen = len - offset;

        auto copy = std::min(sizeof(headerBuf) - headerBufOffset, remainingLen);
        memcpy(headerBuf + headerBufOffset, data + offset, copy);

        headerBufOffset += remainingLen;
    }

    return true;
}

bool HTTPSClient::openConnection()
{
    // open conenction
    char portStr[10];
    snprintf(portStr, sizeof(portStr), "%i", port);

    int ret = mbedtls_net_connect(&net, host.c_str(), portStr, MBEDTLS_NET_PROTO_TCP);
    if(ret != 0)
    {
        printf("mbedtls_net_connect failed, status: %i\n", ret);
        return false;
    }

    // reset SSL session
    mbedtls_ssl_session_reset(&ssl);

    // handshake
    while((ret = mbedtls_ssl_handshake(&ssl)) != 0)
    {
        if(ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE)
        {
            printf("mbedtls_ssl_handshake failed, status: %i\n", ret);
            return false;
        }
    }

    return true;
}

bool HTTPSClient::makeRequest(const char *method, const char *path, const char *headers, const void *data, size_t dataSize)
{
    // build request
    char buf[1024];
    int len = snprintf(buf, sizeof(buf), "%s %s HTTP/1.1\r\nHost: %s\r\n%s\r\n",
        method,
        path,
        host.c_str(),
        headers
    );

    int ret;

    // write request
    while((ret = mbedtls_ssl_write(&ssl, (unsigned char *)buf, len)) <= 0)
    {
        if(ret == MBEDTLS_ERR_NET_CONN_RESET || ret == MBEDTLS_ERR_NET_INVALID_CONTEXT)
        {
            // attempt to re-establish connection and try again
            if(openConnection())
                continue;
        }

        if(ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE)
        {
            printf("mbedtls_ssl_write failed, status: %i\n", ret);
            return false;
        }
    }

    // write data
    if(data)
    {
        while((ret = mbedtls_ssl_write(&ssl, (const unsigned char *)data, dataSize)) <= 0)
        {
            if(ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE)
            {
                printf("mbedtls_ssl_write failed, status: %i\n", ret);
                return false;
            }
        }
    }

    // reset state
    parseState = ParseState::Status;
    status = 0;
    contentLength = -1;
    contentRead = 0;
    headerBufOffset = 0;

    // read response
    do
    {
        len = sizeof(buf);
        ret = mbedtls_ssl_read(&ssl, (unsigned char *)buf, len);

        // not errors
        if(ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE || ret == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET)
            continue;

        // server closed connection
        if(ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY)
            break;

        if(ret < 0)
        {
            printf("mbedtls_ssl_read failed, status: %i\n", ret);
            break;
        }

        // EOF
        if(ret == 0)
            break;

        if(!parse(buf, ret))
            break;

        // entire response is done, connection may be being kept alive
        if(contentLength != -1 && contentRead == contentLength)
            return true;

    }
    while(true);

    // close if peer is going to anyway
    // TODO: also check connection header?
    if(ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY)
        mbedtls_net_close(&net);

    return ret == 0 || ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY;
}

// API wrappers
HTTPSClient *HTTPSClient_create()
{
    auto ret = new HTTPSClient;

    if(!ret->init())
    {
        delete ret;
        ret = nullptr;
    }

    return ret;
}

void HTTPSClient_destroy(HTTPSClient *client)
{
    delete client;
}

bool HTTPSClient_open(HTTPSClient *client, const char *host, int port)
{
    return client->open(host, port);
}

bool HTTPSClient_close(HTTPSClient *client)
{
    return client->close();
}

void HTTPSClient_setCallbackUserData(HTTPSClient *client, void *userData)
{
    client->setCallbackUserData(userData);
}

void HTTPSClient_setHeaderCallback(HTTPSClient *client, HTTPSHeaderCallback cb)
{
    client->setHeaderCallback(cb);
}

void HTTPSClient_setDataCallback(HTTPSClient *client, HTTPSDataCallback cb)
{
    client->setDataCallback(cb);
}

bool HTTPSClient_get(HTTPSClient *client, const char *path, const char *headers)
{
    return client->get(path, headers);
}

bool HTTPSClient_post(HTTPSClient *client, const char *path, const char *headers, const void *data, size_t dataSize)
{
    return client->post(path, headers, data, dataSize);
}

int HTTPSClient_getStatus(HTTPSClient *client)
{
    return client->getStatus();
}