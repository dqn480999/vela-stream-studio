#include "audio/AudioEngine.hpp"

#include "core/Log.hpp"
#include "util/Time.hpp"

#include <pulse/error.h>
#include <pulse/simple.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace vela {

namespace {
constexpr int kSampleRate = 48000;
constexpr int kBlockFrames = 480;
}

AudioEngine::AudioEngine()
{
    desktop_.microphone = false;
    mic_.microphone = true;
}

AudioEngine::~AudioEngine()
{
    shutdown();
}

bool AudioEngine::init()
{
    refreshDevices();

    mixing_ = true;
    mixer_ = std::thread(&AudioEngine::mixLoop, this);
    log::info("Audio engine started (denoise: %s)", mic_.denoiser.available() ? "RNNoise" : "unavailable");
    return true;
}

void AudioEngine::shutdown()
{
    stopChannel(mic_);
    stopChannel(desktop_);

    if (mixing_.exchange(false)) {
        if (mixer_.joinable())
            mixer_.join();
    }

    std::lock_guard lock(sinksMutex_);
    sinks_.clear();
}

void AudioEngine::refreshDevices()
{
    AudioDevices devices = queryAudioDevices();
    std::lock_guard lock(devicesMutex_);
    devices_ = std::move(devices);
}

AudioDevices AudioEngine::devices() const
{
    std::lock_guard lock(devicesMutex_);
    return devices_;
}

void AudioEngine::addSink(AudioSink* sink)
{
    if (!sink)
        return;
    std::lock_guard lock(sinksMutex_);
    if (std::find(sinks_.begin(), sinks_.end(), sink) == sinks_.end())
        sinks_.push_back(sink);
}

void AudioEngine::removeSink(AudioSink* sink)
{
    std::lock_guard lock(sinksMutex_);
    sinks_.erase(std::remove(sinks_.begin(), sinks_.end(), sink), sinks_.end());
}

void AudioEngine::configure(const AudioSettings& settings)
{
    const AudioDevices devices = this->devices();

    std::string micDevice = settings.micDevice;
    if (micDevice.empty() || micDevice == "default")
        micDevice = devices.defaultSource;
    if (micDevice.empty())
        micDevice = "@DEFAULT_SOURCE@";

    std::string desktopDevice = settings.desktopDevice;
    if (desktopDevice.empty() || desktopDevice == "default")
        desktopDevice = devices.defaultMonitor;
    if (desktopDevice.empty())
        desktopDevice = "@DEFAULT_MONITOR@";

    mic_.volume = settings.micVolume;
    mic_.muted = settings.micMuted;
    mic_.denoise = settings.micDenoise && mic_.denoiser.available();

    desktop_.volume = settings.desktopVolume;
    desktop_.muted = settings.desktopMuted;
    desktop_.denoise = false;

    if (mic_.device != micDevice || !mic_.running) {
        stopChannel(mic_);
        mic_.device = micDevice;
        startChannel(mic_);
    }

    if (desktop_.device != desktopDevice || !desktop_.running) {
        stopChannel(desktop_);
        desktop_.device = desktopDevice;
        startChannel(desktop_);
    }
}

void AudioEngine::startChannel(Channel& channel)
{
    if (channel.running.exchange(true))
        return;
    channel.denoiser.reset();
    channel.ring.clear();
    channel.thread = std::thread(&AudioEngine::captureLoop, this, std::ref(channel));
}

void AudioEngine::stopChannel(Channel& channel)
{
    if (!channel.running.exchange(false)) {
        if (channel.thread.joinable())
            channel.thread.join();
        channel.connected = false;
        channel.level = 0.0f;
        return;
    }
    if (channel.thread.joinable())
        channel.thread.join();
    channel.connected = false;
    channel.level = 0.0f;
    channel.ring.clear();
}

void AudioEngine::captureLoop(Channel& channel)
{
    const int channels = channel.microphone ? 1 : 2;
    const size_t rawSamples = static_cast<size_t>(kBlockFrames) * static_cast<size_t>(channels);
    const size_t rawBytes = rawSamples * sizeof(float);

    std::vector<float> raw(rawSamples);
    std::vector<float> stereo(static_cast<size_t>(kBlockFrames) * 2u);

    while (channel.running.load()) {
        int error = 0;
        pa_sample_spec spec {};
        spec.format = PA_SAMPLE_FLOAT32LE;
        spec.rate = kSampleRate;
        spec.channels = static_cast<uint8_t>(channels);

        const char* device = channel.device.empty() ? nullptr : channel.device.c_str();
        pa_simple* stream = pa_simple_new(nullptr, "vela", PA_STREAM_RECORD, device,
            channel.microphone ? "Microphone" : "Desktop", &spec, nullptr, nullptr, &error);

        if (!stream) {
            channel.connected = false;
            log::warn("Cannot open audio device '%s': %s", channel.device.c_str(), pa_strerror(error));
            for (int i = 0; i < 40 && channel.running.load(); ++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        channel.connected = true;
        channel.ring.clear();
        log::info("Audio capture opened: %s (%s)", channel.device.c_str(),
            channel.microphone ? "microphone" : "desktop");

        while (channel.running.load()) {
            if (pa_simple_read(stream, raw.data(), rawBytes, &error) < 0) {
                log::warn("Audio read failed on '%s': %s", channel.device.c_str(), pa_strerror(error));
                break;
            }

            if (channel.microphone && channel.denoise.load())
                channel.denoiser.process(raw.data(), kBlockFrames, channels);

            const float gain = channel.muted.load() ? 0.0f : channel.volume.load();

            if (channels == 1) {
                for (int i = 0; i < kBlockFrames; ++i) {
                    const float value = raw[i] * gain;
                    stereo[static_cast<size_t>(i) * 2] = value;
                    stereo[static_cast<size_t>(i) * 2 + 1] = value;
                }
            } else {
                for (int i = 0; i < kBlockFrames; ++i) {
                    stereo[static_cast<size_t>(i) * 2] = raw[static_cast<size_t>(i) * 2] * gain;
                    stereo[static_cast<size_t>(i) * 2 + 1] = raw[static_cast<size_t>(i) * 2 + 1] * gain;
                }
            }

            channel.ring.push(stereo.data(), static_cast<size_t>(kBlockFrames) * 2u);
        }

        pa_simple_free(stream);
        channel.connected = false;

        for (int i = 0; i < 20 && channel.running.load(); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

float AudioEngine::computeRms(const float* samples, size_t count)
{
    if (!samples || count == 0)
        return 0.0f;
    double sum = 0.0;
    for (size_t i = 0; i < count; ++i)
        sum += static_cast<double>(samples[i]) * samples[i];
    return static_cast<float>(std::sqrt(sum / static_cast<double>(count)));
}

void AudioEngine::mixLoop()
{
    const size_t samples = static_cast<size_t>(kBlockFrames) * 2u;
    std::vector<float> desktopBuffer(samples);
    std::vector<float> micBuffer(samples);
    std::vector<float> mixed(samples);

    auto next = SteadyClock::now();

    while (mixing_.load()) {
        std::fill(desktopBuffer.begin(), desktopBuffer.end(), 0.0f);
        std::fill(micBuffer.begin(), micBuffer.end(), 0.0f);

        desktop_.ring.pop(desktopBuffer.data(), samples);
        mic_.ring.pop(micBuffer.data(), samples);

        desktop_.level = computeRms(desktopBuffer.data(), samples);
        mic_.level = computeRms(micBuffer.data(), samples);

        for (size_t i = 0; i < samples; ++i)
            mixed[i] = std::clamp(desktopBuffer[i] + micBuffer[i], -1.0f, 1.0f);

        {
            std::lock_guard lock(sinksMutex_);
            for (AudioSink* sink : sinks_)
                sink->onAudio(mixed.data(), kBlockFrames);
        }

        next += std::chrono::milliseconds(10);
        std::this_thread::sleep_until(next);
        if (SteadyClock::now() > next + std::chrono::milliseconds(200))
            next = SteadyClock::now();
    }
}

}
