#pragma once

#include "audio/AudioEngine.hpp"
#include "util/RingBuffer.hpp"
#include "util/Time.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct AVFormatContext;
struct AVCodecContext;
struct AVStream;
struct AVFrame;
struct AVBufferRef;
struct SwsContext;
struct AVPacket;

namespace vela {

struct OutputConfig {
    std::string url;
    bool streaming = false;
    int width = 1920;
    int height = 1080;
    int fps = 30;
    int videoBitrateKbps = 6000;
    int keyframeInterval = 2;
    std::string preset = "veryfast";
    std::string encoder = "x264";
    int audioBitrateKbps = 160;
    int audioSampleRate = 48000;
};

class OutputSession : public AudioSink {
public:
    OutputSession();
    ~OutputSession() override;

    bool start(const OutputConfig& config, AudioEngine& engine);
    void stop();

    void pushVideo(const uint8_t* rgba, int width, int height);
    void onAudio(const float* interleavedStereo, int frames) override;

    bool active() const { return active_.load(); }
    std::string lastError() const;
    double duration() const;
    double bitrateKbps() const;
    int droppedFrames() const { return dropped_.load(); }
    int64_t framesSent() const { return framesSent_.load(); }
    int64_t bytesWritten() const { return bytesWritten_.load(); }
    const std::string& url() const { return config_.url; }

private:
    struct RawFrame {
        std::vector<uint8_t> data;
        int width = 0;
        int height = 0;
        int64_t pts = 0;
    };

    bool openFormat();
    bool openVideo();
    bool openAudio();
    bool writeHeader();
    void workerLoop();
    void encodeVideo(RawFrame& frame);
    void drainAudio(bool force);
    void encodeAudioFrame(int samples);
    void flushEncoder(AVCodecContext* context, AVStream* stream);
    void writePackets(AVCodecContext* context, AVStream* stream);
    void finish();
    void cleanup();
    void setError(const std::string& message);

    OutputConfig config_;
    AudioEngine* engine_ = nullptr;

    AVFormatContext* format_ = nullptr;
    AVCodecContext* videoCodec_ = nullptr;
    AVCodecContext* audioCodec_ = nullptr;
    AVStream* videoStream_ = nullptr;
    AVStream* audioStream_ = nullptr;
    AVFrame* videoFrame_ = nullptr;
    AVFrame* audioFrame_ = nullptr;
    AVFrame* softwareFrame_ = nullptr;
    AVBufferRef* hardwareDevice_ = nullptr;
    AVBufferRef* hardwareFrames_ = nullptr;
    SwsContext* scaler_ = nullptr;
    int scalerSourceWidth_ = 0;
    int scalerSourceHeight_ = 0;
    int scalerFormat_ = -1;

    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<RawFrame> videoQueue_;
    std::atomic<bool> active_ { false };
    bool stopping_ = false;
    bool headerWritten_ = false;
    bool ioOpened_ = false;

    FloatRing audioRing_ { 192000 };
    std::vector<float> audioPending_;
    int64_t videoPts_ = 0;
    int64_t audioPts_ = 0;
    bool videoStarted_ = false;

    bool videoClockSet_ = false;
    SteadyClock::time_point videoClockStart_;

    mutable std::mutex errorMutex_;
    std::string error_;

    std::atomic<int> dropped_ { 0 };
    std::atomic<int64_t> framesSent_ { 0 };
    std::atomic<int64_t> bytesWritten_ { 0 };
    SteadyClock::time_point startedAt_;
};

}
