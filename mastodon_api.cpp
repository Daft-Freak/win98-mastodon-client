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

std::optional<MastodonAPI::Account> MastodonAPI::getAccount(std::string_view id)
{
    // TODO: statuses include the account object and we should really be storing that instead of makeing a second request...
    auto path = std::string("/api/v1/accounts/").append(id);

    auto json = jsonGet(path.c_str());

    if(getStatusCode() != 200 || json.is_discarded())
        return {};

    // helper for nullable booleans
    auto nullabool = [&json](const char *key)
    {
        auto it = json.find(key);
        if(it != json.end() && it->is_boolean())
            return it->get<bool>();

        return false;
    };

    Account ret = {};

    ret.id = json["id"].get<std::string>();
    ret.username = json["username"].get<std::string>();
    ret.acct = json["acct"].get<std::string>();

    ret.uri = json["uri"].get<std::string>();
    ret.displayName = json["display_name"].get<std::string>();
    ret.note = json["note"].get<std::string>();

    ret.avatar = json["avatar"].get<std::string>();
    ret.avatarStatic = json["avatar_static"].get<std::string>();
    ret.header = json["header"].get<std::string>();
    ret.headerStatic = json["header_static"].get<std::string>();

    if(json["locked"].get<bool>())
        ret.flags |= Account_Locked;

    if(json["bot"].get<bool>())
        ret.flags |= Account_Bot;

    if(json["group"].get<bool>())
        ret.flags |= Account_Group;

    if(nullabool("discoverable"))
        ret.flags |= Account_Discoverable;

    if(json["indexable"].get<bool>())
        ret.flags |= Account_Indexable;

    if(nullabool("noindex"))
        ret.flags |= Account_NoIndex;

    if(nullabool("moved"))
        ret.flags |= Account_Moved;

    if(json.value("memorial", false))
        ret.flags |= Account_Memorial;

    if(json.value("suspended", false))
        ret.flags |= Account_Suspended;

    if(json.value("limited", false))
        ret.flags |= Account_Limited;

    ret.createdAt.parse(json["created_at"].get<std::string>());

    ret.statusesCount = json["statuses_count"].get<int>();
    ret.followersCount = json["followers_count"].get<int>();
    ret.followingCount = json["following_count"].get<int>();

    if(nullabool("hide_collections"))
        ret.flags |= Account_HideCollections;

    return ret;
}

std::optional<MastodonAPI::Status> MastodonAPI::getStatus(std::string_view id)
{
    auto path = std::string("/api/v1/statuses/").append(id);

    auto json = jsonGet(path.c_str());

    if(getStatusCode() != 200 || json.is_discarded())
        return {};

    return parseStatus(json);
}

std::optional<MastodonAPI::Status> MastodonAPI::createStatus(std::string_view content, std::string_view replyTo)
{
    auto path = std::string("/api/v1/statuses");

    json postData;
    postData["status"] = content;

    if(!replyTo.empty())
        postData["in_reply_to_id"] = replyTo;

    auto json = jsonPost(path.c_str(), postData);

    if(getStatusCode() != 200 || json.is_discarded())
        return {};

    return parseStatus(json);
}

std::vector<MastodonAPI::Status> MastodonAPI::getHomeTimeline()
{
    auto path = std::string("/api/v1/timelines/home");

    auto json = jsonGet(path.c_str());

    if(getStatusCode() != 200 || json.is_discarded())
        return {};

    std::vector<Status> ret;

    ret.reserve(json.size());
    for(auto &jsonStatus : json)
        ret.emplace_back(parseStatus(jsonStatus));

    return ret;
}

std::vector<MastodonAPI::Status> MastodonAPI::getPublicTimeline(PublicTimeline timeline)
{
    auto path = std::string("/api/v1/timelines/public");

    if(timeline == PublicTimeline::Local)
        path.append("?local=true");
    else if(timeline == PublicTimeline::Remote)
        path.append("?remote=true");

    auto json = jsonGet(path.c_str());

    if(getStatusCode() != 200 || json.is_discarded())
        return {};

    std::vector<Status> ret;

    ret.reserve(json.size());
    for(auto &jsonStatus : json)
        ret.emplace_back(parseStatus(jsonStatus));

    return ret;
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
    if(!client || !HTTPSClient_get(client, path, headers))
        return json::value_t::discarded;

    // store status for later
    status = HTTPSClient_getStatus(client);

    // parse json
    auto ret = json::parse(responseData, nullptr, false);

    // clear buffer now that we've parsed it
    responseData = {};

    return ret;
}

json MastodonAPI::jsonPost(const char *path, json &json)
{
    // encode data
    auto dataStr = json.dump();

    // prepare headers
    char headers[512] = {};
    int offset = 0;
    if(!token.empty())
        offset = snprintf(headers, sizeof(headers), "Authorization: Bearer %s\r\n", token.c_str());

    snprintf(headers + offset, sizeof(headers) - offset, "Content-Type: application/json\r\nContent-Length: %u\r\n",
        dataStr.length()    
    );

    // make request
    if(!client || !HTTPSClient_post(client, path, headers, dataStr.data(), dataStr.length()))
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

MastodonAPI::Status MastodonAPI::parseStatus(json &json)
{
    Status ret = {};

    ret.id = json["id"].get<std::string>();
    ret.uri = json["uri"].get<std::string>();
    ret.createdAt.parse(json["created_at"].get<std::string>());

    // only storing the id for now
    // maybe cache the data?
    ret.accountId = json["account"]["id"].get<std::string>();

    ret.content = json["content"].get<std::string>();

    // parse visibility to enum
    auto visibilityStr = json["visibility"].get<std::string>();

    if(visibilityStr == "public")
        ret.visibility = StatusVisibility::Public;
    else if(visibilityStr == "unlisted")
        ret.visibility = StatusVisibility::Unlisted;
    else if(visibilityStr == "private")
        ret.visibility = StatusVisibility::Private;
    else if(visibilityStr == "direct")
        ret.visibility = StatusVisibility::Direct;

    if(json["sensitive"].get<bool>())
        ret.flags |= Status_Sensitive;

    ret.spoilerText = json["spoiler_text"];

    // attachments
    auto attachments = json["media_attachments"];
    ret.mediaAttachments.reserve(attachments.size());
    for(auto &jsonAttachment : attachments)
    {
        MediaAttachment attachment;
        attachment.id = jsonAttachment["id"].get<std::string>();

        auto typeStr = jsonAttachment["type"].get<std::string>();
        attachment.type = MediaAttachmentType::Unknown;

        if(typeStr == "image")
            attachment.type = MediaAttachmentType::Image;
        else if(typeStr == "gifv")
            attachment.type = MediaAttachmentType::GIFV;
        else if(typeStr == "video")
            attachment.type = MediaAttachmentType::Video;
        else if(typeStr == "audio")
            attachment.type = MediaAttachmentType::Audio;

        // these are all nullable
        auto it = jsonAttachment.find("url");
        if(it != jsonAttachment.end() && it->is_string())
            attachment.url = it->get<std::string>();

        it = jsonAttachment.find("preview_url");
        if(it != jsonAttachment.end() && it->is_string())
            attachment.previewUrl = it->get<std::string>();

        it = jsonAttachment.find("remote_url");
        if(it != jsonAttachment.end() && it->is_string())
            attachment.remoteUrl = it->get<std::string>();

        it = jsonAttachment.find("description");
        if(it != jsonAttachment.end() && it->is_string())
            attachment.description = it->get<std::string>();

        it = jsonAttachment.find("blurhash");
        if(it != jsonAttachment.end() && it->is_string())
            attachment.blurhash = it->get<std::string>();

        ret.mediaAttachments.emplace_back(attachment);
    }

    ret.reblogsCount = json["reblogs_count"].get<int>();
    ret.favouritesCount = json["favourites_count"].get<int>();
    ret.quotesCount = json["quotes_count"].get<int>();
    ret.repliesCount = json["replies_count"].get<int>();

    if(json.value("favourited", false))
        ret.flags |= Status_Favourited;

    if(json.value("reblogged", false))
        ret.flags |= Status_Reblogged;

    if(json.value("muted", false))
        ret.flags |= Status_Muted;

    if(json.value("bookmarked", false))
        ret.flags |= Status_Bookmarked;

    return ret;
}