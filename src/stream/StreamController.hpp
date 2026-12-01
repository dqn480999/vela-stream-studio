#pragma once

#include "audio/AudioEngine.hpp"
#include "core/Config.hpp"
#include "encode/OutputSession.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace vela {

class StreamController {
public:
    bool startStream(const AppConfig& config, AudioEngine& engine, std::string& error);
    void stopStream();
    bool streaming() const;
    bool hasStream() const { return static_cast<bool>(stream_); }

    bool startRecording(const AppConfig& config, AudioEngine& engine, std::string& error);
    void stopRecording();
    bool recording() const;
    bool hasRecording() const { return static_cast<bool>(record_); }

    void pushVideo(const uint8_t* rgba, int width, int height);

    double streamDuration() const;
    double streamBitrateKbps() const;
    int droppedFrames() const;
    int64_t streamFrames() const;
    std::string streamError() const;

    double recordDuration() const;
    int64_t recordBytes() const;
    std::string recordError() const;
    const std::string& recordPath() const { return recordPath_; }

private:
    std::unique_ptr<OutputSession> stream_;
    std::unique_ptr<OutputSession> record_;
    std::string recordPath_;
};

}
