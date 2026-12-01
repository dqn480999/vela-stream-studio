#pragma once

#include "audio/AudioEngine.hpp"
#include "core/Config.hpp"
#include "render/Compositor.hpp"
#include "render/Renderer.hpp"
#include "scene/SceneRuntime.hpp"
#include "stream/StreamController.hpp"
#include "ui/UI.hpp"

#include <string>

struct SDL_Window;

namespace vela {

class Application {
public:
    Application();
    ~Application();

    int run();

    bool initialize();
    void shutdown();

    AppConfig& config() { return config_; }
    AudioEngine& audio() { return audio_; }
    StreamController& stream() { return stream_; }
    SceneRuntime& sceneRuntime() { return sceneRuntime_; }
    Renderer& renderer() { return renderer_; }
    Compositor& compositor() { return compositor_; }

    SceneData* activeScene();
    SceneData* findScene(const std::string& id);
    SourceData* findSource(const std::string& id);

    void setActiveScene(const std::string& id);
    void saveConfig();
    void markDirty() { dirty_ = true; }
    void requestQuit() { running_ = false; }

    void startStream(std::string& error);
    void stopStream();
    void startRecording(std::string& error);
    void stopRecording();

    bool streaming() const { return stream_.streaming(); }
    bool recording() const { return stream_.recording(); }

    const std::string& lastOutputError() const { return lastOutputError_; }
    void clearOutputError() { lastOutputError_.clear(); }

    SDL_Window* window() const { return window_; }

private:
    void processVideoOutput(double delta);
    void ensureActiveScene();

    AppConfig config_;
    SDL_Window* window_ = nullptr;
    void* glContext_ = nullptr;

    Renderer renderer_;
    Compositor compositor_;
    SceneRuntime sceneRuntime_;
    AudioEngine audio_;
    StreamController stream_;
    UI ui_;

    bool initialized_ = false;
    bool configLoaded_ = false;
    bool running_ = false;
    bool dirty_ = false;
    double lastSaveTime_ = 0.0;
    double videoAccumulator_ = 0.0;
    std::string runtimeSceneId_;
    std::string lastOutputError_;
};

}
