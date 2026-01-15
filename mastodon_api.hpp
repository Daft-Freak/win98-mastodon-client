#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "https.h"

#include "timestamp.hpp"

class MastodonAPI final
{
public:
    enum class MediaAttachmentType
    {
        Unknown,
        Image,
        GIFV,
        Video,
        Audio,
    };

    enum class StatusVisibility
    {
        Public,
        Unlisted,
        Private,
        Direct,
    };

    enum class PublicTimeline
    {
        All,
        Local,
        Remote,
    };

    enum AccountFlags
    {
        Account_Locked          = 1 << 0,
        Account_Bot             = 1 << 1,
        Account_Group           = 1 << 2,
        Account_Discoverable    = 1 << 3,
        Account_Indexable       = 1 << 4,
        Account_NoIndex         = 1 << 5,
        Account_Moved           = 1 << 6,
        Account_Memorial        = 1 << 7,
        Account_Suspended       = 1 << 8,
        Account_Limited         = 1 << 9,
        Account_HideCollections = 1 << 10,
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

    struct Account
    {
        std::string id;
        std::string username;
        std::string acct;
        //std::string url;
        std::string uri;
        std::string displayName;
        std::string note;
        std::string avatar;
        std::string avatarStatic;
        std::string header;
        std::string headerStatic;
        // fields
        // emojis
        Timestamp createdAt;
        // lastStatusAt (nullable)
        int statusesCount;
        int followersCount;
        int followingCount;
        // roles
        int flags;
    };

    struct MediaAttachment
    {
        std::string id;
        MediaAttachmentType type;
        std::string url;
        std::string previewUrl;
        std::string remoteUrl;
        // meta
        std::string description;
        std::string blurhash;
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
        std::vector<MediaAttachment> mediaAttachments;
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
    std::optional<Account> getAccount(std::string_view id);
    std::optional<Status> getStatus(std::string_view id);

    std::optional<Status> createStatus(std::string_view content, std::string_view replyTo = "");

    std::vector<Status> getHomeTimeline();
    std::vector<Status> getPublicTimeline(PublicTimeline timeline = PublicTimeline::All);

    // should be more of an internal helper...
    nlohmann::json jsonGet(const char *path);
    nlohmann::json jsonPost(const char *path, nlohmann::json &json);

    int getStatusCode() const {return status;}

private:
    static void staticHeaderCallback(HTTPSClient *, const char *key, const char *value, void *userData);
    static void staticDataCallback(HTTPSClient *, const char *data, size_t len, void *userData);

    void headerCallback(const char *key, const char *value);
    void dataCallback(const char *data, size_t len);

    Status parseStatus(nlohmann::json &json);

    HTTPSClient *client = nullptr;
    std::string token;

    // request buffer
    std::vector<char> responseData;
    int status;
};