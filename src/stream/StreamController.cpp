#include "stream/StreamController.hpp"

#include "core/Log.hpp"
#include "core/Paths.hpp"
#include "encode/Encoders.hpp"
#include "stream/Twitch.hpp"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

namespace vela {

namespace {

std::string timestamp()
{
    const std::time_t now = std::time(nullptr);
    std::tm local {};
    localtime_r(&now, &local);
    std::ostringstream stream;
    stream << std::put_time(&local, "%Y-%m-%d_%H-%M-%S");
    return stream.str();
}

OutputConfig buildVideoConfig(const AppConfig& config, const std::string& url, bool streaming)
{
    OutputConfig output;
    output.url = url;
    output.streaming = streaming;
    output.width = config.video.outputWidth;
    output.height = config.video.outputHeight;
    output.fps = config.video.fps;
    output.videoBitrateKbps = config.encoder.videoBitrateKbps;
    output.keyframeInterval = config.encoder.keyframeInterval;
    output.preset = config.encoder.preset;
    output.encoder = config.encoder.codec;
    output.audioBitrateKbps = config.encoder.audioBitrateKbps;
    output.audioSampleRate = 48000;
    return output;
}

}

bool StreamController::startStream(const AppConfig& config, AudioEngine& engine, std::string& error)
{
    if (stream_ && !stream_->active()) {
        stream_->stop();
        stream_.reset();
    }
    if (stream_)
        return false;

    if (!twitch::looksLikeStreamKey(config.stream.streamKey)) {
        error = "Enter a valid Twitch stream key";
        return false;
    }

    const std::string url = twitch::streamUrl(config.stream);
    const std::vector<std::string> encoders = encoderFallbacks(config.encoder.codec);

    std::string lastError;
    for (const std::string& encoder : encoders) {
        auto session = std::make_unique<OutputSession>();
        OutputConfig output = buildVideoConfig(config, url, true);
        output.encoder = encoder;
        if (session->start(output, engine)) {
            stream_ = std::move(session);
            error.clear();
            return true;
        }
        lastError = session->lastError();
        log::warn("Encoder %s failed: %s", encoder.c_str(), lastError.c_str());
    }

    error = lastError.empty() ? "No working H.264 encoder found" : lastError;
    return false;
}

void StreamController::stopStream()
{
    if (stream_) {
        stream_->stop();
        stream_.reset();
    }
}

bool StreamController::streaming() const
{
    return stream_ && stream_->active();
}

bool StreamController::startRecording(const AppConfig& config, AudioEngine& engine, std::string& error)
{
    if (record_ && !record_->active()) {
        record_->stop();
        record_.reset();
    }
    if (record_)
        return false;

    std::string directory = config.record.directory.empty() ? paths::recordingsDir() : config.record.directory;
    std::error_code ec;
    fs::create_directories(directory, ec);
    if (ec) {
        error = "Cannot create recording directory: " + directory;
        return false;
    }

    std::string format = config.record.format.empty() ? "mkv" : config.record.format;
    if (format != "mkv" && format != "mp4" && format != "flv")
        format = "mkv";

    const std::string file = (fs::path(directory) / ("Vela_" + timestamp() + "." + format)).string();

    const std::vector<std::string> encoders = encoderFallbacks(config.encoder.codec);

    std::string lastError;
    for (const std::string& encoder : encoders) {
        auto session = std::make_unique<OutputSession>();
        OutputConfig output = buildVideoConfig(config, file, false);
        output.encoder = encoder;
        if (session->start(output, engine)) {
            recordPath_ = file;
            record_ = std::move(session);
            error.clear();
            log::info("Recording to %s", file.c_str());
            return true;
        }
        lastError = session->lastError();
        log::warn("Encoder %s failed: %s", encoder.c_str(), lastError.c_str());
    }

    error = lastError.empty() ? "No working H.264 encoder found" : lastError;
    return false;
}

void StreamController::stopRecording()
{
    if (record_) {
        record_->stop();
        record_.reset();
    }
}

bool StreamController::recording() const
{
    return record_ && record_->active();
}

void StreamController::pushVideo(const uint8_t* rgba, int width, int height)
{
    if (stream_)
        stream_->pushVideo(rgba, width, height);
    if (record_)
        record_->pushVideo(rgba, width, height);
}

double StreamController::streamDuration() const
{
    return stream_ ? stream_->duration() : 0.0;
}

double StreamController::streamBitrateKbps() const
{
    return stream_ ? stream_->bitrateKbps() : 0.0;
}

int StreamController::droppedFrames() const
{
    return stream_ ? stream_->droppedFrames() : 0;
}

int64_t StreamController::streamFrames() const
{
    return stream_ ? stream_->framesSent() : 0;
}

std::string StreamController::streamError() const
{
    return stream_ ? stream_->lastError() : std::string();
}

double StreamController::recordDuration() const
{
    return record_ ? record_->duration() : 0.0;
}

int64_t StreamController::recordBytes() const
{
    return record_ ? record_->bytesWritten() : 0;
}

std::string StreamController::recordError() const
{
    return record_ ? record_->lastError() : std::string();
}

}
