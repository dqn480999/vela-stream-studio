#include "audio/Denoiser.hpp"

#include <algorithm>
#include <vector>

#ifdef VELA_HAVE_RNNOISE
#include <rnnoise.h>
#ifdef VELA_RNNOISE_TAKES_MODEL
#define VELA_RNNOISE_CREATE() rnnoise_create(nullptr)
#else
#define VELA_RNNOISE_CREATE() rnnoise_create()
#endif
#endif

namespace vela {

struct Denoiser::Impl {
#ifdef VELA_HAVE_RNNOISE
    DenoiseState* states[2] = { nullptr, nullptr };
    int frameSize = 480;
    std::vector<float> input;
    std::vector<float> output;
#endif
};

Denoiser::Denoiser()
    : impl_(std::make_unique<Impl>())
{
#ifdef VELA_HAVE_RNNOISE
#ifdef VELA_RNNOISE_HAS_FRAME_SIZE
    impl_->frameSize = rnnoise_get_frame_size();
#else
    impl_->frameSize = 480;
#endif
    if (impl_->frameSize <= 0)
        impl_->frameSize = 480;
    impl_->input.resize(static_cast<size_t>(impl_->frameSize));
    impl_->output.resize(static_cast<size_t>(impl_->frameSize));
    for (int channel = 0; channel < 2; ++channel)
        impl_->states[channel] = VELA_RNNOISE_CREATE();
#endif
}

Denoiser::~Denoiser()
{
#ifdef VELA_HAVE_RNNOISE
    for (int channel = 0; channel < 2; ++channel) {
        if (impl_->states[channel])
            rnnoise_destroy(impl_->states[channel]);
    }
#endif
}

bool Denoiser::available() const
{
#ifdef VELA_HAVE_RNNOISE
    return impl_->states[0] != nullptr;
#else
    return false;
#endif
}

void Denoiser::reset()
{
#ifdef VELA_HAVE_RNNOISE
    for (int channel = 0; channel < 2; ++channel) {
        if (impl_->states[channel])
            rnnoise_destroy(impl_->states[channel]);
        impl_->states[channel] = VELA_RNNOISE_CREATE();
    }
#endif
}

void Denoiser::process(float* interleaved, int frames, int channels)
{
#ifdef VELA_HAVE_RNNOISE
    if (!interleaved || frames <= 0 || channels <= 0 || !impl_->states[0])
        return;

    const int frameSize = impl_->frameSize;
    const int usedChannels = std::min(channels, 2);

    for (int offset = 0; offset + frameSize <= frames; offset += frameSize) {
        for (int channel = 0; channel < usedChannels; ++channel) {
            if (!impl_->states[channel])
                continue;

            for (int i = 0; i < frameSize; ++i)
                impl_->input[i] = interleaved[(offset + i) * channels + channel] * 32768.0f;

            rnnoise_process_frame(impl_->states[channel], impl_->output.data(), impl_->input.data());

            for (int i = 0; i < frameSize; ++i)
                interleaved[(offset + i) * channels + channel] = impl_->output[i] / 32768.0f;
        }
    }
#else
    (void)interleaved;
    (void)frames;
    (void)channels;
#endif
}

}
