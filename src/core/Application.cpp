#include "core/Application.hpp"

#include "core/Config.hpp"
#include "core/Log.hpp"
#include "core/Paths.hpp"
#include "render/GL.hpp"
#include "util/Time.hpp"

#include <SDL2/SDL.h>

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>

extern "C" {
#include <libavutil/log.h>
}

#include <algorithm>
#include <cstdarg>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <string>

namespace vela {

namespace {

std::string redactStreamUrls(std::string message)
{
    size_t position = 0;
    while ((position = message.find("rtmp", position)) != std::string::npos) {
        const size_t scheme = message.find("://", position);
        if (scheme == std::string::npos)
            break;
        size_t end = message.find_first_of(" \t\n\r\"'", scheme + 3);
        if (end == std::string::npos)
            end = message.size();
        const size_t slash = message.rfind('/', end);
        if (slash != std::string::npos && slash > scheme + 3 && slash < end)
            message.replace(slash + 1, end - slash - 1, "***");
        position = scheme + 3;
    }
    return message;
}

SDL_Surface* createWindowIcon()
{
    const int grid = 16;
    const int scale = 8;
    const int size = grid * scale;
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surface)
        return nullptr;

    SDL_FillRect(surface, nullptr, 0);
    auto* pixels = static_cast<uint32_t*>(surface->pixels);
    static const int playWidths[9] = { 2, 3, 4, 5, 6, 5, 4, 3, 2 };

    for (int by = 0; by < grid; ++by) {
        for (int bx = 0; bx < grid; ++bx) {
            uint8_t red = 0;
            uint8_t green = 0;
            uint8_t blue = 0;
            uint8_t alpha = 0;

            const bool corner = (bx == 0 || bx == grid - 1) && (by == 0 || by == grid - 1);
            const bool border = bx == 0 || bx == grid - 1 || by == 0 || by == grid - 1;

            if (corner) {
                alpha = 0;
            } else if (border) {
                red = 11;
                green = 9;
                blue = 20;
                alpha = 255;
            } else {
                const float t = static_cast<float>(bx + by - 2) / static_cast<float>((grid - 2) * 2);
                if (t < 0.5f) {
                    const float k = t * 2.0f;
                    red = static_cast<uint8_t>(124.0f + (87.0f - 124.0f) * k);
                    green = static_cast<uint8_t>(92.0f + (166.0f - 92.0f) * k);
                    blue = static_cast<uint8_t>(255.0f);
                } else {
                    const float k = (t - 0.5f) * 2.0f;
                    red = static_cast<uint8_t>(87.0f + (52.0f - 87.0f) * k);
                    green = static_cast<uint8_t>(166.0f + (230.0f - 166.0f) * k);
                    blue = static_cast<uint8_t>(255.0f + (168.0f - 255.0f) * k);
                }
                alpha = 255;

                const int row = by - 4;
                if (row >= 0 && row < 9) {
                    const int width = playWidths[row];
                    if (bx >= 5 && bx < 5 + width) {
                        red = 255;
                        green = 255;
                        blue = 255;
                    }
                }
            }

            const uint32_t value = SDL_MapRGBA(surface->format, red, green, blue, alpha);
            for (int py = 0; py < scale; ++py) {
                for (int px = 0; px < scale; ++px) {
                    const int x = bx * scale + px;
                    const int y = by * scale + py;
                    pixels[static_cast<size_t>(y) * size + x] = value;
                }
            }
        }
    }
    return surface;
}

void ffmpegLogCallback(void* context, int level, const char* format, va_list arguments)
{
    if (level > av_log_get_level())
        return;

    char buffer[2048];
    int prefix = 1;
    av_log_format_line2(context, level, format, arguments, buffer, sizeof(buffer), &prefix);

    std::string message = redactStreamUrls(buffer);
    while (!message.empty() && (message.back() == '\n' || message.back() == '\r'))
        message.pop_back();

    if (message.empty())
        return;

    if (level <= AV_LOG_ERROR)
        log::error("ffmpeg: %s", message.c_str());
    else if (level <= AV_LOG_WARNING)
        log::warn("ffmpeg: %s", message.c_str());
    else
        log::debug("ffmpeg: %s", message.c_str());
}

}

Application::Application() = default;

Application::~Application()
{
    shutdown();
}

int Application::run()
{
    if (!initialize()) {
        shutdown();
        return 1;
    }

    running_ = true;
    lastSaveTime_ = secondsSince(SteadyClock::now());
    auto previous = SteadyClock::now();

    while (running_) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT)
                running_ = false;
            if (event.type == SDL_WINDOWEVENT
                && event.window.event == SDL_WINDOWEVENT_CLOSE
                && window_ && event.window.windowID == SDL_GetWindowID(window_))
                running_ = false;
        }

        if (!running_)
            break;

        if (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(10);
            continue;
        }

        const auto now = SteadyClock::now();
        double delta = std::chrono::duration<double>(now - previous).count();
        previous = now;
        if (delta > 0.25)
            delta = 0.25;

        ensureActiveScene();

        SceneData* scene = activeScene();
        if (scene) {
            sceneRuntime_.sync(*scene);
            sceneRuntime_.tick();
            compositor_.render(renderer_, *scene, sceneRuntime_,
                config_.video.canvasWidth, config_.video.canvasHeight,
                config_.video.outputWidth, config_.video.outputHeight);
        }

        processVideoOutput(delta);

        if (stream_.hasStream() && !stream_.streaming()) {
            const std::string error = stream_.streamError();
            lastOutputError_ = error.empty() ? "Stream ended unexpectedly" : error;
            log::error("Stream stopped unexpectedly: %s", lastOutputError_.c_str());
            stream_.stopStream();
        }
        if (stream_.hasRecording() && !stream_.recording()) {
            const std::string error = stream_.recordError();
            lastOutputError_ = error.empty() ? "Recording ended unexpectedly" : error;
            log::error("Recording stopped unexpectedly: %s", lastOutputError_.c_str());
            stream_.stopRecording();
        }

        int drawableWidth = 0;
        int drawableHeight = 0;
        SDL_GL_GetDrawableSize(window_, &drawableWidth, &drawableHeight);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, drawableWidth, drawableHeight);
        glClearColor(0.055f, 0.055f, 0.086f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ui_.frame(*this, delta);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window_);

        if (dirty_ && secondsSince(SteadyClock::now()) - lastSaveTime_ > 2.0) {
            saveConfig();
        }
    }

    shutdown();
    return 0;
}

bool Application::initialize()
{
    initialized_ = true;

    paths::ensureDirs();
    log::init(paths::logFile());
    av_log_set_level(AV_LOG_WARNING);
    av_log_set_callback(ffmpegLogCallback);
    log::info("Vela %s starting", VELA_VERSION);

    config_ = ConfigStore::load();
    configLoaded_ = true;

    if (!std::getenv("DISPLAY")) {
        log::error("No X11 display found. Vela requires an X11 session (DISPLAY is not set).");
        return false;
    }

    SDL_SetHint(SDL_HINT_VIDEODRIVER, "x11");
    SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0) {
        log::error("SDL initialization failed: %s", SDL_GetError());
        return false;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);

    SDL_Rect usable {};
    SDL_GetDisplayUsableBounds(0, &usable);
    int width = std::min(1600, std::max(960, usable.w - 80));
    int height = std::min(900, std::max(600, usable.h - 80));

    window_ = SDL_CreateWindow("Vela Stream Studio",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        width, height,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window_) {
        log::error("Cannot create window: %s", SDL_GetError());
        return false;
    }

    SDL_SetWindowMinimumSize(window_, 1100, 700);
    if (SDL_Surface* icon = createWindowIcon()) {
        SDL_SetWindowIcon(window_, icon);
        SDL_FreeSurface(icon);
    }

    glContext_ = SDL_GL_CreateContext(window_);
    if (!glContext_) {
        log::error("Cannot create OpenGL context: %s", SDL_GetError());
        return false;
    }
    SDL_GL_MakeCurrent(window_, glContext_);
    SDL_GL_SetSwapInterval(1);

    if (!velaGlLoad()) {
        log::error("OpenGL 3.3 is required");
        return false;
    }

    const GLubyte* version = glGetString(GL_VERSION);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    log::info("OpenGL: %s (%s)", version ? reinterpret_cast<const char*>(version) : "?",
        renderer ? reinterpret_cast<const char*>(renderer) : "?");

    if (!renderer_.init()) {
        log::error("Renderer initialization failed");
        return false;
    }
    if (!compositor_.init()) {
        log::error("Compositor initialization failed");
        return false;
    }

    audio_.init();
    audio_.configure(config_.audio);

    if (!ui_.init(window_, glContext_)) {
        log::error("UI initialization failed");
        return false;
    }

    ensureActiveScene();
    if (SceneData* scene = activeScene()) {
        sceneRuntime_.sync(*scene);
        runtimeSceneId_ = scene->id;
    }

    lastSaveTime_ = secondsSince(SteadyClock::now());
    log::info("Vela is ready");
    return true;
}

void Application::shutdown()
{
    if (!initialized_)
        return;
    initialized_ = false;

    log::info("Shutting down");
    stream_.stopStream();
    stream_.stopRecording();

    if (configLoaded_)
        ConfigStore::save(config_);

    ui_.shutdown();
    audio_.shutdown();
    sceneRuntime_.shutdown();
    compositor_.shutdown();
    renderer_.shutdown();

    if (glContext_) {
        SDL_GL_DeleteContext(glContext_);
        glContext_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }

    SDL_Quit();
    log::shutdown();
}

SceneData* Application::activeScene()
{
    return findScene(config_.activeSceneId);
}

SceneData* Application::findScene(const std::string& id)
{
    for (SceneData& scene : config_.scenes) {
        if (scene.id == id)
            return &scene;
    }
    return nullptr;
}

SourceData* Application::findSource(const std::string& id)
{
    for (SceneData& scene : config_.scenes) {
        for (SourceData& source : scene.sources) {
            if (source.id == id)
                return &source;
        }
    }
    return nullptr;
}

void Application::setActiveScene(const std::string& id)
{
    if (config_.activeSceneId == id)
        return;
    config_.activeSceneId = id;
    markDirty();
}

void Application::ensureActiveScene()
{
    SceneData* scene = activeScene();
    if (!scene && !config_.scenes.empty()) {
        config_.activeSceneId = config_.scenes.front().id;
        scene = activeScene();
    }
    if (!scene)
        return;

    if (runtimeSceneId_ != scene->id) {
        sceneRuntime_.shutdown();
        runtimeSceneId_ = scene->id;
    }
}

void Application::processVideoOutput(double delta)
{
    if (!stream_.streaming() && !stream_.recording()) {
        videoAccumulator_ = 0.0;
        return;
    }

    const int fps = std::max(1, config_.video.fps);
    const double interval = 1.0 / static_cast<double>(fps);
    videoAccumulator_ += delta;

    if (videoAccumulator_ < interval)
        return;

    videoAccumulator_ = std::min(videoAccumulator_ - interval, interval);

    if (compositor_.width() <= 0 || compositor_.height() <= 0)
        return;

    const std::vector<uint8_t>& pixels = compositor_.readback();
    if (!pixels.empty())
        stream_.pushVideo(pixels.data(), compositor_.width(), compositor_.height());
}

void Application::saveConfig()
{
    if (ConfigStore::save(config_))
        log::info("Configuration saved");
    else
        log::error("Configuration save failed");
    dirty_ = false;
    lastSaveTime_ = secondsSince(SteadyClock::now());
}

void Application::startStream(std::string& error)
{
    if (stream_.startStream(config_, audio_, error)) {
        lastOutputError_.clear();
        markDirty();
        return;
    }
    lastOutputError_ = error;
    log::error("Stream start failed: %s", error.c_str());
}

void Application::stopStream()
{
    stream_.stopStream();
}

void Application::startRecording(std::string& error)
{
    if (stream_.startRecording(config_, audio_, error)) {
        lastOutputError_.clear();
        markDirty();
        return;
    }
    lastOutputError_ = error;
    log::error("Recording start failed: %s", error.c_str());
}

void Application::stopRecording()
{
    stream_.stopRecording();
}

}
