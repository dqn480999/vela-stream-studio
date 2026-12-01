#pragma once

#include "capture/X11Info.hpp"
#include "core/Config.hpp"
#include "ui/FileBrowser.hpp"

#include <string>
#include <vector>

struct SDL_Window;

namespace vela {

class Application;

class UI {
public:
    UI();
    ~UI();

    bool init(SDL_Window* window, void* glContext);
    void shutdown();
    void frame(Application& app, double delta);

private:
    void drawMenuBar(Application& app);
    void drawScenes(Application& app);
    void drawSources(Application& app);
    void drawPreview(Application& app);
    void drawProperties(Application& app);
    void drawAudio(Application& app);
    void drawSettings(Application& app);
    void drawGoLive(Application& app);
    void drawRenameDialog(Application& app);
    void drawNotifications();

    void buildLayout(unsigned int dockspaceId);
    void refreshWindows(bool force);
    void ensureSelection(Application& app);

    SceneData* activeScene(Application& app);
    SourceData* selectedSource(Application& app);

    void addScene(Application& app, const std::string& name);
    void addSource(Application& app, SourceType type);
    void deleteSelectedSource(Application& app);
    void duplicateSelectedSource(Application& app);
    void moveSelectedSource(Application& app, int direction);

    void startStreamAction(Application& app);
    void startRecordAction(Application& app);
    void notify(const std::string& message, bool error);

    bool initialized_ = false;
    bool layoutInitialized_ = false;

    std::string selectedSceneId_;
    std::string selectedSourceId_;

    bool settingsRequested_ = false;
    bool goLiveRequested_ = false;
    bool renameRequested_ = false;
    int settingsTabRequest_ = -1;

    bool showStreamKey_ = false;
    bool goLiveKeyLoaded_ = false;
    std::string streamKeyEdit_;

    std::vector<MonitorInfo> monitors_;
    std::vector<WindowInfo> windows_;
    double windowsRefreshTime_ = 0.0;

    FileBrowser browser_;

    std::string renameId_;
    int renameKind_ = 0;
    std::string renameBuffer_;

    std::string message_;
    bool messageIsError_ = false;
    double messageTime_ = -100.0;
};

}
