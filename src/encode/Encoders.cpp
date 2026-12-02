#include "encode/Encoders.hpp"

#include "core/Log.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/hwcontext.h>
#include <libavutil/opt.h>
}

#include <algorithm>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace vela {

namespace {

std::mutex g_mutex;
bool g_probed = false;
std::vector<EncoderOption> g_options;

bool probeNvenc()
{
    const AVCodec* codec = avcodec_find_encoder_by_name("h264_nvenc");
    if (!codec)
        return false;

    AVCodecContext* context = avcodec_alloc_context3(codec);
    if (!context)
        return false;

    context->width = 1280;
    context->height = 720;
    context->time_base = { 1, 30 };
    context->framerate = { 30, 1 };
    context->pix_fmt = AV_PIX_FMT_YUV420P;
    context->bit_rate = 2000000;
    context->gop_size = 30;
    context->max_b_frames = 0;
    context->thread_count = 1;

    AVDictionary* options = nullptr;
    av_dict_set(&options, "preset", "medium", 0);
    av_dict_set(&options, "tune", "ll", 0);
    av_dict_set(&options, "rc", "cbr", 0);
    av_dict_set(&options, "zerolatency", "1", 0);

    const int result = avcodec_open2(context, codec, &options);
    av_dict_free(&options);
    avcodec_free_context(&context);
    return result >= 0;
}

std::string vaapiDevice()
{
    for (int index = 128; index <= 132; ++index) {
        const std::string path = "/dev/dri/renderD" + std::to_string(index);
        std::error_code error;
        if (std::filesystem::exists(path, error))
            return path;
    }
    return {};
}

bool probeVaapi()
{
    const AVCodec* codec = avcodec_find_encoder_by_name("h264_vaapi");
    if (!codec)
        return false;

    const std::string devicePath = vaapiDevice();
    if (devicePath.empty())
        return false;

    AVBufferRef* device = nullptr;
    if (av_hwdevice_ctx_create(&device, AV_HWDEVICE_TYPE_VAAPI, devicePath.c_str(), nullptr, 0) < 0)
        return false;

    AVBufferRef* framesRef = av_hwframe_ctx_alloc(device);
    if (!framesRef) {
        av_buffer_unref(&device);
        return false;
    }

    auto* frames = reinterpret_cast<AVHWFramesContext*>(framesRef->data);
    frames->format = AV_PIX_FMT_VAAPI;
    frames->sw_format = AV_PIX_FMT_NV12;
    frames->width = 1280;
    frames->height = 720;
    frames->initial_pool_size = 2;

    if (av_hwframe_ctx_init(framesRef) < 0) {
        av_buffer_unref(&framesRef);
        av_buffer_unref(&device);
        return false;
    }

    AVCodecContext* context = avcodec_alloc_context3(codec);
    if (!context) {
        av_buffer_unref(&framesRef);
        av_buffer_unref(&device);
        return false;
    }

    context->width = 1280;
    context->height = 720;
    context->time_base = { 1, 30 };
    context->framerate = { 30, 1 };
    context->pix_fmt = AV_PIX_FMT_VAAPI;
    context->bit_rate = 2000000;
    context->gop_size = 30;
    context->max_b_frames = 0;
    context->thread_count = 1;
    context->hw_frames_ctx = av_buffer_ref(framesRef);

    AVDictionary* options = nullptr;
    av_dict_set(&options, "rc_mode", "CBR", 0);

    const int result = context->hw_frames_ctx
        ? avcodec_open2(context, codec, &options)
        : AVERROR(ENOMEM);
    av_dict_free(&options);
    avcodec_free_context(&context);
    av_buffer_unref(&framesRef);
    av_buffer_unref(&device);
    return result >= 0;
}

void probeOptions()
{
    g_options.clear();

    if (probeNvenc())
        g_options.push_back({ "nvenc", "NVIDIA NVENC (H.264)", true, true });

    if (probeVaapi())
        g_options.push_back({ "vaapi", "AMD / Intel VAAPI (H.264)", true, true });

    const bool x264 = avcodec_find_encoder_by_name("libx264") != nullptr
        || avcodec_find_encoder(AV_CODEC_ID_H264) != nullptr;
    if (x264)
        g_options.push_back({ "x264", "x264 (CPU)", false, true });

    if (g_options.empty())
        g_options.push_back({ "x264", "x264 (CPU)", false, true });

    g_probed = true;

    std::string summary;
    for (const EncoderOption& option : g_options) {
        if (!summary.empty())
            summary += ", ";
        summary += option.id;
    }
    log::info("Available H.264 encoders: %s", summary.c_str());
}

}

std::vector<EncoderOption> encoderOptions(bool refresh)
{
    std::lock_guard lock(g_mutex);
    if (refresh || !g_probed)
        probeOptions();
    return g_options;
}

std::string autoEncoder()
{
    const std::vector<EncoderOption> options = encoderOptions();
    for (const EncoderOption& option : options) {
        if (option.hardware && option.available)
            return option.id;
    }
    return "x264";
}

std::vector<std::string> encoderFallbacks(const std::string& selected)
{
    const std::vector<EncoderOption> options = encoderOptions();

    std::vector<std::string> result;
    if (selected == "auto" || selected.empty()) {
        for (const EncoderOption& option : options) {
            if (option.available)
                result.push_back(option.id);
        }
    } else {
        for (const EncoderOption& option : options) {
            if (option.id == selected && option.available) {
                result.push_back(selected);
                break;
            }
        }
        if (result.empty()) {
            for (const EncoderOption& option : options) {
                if (option.available)
                    result.push_back(option.id);
            }
        }
    }

    if (std::find(result.begin(), result.end(), "x264") == result.end())
        result.push_back("x264");
    return result;
}

bool encoderAvailable(const std::string& id)
{
    const std::vector<EncoderOption> options = encoderOptions();
    for (const EncoderOption& option : options) {
        if (option.id == id)
            return option.available;
    }
    return false;
}

std::string encoderLabel(const std::string& id)
{
    if (id == "auto")
        return "Auto";
    const std::vector<EncoderOption> options = encoderOptions();
    for (const EncoderOption& option : options) {
        if (option.id == id)
            return option.label;
    }
    return id;
}

}
