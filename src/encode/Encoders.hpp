#pragma once

#include <string>
#include <vector>

namespace vela {

struct EncoderOption {
    std::string id;
    std::string label;
    bool hardware = false;
    bool available = false;
};

std::vector<EncoderOption> encoderOptions(bool refresh = false);
std::string autoEncoder();
std::vector<std::string> encoderFallbacks(const std::string& selected);
bool encoderAvailable(const std::string& id);
std::string encoderLabel(const std::string& id);

}
