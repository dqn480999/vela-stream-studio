#include "encode/OutputSession.hpp"

#include "core/Log.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/hwcontext.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}

#include <filesystem>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>

namespace vela {

namespace {

std::string ffError(int code)
{
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(code, buffer, sizeof(buffer));
    return buffer;
}

std::string safeUrl(const std::string& url)
{
    const size_t scheme = url.find("://");
    if (scheme == std::string::npos)
        return url;
    const size_t slash = url.rfind('/');
    if (slash == std::string::npos || slash <= scheme + 3)
        return url;
    return url.substr(0, slash + 1) + "***";
}

}

OutputSession::OutputSession() = default;

OutputSession::~OutputSession()
{
    stop();
}

bool OutputSession::start(const OutputConfig& config, AudioEngine& engine)
{
    if (active_.load())
        return false;

    config_ = config;
    engine_ = &engine;

    {
        std::lock_guard lock(errorMutex_);
        error_.clear();
    }

    dropped_ = 0;
    framesSent_ = 0;
    bytesWritten_ = 0;
    videoPts_ = 0;
    audioPts_ = 0;
    videoStarted_ = false;
    videoClockSet_ = false;
    scalerSourceWidth_ = 0;
    scalerSourceHeight_ = 0;

    {
        std::lock_guard lock(mutex_);
        videoQueue_.clear();
        stopping_ = false;
    }
    audioRing_.clear();
    audioPending_.clear();

    if (!openFormat()) {
        cleanup();
        return false;
    }
    if (!openVideo()) {
        cleanup();
        return false;
    }
    if (!openAudio()) {
        cleanup();
        return false;
    }
    if (!writeHeader()) {
        cleanup();
        return false;
    }

    startedAt_ = SteadyClock::now();
    active_ = true;
    worker_ = std::thread(&OutputSession::workerLoop, this);
    engine_->addSink(this);

    log::info("Output started: %s (%dx%d @ %d fps, %d kbps, encoder %s)",
        safeUrl(config_.url).c_str(), config_.width, config_.height, config_.fps,
        config_.videoBitrateKbps, config_.encoder.c_str());
    return true;
}

void OutputSession::stop()
{
    const bool wasActive = active_.exchange(false);

    if (engine_) {
        engine_->removeSink(this);
        engine_ = nullptr;
    }

    if (!wasActive) {
        if (worker_.joinable())
            worker_.join();
        cleanup();
        return;
    }

    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    wake_.notify_all();

    if (worker_.joinable())
        worker_.join();

    cleanup();
    log::info("Output stopped: %s", safeUrl(config_.url).c_str());
}

void OutputSession::setError(const std::string& message)
{
    std::lock_guard lock(errorMutex_);
    if (error_.empty()) {
        error_ = message;
        log::error("Output error: %s", message.c_str());
    }
}

std::string OutputSession::lastError() const
{
    std::lock_guard lock(errorMutex_);
    return error_;
}

double OutputSession::duration() const
{
    if (!active_.load())
        return 0.0;
    return secondsSince(startedAt_);
}

double OutputSession::bitrateKbps() const
{
    const double seconds = duration();
    if (seconds <= 0.001)
        return 0.0;
    return static_cast<double>(bytesWritten_.load()) * 8.0 / 1000.0 / seconds;
}

bool OutputSession::openFormat()
{
    const char* formatName = config_.streaming ? "flv" : nullptr;
    int result = avformat_alloc_output_context2(&format_, nullptr, formatName, config_.url.c_str());
    if (result < 0 || !format_) {
        setError("Cannot create output context: " + ffError(result));
        return false;
    }

    if (!ioOpened_) {
        const int openResult = avio_open(&format_->pb, config_.url.c_str(), AVIO_FLAG_WRITE);
        if (openResult < 0) {
            setError("Cannot open output '" + safeUrl(config_.url) + "': " + ffError(openResult));
            return false;
        }
        ioOpened_ = true;
    }
    return true;
}

bool OutputSession::openVideo()
{
    const bool useVaapi = config_.encoder == "vaapi";
    const bool useNvenc = config_.encoder == "nvenc";
    const char* encoderName = useVaapi ? "h264_vaapi" : (useNvenc ? "h264_nvenc" : "libx264");

    const AVCodec* codec = avcodec_find_encoder_by_name(encoderName);
    if (!codec && !useVaapi && !useNvenc)
        codec = avcodec_find_encoder(AV_CODEC_ID_H264);
    if (!codec) {
        setError("H.264 encoder is not available: " + config_.encoder);
        return false;
    }

    videoCodec_ = avcodec_alloc_context3(codec);
    if (!videoCodec_) {
        setError("Cannot allocate video encoder");
        return false;
    }

    videoCodec_->width = config_.width;
    videoCodec_->height = config_.height;
    videoCodec_->time_base = { 1, config_.fps };
    videoCodec_->framerate = { config_.fps, 1 };
    videoCodec_->bit_rate = static_cast<int64_t>(config_.videoBitrateKbps) * 1000;
    videoCodec_->rc_max_rate = static_cast<int64_t>(config_.videoBitrateKbps) * 1000;
    videoCodec_->rc_buffer_size = config_.videoBitrateKbps * 2000;
    videoCodec_->gop_size = config_.fps * std::max(1, config_.keyframeInterval);
    videoCodec_->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    videoCodec_->color_range = AVCOL_RANGE_MPEG;
    videoCodec_->colorspace = AVCOL_SPC_BT709;
    videoCodec_->color_primaries = AVCOL_PRI_BT709;
    videoCodec_->color_trc = AVCOL_TRC_BT709;

    AVDictionary* options = nullptr;

    if (useVaapi) {
        std::string devicePath;
        for (int index = 128; index <= 132; ++index) {
            const std::string candidate = "/dev/dri/renderD" + std::to_string(index);
            std::error_code error;
            if (std::filesystem::exists(candidate, error)) {
                devicePath = candidate;
                break;
            }
        }
        if (devicePath.empty()) {
            setError("No VAAPI render device found");
            return false;
        }

        if (av_hwdevice_ctx_create(&hardwareDevice_, AV_HWDEVICE_TYPE_VAAPI,
                devicePath.c_str(), nullptr, 0) < 0) {
            setError("Cannot create VAAPI device");
            return false;
        }

        hardwareFrames_ = av_hwframe_ctx_alloc(hardwareDevice_);
        if (!hardwareFrames_) {
            setError("Cannot allocate VAAPI frames");
            return false;
        }

        auto* frames = reinterpret_cast<AVHWFramesContext*>(hardwareFrames_->data);
        frames->format = AV_PIX_FMT_VAAPI;
        frames->sw_format = AV_PIX_FMT_NV12;
        frames->width = config_.width;
        frames->height = config_.height;
        frames->initial_pool_size = 4;
        if (av_hwframe_ctx_init(hardwareFrames_) < 0) {
            setError("Cannot initialize VAAPI frames");
            return false;
        }

        videoCodec_->pix_fmt = AV_PIX_FMT_VAAPI;
        videoCodec_->hw_frames_ctx = av_buffer_ref(hardwareFrames_);
        videoCodec_->max_b_frames = 0;
        videoCodec_->thread_count = 1;
        av_dict_set(&options, "rc_mode", "CBR", 0);
        av_dict_set(&options, "quality", "4", 0);
        av_dict_set(&options, "profile", "high", 0);
    } else if (useNvenc) {
        videoCodec_->pix_fmt = AV_PIX_FMT_YUV420P;
        videoCodec_->max_b_frames = 0;
        videoCodec_->thread_count = 1;
        av_dict_set(&options, "preset", "medium", 0);
        av_dict_set(&options, "tune", "ll", 0);
        av_dict_set(&options, "rc", "cbr", 0);
        av_dict_set(&options, "zerolatency", "1", 0);
        av_dict_set(&options, "delay", "0", 0);
        av_dict_set(&options, "bf", "0", 0);
        av_dict_set(&options, "profile", "high", 0);
    } else {
        videoCodec_->pix_fmt = AV_PIX_FMT_YUV420P;
        videoCodec_->max_b_frames = 2;
        const unsigned int cores = std::thread::hardware_concurrency();
        const long long pixelRate = static_cast<long long>(config_.width) * config_.height * config_.fps;
        int threads = pixelRate > 1920LL * 1080 * 50 ? 8 : (pixelRate > 1920LL * 1080 * 35 ? 6 : 4);
        threads = std::min(threads, static_cast<int>(std::max(2u, cores)));
        videoCodec_->thread_count = threads;
        videoCodec_->thread_type = FF_THREAD_SLICE;
        av_dict_set(&options, "preset", config_.preset.c_str(), 0);
        av_dict_set(&options, "profile", "high", 0);
        av_dict_set(&options, "keyint_min", std::to_string(videoCodec_->gop_size).c_str(), 0);
        av_dict_set(&options, "sc_threshold", "0", 0);
        av_dict_set(&options, "tune", "zerolatency", 0);
    }

    if (!useVaapi && !useNvenc) {
        av_dict_set(&options, "colorspace", "bt709", 0);
        av_dict_set(&options, "color_primaries", "bt709", 0);
        av_dict_set(&options, "color_trc", "bt709", 0);
    }

    const int result = avcodec_open2(videoCodec_, codec, &options);
    av_dict_free(&options);
    if (result < 0) {
        setError("Cannot open " + config_.encoder + " encoder: " + ffError(result));
        return false;
    }

    videoStream_ = avformat_new_stream(format_, nullptr);
    if (!videoStream_) {
        setError("Cannot create video stream");
        return false;
    }
    videoStream_->time_base = videoCodec_->time_base;
    avcodec_parameters_from_context(videoStream_->codecpar, videoCodec_);

    if (useVaapi) {
        softwareFrame_ = av_frame_alloc();
        if (!softwareFrame_) {
            setError("Cannot allocate software frame for VAAPI");
            return false;
        }
        softwareFrame_->format = AV_PIX_FMT_NV12;
        softwareFrame_->width = videoCodec_->width;
        softwareFrame_->height = videoCodec_->height;
        if (av_frame_get_buffer(softwareFrame_, 0) < 0) {
            setError("Cannot allocate software frame for VAAPI");
            return false;
        }
    } else {
        videoFrame_ = av_frame_alloc();
        if (!videoFrame_) {
            setError("Cannot allocate video frame");
            return false;
        }
        videoFrame_->format = videoCodec_->pix_fmt;
        videoFrame_->width = videoCodec_->width;
        videoFrame_->height = videoCodec_->height;
        if (av_frame_get_buffer(videoFrame_, 0) < 0) {
            setError("Cannot allocate video frame");
            return false;
        }
    }
    return true;
}

bool OutputSession::openAudio()
{
    const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (!codec) {
        setError("AAC encoder is not available");
        return false;
    }

    audioCodec_ = avcodec_alloc_context3(codec);
    if (!audioCodec_) {
        setError("Cannot allocate audio encoder");
        return false;
    }

    audioCodec_->sample_rate = config_.audioSampleRate;
    av_channel_layout_default(&audioCodec_->ch_layout, 2);
    audioCodec_->sample_fmt = AV_SAMPLE_FMT_FLTP;
    audioCodec_->bit_rate = static_cast<int64_t>(config_.audioBitrateKbps) * 1000;
    audioCodec_->time_base = { 1, config_.audioSampleRate };

    const int result = avcodec_open2(audioCodec_, codec, nullptr);
    if (result < 0) {
        setError("Cannot open AAC encoder: " + ffError(result));
        return false;
    }

    audioStream_ = avformat_new_stream(format_, nullptr);
    if (!audioStream_) {
        setError("Cannot create audio stream");
        return false;
    }
    audioStream_->time_base = audioCodec_->time_base;
    avcodec_parameters_from_context(audioStream_->codecpar, audioCodec_);

    audioFrame_ = av_frame_alloc();
    audioFrame_->format = audioCodec_->sample_fmt;
    audioFrame_->sample_rate = audioCodec_->sample_rate;
    av_channel_layout_copy(&audioFrame_->ch_layout, &audioCodec_->ch_layout);
    audioFrame_->nb_samples = audioCodec_->frame_size;
    if (av_frame_get_buffer(audioFrame_, 0) < 0) {
        setError("Cannot allocate audio frame");
        return false;
    }
    return true;
}

bool OutputSession::writeHeader()
{
    AVDictionary* options = nullptr;
    if (config_.streaming)
        av_dict_set(&options, "flvflags", "no_duration_filesize", 0);

    const int result = avformat_write_header(format_, &options);
    av_dict_free(&options);
    if (result < 0) {
        setError("Cannot write stream header: " + ffError(result));
        return false;
    }
    headerWritten_ = true;
    return true;
}

void OutputSession::pushVideo(const uint8_t* rgba, int width, int height)
{
    if (!active_.load() || !rgba || width <= 0 || height <= 0)
        return;

    const size_t bytes = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
    RawFrame frame;
    frame.data.resize(bytes);
    std::memcpy(frame.data.data(), rgba, bytes);
    frame.width = width;
    frame.height = height;

    {
        std::lock_guard lock(mutex_);

        const auto now = SteadyClock::now();
        if (!videoClockSet_) {
            videoClockSet_ = true;
            videoClockStart_ = now;
        }

        const double elapsed = std::chrono::duration<double>(now - videoClockStart_).count();
        int64_t pts = static_cast<int64_t>(std::llround(elapsed * static_cast<double>(config_.fps)));
        if (pts <= videoPts_)
            pts = videoPts_ + 1;
        videoPts_ = pts;
        frame.pts = pts;

        if (videoQueue_.size() >= 3) {
            videoQueue_.pop_front();
            dropped_.fetch_add(1);
        }
        videoQueue_.push_back(std::move(frame));
    }
    wake_.notify_one();
}

void OutputSession::onAudio(const float* interleavedStereo, int frames)
{
    if (!active_.load() || !interleavedStereo || frames <= 0)
        return;
    audioRing_.push(interleavedStereo, static_cast<size_t>(frames) * 2u);
}

void OutputSession::workerLoop()
{
    while (true) {
        RawFrame frame;
        bool hasFrame = false;
        bool stopping = false;

        {
            std::unique_lock lock(mutex_);
            wake_.wait_for(lock, std::chrono::milliseconds(10), [this] {
                return stopping_ || !videoQueue_.empty();
            });
            stopping = stopping_;
            if (!videoQueue_.empty()) {
                frame = std::move(videoQueue_.front());
                videoQueue_.pop_front();
                hasFrame = true;
            }
        }

        if (hasFrame)
            encodeVideo(frame);

        if (videoStarted_)
            drainAudio(false);
        else
            audioRing_.clear();

        if (stopping && !hasFrame)
            break;
    }

    drainAudio(true);

    if (videoCodec_) {
        flushEncoder(videoCodec_, videoStream_);
    }
    if (audioCodec_) {
        flushEncoder(audioCodec_, audioStream_);
    }

    if (headerWritten_ && format_) {
        av_write_trailer(format_);
        headerWritten_ = false;
    }

    active_ = false;
}

void OutputSession::encodeVideo(RawFrame& frame)
{
    if (!videoCodec_)
        return;

    const bool useVaapi = videoCodec_->pix_fmt == AV_PIX_FMT_VAAPI;
    const AVPixelFormat targetFormat = useVaapi ? AV_PIX_FMT_NV12 : AV_PIX_FMT_YUV420P;

    if (!scaler_ || scalerSourceWidth_ != frame.width || scalerSourceHeight_ != frame.height
        || scalerFormat_ != static_cast<int>(targetFormat)) {
        if (scaler_)
            sws_freeContext(scaler_);
        scaler_ = sws_getContext(frame.width, frame.height, AV_PIX_FMT_RGBA,
            config_.width, config_.height, targetFormat,
            SWS_BILINEAR, nullptr, nullptr, nullptr);
        scalerSourceWidth_ = frame.width;
        scalerSourceHeight_ = frame.height;
        scalerFormat_ = static_cast<int>(targetFormat);
        if (!scaler_) {
            setError("Cannot create video scaler");
            return;
        }
    }

    const uint8_t* sourceData[1] = { frame.data.data() };
    const int sourceStride[1] = { frame.width * 4 };

    int result = -1;

    if (useVaapi) {
        if (!softwareFrame_ || !hardwareFrames_) {
            setError("VAAPI frames are not initialized");
            return;
        }
        if (av_frame_make_writable(softwareFrame_) < 0) {
            setError("VAAPI software frame is not writable");
            return;
        }
        sws_scale(scaler_, sourceData, sourceStride, 0, frame.height,
            softwareFrame_->data, softwareFrame_->linesize);

        AVFrame* hardware = av_frame_alloc();
        if (!hardware) {
            setError("Cannot allocate VAAPI frame");
            return;
        }
        hardware->format = AV_PIX_FMT_VAAPI;
        hardware->width = videoCodec_->width;
        hardware->height = videoCodec_->height;
        if (av_hwframe_get_buffer(hardwareFrames_, hardware, 0) < 0
            || av_hwframe_transfer_data(hardware, softwareFrame_, 0) < 0) {
            av_frame_free(&hardware);
            setError("Cannot upload frame to VAAPI");
            return;
        }
        hardware->pts = frame.pts;
        result = avcodec_send_frame(videoCodec_, hardware);
        av_frame_free(&hardware);
    } else {
        if (!videoFrame_) {
            setError("Video frame is not allocated");
            return;
        }
        if (av_frame_make_writable(videoFrame_) < 0) {
            setError("Video frame is not writable");
            return;
        }
        sws_scale(scaler_, sourceData, sourceStride, 0, frame.height,
            videoFrame_->data, videoFrame_->linesize);
        videoFrame_->pts = frame.pts;
        result = avcodec_send_frame(videoCodec_, videoFrame_);
    }

    if (result < 0) {
        setError("Cannot encode video frame: " + ffError(result));
        return;
    }

    writePackets(videoCodec_, videoStream_);
    framesSent_.fetch_add(1);

    if (!videoStarted_) {
        videoStarted_ = true;
        audioRing_.clear();
        audioPending_.clear();
        audioPts_ = 0;
    }
}

void OutputSession::drainAudio(bool force)
{
    if (!audioCodec_ || !audioFrame_)
        return;

    const size_t available = audioRing_.available();
    if (available > 0) {
        const size_t offset = audioPending_.size();
        audioPending_.resize(offset + available);
        const size_t read = audioRing_.pop(audioPending_.data() + offset, available);
        audioPending_.resize(offset + read);
    }

    const int frameSize = audioFrame_->nb_samples;
    const size_t needed = static_cast<size_t>(frameSize) * 2u;

    while (audioPending_.size() >= needed) {
        encodeAudioFrame(frameSize);
        audioPending_.erase(audioPending_.begin(), audioPending_.begin() + static_cast<std::ptrdiff_t>(needed));
    }

    if (force && !audioPending_.empty()) {
        encodeAudioFrame(frameSize);
        audioPending_.clear();
    }
}

void OutputSession::encodeAudioFrame(int samples)
{
    if (!audioCodec_ || !audioFrame_)
        return;

    if (av_frame_make_writable(audioFrame_) < 0) {
        setError("Audio frame is not writable");
        return;
    }

    const int availableSamples = static_cast<int>(audioPending_.size() / 2u);
    for (int channel = 0; channel < 2; ++channel) {
        auto* destination = reinterpret_cast<float*>(audioFrame_->data[channel]);
        for (int i = 0; i < samples; ++i) {
            if (i < availableSamples)
                destination[i] = audioPending_[static_cast<size_t>(i) * 2u + static_cast<size_t>(channel)];
            else
                destination[i] = 0.0f;
        }
    }

    audioFrame_->pts = audioPts_;
    audioPts_ += samples;

    const int result = avcodec_send_frame(audioCodec_, audioFrame_);
    if (result < 0) {
        setError("Cannot encode audio frame: " + ffError(result));
        return;
    }
    writePackets(audioCodec_, audioStream_);
}

void OutputSession::writePackets(AVCodecContext* context, AVStream* stream)
{
    if (!format_ || !context || !stream)
        return;

    AVPacket* packet = av_packet_alloc();
    if (!packet)
        return;

    while (true) {
        const int result = avcodec_receive_packet(context, packet);
        if (result == AVERROR(EAGAIN) || result == AVERROR_EOF) {
            av_packet_unref(packet);
            break;
        }
        if (result < 0) {
            setError("Cannot receive encoded packet: " + ffError(result));
            av_packet_unref(packet);
            break;
        }

        av_packet_rescale_ts(packet, context->time_base, stream->time_base);
        packet->stream_index = stream->index;

        const int packetSize = packet->size;
        const int writeResult = av_interleaved_write_frame(format_, packet);
        if (writeResult < 0) {
            setError("Cannot write packet: " + ffError(writeResult));
            {
                std::lock_guard lock(mutex_);
                stopping_ = true;
            }
            active_ = false;
            wake_.notify_all();
            av_packet_unref(packet);
            break;
        }
        bytesWritten_.fetch_add(packetSize);
        av_packet_unref(packet);
    }

    av_packet_free(&packet);
}

void OutputSession::flushEncoder(AVCodecContext* context, AVStream* stream)
{
    if (!context || !format_ || !headerWritten_)
        return;
    avcodec_send_frame(context, nullptr);
    writePackets(context, stream);
}

void OutputSession::cleanup()
{
    if (videoCodec_)
        avcodec_free_context(&videoCodec_);
    if (audioCodec_)
        avcodec_free_context(&audioCodec_);
    if (videoFrame_)
        av_frame_free(&videoFrame_);
    if (softwareFrame_)
        av_frame_free(&softwareFrame_);
    if (audioFrame_)
        av_frame_free(&audioFrame_);
    if (hardwareFrames_)
        av_buffer_unref(&hardwareFrames_);
    if (hardwareDevice_)
        av_buffer_unref(&hardwareDevice_);
    if (scaler_) {
        sws_freeContext(scaler_);
        scaler_ = nullptr;
    }
    if (format_) {
        if (ioOpened_ && format_->pb) {
            avio_closep(&format_->pb);
            ioOpened_ = false;
        }
        avformat_free_context(format_);
        format_ = nullptr;
    }
    videoStream_ = nullptr;
    audioStream_ = nullptr;
    headerWritten_ = false;
    scalerSourceWidth_ = 0;
    scalerSourceHeight_ = 0;
    scalerFormat_ = -1;
}

}
