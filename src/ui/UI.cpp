#include "ui/UI.hpp"

#include "capture/X11Info.hpp"
#include "core/Application.hpp"
#include "core/Config.hpp"
#include "core/Log.hpp"
#include "core/Paths.hpp"
#include "stream/Twitch.hpp"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <imgui_internal.h>

#include <SDL2/SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

namespace vela {

namespace {

const ImVec4 kAccent(0.49f, 0.36f, 1.00f, 1.00f);
const ImVec4 kAccentHover(0.57f, 0.45f, 1.00f, 1.00f);
const ImVec4 kDanger(0.94f, 0.28f, 0.36f, 1.00f);
const ImVec4 kSuccess(0.30f, 0.85f, 0.55f, 1.00f);
const ImVec4 kWarning(0.98f, 0.70f, 0.25f, 1.00f);

void applyTheme()
{
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 8.0f;
    style.ScrollbarRounding = 8.0f;
    style.GrabRounding = 5.0f;
    style.TabRounding = 6.0f;
    style.WindowPadding = ImVec2(12.0f, 10.0f);
    style.FramePadding = ImVec2(9.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.ScrollbarSize = 12.0f;
    style.GrabMinSize = 10.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = ImVec4(0.91f, 0.91f, 0.96f, 1.00f);
    colors[ImGuiCol_TextDisabled] = ImVec4(0.45f, 0.45f, 0.58f, 1.00f);
    colors[ImGuiCol_WindowBg] = ImVec4(0.075f, 0.075f, 0.110f, 1.00f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.065f, 0.065f, 0.095f, 1.00f);
    colors[ImGuiCol_PopupBg] = ImVec4(0.100f, 0.100f, 0.150f, 0.98f);
    colors[ImGuiCol_Border] = ImVec4(0.170f, 0.170f, 0.250f, 1.00f);
    colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.120f, 0.120f, 0.180f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.160f, 0.160f, 0.250f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.200f, 0.200f, 0.320f, 1.00f);
    colors[ImGuiCol_TitleBg] = ImVec4(0.090f, 0.090f, 0.140f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.110f, 0.110f, 0.170f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.070f, 0.070f, 0.110f, 1.00f);
    colors[ImGuiCol_MenuBarBg] = ImVec4(0.070f, 0.070f, 0.105f, 1.00f);
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0.060f, 0.060f, 0.090f, 1.00f);
    colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.220f, 0.220f, 0.330f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.280f, 0.280f, 0.420f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.340f, 0.340f, 0.500f, 1.00f);
    colors[ImGuiCol_CheckMark] = kAccent;
    colors[ImGuiCol_SliderGrab] = kAccent;
    colors[ImGuiCol_SliderGrabActive] = kAccentHover;
    colors[ImGuiCol_Button] = ImVec4(0.160f, 0.160f, 0.260f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.220f, 0.220f, 0.360f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.280f, 0.280f, 0.460f, 1.00f);
    colors[ImGuiCol_Header] = ImVec4(0.160f, 0.160f, 0.260f, 1.00f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.220f, 0.220f, 0.360f, 1.00f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.260f, 0.260f, 0.420f, 1.00f);
    colors[ImGuiCol_Separator] = ImVec4(0.170f, 0.170f, 0.250f, 1.00f);
    colors[ImGuiCol_SeparatorHovered] = kAccent;
    colors[ImGuiCol_SeparatorActive] = kAccentHover;
    colors[ImGuiCol_ResizeGrip] = ImVec4(0.200f, 0.200f, 0.300f, 0.60f);
    colors[ImGuiCol_ResizeGripHovered] = kAccent;
    colors[ImGuiCol_ResizeGripActive] = kAccentHover;
    colors[ImGuiCol_Tab] = ImVec4(0.110f, 0.110f, 0.170f, 1.00f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.220f, 0.220f, 0.360f, 1.00f);
    colors[ImGuiCol_TabSelected] = ImVec4(0.180f, 0.160f, 0.300f, 1.00f);
    colors[ImGuiCol_TabDimmed] = ImVec4(0.090f, 0.090f, 0.140f, 1.00f);
    colors[ImGuiCol_TabDimmedSelected] = ImVec4(0.140f, 0.130f, 0.230f, 1.00f);
    colors[ImGuiCol_DockingPreview] = ImVec4(0.49f, 0.36f, 1.00f, 0.60f);
    colors[ImGuiCol_DockingEmptyBg] = ImVec4(0.055f, 0.055f, 0.086f, 1.00f);
    colors[ImGuiCol_PlotLines] = kAccent;
    colors[ImGuiCol_PlotLinesHovered] = kAccentHover;
    colors[ImGuiCol_PlotHistogram] = kAccent;
    colors[ImGuiCol_PlotHistogramHovered] = kAccentHover;
    colors[ImGuiCol_TableHeaderBg] = ImVec4(0.110f, 0.110f, 0.170f, 1.00f);
    colors[ImGuiCol_TableBorderStrong] = ImVec4(0.170f, 0.170f, 0.250f, 1.00f);
    colors[ImGuiCol_TableBorderLight] = ImVec4(0.130f, 0.130f, 0.200f, 1.00f);
    colors[ImGuiCol_TextSelectedBg] = ImVec4(0.49f, 0.36f, 1.00f, 0.35f);
    colors[ImGuiCol_NavCursor] = kAccent;
    colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.02f, 0.02f, 0.04f, 0.65f);
}

bool inputString(const char* label, std::string& value, ImGuiInputTextFlags flags = 0)
{
    char buffer[2048];
    std::snprintf(buffer, sizeof(buffer), "%s", value.c_str());
    if (ImGui::InputText(label, buffer, sizeof(buffer), flags)) {
        value = buffer;
        return true;
    }
    return false;
}

std::string trimCopy(const std::string& value)
{
    size_t begin = 0;
    size_t end = value.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(value[begin])))
        ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])))
        --end;
    return value.substr(begin, end - begin);
}

const char* sourceTypeLabel(SourceType type)
{
    switch (type) {
    case SourceType::Color: return "Color";
    case SourceType::Image: return "Image";
    case SourceType::Screen: return "Display Capture";
    case SourceType::Window: return "Window Capture";
    }
    return "Source";
}

const char* sourceTypeBadge(SourceType type)
{
    switch (type) {
    case SourceType::Color: return "C";
    case SourceType::Image: return "I";
    case SourceType::Screen: return "D";
    case SourceType::Window: return "W";
    }
    return "?";
}

ImVec4 sourceTypeColor(SourceType type)
{
    switch (type) {
    case SourceType::Color: return ImVec4(0.98f, 0.70f, 0.25f, 1.0f);
    case SourceType::Image: return ImVec4(0.30f, 0.85f, 0.55f, 1.0f);
    case SourceType::Screen: return ImVec4(0.35f, 0.65f, 1.00f, 1.0f);
    case SourceType::Window: return ImVec4(0.70f, 0.55f, 1.00f, 1.0f);
    }
    return ImVec4(1, 1, 1, 1);
}

std::string formatDuration(double seconds)
{
    if (seconds < 0.0)
        seconds = 0.0;
    const int total = static_cast<int>(seconds);
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
    return buffer;
}

void levelMeter(float linearLevel)
{
    const float db = 20.0f * std::log10(std::max(linearLevel, 1e-6f));
    const float normalized = std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);

    ImVec2 position = ImGui::GetCursorScreenPos();
    ImVec2 size(ImGui::GetContentRegionAvail().x, 9.0f);
    if (size.x < 4.0f)
        size.x = 4.0f;

    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(position, ImVec2(position.x + size.x, position.y + size.y),
        IM_COL32(26, 26, 40, 255), 3.0f);

    ImU32 color = IM_COL32(70, 220, 140, 255);
    if (normalized > 0.90f)
        color = IM_COL32(240, 80, 90, 255);
    else if (normalized > 0.72f)
        color = IM_COL32(245, 200, 70, 255);

    if (normalized > 0.0f) {
        draw->AddRectFilled(position, ImVec2(position.x + size.x * normalized, position.y + size.y),
            color, 3.0f);
    }

    ImGui::Dummy(size);
}

}

UI::UI() = default;

UI::~UI()
{
    shutdown();
}

bool UI::init(SDL_Window* window, void* glContext)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigWindowsMoveFromTitleBarOnly = true;

    static std::string iniPath = paths::imguiIni();
    io.IniFilename = iniPath.c_str();
    io.LogFilename = nullptr;

    if (!ImGui_ImplSDL2_InitForOpenGL(window, glContext)) {
        ImGui::DestroyContext();
        return false;
    }
    if (!ImGui_ImplOpenGL3_Init("#version 330 core")) {
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext();
        return false;
    }

    applyTheme();

    const ImWchar* glyphRanges = io.Fonts->GetGlyphRangesCyrillic();
    const char* candidates[] = {
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"
    };

    ImFont* font = nullptr;
    for (const char* path : candidates) {
        if (!std::filesystem::exists(path))
            continue;
        ImFontConfig config;
        config.OversampleH = 2;
        config.OversampleV = 2;
        config.PixelSnapH = true;
        font = io.Fonts->AddFontFromFileTTF(path, 16.0f, &config, glyphRanges);
        if (font)
            break;
    }
    if (!font)
        io.Fonts->AddFontDefault();

    layoutInitialized_ = std::filesystem::exists(paths::imguiIni());
    monitors_ = listMonitors();
    windows_ = listWindows();
    windowsRefreshTime_ = 0.0;

    initialized_ = true;
    return true;
}

void UI::shutdown()
{
    if (!initialized_)
        return;
    initialized_ = false;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
}

void UI::frame(Application& app, double delta)
{
    (void)delta;

    if (selectedSceneId_.empty())
        selectedSceneId_ = app.config().activeSceneId;

    ensureSelection(app);
    refreshWindows(false);

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    const ImGuiWindowFlags hostFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse
        | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus
        | ImGuiWindowFlags_MenuBar;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("##VelaRoot", nullptr, hostFlags);
    ImGui::PopStyleVar(3);

    drawMenuBar(app);

    const ImGuiID dockspaceId = ImGui::GetID("VelaDockspace");
    ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);
    if (!layoutInitialized_) {
        buildLayout(dockspaceId);
        layoutInitialized_ = true;
    }

    ImGui::End();

    drawScenes(app);
    drawSources(app);
    drawPreview(app);
    drawProperties(app);
    drawAudio(app);
    drawSettings(app);
    drawGoLive(app);
    drawRenameDialog(app);
    browser_.draw();
    drawNotifications();

    ImGuiIO& io = ImGui::GetIO();
    if (!io.WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_F9))
            startStreamAction(app);
        if (ImGui::IsKeyPressed(ImGuiKey_F10))
            startRecordAction(app);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))
        app.saveConfig();
}

void UI::buildLayout(unsigned int dockspaceId)
{
    ImGui::DockBuilderRemoveNode(dockspaceId);
    ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspaceId, ImGui::GetMainViewport()->WorkSize);

    ImGuiID center = dockspaceId;
    ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.18f, nullptr, &center);
    ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.24f, nullptr, &center);
    ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.26f, nullptr, &center);
    ImGuiID leftTop = ImGui::DockBuilderSplitNode(left, ImGuiDir_Up, 0.42f, nullptr, &left);

    ImGui::DockBuilderDockWindow("Scenes", leftTop);
    ImGui::DockBuilderDockWindow("Sources", left);
    ImGui::DockBuilderDockWindow("Preview", center);
    ImGui::DockBuilderDockWindow("Properties", right);
    ImGui::DockBuilderDockWindow("Audio Mixer", bottom);
    ImGui::DockBuilderFinish(dockspaceId);
}

void UI::drawMenuBar(Application& app)
{
    if (!ImGui::BeginMenuBar())
        return;

    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Save configuration", "Ctrl+S"))
            app.saveConfig();
        ImGui::Separator();
        if (ImGui::MenuItem("Quit"))
            app.requestQuit();
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Scene")) {
        if (ImGui::MenuItem("New Scene"))
            addScene(app, "Scene " + std::to_string(app.config().scenes.size() + 1));
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Source")) {
        if (ImGui::MenuItem("Color Source"))
            addSource(app, SourceType::Color);
        if (ImGui::MenuItem("Image"))
            addSource(app, SourceType::Image);
        ImGui::Separator();
        if (ImGui::MenuItem("Display Capture"))
            addSource(app, SourceType::Screen);
        if (ImGui::MenuItem("Window Capture"))
            addSource(app, SourceType::Window);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Stream")) {
        if (ImGui::MenuItem(app.streaming() ? "Stop Streaming" : "Go Live...", "F9"))
            startStreamAction(app);
        if (ImGui::MenuItem(app.recording() ? "Stop Recording" : "Start Recording", "F10"))
            startRecordAction(app);
        ImGui::Separator();
        if (ImGui::MenuItem("Twitch Dashboard"))
            twitch::openStreamDashboard();
        if (ImGui::MenuItem("Open Twitch Chat", nullptr, false, !app.config().stream.channel.empty()))
            twitch::openChat(app.config().stream.channel);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Tools")) {
        if (ImGui::MenuItem("Settings...")) {
            settingsTabRequest_ = 0;
            settingsRequested_ = true;
        }
        if (ImGui::MenuItem("About Vela")) {
            settingsTabRequest_ = 4;
            settingsRequested_ = true;
        }
        ImGui::EndMenu();
    }

    const float rightBoundary = ImGui::GetWindowWidth() - 360.0f;
    if (rightBoundary > ImGui::GetCursorPosX() + 24.0f)
        ImGui::SameLine(rightBoundary);

    if (app.streaming()) {
        ImGui::TextColored(kDanger, "● LIVE");
        ImGui::SameLine();
        ImGui::Text("%s", formatDuration(app.stream().streamDuration()).c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("%.0f kbps", app.stream().streamBitrateKbps());
    } else {
        ImGui::TextDisabled("Offline");
    }

    if (app.recording()) {
        ImGui::SameLine();
        ImGui::TextColored(kWarning, "● REC %s", formatDuration(app.stream().recordDuration()).c_str());
    }

    ImGui::EndMenuBar();
}

void UI::drawScenes(Application& app)
{
    ImGui::Begin("Scenes");

    if (ImGui::Button("+ New Scene", ImVec2(-1.0f, 0.0f)))
        addScene(app, "Scene " + std::to_string(app.config().scenes.size() + 1));

    ImGui::Separator();

    std::string deleteSceneId;
    std::string duplicateSceneId;

    for (SceneData& scene : app.config().scenes) {
        ImGui::PushID(scene.id.c_str());
        if (ImGui::Selectable(scene.name.c_str(), scene.id == app.config().activeSceneId)) {
            app.setActiveScene(scene.id);
            selectedSceneId_ = scene.id;
            selectedSourceId_.clear();
        }
        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::MenuItem("Rename")) {
                renameKind_ = 0;
                renameId_ = scene.id;
                renameBuffer_ = scene.name;
                renameRequested_ = true;
            }
            if (ImGui::MenuItem("Duplicate"))
                duplicateSceneId = scene.id;
            ImGui::Separator();
            ImGui::BeginDisabled(app.config().scenes.size() <= 1);
            if (ImGui::MenuItem("Delete"))
                deleteSceneId = scene.id;
            ImGui::EndDisabled();
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }

    if (!duplicateSceneId.empty()) {
        auto it = std::find_if(app.config().scenes.begin(), app.config().scenes.end(),
            [&](const SceneData& scene) { return scene.id == duplicateSceneId; });
        if (it != app.config().scenes.end()) {
            SceneData copy = *it;
            copy.id = ConfigStore::newId();
            copy.name += " Copy";
            for (SourceData& source : copy.sources)
                source.id = ConfigStore::newId();
            const size_t index = static_cast<size_t>(it - app.config().scenes.begin());
            app.config().scenes.insert(app.config().scenes.begin() + static_cast<std::ptrdiff_t>(index) + 1, std::move(copy));
            app.setActiveScene(app.config().scenes[index + 1].id);
            selectedSourceId_.clear();
            app.markDirty();
        }
    }

    if (!deleteSceneId.empty()) {
        auto it = std::find_if(app.config().scenes.begin(), app.config().scenes.end(),
            [&](const SceneData& scene) { return scene.id == deleteSceneId; });
        if (it != app.config().scenes.end() && app.config().scenes.size() > 1) {
            const bool wasActive = app.config().activeSceneId == deleteSceneId;
            app.config().scenes.erase(it);
            if (wasActive)
                app.setActiveScene(app.config().scenes.front().id);
            selectedSourceId_.clear();
            app.markDirty();
        }
    }

    ImGui::End();
}

void UI::drawSources(Application& app)
{
    ImGui::Begin("Sources");

    if (ImGui::Button("+ Add Source", ImVec2(-1.0f, 0.0f)))
        ImGui::OpenPopup("##add_source");

    if (ImGui::BeginPopup("##add_source")) {
        if (ImGui::MenuItem("Color Source"))
            addSource(app, SourceType::Color);
        if (ImGui::MenuItem("Image"))
            addSource(app, SourceType::Image);
        ImGui::Separator();
        if (ImGui::MenuItem("Display Capture"))
            addSource(app, SourceType::Screen);
        if (ImGui::MenuItem("Window Capture"))
            addSource(app, SourceType::Window);
        ImGui::EndPopup();
    }

    ImGui::Separator();

    SceneData* scene = activeScene(app);
    if (!scene || scene->sources.empty()) {
        ImGui::TextDisabled("No sources yet");
        ImGui::End();
        return;
    }

    std::vector<std::string> ids;
    ids.reserve(scene->sources.size());
    for (const SourceData& source : scene->sources)
        ids.push_back(source.id);

    bool stopped = false;
    for (int index = static_cast<int>(ids.size()) - 1; index >= 0 && !stopped; --index) {
        SourceData* source = nullptr;
        for (SourceData& candidate : scene->sources) {
            if (candidate.id == ids[static_cast<size_t>(index)]) {
                source = &candidate;
                break;
            }
        }
        if (!source)
            continue;

        ImGui::PushID(source->id.c_str());

        bool visible = source->transform.visible;
        if (ImGui::Checkbox("##visible", &visible)) {
            source->transform.visible = visible;
            app.markDirty();
        }
        ImGui::SameLine();

        ImGui::TextColored(sourceTypeColor(source->type), "%s", sourceTypeBadge(source->type));
        ImGui::SameLine();

        if (ImGui::Selectable(source->name.c_str(), source->id == selectedSourceId_))
            selectedSourceId_ = source->id;

        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::MenuItem("Rename")) {
                selectedSourceId_ = source->id;
                renameKind_ = 1;
                renameId_ = source->id;
                renameBuffer_ = source->name;
                renameRequested_ = true;
            }
            if (ImGui::MenuItem("Duplicate")) {
                selectedSourceId_ = source->id;
                duplicateSelectedSource(app);
                stopped = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Bring Forward", nullptr, false, index + 1 < static_cast<int>(scene->sources.size()))) {
                selectedSourceId_ = source->id;
                moveSelectedSource(app, 1);
                stopped = true;
            }
            if (ImGui::MenuItem("Send Backward", nullptr, false, index > 0)) {
                selectedSourceId_ = source->id;
                moveSelectedSource(app, -1);
                stopped = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete")) {
                selectedSourceId_ = source->id;
                deleteSelectedSource(app);
                stopped = true;
            }
            ImGui::EndPopup();
        }

        ImGui::PopID();
    }

    ImGui::End();
}

void UI::drawPreview(Application& app)
{
    ImGui::Begin("Preview");

    if (app.streaming()) {
        ImGui::PushStyleColor(ImGuiCol_Button, kDanger);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.98f, 0.40f, 0.46f, 1.0f));
        if (ImGui::Button("Stop Streaming", ImVec2(160.0f, 0.0f)))
            startStreamAction(app);
        ImGui::PopStyleColor(2);
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kAccentHover);
        if (ImGui::Button("Go Live", ImVec2(160.0f, 0.0f)))
            startStreamAction(app);
        ImGui::PopStyleColor(2);
    }

    ImGui::SameLine();
    if (app.recording()) {
        ImGui::PushStyleColor(ImGuiCol_Button, kWarning);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 0.78f, 0.38f, 1.0f));
        if (ImGui::Button("Stop Recording", ImVec2(160.0f, 0.0f)))
            startRecordAction(app);
        ImGui::PopStyleColor(2);
    } else {
        if (ImGui::Button("Record", ImVec2(160.0f, 0.0f)))
            startRecordAction(app);
    }

    ImGui::SameLine();
    if (app.streaming()) {
        ImGui::TextColored(kDanger, "LIVE %s", formatDuration(app.stream().streamDuration()).c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("%.0f kbps · %d dropped", app.stream().streamBitrateKbps(), app.stream().droppedFrames());
    } else {
        ImGui::TextDisabled("Ready to stream");
    }

    if (app.recording()) {
        ImGui::SameLine();
        ImGui::TextColored(kWarning, "REC %s", formatDuration(app.stream().recordDuration()).c_str());
    }

    if (!app.lastOutputError().empty()) {
        ImGui::TextColored(kDanger, "%s", app.lastOutputError().c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("Dismiss"))
            app.clearOutputError();
    }

    ImGui::Separator();

    const int outputWidth = app.compositor().width();
    const int outputHeight = app.compositor().height();
    if (outputWidth <= 0 || outputHeight <= 0) {
        ImGui::TextDisabled("Preview is not available");
        ImGui::End();
        return;
    }

    ImVec2 available = ImGui::GetContentRegionAvail();
    if (available.x < 16.0f || available.y < 16.0f) {
        ImGui::End();
        return;
    }

    const float aspect = static_cast<float>(outputWidth) / static_cast<float>(outputHeight);
    float imageWidth = available.x;
    float imageHeight = imageWidth / aspect;
    if (imageHeight > available.y) {
        imageHeight = available.y;
        imageWidth = imageHeight * aspect;
    }
    imageWidth = std::max(imageWidth, 1.0f);
    imageHeight = std::max(imageHeight, 1.0f);

    ImVec2 cursor = ImGui::GetCursorScreenPos();
    ImVec2 imagePosition(cursor.x + (available.x - imageWidth) * 0.5f,
        cursor.y + (available.y - imageHeight) * 0.5f);
    ImGui::SetCursorScreenPos(imagePosition);

    ImGui::Image(static_cast<ImTextureID>(app.compositor().texture()),
        ImVec2(imageWidth, imageHeight), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

    ImVec2 imageMin = ImGui::GetItemRectMin();
    ImVec2 imageMax = ImGui::GetItemRectMax();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRect(imageMin, imageMax, IM_COL32(58, 58, 88, 255), 0.0f, 0, 1.5f);

    const int canvasWidth = std::max(1, app.config().video.canvasWidth);
    const int canvasHeight = std::max(1, app.config().video.canvasHeight);
    const float scaleX = imageWidth / static_cast<float>(canvasWidth);
    const float scaleY = imageHeight / static_cast<float>(canvasHeight);

    SourceData* selected = selectedSource(app);
    if (selected && selected->transform.visible) {
        ImVec2 topLeft(imageMin.x + selected->transform.x * scaleX,
            imageMin.y + selected->transform.y * scaleY);
        ImVec2 bottomRight(topLeft.x + selected->transform.width * scaleX,
            topLeft.y + selected->transform.height * scaleY);
        draw->AddRect(topLeft, bottomRight, IM_COL32(255, 196, 0, 230), 0.0f, 0, 2.0f);
    }

    char info[128];
    std::snprintf(info, sizeof(info), "%dx%d  ·  %d fps", outputWidth, outputHeight, app.config().video.fps);
    draw->AddText(ImVec2(imageMin.x + 10.0f, imageMin.y + 8.0f), IM_COL32(205, 205, 225, 230), info);

    if (app.streaming()) {
        const char* label = "● LIVE";
        ImVec2 textSize = ImGui::CalcTextSize(label);
        ImVec2 badgeMin(imageMax.x - textSize.x - 24.0f, imageMin.y + 8.0f);
        ImVec2 badgeMax(imageMax.x - 8.0f, imageMin.y + textSize.y + 14.0f);
        draw->AddRectFilled(badgeMin, badgeMax, IM_COL32(190, 40, 55, 235), 4.0f);
        draw->AddText(ImVec2(badgeMin.x + 8.0f, badgeMin.y + 3.0f), IM_COL32(255, 255, 255, 255), label);
    }

    ImGui::End();
}

void UI::drawProperties(Application& app)
{
    ImGui::Begin("Properties");

    SourceData* source = selectedSource(app);
    if (!source) {
        ImGui::TextDisabled("Select a source to edit its properties");
        ImGui::End();
        return;
    }

    ImGui::SetNextItemWidth(-150.0f);
    if (inputString("##source_name", source->name))
        app.markDirty();

    ImGui::SameLine();
    ImGui::TextColored(sourceTypeColor(source->type), "[%s]", sourceTypeLabel(source->type));

    ImGui::SeparatorText("Transform");

    bool changed = false;
    ImGui::SetNextItemWidth(-1.0f);
    changed |= ImGui::DragFloat("##position_x", &source->transform.x, 1.0f, -20000.0f, 20000.0f, "X  %.1f");
    ImGui::SetNextItemWidth(-1.0f);
    changed |= ImGui::DragFloat("##position_y", &source->transform.y, 1.0f, -20000.0f, 20000.0f, "Y  %.1f");
    ImGui::SetNextItemWidth(-1.0f);
    changed |= ImGui::DragFloat("##size_w", &source->transform.width, 1.0f, 1.0f, 20000.0f, "Width  %.1f");
    ImGui::SetNextItemWidth(-1.0f);
    changed |= ImGui::DragFloat("##size_h", &source->transform.height, 1.0f, 1.0f, 20000.0f, "Height  %.1f");

    ImGui::SetNextItemWidth(-1.0f);
    changed |= ImGui::SliderFloat("##rotation", &source->transform.rotation, -180.0f, 180.0f, "Rotation  %.0f deg");

    float opacityPercent = source->transform.opacity * 100.0f;
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##opacity", &opacityPercent, 0.0f, 100.0f, "Opacity  %.0f%%")) {
        source->transform.opacity = opacityPercent / 100.0f;
        changed = true;
    }

    changed |= ImGui::Checkbox("Flip horizontally", &source->transform.flipH);
    ImGui::SameLine();
    changed |= ImGui::Checkbox("Flip vertically", &source->transform.flipV);

    if (ImGui::Button("Fit to canvas")) {
        source->transform.x = 0.0f;
        source->transform.y = 0.0f;
        source->transform.width = static_cast<float>(app.config().video.canvasWidth);
        source->transform.height = static_cast<float>(app.config().video.canvasHeight);
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Center")) {
        source->transform.x = (static_cast<float>(app.config().video.canvasWidth) - source->transform.width) * 0.5f;
        source->transform.y = (static_cast<float>(app.config().video.canvasHeight) - source->transform.height) * 0.5f;
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset")) {
        source->transform.x = 0.0f;
        source->transform.y = 0.0f;
        source->transform.width = static_cast<float>(app.config().video.canvasWidth);
        source->transform.height = static_cast<float>(app.config().video.canvasHeight);
        source->transform.rotation = 0.0f;
        source->transform.opacity = 1.0f;
        source->transform.flipH = false;
        source->transform.flipV = false;
        changed = true;
    }

    ImGui::SeparatorText("Source");

    if (source->type == SourceType::Color) {
        float rgba[4];
        unpackColor(source->settings.color, rgba[0], rgba[1], rgba[2], rgba[3]);
        if (ImGui::ColorEdit4("Color", rgba, ImGuiColorEditFlags_AlphaBar)) {
            source->settings.color = packColor(rgba[0], rgba[1], rgba[2], rgba[3]);
            changed = true;
        }
    } else if (source->type == SourceType::Image) {
        ImGui::TextUnformatted("Image file");
        if (inputString("##image_path", source->settings.imagePath))
            changed = true;
        if (ImGui::Button("Browse...", ImVec2(140.0f, 0.0f))) {
            std::filesystem::path current(source->settings.imagePath);
            std::string directory = current.has_parent_path() ? current.parent_path().string() : paths::home();
            const std::string sourceId = source->id;
            browser_.openFile(directory, "Select Image",
                { ".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif" },
                [&app, sourceId](const std::string& path) {
                    SourceData* target = app.findSource(sourceId);
                    if (!target)
                        return;
                    target->settings.imagePath = path;
                    app.markDirty();
                });
        }

        const char* modes[] = { "Stretch", "Fit" };
        int mode = source->settings.imageMode == "fit" ? 1 : 0;
        if (ImGui::Combo("Scaling", &mode, modes, 2)) {
            source->settings.imageMode = mode == 1 ? "fit" : "stretch";
            changed = true;
        }

        if (ISource* runtime = app.sceneRuntime().find(source->id)) {
            if (runtime->width() > 0)
                ImGui::TextDisabled("Native size: %dx%d", runtime->width(), runtime->height());
        }
    } else if (source->type == SourceType::Screen) {
        if (monitors_.empty())
            monitors_ = listMonitors();

        std::string currentMonitor = "Display " + std::to_string(source->settings.monitor);
        for (const MonitorInfo& monitor : monitors_) {
            if (monitor.index == source->settings.monitor) {
                char label[160];
                std::snprintf(label, sizeof(label), "%s (%dx%d)",
                    monitor.name.empty() ? "Display" : monitor.name.c_str(), monitor.width, monitor.height);
                currentMonitor = label;
                break;
            }
        }

        if (ImGui::BeginCombo("Monitor", currentMonitor.c_str())) {
            for (const MonitorInfo& monitor : monitors_) {
                char label[160];
                std::snprintf(label, sizeof(label), "%s (%dx%d)",
                    monitor.name.empty() ? "Display" : monitor.name.c_str(), monitor.width, monitor.height);
                const bool selected = monitor.index == source->settings.monitor;
                if (ImGui::Selectable(label, selected)) {
                    source->settings.monitor = monitor.index;
                    changed = true;
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        if (ImGui::Button("Refresh monitors"))
            monitors_ = listMonitors();

        changed |= ImGui::Checkbox("Show cursor", &source->settings.showCursor);
    } else if (source->type == SourceType::Window) {
        std::string currentWindow = "Select a window...";
        if (source->settings.windowId != 0) {
            currentWindow = source->settings.windowTitle.empty()
                ? "Window " + std::to_string(source->settings.windowId)
                : source->settings.windowTitle;
        }

        if (ImGui::BeginCombo("Window", currentWindow.c_str())) {
            for (const WindowInfo& window : windows_) {
                const bool selected = window.id == source->settings.windowId;
                if (ImGui::Selectable(window.title.c_str(), selected)) {
                    source->settings.windowId = window.id;
                    source->settings.windowTitle = window.title;
                    if (source->name == "Window Capture" || source->name.empty())
                        source->name = window.title;
                    changed = true;
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        if (ImGui::Button("Refresh windows"))
            refreshWindows(true);
    }

    if (source->type == SourceType::Screen || source->type == SourceType::Window) {
        const int rates[] = { 30, 60, 90, 120, 144 };
        int rateIndex = 1;
        for (int i = 0; i < 5; ++i) {
            if (rates[i] == source->settings.captureFps) {
                rateIndex = i;
                break;
            }
        }
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("Capture rate", &rateIndex, "30 fps\0" "60 fps\0" "90 fps\0" "120 fps\0" "144 fps\0")) {
            source->settings.captureFps = rates[rateIndex];
            changed = true;
        }

        if (ISource* runtime = app.sceneRuntime().find(source->id)) {
            if (runtime->width() > 0)
                ImGui::TextDisabled("Captured size: %dx%d", runtime->width(), runtime->height());
        }
    }

    if (changed)
        app.markDirty();

    ImGui::End();
}

void UI::drawAudio(Application& app)
{
    ImGui::Begin("Audio Mixer");

    if (ImGui::Button("Refresh devices")) {
        app.audio().refreshDevices();
        app.audio().configure(app.config().audio);
    }
    ImGui::SameLine();
    ImGui::TextDisabled("PulseAudio / PipeWire");

    ImGui::Separator();

    const AudioDevices devices = app.audio().devices();

    auto configureNow = [&app]() {
        app.audio().configure(app.config().audio);
        app.markDirty();
    };

    if (ImGui::BeginTable("##audio_channels", 2,
            ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Desktop", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Microphone", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();

        for (int channelIndex = 0; channelIndex < 2; ++channelIndex) {
            ImGui::TableSetColumnIndex(channelIndex);
            const bool microphone = channelIndex == 1;
            ImGui::PushID(microphone ? "mic" : "desktop");

            ImGui::TextColored(microphone ? kSuccess : ImVec4(0.35f, 0.65f, 1.0f, 1.0f), "%s",
                microphone ? "Microphone" : "Desktop Audio");

            const bool connected = microphone ? app.audio().micConnected() : app.audio().desktopConnected();
            ImGui::SameLine();
            ImGui::TextColored(connected ? kSuccess : ImVec4(0.55f, 0.55f, 0.68f, 1.0f), "%s",
                connected ? "● connected" : "○ no signal");

            std::string selectedDevice = microphone
                ? app.config().audio.micDevice
                : app.config().audio.desktopDevice;

            std::string preview = "System default";
            if (microphone) {
                for (const AudioEndpoint& source : devices.sources) {
                    if (source.name == selectedDevice) {
                        preview = source.description;
                        break;
                    }
                }
            } else {
                for (const AudioEndpoint& sink : devices.sinks) {
                    if (sink.monitorSource == selectedDevice) {
                        preview = sink.description + " (Monitor)";
                        break;
                    }
                }
            }

            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::BeginCombo("##device", preview.c_str())) {
                if (microphone) {
                    if (ImGui::Selectable("System default", selectedDevice.empty())) {
                        app.config().audio.micDevice.clear();
                        configureNow();
                    }
                    for (const AudioEndpoint& source : devices.sources) {
                        const bool selected = source.name == selectedDevice;
                        const std::string label = source.description + (source.monitor ? " (Monitor)" : "");
                        if (ImGui::Selectable(label.c_str(), selected)) {
                            app.config().audio.micDevice = source.name;
                            configureNow();
                        }
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }
                } else {
                    if (ImGui::Selectable("System default", selectedDevice.empty())) {
                        app.config().audio.desktopDevice.clear();
                        configureNow();
                    }
                    for (const AudioEndpoint& sink : devices.sinks) {
                        const bool selected = sink.monitorSource == selectedDevice;
                        const std::string label = sink.description + " (Monitor)";
                        if (ImGui::Selectable(label.c_str(), selected)) {
                            app.config().audio.desktopDevice = sink.monitorSource;
                            configureNow();
                        }
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }

            levelMeter(microphone ? app.audio().micLevel() : app.audio().desktopLevel());

            float& volume = microphone ? app.config().audio.micVolume : app.config().audio.desktopVolume;
            float percent = volume * 100.0f;
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::SliderFloat("##volume", &percent, 0.0f, 100.0f, "Volume  %.0f%%")) {
                volume = percent / 100.0f;
                configureNow();
            }

            bool muted = microphone ? app.config().audio.micMuted : app.config().audio.desktopMuted;
            if (ImGui::Checkbox("Mute", &muted)) {
                if (microphone)
                    app.config().audio.micMuted = muted;
                else
                    app.config().audio.desktopMuted = muted;
                configureNow();
            }

            if (microphone) {
                ImGui::SameLine();
                const bool denoiseAvailable = app.audio().denoiseAvailable();
                if (!denoiseAvailable)
                    ImGui::BeginDisabled();
                bool denoise = app.config().audio.micDenoise;
                if (ImGui::Checkbox("Noise suppression", &denoise)) {
                    app.config().audio.micDenoise = denoise;
                    configureNow();
                }
                if (!denoiseAvailable) {
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    ImGui::TextDisabled("(RNNoise missing)");
                }
            }

            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    ImGui::End();
}

void UI::drawSettings(Application& app)
{
    if (settingsRequested_) {
        settingsRequested_ = false;
        ImGui::OpenPopup("Settings");
    }

    ImGui::SetNextWindowSize(ImVec2(640.0f, 540.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Settings", nullptr, ImGuiWindowFlags_NoSavedSettings))
        return;

    const auto tabFlag = [this](int index) {
        return settingsTabRequest_ == index ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
    };

    if (ImGui::BeginTabBar("##settings_tabs")) {
        if (ImGui::BeginTabItem("Video", nullptr, tabFlag(0))) {
            bool changed = false;

            const bool outputActive = app.streaming() || app.recording();
            if (outputActive)
                ImGui::TextColored(kWarning, "Stop streaming or recording to change video settings.");
            ImGui::BeginDisabled(outputActive);

            int canvasWidth = app.config().video.canvasWidth;
            int canvasHeight = app.config().video.canvasHeight;
            int outputWidth = app.config().video.outputWidth;
            int outputHeight = app.config().video.outputHeight;

            ImGui::SeparatorText("Canvas");
            ImGui::SetNextItemWidth(160.0f);
            changed |= ImGui::InputInt("Width##canvas", &canvasWidth, 2, 16);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(160.0f);
            changed |= ImGui::InputInt("Height##canvas", &canvasHeight, 2, 16);

            ImGui::SeparatorText("Output");
            ImGui::SetNextItemWidth(160.0f);
            changed |= ImGui::InputInt("Width##output", &outputWidth, 2, 16);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(160.0f);
            changed |= ImGui::InputInt("Height##output", &outputHeight, 2, 16);

            const int rates[] = { 30, 60, 120, 144 };
            int rateIndex = 0;
            for (int i = 0; i < 4; ++i) {
                if (rates[i] == app.config().video.fps) {
                    rateIndex = i;
                    break;
                }
            }
            ImGui::SetNextItemWidth(160.0f);
            if (ImGui::Combo("Frame rate", &rateIndex, "30 fps\0" "60 fps\0" "120 fps\0" "144 fps\0")) {
                app.config().video.fps = rates[rateIndex];
                changed = true;
            }

            if (ImGui::Button("Reset to 1920x1080 @ 30")) {
                app.config().video.canvasWidth = 1920;
                app.config().video.canvasHeight = 1080;
                app.config().video.outputWidth = 1920;
                app.config().video.outputHeight = 1080;
                app.config().video.fps = 30;
                changed = true;
            }

            if (changed) {
                auto snap = [](int& value) {
                    value = std::clamp(value, 2, 7680);
                    if (value % 2 != 0)
                        --value;
                };
                snap(canvasWidth);
                snap(canvasHeight);
                snap(outputWidth);
                snap(outputHeight);
                app.config().video.canvasWidth = canvasWidth;
                app.config().video.canvasHeight = canvasHeight;
                app.config().video.outputWidth = outputWidth;
                app.config().video.outputHeight = outputHeight;
                app.markDirty();
            }

            ImGui::EndDisabled();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Encoder", nullptr, tabFlag(1))) {
            bool changed = false;

            const char* presets[] = { "ultrafast", "superfast", "veryfast", "faster", "fast", "medium", "slow", "slower" };
            int presetIndex = 2;
            for (int i = 0; i < 8; ++i) {
                if (app.config().encoder.preset == presets[i]) {
                    presetIndex = i;
                    break;
                }
            }
            ImGui::SetNextItemWidth(200.0f);
            if (ImGui::Combo("x264 preset", &presetIndex, presets, 8)) {
                app.config().encoder.preset = presets[presetIndex];
                changed = true;
            }

            ImGui::TextUnformatted("Video bitrate");
            ImGui::SetNextItemWidth(-1.0f);
            changed |= ImGui::SliderInt("##video_bitrate", &app.config().encoder.videoBitrateKbps, 1000, 20000, "%d kbps");

            ImGui::TextUnformatted("Keyframe interval");
            ImGui::SetNextItemWidth(-1.0f);
            changed |= ImGui::SliderInt("##keyframe_interval", &app.config().encoder.keyframeInterval, 1, 10, "%d s");

            ImGui::TextUnformatted("Audio bitrate");
            ImGui::SetNextItemWidth(-1.0f);
            changed |= ImGui::SliderInt("##audio_bitrate", &app.config().encoder.audioBitrateKbps, 64, 320, "%d kbps");

            ImGui::TextDisabled("Changes apply to the next stream or recording.");
            if (changed)
                app.markDirty();

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Stream", nullptr, tabFlag(2))) {
            bool changed = false;

            const auto& servers = twitch::ingests();
            const twitch::IngestServer* current = twitch::findIngest(app.config().stream.ingest);
            const char* preview = current ? current->label.c_str() : "Automatic (Global)";

            ImGui::SetNextItemWidth(320.0f);
            if (ImGui::BeginCombo("Ingest server", preview)) {
                for (const twitch::IngestServer& server : servers) {
                    const bool selected = server.id == app.config().stream.ingest;
                    if (ImGui::Selectable(server.label.c_str(), selected)) {
                        app.config().stream.ingest = server.id;
                        changed = true;
                    }
                    if (selected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            if (app.config().stream.ingest == "custom") {
                ImGui::TextUnformatted("Custom ingest URL");
                ImGui::SetNextItemWidth(-1.0f);
                if (inputString("##custom_ingest", app.config().stream.customIngest))
                    changed = true;
                ImGui::TextDisabled("The stream key is appended to this URL.");
            }

            ImGui::TextUnformatted("Stream key");
            ImGui::SetNextItemWidth(-1.0f);
            const ImGuiInputTextFlags keyFlags = showStreamKey_ ? 0 : ImGuiInputTextFlags_Password;
            if (inputString("##stream_key", app.config().stream.streamKey, keyFlags))
                changed = true;

            ImGui::Checkbox("Show key", &showStreamKey_);
            ImGui::SameLine();
            if (ImGui::Button("Open Twitch Dashboard"))
                twitch::openStreamDashboard();
            ImGui::SameLine();
            if (ImGui::Button("Paste key")) {
                char* clipboard = SDL_GetClipboardText();
                if (clipboard) {
                    app.config().stream.streamKey = trimCopy(clipboard);
                    SDL_free(clipboard);
                    changed = true;
                }
            }

            if (app.config().stream.streamKey.empty()) {
                ImGui::TextDisabled("A stream key is required to go live.");
            } else if (twitch::looksLikeStreamKey(app.config().stream.streamKey)) {
                ImGui::TextColored(kSuccess, "Stream key format looks valid: %s",
                    twitch::maskStreamKey(app.config().stream.streamKey).c_str());
            } else {
                ImGui::TextColored(kWarning, "Stream key looks unusual, double-check it.");
            }

            ImGui::TextUnformatted("Channel name (optional)");
            ImGui::SetNextItemWidth(-1.0f);
            if (inputString("##channel_name", app.config().stream.channel))
                changed = true;
            ImGui::TextDisabled("Channel name is used for the Twitch chat shortcut.");

            ImGui::Separator();
            ImGui::TextWrapped("1. Open the Twitch dashboard.  2. Copy the primary stream key.  "
                               "3. Paste it here. The key is stored locally in a 0600 file.");
            ImGui::TextDisabled("Ingest URL: %s", twitch::ingestUrl(app.config().stream).c_str());

            if (changed)
                app.markDirty();

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Recording", nullptr, tabFlag(3))) {
            bool changed = false;

            ImGui::SetNextItemWidth(-140.0f);
            if (inputString("Folder", app.config().record.directory))
                changed = true;
            ImGui::SameLine();
            if (ImGui::Button("Browse...")) {
                const std::string start = app.config().record.directory.empty()
                    ? paths::recordingsDir()
                    : app.config().record.directory;
                browser_.openDirectory(start, "Select Recording Folder",
                    [&app](const std::string& path) {
                        app.config().record.directory = path;
                        app.markDirty();
                    });
            }

            const char* formats[] = { "mkv", "mp4", "flv" };
            int formatIndex = 0;
            for (int i = 0; i < 3; ++i) {
                if (app.config().record.format == formats[i]) {
                    formatIndex = i;
                    break;
                }
            }
            ImGui::SetNextItemWidth(160.0f);
            if (ImGui::Combo("Format", &formatIndex, formats, 3)) {
                app.config().record.format = formats[formatIndex];
                changed = true;
            }

            ImGui::TextDisabled("MKV is the safest choice: a crash will not corrupt the recording.");
            if (!app.stream().recordPath().empty())
                ImGui::Text("Last file: %s", app.stream().recordPath().c_str());

            if (changed)
                app.markDirty();

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("About", nullptr, tabFlag(4))) {
            ImGui::Text("Vela Stream Studio %s", VELA_VERSION);
            ImGui::TextDisabled("Native Linux streaming studio");
            ImGui::Separator();
            ImGui::BulletText("C++20, SDL2, OpenGL 3.3, Dear ImGui");
            ImGui::BulletText("FFmpeg H.264/AAC, RTMP/RTMPS");
            ImGui::BulletText("X11 XComposite and XShm capture");
            ImGui::BulletText("PulseAudio/PipeWire mixing, RNNoise suppression");
            ImGui::Separator();
            ImGui::TextWrapped("Stream keys are stored in %s with owner-only permissions.",
                paths::configFile().c_str());
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
    settingsTabRequest_ = -1;

    ImGui::Separator();
    if (ImGui::Button("Close", ImVec2(120.0f, 0.0f)))
        ImGui::CloseCurrentPopup();

    ImGui::EndPopup();
}

void UI::drawGoLive(Application& app)
{
    if (goLiveRequested_) {
        goLiveRequested_ = false;
        goLiveKeyLoaded_ = false;
        ImGui::OpenPopup("Go Live");
    }

    ImGui::SetNextWindowSize(ImVec2(560.0f, 0.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Go Live", nullptr, ImGuiWindowFlags_NoSavedSettings))
        return;

    if (!goLiveKeyLoaded_) {
        streamKeyEdit_ = app.config().stream.streamKey;
        goLiveKeyLoaded_ = true;
    }

    if (app.streaming()) {
        ImGui::TextColored(kDanger, "You are live on Twitch");
        ImGui::Separator();
        ImGui::Text("Duration: %s", formatDuration(app.stream().streamDuration()).c_str());
        ImGui::Text("Bitrate: %.0f kbps", app.stream().streamBitrateKbps());
        ImGui::Text("Frames sent: %lld", static_cast<long long>(app.stream().streamFrames()));
        ImGui::Text("Dropped frames: %d", app.stream().droppedFrames());

        if (ImGui::Button("Stop Streaming", ImVec2(180.0f, 0.0f))) {
            app.stopStream();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Close", ImVec2(120.0f, 0.0f)))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
        return;
    }

    ImGui::TextWrapped("Connect your Twitch channel. Open the dashboard, copy the primary stream key "
                       "and paste it below. Vela never sends the key anywhere except the Twitch ingest server.");

    if (ImGui::Button("Open Twitch Dashboard"))
        twitch::openStreamDashboard();
    ImGui::SameLine();
    if (ImGui::Button("Paste key from clipboard")) {
        char* clipboard = SDL_GetClipboardText();
        if (clipboard) {
            streamKeyEdit_ = trimCopy(clipboard);
            SDL_free(clipboard);
        }
    }

    ImGui::TextUnformatted("Stream key");
    ImGui::SetNextItemWidth(-1.0f);
    inputString("##go_live_stream_key", streamKeyEdit_, ImGuiInputTextFlags_Password);

    if (streamKeyEdit_.empty()) {
        ImGui::TextDisabled("Paste your stream key to continue.");
    } else if (twitch::looksLikeStreamKey(streamKeyEdit_)) {
        ImGui::TextColored(kSuccess, "Key format looks valid");
    } else {
        ImGui::TextColored(kWarning, "Key format looks unusual, double-check it");
    }

    ImGui::Separator();
    const twitch::IngestServer* ingest = twitch::findIngest(app.config().stream.ingest);
    ImGui::TextDisabled("Ingest: %s", ingest ? ingest->label.c_str() : "Automatic");
    ImGui::TextDisabled("Output: %dx%d @ %d fps, %d kbps",
        app.config().video.outputWidth, app.config().video.outputHeight,
        app.config().video.fps, app.config().encoder.videoBitrateKbps);

    const bool canStart = !streamKeyEdit_.empty();
    ImGui::BeginDisabled(!canStart);
    if (ImGui::Button("Save Key and Go Live", ImVec2(200.0f, 0.0f))) {
        app.config().stream.streamKey = trimCopy(streamKeyEdit_);
        app.markDirty();
        std::string error;
        app.startStream(error);
        if (error.empty()) {
            notify("Streaming to Twitch", false);
            ImGui::CloseCurrentPopup();
        } else {
            notify(error, true);
        }
    }
    ImGui::EndDisabled();

    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)))
        ImGui::CloseCurrentPopup();

    ImGui::EndPopup();
}

void UI::drawRenameDialog(Application& app)
{
    if (renameRequested_) {
        renameRequested_ = false;
        ImGui::OpenPopup("Rename");
    }

    if (!ImGui::BeginPopupModal("Rename", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;

    ImGui::SetNextItemWidth(360.0f);
    inputString("Name", renameBuffer_);

    if (ImGui::Button("OK", ImVec2(120.0f, 0.0f))) {
        if (!renameBuffer_.empty()) {
            if (renameKind_ == 0) {
                if (SceneData* scene = app.findScene(renameId_))
                    scene->name = renameBuffer_;
            } else {
                if (SourceData* source = app.findSource(renameId_))
                    source->name = renameBuffer_;
            }
            app.markDirty();
        }
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)))
        ImGui::CloseCurrentPopup();

    ImGui::EndPopup();
}

void UI::drawNotifications()
{
    if (message_.empty())
        return;

    const double age = ImGui::GetTime() - messageTime_;
    if (age < 0.0 || age > 4.0)
        return;

    const float alpha = age > 3.2 ? static_cast<float>((4.0 - age) / 0.8) : 1.0f;
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImDrawList* draw = ImGui::GetForegroundDrawList();

    ImVec2 textSize = ImGui::CalcTextSize(message_.c_str());
    ImVec2 position(viewport->WorkPos.x + (viewport->WorkSize.x - textSize.x) * 0.5f,
        viewport->WorkPos.y + 64.0f);

    ImU32 background = messageIsError_
        ? IM_COL32(150, 38, 52, static_cast<int>(235 * alpha))
        : IM_COL32(32, 32, 52, static_cast<int>(235 * alpha));
    ImU32 textColor = IM_COL32(255, 255, 255, static_cast<int>(255 * alpha));

    draw->AddRectFilled(ImVec2(position.x - 16.0f, position.y - 8.0f),
        ImVec2(position.x + textSize.x + 16.0f, position.y + textSize.y + 8.0f),
        background, 6.0f);
    draw->AddRect(ImVec2(position.x - 16.0f, position.y - 8.0f),
        ImVec2(position.x + textSize.x + 16.0f, position.y + textSize.y + 8.0f),
        messageIsError_ ? IM_COL32(240, 90, 105, static_cast<int>(255 * alpha))
                        : IM_COL32(90, 80, 150, static_cast<int>(255 * alpha)),
        6.0f, 0, 1.0f);
    draw->AddText(position, textColor, message_.c_str());
}

void UI::refreshWindows(bool force)
{
    const double now = ImGui::GetTime();
    if (!force && now - windowsRefreshTime_ < 3.0)
        return;
    windowsRefreshTime_ = now;
    windows_ = listWindows();
}

void UI::ensureSelection(Application& app)
{
    selectedSceneId_ = app.config().activeSceneId;

    if (!selectedSourceId_.empty()) {
        SceneData* scene = activeScene(app);
        bool found = false;
        if (scene) {
            for (const SourceData& source : scene->sources)
                found = found || source.id == selectedSourceId_;
        }
        if (!found)
            selectedSourceId_.clear();
    }
}

SceneData* UI::activeScene(Application& app)
{
    return app.activeScene();
}

SourceData* UI::selectedSource(Application& app)
{
    if (selectedSourceId_.empty())
        return nullptr;
    SceneData* scene = activeScene(app);
    if (!scene)
        return nullptr;
    for (SourceData& source : scene->sources) {
        if (source.id == selectedSourceId_)
            return &source;
    }
    return nullptr;
}

void UI::addScene(Application& app, const std::string& name)
{
    SceneData scene;
    scene.id = ConfigStore::newId();
    scene.name = name;
    scene.background = 0x0E0E16FF;
    app.config().scenes.push_back(std::move(scene));
    app.setActiveScene(app.config().scenes.back().id);
    selectedSourceId_.clear();
    app.markDirty();
}

void UI::addSource(Application& app, SourceType type)
{
    SceneData* scene = activeScene(app);
    if (!scene)
        return;

    SourceData source = ConfigStore::makeSource(type, app.config().video.canvasWidth, app.config().video.canvasHeight);
    if (type == SourceType::Screen || type == SourceType::Window)
        source.settings.captureFps = app.config().video.fps;

    if (type == SourceType::Screen) {
        source.settings.monitor = 0;
        source.settings.showCursor = true;
    } else if (type == SourceType::Window) {
        if (windows_.empty())
            windows_ = listWindows();
        if (!windows_.empty()) {
            source.settings.windowId = windows_.front().id;
            source.settings.windowTitle = windows_.front().title;
            source.name = windows_.front().title;
        }
    } else if (type == SourceType::Image) {
        source.settings.imageMode = "fit";
    }

    scene->sources.push_back(std::move(source));
    selectedSourceId_ = scene->sources.back().id;
    app.markDirty();
}

void UI::deleteSelectedSource(Application& app)
{
    SceneData* scene = activeScene(app);
    if (!scene || selectedSourceId_.empty())
        return;

    auto it = std::find_if(scene->sources.begin(), scene->sources.end(),
        [&](const SourceData& source) { return source.id == selectedSourceId_; });
    if (it != scene->sources.end()) {
        scene->sources.erase(it);
        selectedSourceId_.clear();
        app.markDirty();
    }
}

void UI::duplicateSelectedSource(Application& app)
{
    SceneData* scene = activeScene(app);
    if (!scene || selectedSourceId_.empty())
        return;

    auto it = std::find_if(scene->sources.begin(), scene->sources.end(),
        [&](const SourceData& source) { return source.id == selectedSourceId_; });
    if (it == scene->sources.end())
        return;

    SourceData copy = *it;
    copy.id = ConfigStore::newId();
    copy.name += " Copy";
    const size_t index = static_cast<size_t>(it - scene->sources.begin());
    scene->sources.insert(scene->sources.begin() + static_cast<std::ptrdiff_t>(index) + 1, std::move(copy));
    selectedSourceId_ = scene->sources[index + 1].id;
    app.markDirty();
}

void UI::moveSelectedSource(Application& app, int direction)
{
    SceneData* scene = activeScene(app);
    if (!scene || selectedSourceId_.empty())
        return;

    for (size_t i = 0; i < scene->sources.size(); ++i) {
        if (scene->sources[i].id != selectedSourceId_)
            continue;
        const int target = static_cast<int>(i) + direction;
        if (target < 0 || target >= static_cast<int>(scene->sources.size()))
            return;
        std::swap(scene->sources[i], scene->sources[static_cast<size_t>(target)]);
        app.markDirty();
        return;
    }
}

void UI::startStreamAction(Application& app)
{
    if (app.streaming()) {
        app.stopStream();
        notify("Stream stopped", false);
        return;
    }

    if (!twitch::looksLikeStreamKey(app.config().stream.streamKey)) {
        goLiveRequested_ = true;
        goLiveKeyLoaded_ = false;
        return;
    }

    std::string error;
    app.startStream(error);
    if (error.empty())
        notify("Streaming to Twitch", false);
    else
        notify(error, true);
}

void UI::startRecordAction(Application& app)
{
    if (app.recording()) {
        app.stopRecording();
        notify("Recording stopped", false);
        return;
    }

    std::string error;
    app.startRecording(error);
    if (error.empty())
        notify("Recording started", false);
    else
        notify(error, true);
}

void UI::notify(const std::string& message, bool error)
{
    message_ = message;
    messageIsError_ = error;
    messageTime_ = ImGui::GetTime();
}

}
