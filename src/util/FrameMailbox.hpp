#pragma once

#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

namespace vela {

struct VideoFrame {
    std::vector<uint8_t> data;
    int width = 0;
    int height = 0;
    uint64_t sequence = 0;
};

class FrameMailbox {
public:
    void publish(int width, int height, const uint8_t* rgba)
    {
        const size_t bytes = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
        std::lock_guard lock(mutex_);
        if (!current_ || current_.use_count() > 1 || current_->data.size() != bytes) {
            current_ = std::make_shared<VideoFrame>();
            current_->data.resize(bytes);
        }
        current_->width = width;
        current_->height = height;
        current_->sequence = ++sequence_;
        if (bytes > 0)
            std::memcpy(current_->data.data(), rgba, bytes);
    }

    std::shared_ptr<VideoFrame> latest()
    {
        std::lock_guard lock(mutex_);
        return current_;
    }

    uint64_t sequence()
    {
        std::lock_guard lock(mutex_);
        return sequence_;
    }

private:
    std::mutex mutex_;
    std::shared_ptr<VideoFrame> current_;
    uint64_t sequence_ = 0;
};

}
