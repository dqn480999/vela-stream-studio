#pragma once

#include "render/GL.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace vela {

class Texture {
public:
    Texture() = default;
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    void ensure(int width, int height);
    void upload(const uint8_t* rgba, int width, int height);
    void destroy();

    GLuint id() const { return id_; }
    int width() const { return width_; }
    int height() const { return height_; }

private:
    GLuint id_ = 0;
    int width_ = 0;
    int height_ = 0;
};

class ShaderProgram {
public:
    ShaderProgram() = default;
    ~ShaderProgram();

    bool build(const char* vertexSource, const char* fragmentSource);
    void destroy();
    void use() const;
    GLuint id() const { return program_; }

private:
    GLuint program_ = 0;
};

class Framebuffer {
public:
    Framebuffer() = default;
    ~Framebuffer();
    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;

    bool resize(int width, int height);
    void bind() const;
    void destroy();

    GLuint texture() const { return texture_; }
    int width() const { return width_; }
    int height() const { return height_; }

private:
    GLuint framebuffer_ = 0;
    GLuint texture_ = 0;
    int width_ = 0;
    int height_ = 0;
};

class Renderer {
public:
    bool init();
    void shutdown();

    void begin(int canvasWidth, int canvasHeight);
    void drawQuad(GLuint texture, bool useTexture,
        float x, float y, float width, float height, float rotation,
        float r, float g, float b, float a,
        bool flipH, bool flipV);

    Texture& whiteTexture() { return white_; }

private:
    ShaderProgram shader_;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLint projectionLocation_ = -1;
    GLint useTextureLocation_ = -1;
    GLint samplerLocation_ = -1;
    Texture white_;
};

}
