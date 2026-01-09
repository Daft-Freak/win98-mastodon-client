#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "https.h"

#include "timestamp.hpp"

class MastodonAPI final
{
public:
    enum class StatusVisibility
    {
        Public,
        Unlisted,
        Private,
        Direct,
    };

    enum StatusFlags
    {
        Status_Sensitive  = 1 << 0,
        
        // require authed user
        Status_Favourited = 1 << 1,
        Status_Reblogged  = 1 << 2,
        Status_Muted      = 1 << 3,
        Status_Bookmarked = 1 << 4,
        Status_Pinned     = 1 << 5,
    };

    struct Status
    {
        std::string id;
        std::string uri;
        Timestamp createdAt;
        std::string accountId;
        std::string content;
        StatusVisibility visibility;
        std::string spoilerText;
        // mediaAttachments
        // application (optional)
        // mentions
        // tags
        // emojis
        int reblogsCount;
        int favouritesCount;
        int quotesCount;
        int repliesCount;
        // url (nullable)
        // in_reply_to_id (nullable)
        // in_reply_to_account_id (nullable)
        // reblog (nullable)
        // poll (nullable)
        // card (nullable)
        // language (nullable)
        // text (nullable)
        // editedAt (nullable)
        // quote (nullable)
        // quoteApproval
        // filtered (optional)

        int flags; // combining bool fields (sensitive, favourited, reblogged, muted, bookmarked, pinned)
    };

    ~MastodonAPI();

    bool setHost(const char *host, int port = 443);

    void setToken(std::string_view token);

    // api methods
    std::optional<Status> getStatus(std::string_view id);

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