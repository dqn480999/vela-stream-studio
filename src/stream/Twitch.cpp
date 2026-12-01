#include "stream/Twitch.hpp"

#include "core/Log.hpp"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cctype>

namespace vela::twitch {

const std::vector<IngestServer>& ingests()
{
    static const std::vector<IngestServer> servers = {
        { "auto", "Automatic (Global)", "rtmp://live.twitch.tv/app" },
        { "secure", "Automatic (TLS)", "rtmps://live-api-s.twitch.tv:443/rtmp" },
        { "eu", "Europe (Frankfurt)", "rtmp://live-fra.twitch.tv/app" },
        { "na", "North America (Virginia)", "rtmp://live-ord.twitch.tv/app" },
        { "sa", "South America (Sao Paulo)", "rtmp://live-sao.twitch.tv/app" },
        { "asia", "Asia (Singapore)", "rtmp://live-sin.twitch.tv/app" },
        { "au", "Australia (Sydney)", "rtmp://live-syd.twitch.tv/app" },
        { "custom", "Custom RTMP / RTMPS server", "" }
    };
    return servers;
}

const IngestServer* findIngest(const std::string& id)
{
    const auto& servers = ingests();
    auto it = std::find_if(servers.begin(), servers.end(), [&id](const IngestServer& server) {
        return server.id == id;
    });
    return it == servers.end() ? nullptr : &*it;
}

std::string ingestUrl(const StreamSettings& settings)
{
    if (settings.ingest == "custom" && !settings.customIngest.empty())
        return settings.customIngest;
    const IngestServer* server = findIngest(settings.ingest);
    if (server && !server->url.empty())
        return server->url;
    return ingests().front().url;
}

std::string streamUrl(const StreamSettings& settings)
{
    const std::string base = ingestUrl(settings);
    std::string key = settings.streamKey;
    while (!key.empty() && (key.back() == '\n' || key.back() == '\r' || key.back() == ' '))
        key.pop_back();
    while (!key.empty() && key.front() == ' ')
        key.erase(key.begin());
    return base + "/" + key;
}

bool looksLikeStreamKey(const std::string& key)
{
    if (key.size() < 16 || key.size() > 256)
        return false;
    return std::all_of(key.begin(), key.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '_' || c == '-';
    });
}

std::string maskStreamKey(const std::string& key)
{
    if (key.size() <= 10)
        return std::string(key.size(), '*');
    return key.substr(0, 5) + "..." + key.substr(key.size() - 4);
}

void openStreamDashboard()
{
    if (SDL_OpenURL("https://dashboard.twitch.tv/settings/stream") < 0)
        log::warn("Cannot open the Twitch dashboard: %s", SDL_GetError());
}

void openChat(const std::string& channel)
{
    if (channel.empty())
        return;
    const std::string url = "https://www.twitch.tv/popout/" + channel + "/chat?popout=";
    if (SDL_OpenURL(url.c_str()) < 0)
        log::warn("Cannot open Twitch chat: %s", SDL_GetError());
}

}
