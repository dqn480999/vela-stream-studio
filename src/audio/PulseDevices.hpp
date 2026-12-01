#pragma once

#include <string>
#include <vector>

namespace vela {

struct AudioEndpoint {
    std::string name;
    std::string description;
    std::string monitorSource;
    bool monitor = false;
};

struct AudioDevices {
    std::vector<AudioEndpoint> sinks;
    std::vector<AudioEndpoint> sources;
    std::string defaultSink;
    std::string defaultSource;
    std::string defaultMonitor;
};

AudioDevices queryAudioDevices();

}
