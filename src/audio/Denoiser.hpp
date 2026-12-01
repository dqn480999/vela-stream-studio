#pragma once

#include <memory>

namespace vela {

class Denoiser {
public:
    Denoiser();
    ~Denoiser();
    Denoiser(const Denoiser&) = delete;
    Denoiser& operator=(const Denoiser&) = delete;

    bool available() const;
    void reset();
    void process(float* interleaved, int frames, int channels);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
