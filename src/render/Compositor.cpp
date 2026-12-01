#include "render/Compositor.hpp"

#include "core/Log.hpp"

#include <algorithm>
#include <cstring>

namespace vela {

bool Compositor::init()
{
    return true;
}

void Compositor::shutdown()
{
    framebuffer_.destroy();
}

void Compositor::render(Renderer& renderer, const SceneData& scene, SceneRuntime& runtime,
    int canvasWidth, int canvasHeight, int outputWidth, int outputHeight)
{
    if (canvasWidth <= 0 || canvasHeight <= 0 || outputWidth <= 0 || outputHeight <= 0)
        return;

    if (!framebuffer_.resize(outputWidth, outputHeight))
        return;

    renderWidth_ = outputWidth;
    renderHeight_ = outputHeight;

    framebuffer_.bind();

    float backgroundR = 0.0f;
    float backgroundG = 0.0f;
    float backgroundB = 0.0f;
    float backgroundA = 1.0f;
    unpackColor(scene.background, backgroundR, backgroundG, backgroundB, backgroundA);
    glClearColor(backgroundR, backgroundG, backgroundB, backgroundA);
    glClear(GL_COLOR_BUFFER_BIT);

    renderer.begin(canvasWidth, canvasHeight);

    for (const SourceData& source : scene.sources) {
        if (!source.transform.visible || source.transform.opacity <= 0.0f)
            continue;

        ISource* instance = runtime.find(source.id);
        if (!instance)
            continue;

        const SourceTransform& transform = source.transform;
        const float opacity = std::clamp(transform.opacity, 0.0f, 1.0f);

        if (instance->isColor()) {
            float r = 0.0f;
            float g = 0.0f;
            float b = 0.0f;
            float a = 0.0f;
            unpackColor(instance->color(), r, g, b, a);
            renderer.drawQuad(0, false,
                transform.x, transform.y, transform.width, transform.height,
                transform.rotation, r, g, b, a * opacity,
                transform.flipH, transform.flipV);
            continue;
        }

        const GLuint texture = instance->texture();
        if (texture == 0)
            continue;

        float drawX = transform.x;
        float drawY = transform.y;
        float drawWidth = transform.width;
        float drawHeight = transform.height;

        const int textureWidth = instance->width();
        const int textureHeight = instance->height();

        if (source.settings.imageMode == "fit" && textureWidth > 0 && textureHeight > 0
            && transform.width > 0.0f && transform.height > 0.0f) {
            const float scale = std::min(transform.width / static_cast<float>(textureWidth),
                transform.height / static_cast<float>(textureHeight));
            drawWidth = static_cast<float>(textureWidth) * scale;
            drawHeight = static_cast<float>(textureHeight) * scale;
            drawX = transform.x + (transform.width - drawWidth) * 0.5f;
            drawY = transform.y + (transform.height - drawHeight) * 0.5f;
        }

        renderer.drawQuad(texture, true,
            drawX, drawY, drawWidth, drawHeight,
            transform.rotation, 1.0f, 1.0f, 1.0f, opacity,
            transform.flipH, transform.flipV);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

const std::vector<uint8_t>& Compositor::readback()
{
    const int width = framebuffer_.width();
    const int height = framebuffer_.height();
    if (width <= 0 || height <= 0)
        return pixels_;

    const size_t stride = static_cast<size_t>(width) * 4u;
    pixels_.resize(stride * static_cast<size_t>(height));

    framebuffer_.bind();
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels_.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    row_.resize(stride);
    for (int y = 0; y < height / 2; ++y) {
        uint8_t* top = pixels_.data() + static_cast<size_t>(y) * stride;
        uint8_t* bottom = pixels_.data() + static_cast<size_t>(height - 1 - y) * stride;
        std::memcpy(row_.data(), top, stride);
        std::memcpy(top, bottom, stride);
        std::memcpy(bottom, row_.data(), stride);
    }

    return pixels_;
}

}
