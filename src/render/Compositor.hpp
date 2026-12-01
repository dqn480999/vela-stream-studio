#pragma once

#include "core/Config.hpp"
#include "render/Renderer.hpp"
#include "scene/SceneRuntime.hpp"

#include <cstdint>
#include <vector>

namespace vela {

class Compositor {
public:
    bool init();
    void shutdown();

    void render(Renderer& renderer, const SceneData& scene, SceneRuntime& runtime,
        int canvasWidth, int canvasHeight, int outputWidth, int outputHeight);

    const std::vector<uint8_t>& readback();
    GLuint texture() const { return framebuffer_.texture(); }
    int width() const { return framebuffer_.width(); }
    int height() const { return framebuffer_.height(); }

private:
    Framebuffer framebuffer_;
    std::vector<uint8_t> pixels_;
    std::vector<uint8_t> row_;
    int renderWidth_ = 0;
    int renderHeight_ = 0;
};

}
