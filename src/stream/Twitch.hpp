#pragma once

#include "core/Config.hpp"

#include <string>
#include <vector>

namespace vela::twitch {

struct IngestServer {
    std::string id;
    std::string label;
    std::string url;
};

const std::vector<IngestServer>& ingests();
const IngestServer* findIngest(const std::string& id);
std::string ingestUrl(const StreamSettings& settings);
std::string streamUrl(const StreamSettings& settings);

bool looksLikeStreamKey(const std::string& key);
std::string maskStreamKey(const std::string& key);

void openStreamDashboard();
void openChat(const std::string& channel);

}
