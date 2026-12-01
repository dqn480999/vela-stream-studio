#pragma once

#include "audio/Denoiser.hpp"
#include "audio/PulseDevices.hpp"
#include "core/Config.hpp"
#include "util/RingBuffer.hpp"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace vela {

class AudioSink {
public:
    virtual ~AudioSink() = default;
    virtual void onAudio(const float* interleavedStereo, int frames) = 0;
};

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    bool init();
    void shutdown();
    void configure(const AudioSettings& settings);

    AudioDevices devices() const;
    void refreshDevices();

    void addSink(AudioSink* sink);
    void removeSink(AudioSink* sink);

    float desktopLevel() const { return desktop_.level.load(); }
    float micLevel() const { return mic_.level.load(); }
    bool desktopConnected() const { return desktop_.connected.load(); }
    bool micConnected() const { return mic_.connected.load(); }
    bool denoiseAvailable() const { return mic_.denoiser.available(); }

private:
    struct Channel {
        bool microphone = false;
        std::string device;
        FloatRing ring { 192000 };
        std::thread thread;
        std::atomic<bool> running { false };
        std::atomic<bool> connected { false };
        std::atomic<float> volume { 1.0f };
        std::atomic<bool> muted { false };
        std::atomic<bool> denoise { false };
        std::atomic<float> level { 0.0f };
        Denoiser denoiser;
    };

    void startChannel(Channel& channel);
    void stopChannel(Channel& channel);
    void captureLoop(Channel& channel);
    void mixLoop();
    static float computeRms(const float* samples, size_t count);

    Channel desktop_;
    Channel mic_;
    std::thread mixer_;
    std::atomic<bool> mixing_ { false };

    mutable std::mutex devicesMutex_;
    AudioDevices devices_;

    std::mutex sinksMutex_;
    std::vector<AudioSink*> sinks_;
};

}
