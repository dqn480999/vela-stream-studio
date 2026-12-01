#pragma once

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <mutex>
#include <vector>

namespace vela {

class FloatRing {
public:
    explicit FloatRing(size_t capacity = 96000)
        : capacity_(capacity)
        , buffer_(capacity, 0.0f)
    {
    }

    void clear()
    {
        std::lock_guard lock(mutex_);
        head_ = 0;
        size_ = 0;
    }

    void push(const float* data, size_t count)
    {
        std::lock_guard lock(mutex_);
        if (count >= capacity_) {
            std::memcpy(buffer_.data(), data + (count - capacity_), capacity_ * sizeof(float));
            head_ = 0;
            size_ = capacity_;
            return;
        }
        if (size_ + count > capacity_) {
            const size_t drop = size_ + count - capacity_;
            head_ = (head_ + drop) % capacity_;
            size_ -= drop;
        }
        const size_t tail = (head_ + size_) % capacity_;
        const size_t first = std::min(count, capacity_ - tail);
        std::memcpy(buffer_.data() + tail, data, first * sizeof(float));
        if (first < count)
            std::memcpy(buffer_.data(), data + first, (count - first) * sizeof(float));
        size_ += count;
    }

    size_t pop(float* data, size_t count)
    {
        std::lock_guard lock(mutex_);
        const size_t taken = std::min(count, size_);
        const size_t first = std::min(taken, capacity_ - head_);
        std::memcpy(data, buffer_.data() + head_, first * sizeof(float));
        if (first < taken)
            std::memcpy(data + first, buffer_.data(), (taken - first) * sizeof(float));
        head_ = (head_ + taken) % capacity_;
        size_ -= taken;
        return taken;
    }

    size_t available() const
    {
        std::lock_guard lock(mutex_);
        return size_;
    }

    size_t capacity() const { return capacity_; }

private:
    mutable std::mutex mutex_;
    size_t capacity_;
    std::vector<float> buffer_;
    size_t head_ = 0;
    size_t size_ = 0;
};

}
