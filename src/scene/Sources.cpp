#include "scene/Sources.hpp"

#include "capture/X11Capture.hpp"
#include "core/Log.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#include <cstring>

namespace vela {

namespace {

class ColorSource final : public ISource {
public:
    void configure(const SourceData& source) override { color_ = source.settings.color; }
    void tick() override {}
    GLuint texture() const override { return 0; }
    int width() const override { return 0; }
    int height() const override { return 0; }
    bool isColor() const override { return true; }
    uint32_t color() const override { return color_; }

private:
    uint32_t color_ = 0x1E1E28FF;
};

class ImageSource final : public ISource {
public:
    void configure(const SourceData& source) override
    {
        const std::string& path = source.settings.imagePath;
        if (path == path_ && (loaded_ || path.empty()))
            return;
        path_ = path;
        load();
    }

    void tick() override {}

    GLuint texture() const override { return texture_.id(); }
    int width() const override { return width_; }
    int height() const override { return height_; }

private:
    void load()
    {
        loaded_ = false;
        width_ = 0;
        height_ = 0;
        texture_.destroy();

        if (path_.empty())
            return;

        int channels = 0;
        stbi_uc* pixels = stbi_load(path_.c_str(), &width_, &height_, &channels, 4);
        if (!pixels) {
            log::warn("Cannot load image '%s': %s", path_.c_str(), stbi_failure_reason());
            width_ = 0;
            height_ = 0;
            return;
        }

        texture_.upload(pixels, width_, height_);
        stbi_image_free(pixels);
        loaded_ = true;
        log::info("Loaded image '%s' (%dx%d)", path_.c_str(), width_, height_);
    }

    Texture texture_;
    std::string path_;
    int width_ = 0;
    int height_ = 0;
    bool loaded_ = false;
};

class CaptureSource final : public ISource {
public:
    explicit CaptureSource(SourceType type)
        : type_(type)
    {
    }

    ~CaptureSource() override { capture_.stop(); }

    void configure(const SourceData& source) override
    {
        const int wantedFps = source.settings.captureFps > 0 ? source.settings.captureFps : 60;
        const bool changed = !started_
            || source.settings.monitor != monitor_
            || source.settings.windowId != windowId_
            || wantedFps != fps_
            || source.settings.showCursor != cursor_;

        monitor_ = source.settings.monitor;
        windowId_ = source.settings.windowId;
        fps_ = wantedFps;
        cursor_ = source.settings.showCursor;

        if (!changed)
            return;

        capture_.stop();
        lastSequence_ = 0;
        texture_.destroy();
        width_ = 0;
        height_ = 0;

        if (type_ == SourceType::Screen) {
            capture_.startScreen(monitor_, fps_, cursor_);
            started_ = true;
        } else if (windowId_ != 0) {
            capture_.startWindow(windowId_, fps_, cursor_);
            started_ = true;
        } else {
            started_ = false;
        }
    }

    void tick() override
    {
        std::shared_ptr<VideoFrame> frame = capture_.latest();
        if (!frame || frame->sequence == lastSequence_)
            return;

        lastSequence_ = frame->sequence;
        width_ = frame->width;
        height_ = frame->height;
        texture_.upload(frame->data.data(), frame->width, frame->height);
    }

    GLuint texture() const override { return texture_.id(); }
    int width() const override { return width_; }
    int height() const override { return height_; }

private:
    SourceType type_;
    X11Capture capture_;
    Texture texture_;
    int monitor_ = 0;
    unsigned long windowId_ = 0;
    int fps_ = 60;
    bool cursor_ = true;
    bool started_ = false;
    uint64_t lastSequence_ = 0;
    int width_ = 0;
    int height_ = 0;
};

}

std::unique_ptr<ISource> createSource(SourceType type)
{
    switch (type) {
    case SourceType::Color:
        return std::make_unique<ColorSource>();
    case SourceType::Image:
        return std::make_unique<ImageSource>();
    case SourceType::Screen:
    case SourceType::Window:
        return std::make_unique<CaptureSource>(type);
    }
    return std::make_unique<ColorSource>();
}

}
