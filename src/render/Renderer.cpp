#include "render/Renderer.hpp"

#include "core/Log.hpp"

#include <cmath>
#include <cstring>

namespace vela {

static const char* kVertexShader = R"(#version 330 core
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in vec4 aColor;
uniform mat4 uProjection;
out vec2 vTexCoord;
out vec4 vColor;
void main()
{
    vTexCoord = aTexCoord;
    vColor = aColor;
    gl_Position = uProjection * vec4(aPosition, 0.0, 1.0);
}
)";

static const char* kFragmentShader = R"(#version 330 core
in vec2 vTexCoord;
in vec4 vColor;
uniform sampler2D uTexture;
uniform int uUseTexture;
out vec4 FragColor;
void main()
{
    vec4 sampleColor = (uUseTexture == 1) ? texture(uTexture, vTexCoord) : vec4(1.0);
    FragColor = sampleColor * vColor;
}
)";

Texture::~Texture()
{
    destroy();
}

Texture::Texture(Texture&& other) noexcept
    : id_(other.id_)
    , width_(other.width_)
    , height_(other.height_)
{
    other.id_ = 0;
    other.width_ = 0;
    other.height_ = 0;
}

Texture& Texture::operator=(Texture&& other) noexcept
{
    if (this != &other) {
        destroy();
        id_ = other.id_;
        width_ = other.width_;
        height_ = other.height_;
        other.id_ = 0;
        other.width_ = 0;
        other.height_ = 0;
    }
    return *this;
}

void Texture::ensure(int width, int height)
{
    if (width <= 0 || height <= 0)
        return;
    if (id_ != 0 && width_ == width && height_ == height)
        return;

    if (id_ == 0) {
        glGenTextures(1, &id_);
        glBindTexture(GL_TEXTURE_2D, id_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        glBindTexture(GL_TEXTURE_2D, id_);
    }

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    width_ = width;
    height_ = height;
}

void Texture::upload(const uint8_t* rgba, int width, int height)
{
    if (!rgba || width <= 0 || height <= 0)
        return;
    ensure(width, height);
    glBindTexture(GL_TEXTURE_2D, id_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
}

void Texture::destroy()
{
    if (id_ != 0) {
        glDeleteTextures(1, &id_);
        id_ = 0;
    }
    width_ = 0;
    height_ = 0;
}

ShaderProgram::~ShaderProgram()
{
    destroy();
}

static GLuint compileStage(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char log[2048];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        log::error("Shader compilation failed: %s", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool ShaderProgram::build(const char* vertexSource, const char* fragmentSource)
{
    destroy();

    GLuint vertex = compileStage(GL_VERTEX_SHADER, vertexSource);
    GLuint fragment = compileStage(GL_FRAGMENT_SHADER, fragmentSource);
    if (!vertex || !fragment) {
        if (vertex)
            glDeleteShader(vertex);
        if (fragment)
            glDeleteShader(fragment);
        return false;
    }

    program_ = glCreateProgram();
    glAttachShader(program_, vertex);
    glAttachShader(program_, fragment);
    glLinkProgram(program_);

    GLint success = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &success);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    if (!success) {
        char log[2048];
        glGetProgramInfoLog(program_, sizeof(log), nullptr, log);
        log::error("Shader linking failed: %s", log);
        destroy();
        return false;
    }
    return true;
}

void ShaderProgram::destroy()
{
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
}

void ShaderProgram::use() const
{
    glUseProgram(program_);
}

Framebuffer::~Framebuffer()
{
    destroy();
}

bool Framebuffer::resize(int width, int height)
{
    if (width <= 0 || height <= 0)
        return false;
    if (framebuffer_ != 0 && width_ == width && height_ == height)
        return true;

    destroy();

    glGenFramebuffers(1, &framebuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);

    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_, 0);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        log::error("Framebuffer is incomplete");
        destroy();
        return false;
    }

    width_ = width;
    height_ = height;
    return true;
}

void Framebuffer::bind() const
{
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    glViewport(0, 0, width_, height_);
}

void Framebuffer::destroy()
{
    if (framebuffer_ != 0) {
        glDeleteFramebuffers(1, &framebuffer_);
        framebuffer_ = 0;
    }
    if (texture_ != 0) {
        glDeleteTextures(1, &texture_);
        texture_ = 0;
    }
    width_ = 0;
    height_ = 0;
}

bool Renderer::init()
{
    if (!shader_.build(kVertexShader, kFragmentShader))
        return false;

    projectionLocation_ = glGetUniformLocation(shader_.id(), "uProjection");
    useTextureLocation_ = glGetUniformLocation(shader_.id(), "uUseTexture");
    samplerLocation_ = glGetUniformLocation(shader_.id(), "uTexture");

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 8, reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 8, reinterpret_cast<void*>(sizeof(float) * 2));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 8, reinterpret_cast<void*>(sizeof(float) * 4));

    const uint8_t whitePixel[4] = { 255, 255, 255, 255 };
    white_.upload(whitePixel, 1, 1);

    return true;
}

void Renderer::shutdown()
{
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (vao_ != 0) {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
    shader_.destroy();
    white_.destroy();
}

void Renderer::begin(int canvasWidth, int canvasHeight)
{
    const float sx = 2.0f / static_cast<float>(canvasWidth);
    const float sy = -2.0f / static_cast<float>(canvasHeight);
    const GLfloat projection[16] = {
        sx, 0.0f, 0.0f, 0.0f,
        0.0f, sy, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        -1.0f, 1.0f, 0.0f, 1.0f
    };

    shader_.use();
    glUniformMatrix4fv(projectionLocation_, 1, GL_FALSE, projection);
    glUniform1i(samplerLocation_, 0);
    glActiveTexture(GL_TEXTURE0);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Renderer::drawQuad(GLuint texture, bool useTexture,
    float x, float y, float width, float height, float rotation,
    float r, float g, float b, float a,
    bool flipH, bool flipV)
{
    if (width <= 0.0f || height <= 0.0f || a <= 0.0f)
        return;

    const float cx = x + width * 0.5f;
    const float cy = y + height * 0.5f;
    const float radians = rotation * 3.14159265358979323846f / 180.0f;
    const float cosValue = std::cos(radians);
    const float sinValue = std::sin(radians);

    const float corners[4][2] = {
        { -width * 0.5f, -height * 0.5f },
        { width * 0.5f, -height * 0.5f },
        { -width * 0.5f, height * 0.5f },
        { width * 0.5f, height * 0.5f }
    };

    float u0 = 0.0f;
    float u1 = 1.0f;
    float v0 = 0.0f;
    float v1 = 1.0f;
    if (flipH) {
        u0 = 1.0f;
        u1 = 0.0f;
    }
    if (flipV) {
        v0 = 1.0f;
        v1 = 0.0f;
    }

    const float uv[4][2] = {
        { u0, v0 },
        { u1, v0 },
        { u0, v1 },
        { u1, v1 }
    };

    float vertices[6 * 8];
    const int order[6] = { 0, 1, 2, 2, 1, 3 };

    for (int i = 0; i < 6; ++i) {
        const int corner = order[i];
        const float lx = corners[corner][0];
        const float ly = corners[corner][1];
        const float px = cx + lx * cosValue - ly * sinValue;
        const float py = cy + lx * sinValue + ly * cosValue;

        float* vertex = &vertices[i * 8];
        vertex[0] = px;
        vertex[1] = py;
        vertex[2] = uv[corner][0];
        vertex[3] = uv[corner][1];
        vertex[4] = r;
        vertex[5] = g;
        vertex[6] = b;
        vertex[7] = a;
    }

    shader_.use();
    glUniform1i(useTextureLocation_, useTexture ? 1 : 0);
    if (useTexture) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
    }

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

}
