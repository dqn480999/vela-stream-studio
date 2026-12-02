#include "ui/UI.hpp"

#include "capture/X11Info.hpp"
#include "core/Application.hpp"
#include "core/Config.hpp"
#include "core/Log.hpp"
#include "core/Paths.hpp"
#include "encode/Encoders.hpp"
#include "stream/Twitch.hpp"
#include "ui/PixelUI.hpp"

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
#include <system_error>

namespace vela {

namespace {

using pixel::Accent;
using pixel::Accent2;
using pixel::Border;
using pixel::Danger;
using pixel::Ink;
using pixel::Muted;
using pixel::Panel;
using pixel::Panel2;
using pixel::Pink;
using pixel::Text;
using pixel::Warning;

bool inputString(const char* label, std::string& value, ImGuiInputTextFlags flags = 0, const char* hint = nullptr)
{
    char buffer[2048];
    std::snprintf(buffer, sizeof(buffer), "%s", value.c_str());
    const bool changed = hint
        ? ImGui::InputTextWithHint(label, hint, buffer, sizeof(buffer), flags)
        : ImGui::InputText(label, buffer, sizeof(buffer), flags);
    if (changed)
        value = buffer;
    return changed;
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
    case SourceType::Color: return "COLOR";
    case SourceType::Image: return "IMAGE";
    case SourceType::Screen: return "DISPLAY";
    case SourceType::Window: return "WINDOW";
    }
    return "SOURCE";
}

pixel::Icon sourceTypeIcon(SourceType type)
{
    switch (type) {
    case SourceType::Color: return pixel::Icon::Scene;
    case SourceType::Image: return pixel::Icon::Image;
    case SourceType::Screen: return pixel::Icon::Screen;
    case SourceType::Window: return pixel::Icon::Window;
    }
    return pixel::Icon::Scene;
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

void drawBadgeAt(ImDrawList* draw, ImVec2 position, const char* text, const ImVec4& tone, bool filled)
{
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    const ImVec2 size(textSize.x + 16.0f, textSize.y + 8.0f);
    const ImU32 fill = ImGui::ColorConvertFloat4ToU32(filled ? tone : ImVec4(tone.x, tone.y, tone.z, 0.18f));
    const ImU32 border = ImGui::ColorConvertFloat4ToU32(filled ? ImVec4(tone.x * 0.55f, tone.y * 0.55f, tone.z * 0.55f, 1.0f) : tone);
    const ImU32 textColor = ImGui::ColorConvertFloat4ToU32(
        filled && (tone.x * 0.299f + tone.y * 0.587f + tone.z * 0.114f) > 0.55f ? Ink : tone);

    draw->AddRectFilled(ImVec2(position.x + 2.0f, position.y + 2.0f),
        ImVec2(position.x + size.x + 2.0f, position.y + size.y + 2.0f), IM_COL32(0, 0, 0, 130));
    draw->AddRectFilled(position, ImVec2(position.x + size.x, position.y + size.y), fill);
    draw->AddRect(position, ImVec2(position.x + size.x, position.y + size.y), border, 0.0f, 0, 2.0f);
    draw->AddText(ImVec2(position.x + 8.0f, position.y + 4.0f), textColor, text);
}

void drawCornerBrackets(ImDrawList* draw, ImVec2 minimum, ImVec2 maximum, ImU32 color, float length = 14.0f)
{
    draw->AddLine(minimum, ImVec2(minimum.x + length, minimum.y), color, 2.0f);
    draw->AddLine(minimum, ImVec2(minimum.x, minimum.y + length), color, 2.0f);
    draw->AddLine(ImVec2(maximum.x, minimum.y), ImVec2(maximum.x - length, minimum.y), color, 2.0f);
    draw->AddLine(ImVec2(maximum.x, minimum.y), ImVec2(maximum.x, minimum.y + length), color, 2.0f);
    draw->AddLine(ImVec2(minimum.x, maximum.y), ImVec2(minimum.x + length, maximum.y), color, 2.0f);
    draw->AddLine(ImVec2(minimum.x, maximum.y), ImVec2(minimum.x, maximum.y - length), color, 2.0f);
    draw->AddLine(maximum, ImVec2(maximum.x - length, maximum.y), color, 2.0f);
    draw->AddLine(maximum, ImVec2(maximum.x, maximum.y - length), color, 2.0f);
}

void drawCheckerboard(ImDrawList* draw, ImVec2 minimum, ImVec2 maximum, float cell)
{
    draw->PushClipRect(minimum, maximum, true);
    const ImU32 first = IM_COL32(17, 15, 27, 255);
    const ImU32 second = IM_COL32(23, 20, 37, 255);
    for (float y = minimum.y; y < maximum.y; y += cell) {
        for (float x = minimum.x; x < maximum.x; x += cell) {
            const int ix = static_cast<int>((x - minimum.x) / cell);
            const int iy = static_cast<int>((y - minimum.y) / cell);
            draw->AddRectFilled(ImVec2(x, y), ImVec2(x + cell, y + cell), ((ix + iy) & 1) ? second : first);
        }
    }
    draw->PopClipRect();
}

void drawCenteredHint(const char* title, const char* subtitle, pixel::Icon icon)
{
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImGui::PushFont(pixel::fonts().heading);
    const ImVec2 titleSize = ImGui::CalcTextSize(title);
    ImGui::PopFont();
    const ImVec2 subtitleSize = ImGui::CalcTextSize(subtitle);
    const float blockHeight = 32.0f + 10.0f + titleSize.y + 6.0f + subtitleSize.y;
    const float centerX = start.x + available.x * 0.5f;
    const float centerY = start.y + available.y * 0.5f;
    const ImVec2 iconPos(centerX - 16.0f, centerY - blockHeight * 0.5f);
    pixel::DrawIcon(draw, icon, iconPos, 32.0f, pixel::color(Muted));
    ImGui::PushFont(pixel::fonts().heading);
    draw->AddText(ImVec2(centerX - titleSize.x * 0.5f, iconPos.y + 42.0f), pixel::color(Text), title);
    ImGui::PopFont();
    draw->AddText(ImVec2(centerX - subtitleSize.x * 0.5f, iconPos.y + 42.0f + titleSize.y + 6.0f),
        pixel::color(Muted), subtitle);
    ImGui::Dummy(ImVec2(available.x, 1.0f));
}

bool deviceCombo(const char* id, const std::string& current, const AudioDevices& devices,
    bool microphone, std::string& value)
{
    std::string preview = "SYSTEM DEFAULT";
    if (microphone) {
        for (const AudioEndpoint& source : devices.sources) {
            if (source.name == current) {
                preview = source.description;
                break;
            }
        }
    } else {
        for (const AudioEndpoint& sink : devices.sinks) {
            if (sink.monitorSource == current) {
                preview = sink.description + " (MONITOR)";
                break;
            }
        }
    }

    bool changed = false;
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo(id, preview.c_str())) {
        if (ImGui::Selectable("SYSTEM DEFAULT", current.empty())) {
            value.clear();
            changed = true;
        }
        if (microphone) {
            for (const AudioEndpoint& source : devices.sources) {
                const std::string label = source.description + (source.monitor ? " (MONITOR)" : "");
                if (ImGui::Selectable(label.c_str(), source.name == current)) {
                    value = source.name;
                    changed = true;
                }
            }
        } else {
            for (const AudioEndpoint& sink : devices.sinks) {
                const std::string label = sink.description + " (MONITOR)";
                if (ImGui::Selectable(label.c_str(), sink.monitorSource == current)) {
                    value = sink.monitorSource;
                    changed = true;
                }
            }
        }
        ImGui::EndCombo();
    }
    return changed;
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

    pixel::applyTheme();
    pixel::loadFonts();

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

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::BeginChild("##topbar", ImVec2(0.0f, 64.0f), ImGuiChildFlags_None,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    drawTopBar(app);
    ImGui::EndChild();
    ImGui::PopStyleVar();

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
    drawSetupWizard(app);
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
    ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.29f, nullptr, &center);
    ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.19f, nullptr, &center);
    ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.26f, nullptr, &center);
    ImGuiID leftTop = ImGui::DockBuilderSplitNode(left, ImGuiDir_Up, 0.40f, nullptr, &left);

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
        if (ImGui::MenuItem("Save settings", "Ctrl+S"))
            app.saveConfig();
        ImGui::Separator();
        if (ImGui::MenuItem("Open recordings folder"))
            paths::openPath(paths::recordingsDir());
        ImGui::Separator();
        if (ImGui::MenuItem("Quit"))
            app.requestQuit();
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Scene")) {
        if (ImGui::MenuItem("New scene"))
            addScene(app, "Scene " + std::to_string(app.config().scenes.size() + 1));
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Source")) {
        if (ImGui::MenuItem("Color source"))
            addSource(app, SourceType::Color);
        if (ImGui::MenuItem("Image"))
            addSource(app, SourceType::Image);
        ImGui::Separator();
        if (ImGui::MenuItem("Display capture"))
            addSource(app, SourceType::Screen);
        if (ImGui::MenuItem("Window capture"))
            addSource(app, SourceType::Window);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Stream")) {
        if (ImGui::MenuItem(app.streaming() ? "Stop streaming" : "Go live...", "F9"))
            startStreamAction(app);
        if (ImGui::MenuItem(app.recording() ? "Stop recording" : "Start recording", "F10"))
            startRecordAction(app);
        ImGui::Separator();
        if (ImGui::MenuItem("Twitch dashboard"))
            twitch::openStreamDashboard();
        if (ImGui::MenuItem("Twitch chat", nullptr, false, !app.config().stream.channel.empty()))
            twitch::openChat(app.config().stream.channel);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Tools")) {
        if (ImGui::MenuItem("Settings...")) {
            settingsCategoryRequest_ = 0;
            settingsRequested_ = true;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Open config folder"))
            paths::openPath(paths::configDir());
        if (ImGui::MenuItem("Open log"))
            paths::openPath(paths::logFile());
        if (ImGui::MenuItem("Reset window layout")) {
            std::error_code error;
            std::filesystem::remove(paths::imguiIni(), error);
            layoutInitialized_ = false;
            notify("Window layout will be rebuilt", false);
        }
        ImGui::Separator();
        if (ImGui::MenuItem("About Vela")) {
            settingsCategoryRequest_ = 6;
            settingsRequested_ = true;
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("Documentation"))
            SDL_OpenURL("https://github.com/dqn480999/vela-stream-studio#readme");
        if (ImGui::MenuItem("Console mode"))
            notify("Run: vela --console", false);
        ImGui::EndMenu();
    }

    ImGui::EndMenuBar();
}

void UI::drawTopBar(Application& app)
{
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float height = 64.0f;
    ImDrawList* draw = ImGui::GetWindowDrawList();

    draw->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), pixel::color(Ink));
    draw->AddLine(ImVec2(origin.x, origin.y + height - 1.0f),
        ImVec2(origin.x + width, origin.y + height - 1.0f), pixel::color(Border), 2.0f);

    pixel::PixelLogo(draw, ImVec2(origin.x + 16.0f, origin.y + 12.0f), 40.0f);

    ImGui::SetCursorScreenPos(ImVec2(origin.x + 68.0f, origin.y + 8.0f));
    ImGui::PushFont(pixel::fonts().logo);
    ImGui::TextColored(Accent, "VELA");
    ImGui::PopFont();

    ImGui::SetCursorScreenPos(ImVec2(origin.x + 68.0f, origin.y + 34.0f));
    ImGui::PushFont(pixel::fonts().small);
    ImGui::TextColored(Muted, "STREAM STUDIO  //  %s", VELA_VERSION);
    ImGui::PopFont();

    SceneData* scene = activeScene(app);
    if (scene && width > 760.0f) {
        ImGui::SetCursorScreenPos(ImVec2(origin.x + 252.0f, origin.y + 20.0f));
        const std::string label = "SCENE  " + scene->name;
        pixel::PixelBadge(label.c_str(), Accent2, false);
    }

    if (width > 1120.0f) {
        float statusX = origin.x + 430.0f;
        if (app.streaming()) {
            ImGui::SetCursorScreenPos(ImVec2(statusX, origin.y + 20.0f));
            const std::string label = "LIVE " + formatDuration(app.stream().streamDuration());
            pixel::PixelBadge(label.c_str(), Pink, true);
            statusX += ImGui::CalcTextSize(label.c_str()).x + 32.0f;
        }
        if (app.recording()) {
            ImGui::SetCursorScreenPos(ImVec2(statusX, origin.y + 20.0f));
            const std::string label = "REC " + formatDuration(app.stream().recordDuration());
            pixel::PixelBadge(label.c_str(), Warning, true);
        }
        if (!app.streaming() && !app.recording()) {
            ImGui::SetCursorScreenPos(ImVec2(statusX, origin.y + 20.0f));
            pixel::PixelBadge("OFFLINE", Muted, false);
        }
    }

    const float gearWidth = 38.0f;
    const float recordWidth = 124.0f;
    const float liveWidth = 150.0f;
    const float gap = 8.0f;
    const float total = gearWidth + recordWidth + liveWidth + gap * 2.0f;
    const float right = origin.x + width - 14.0f;
    const float y = origin.y + 15.0f;

    ImGui::SetCursorScreenPos(ImVec2(right - total, y));
    if (app.streaming()) {
        if (pixel::PixelButton("STOP", ImVec2(liveWidth, 34.0f), pixel::ButtonStyle::Danger, pixel::Icon::Stop))
            startStreamAction(app);
    } else {
        if (pixel::PixelButton("GO LIVE", ImVec2(liveWidth, 34.0f), pixel::ButtonStyle::Primary, pixel::Icon::Play))
            startStreamAction(app);
    }

    ImGui::SameLine(0.0f, gap);
    if (app.recording()) {
        if (pixel::PixelButton("STOP REC", ImVec2(recordWidth, 34.0f), pixel::ButtonStyle::Warning, pixel::Icon::Stop))
            startRecordAction(app);
    } else {
        if (pixel::PixelButton("RECORD", ImVec2(recordWidth, 34.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Record))
            startRecordAction(app);
    }

    ImGui::SameLine(0.0f, gap);
    if (pixel::PixelIconButton("##top_settings", pixel::Icon::Gear, ImVec2(gearWidth, 34.0f),
            pixel::ButtonStyle::Secondary, "Settings")) {
        settingsCategoryRequest_ = 0;
        settingsRequested_ = true;
    }
}

void UI::drawScenes(Application& app)
{
    ImGui::Begin("Scenes");

    const float addWidth = ImGui::GetContentRegionAvail().x;
    if (pixel::PixelButton("NEW SCENE", ImVec2(addWidth, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Plus))
        addScene(app, "Scene " + std::to_string(app.config().scenes.size() + 1));

    ImGui::Dummy(ImVec2(0.0f, 2.0f));

    std::string deleteSceneId;
    std::string duplicateSceneId;

    for (SceneData& scene : app.config().scenes) {
        ImGui::PushID(scene.id.c_str());
        std::string label = scene.name;
        if (!scene.sources.empty())
            label += "  [" + std::to_string(scene.sources.size()) + "]";
        if (pixel::PixelSelectable(label.c_str(), scene.id == app.config().activeSceneId,
                ImVec2(0.0f, 32.0f), pixel::Icon::Scene)) {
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

    const float addWidth = ImGui::GetContentRegionAvail().x;
    if (pixel::PixelButton("ADD SOURCE", ImVec2(addWidth, 30.0f), pixel::ButtonStyle::Primary, pixel::Icon::Plus))
        ImGui::OpenPopup("##add_source");

    if (ImGui::BeginPopup("##add_source")) {
        if (ImGui::MenuItem("Color source"))
            addSource(app, SourceType::Color);
        if (ImGui::MenuItem("Image"))
            addSource(app, SourceType::Image);
        ImGui::Separator();
        if (ImGui::MenuItem("Display capture"))
            addSource(app, SourceType::Screen);
        if (ImGui::MenuItem("Window capture"))
            addSource(app, SourceType::Window);
        ImGui::EndPopup();
    }

    ImGui::Dummy(ImVec2(0.0f, 2.0f));

    SceneData* scene = activeScene(app);
    if (!scene || scene->sources.empty()) {
        ImGui::Dummy(ImVec2(0.0f, 8.0f));
        pixel::PixelHelp("No sources yet. Add a color, image, display, or window source.");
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

        const bool visible = source->transform.visible;
        if (pixel::PixelIconButton("##eye", visible ? pixel::Icon::Eye : pixel::Icon::EyeOff,
                ImVec2(28.0f, 28.0f),
                visible ? pixel::ButtonStyle::Secondary : pixel::ButtonStyle::Ghost,
                visible ? "Hide source" : "Show source")) {
            source->transform.visible = !visible;
            app.markDirty();
        }
        ImGui::SameLine(0.0f, 4.0f);

        if (pixel::PixelSelectable(source->name.c_str(), source->id == selectedSourceId_,
                ImVec2(0.0f, 28.0f), sourceTypeIcon(source->type)))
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
            if (ImGui::MenuItem("Bring forward", nullptr, false, index + 1 < static_cast<int>(scene->sources.size()))) {
                selectedSourceId_ = source->id;
                moveSelectedSource(app, 1);
                stopped = true;
            }
            if (ImGui::MenuItem("Send backward", nullptr, false, index > 0)) {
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
        if (pixel::PixelButton("STOP STREAM", ImVec2(158.0f, 34.0f), pixel::ButtonStyle::Danger, pixel::Icon::Stop))
            startStreamAction(app);
    } else {
        if (pixel::PixelButton("GO LIVE", ImVec2(158.0f, 34.0f), pixel::ButtonStyle::Primary, pixel::Icon::Play))
            startStreamAction(app);
    }

    ImGui::SameLine();
    if (app.recording()) {
        if (pixel::PixelButton("STOP REC", ImVec2(140.0f, 34.0f), pixel::ButtonStyle::Warning, pixel::Icon::Stop))
            startRecordAction(app);
    } else {
        if (pixel::PixelButton("RECORD", ImVec2(140.0f, 34.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Record))
            startRecordAction(app);
    }

    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 8.0f);
    if (app.streaming()) {
        ImGui::TextColored(Pink, "LIVE %s", formatDuration(app.stream().streamDuration()).c_str());
        ImGui::SameLine();
        ImGui::TextColored(Muted, "%.0f kbps  %d dropped",
            app.stream().streamBitrateKbps(), app.stream().droppedFrames());
    } else {
        ImGui::TextColored(Muted, "READY");
    }
    if (app.recording()) {
        ImGui::SameLine();
        ImGui::TextColored(Warning, "REC %s", formatDuration(app.stream().recordDuration()).c_str());
    }

    if (!app.lastOutputError().empty()) {
        ImGui::TextColored(Danger, "%s", app.lastOutputError().c_str());
        ImGui::SameLine();
        if (pixel::PixelButton("DISMISS###dismiss_error", ImVec2(92.0f, 24.0f), pixel::ButtonStyle::Ghost))
            app.clearOutputError();
    }

    ImGui::Separator();

    const int outputWidth = app.compositor().width();
    const int outputHeight = app.compositor().height();
    if (outputWidth <= 0 || outputHeight <= 0) {
        drawCenteredHint("NO PREVIEW", "Waiting for the first frame", pixel::Icon::Screen);
        ImGui::End();
        return;
    }

    ImVec2 available = ImGui::GetContentRegionAvail();
    if (available.x < 24.0f || available.y < 24.0f) {
        ImGui::End();
        return;
    }

    const ImVec2 areaMin = ImGui::GetCursorScreenPos();
    const ImVec2 areaMax(areaMin.x + available.x, areaMin.y + available.y);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    drawCheckerboard(draw, areaMin, areaMax, 14.0f);

    const float aspect = static_cast<float>(outputWidth) / static_cast<float>(outputHeight);
    float imageWidth = available.x;
    float imageHeight = imageWidth / aspect;
    if (imageHeight > available.y) {
        imageHeight = available.y;
        imageWidth = imageHeight * aspect;
    }
    imageWidth = std::max(imageWidth, 1.0f);
    imageHeight = std::max(imageHeight, 1.0f);

    const ImVec2 imagePosition(areaMin.x + (available.x - imageWidth) * 0.5f,
        areaMin.y + (available.y - imageHeight) * 0.5f);
    ImGui::SetCursorScreenPos(imagePosition);
    ImGui::Image(static_cast<ImTextureID>(app.compositor().texture()),
        ImVec2(imageWidth, imageHeight), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

    const ImVec2 imageMin = ImGui::GetItemRectMin();
    const ImVec2 imageMax = ImGui::GetItemRectMax();
    draw->AddRect(imageMin, imageMax, pixel::color(Border), 0.0f, 0, 2.0f);
    drawCornerBrackets(draw, imageMin, imageMax, pixel::color(Accent), 18.0f);

    const int canvasWidth = std::max(1, app.config().video.canvasWidth);
    const int canvasHeight = std::max(1, app.config().video.canvasHeight);
    const float scaleX = imageWidth / static_cast<float>(canvasWidth);
    const float scaleY = imageHeight / static_cast<float>(canvasHeight);

    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const float canvasX = (mouse.x - imageMin.x) / scaleX;
        const float canvasY = (mouse.y - imageMin.y) / scaleY;
        SceneData* scene = activeScene(app);
        bool found = false;
        if (scene) {
            for (auto it = scene->sources.rbegin(); it != scene->sources.rend(); ++it) {
                const SourceTransform& transform = it->transform;
                if (!transform.visible)
                    continue;
                if (canvasX >= transform.x && canvasX <= transform.x + transform.width
                    && canvasY >= transform.y && canvasY <= transform.y + transform.height) {
                    selectedSourceId_ = it->id;
                    found = true;
                    break;
                }
            }
        }
        if (!found)
            selectedSourceId_.clear();
    }

    SourceData* selected = selectedSource(app);
    if (selected && selected->transform.visible) {
        ImVec2 topLeft(imageMin.x + selected->transform.x * scaleX,
            imageMin.y + selected->transform.y * scaleY);
        ImVec2 bottomRight(topLeft.x + selected->transform.width * scaleX,
            topLeft.y + selected->transform.height * scaleY);
        drawCornerBrackets(draw, topLeft, bottomRight, pixel::color(Warning), 12.0f);
    }

    char info[128];
    std::snprintf(info, sizeof(info), "%dx%d  //  %d FPS", outputWidth, outputHeight, app.config().video.fps);
    drawBadgeAt(draw, ImVec2(imageMin.x + 10.0f, imageMin.y + 10.0f), info, Accent2, false);

    if (app.streaming()) {
        const std::string label = "LIVE " + formatDuration(app.stream().streamDuration());
        const ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
        drawBadgeAt(draw, ImVec2(imageMax.x - textSize.x - 34.0f, imageMin.y + 10.0f), label.c_str(), Pink, true);
    }
    if (app.recording()) {
        const std::string label = "REC " + formatDuration(app.stream().recordDuration());
        const ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
        drawBadgeAt(draw, ImVec2(imageMax.x - textSize.x - 34.0f, imageMin.y + 38.0f), label.c_str(), Warning, true);
    }

    SceneData* scene = activeScene(app);
    if (scene && scene->sources.empty()) {
        drawCenteredHint("EMPTY SCENE", "Add a source to start composing", pixel::Icon::Scene);
    }

    ImGui::End();
}

void UI::drawProperties(Application& app)
{
    ImGui::Begin("Properties");

    SourceData* source = selectedSource(app);
    if (!source) {
        drawCenteredHint("NO SOURCE SELECTED", "Pick a source from the list", pixel::Icon::Scene);
        ImGui::End();
        return;
    }

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 4.0f));

    ImGui::SetNextItemWidth(-150.0f);
    if (inputString("##source_name", source->name))
        app.markDirty();
    ImGui::SameLine();
    pixel::PixelBadge(sourceTypeLabel(source->type), Accent2, false);

    pixel::PixelSection("TRANSFORM");

    bool changed = false;
    const float fieldWidth = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
    ImGui::SetNextItemWidth(fieldWidth);
    changed |= ImGui::DragFloat("##position_x", &source->transform.x, 1.0f, -20000.0f, 20000.0f, "X  %.0f");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(fieldWidth);
    changed |= ImGui::DragFloat("##position_y", &source->transform.y, 1.0f, -20000.0f, 20000.0f, "Y  %.0f");

    ImGui::SetNextItemWidth(fieldWidth);
    changed |= ImGui::DragFloat("##size_w", &source->transform.width, 1.0f, 1.0f, 20000.0f, "W  %.0f");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(fieldWidth);
    changed |= ImGui::DragFloat("##size_h", &source->transform.height, 1.0f, 1.0f, 20000.0f, "H  %.0f");

    ImGui::SetNextItemWidth(-1.0f);
    changed |= ImGui::SliderFloat("##rotation", &source->transform.rotation, -180.0f, 180.0f, "ROTATION  %.0f DEG");

    float opacityPercent = source->transform.opacity * 100.0f;
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##opacity", &opacityPercent, 0.0f, 100.0f, "OPACITY  %.0f%%")) {
        source->transform.opacity = opacityPercent / 100.0f;
        changed = true;
    }

    changed |= pixel::PixelToggle("FLIP H", &source->transform.flipH);
    ImGui::SameLine();
    changed |= pixel::PixelToggle("FLIP V", &source->transform.flipV);

    const float buttonWidth = (ImGui::GetContentRegionAvail().x - 16.0f) / 3.0f;
    if (pixel::PixelButton("FIT", ImVec2(buttonWidth, 28.0f), pixel::ButtonStyle::Secondary)) {
        source->transform.x = 0.0f;
        source->transform.y = 0.0f;
        source->transform.width = static_cast<float>(app.config().video.canvasWidth);
        source->transform.height = static_cast<float>(app.config().video.canvasHeight);
        changed = true;
    }
    ImGui::SameLine();
    if (pixel::PixelButton("CENTER", ImVec2(buttonWidth, 28.0f), pixel::ButtonStyle::Secondary)) {
        source->transform.x = (static_cast<float>(app.config().video.canvasWidth) - source->transform.width) * 0.5f;
        source->transform.y = (static_cast<float>(app.config().video.canvasHeight) - source->transform.height) * 0.5f;
        changed = true;
    }
    ImGui::SameLine();
    if (pixel::PixelButton("RESET", ImVec2(buttonWidth, 28.0f), pixel::ButtonStyle::Ghost)) {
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

    ImGui::Dummy(ImVec2(0.0f, 2.0f));
    pixel::PixelSection("SOURCE");

    if (source->type == SourceType::Color) {
        float rgba[4];
        unpackColor(source->settings.color, rgba[0], rgba[1], rgba[2], rgba[3]);
        if (ImGui::ColorEdit4("COLOR", rgba, ImGuiColorEditFlags_AlphaBar)) {
            source->settings.color = packColor(rgba[0], rgba[1], rgba[2], rgba[3]);
            changed = true;
        }
    } else if (source->type == SourceType::Image) {
        ImGui::PushStyleColor(ImGuiCol_Text, Muted);
        ImGui::TextUnformatted("IMAGE FILE");
        ImGui::PopStyleColor();
        if (inputString("##image_path", source->settings.imagePath))
            changed = true;
        if (pixel::PixelButton("BROWSE IMAGE", ImVec2(150.0f, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Folder)) {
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

        const char* modes[] = { "STRETCH", "FIT" };
        int mode = source->settings.imageMode == "fit" ? 1 : 0;
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##scaling", &mode, modes, 2)) {
            source->settings.imageMode = mode == 1 ? "fit" : "stretch";
            changed = true;
        }

        if (ISource* runtime = app.sceneRuntime().find(source->id)) {
            if (runtime->width() > 0)
                ImGui::TextColored(Muted, "NATIVE %dx%d", runtime->width(), runtime->height());
        }
    } else if (source->type == SourceType::Screen) {
        if (monitors_.empty())
            monitors_ = listMonitors();

        std::string currentMonitor = "DISPLAY " + std::to_string(source->settings.monitor);
        for (const MonitorInfo& monitor : monitors_) {
            if (monitor.index == source->settings.monitor) {
                char label[160];
                std::snprintf(label, sizeof(label), "%s (%dx%d)",
                    monitor.name.empty() ? "DISPLAY" : monitor.name.c_str(), monitor.width, monitor.height);
                currentMonitor = label;
                break;
            }
        }

        if (ImGui::BeginCombo("##monitor", currentMonitor.c_str())) {
            for (const MonitorInfo& monitor : monitors_) {
                char label[160];
                std::snprintf(label, sizeof(label), "%s (%dx%d)",
                    monitor.name.empty() ? "DISPLAY" : monitor.name.c_str(), monitor.width, monitor.height);
                if (ImGui::Selectable(label, monitor.index == source->settings.monitor)) {
                    source->settings.monitor = monitor.index;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::TextColored(Muted, "MONITOR");

        if (pixel::PixelButton("REFRESH DISPLAYS", ImVec2(170.0f, 28.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Refresh))
            monitors_ = listMonitors();

        changed |= pixel::PixelToggle("SHOW CURSOR", &source->settings.showCursor);
    } else if (source->type == SourceType::Window) {
        std::string currentWindow = "SELECT A WINDOW";
        if (source->settings.windowId != 0)
            currentWindow = source->settings.windowTitle.empty()
                ? "WINDOW " + std::to_string(source->settings.windowId)
                : source->settings.windowTitle;

        if (ImGui::BeginCombo("##window", currentWindow.c_str())) {
            for (const WindowInfo& window : windows_) {
                if (ImGui::Selectable(window.title.c_str(), window.id == source->settings.windowId)) {
                    source->settings.windowId = window.id;
                    source->settings.windowTitle = window.title;
                    if (source->name == "Window Capture" || source->name.empty())
                        source->name = window.title;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::TextColored(Muted, "WINDOW");

        if (pixel::PixelButton("REFRESH WINDOWS", ImVec2(170.0f, 28.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Refresh))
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
        ImGui::SetNextItemWidth(160.0f);
        if (ImGui::Combo("##capture_rate", &rateIndex, "30 FPS\0" "60 FPS\0" "90 FPS\0" "120 FPS\0" "144 FPS\0")) {
            source->settings.captureFps = rates[rateIndex];
            changed = true;
        }
        ImGui::SameLine();
        ImGui::TextColored(Muted, "CAPTURE RATE");

        if (ISource* runtime = app.sceneRuntime().find(source->id)) {
            if (runtime->width() > 0)
                ImGui::TextColored(Muted, "CAPTURED %dx%d", runtime->width(), runtime->height());
        }
    }

    ImGui::Dummy(ImVec2(0.0f, 2.0f));
    pixel::PixelSection("ACTIONS");
    const float halfWidth = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
    if (pixel::PixelButton("DUPLICATE", ImVec2(halfWidth, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Copy))
        duplicateSelectedSource(app);
    ImGui::SameLine();
    if (pixel::PixelButton("DELETE", ImVec2(halfWidth, 30.0f), pixel::ButtonStyle::Danger, pixel::Icon::Trash))
        deleteSelectedSource(app);

    if (changed)
        app.markDirty();

    ImGui::PopStyleVar();
    ImGui::End();
}

void UI::drawAudio(Application& app)
{
    ImGui::Begin("Audio Mixer");
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 4.0f));

    const float refreshWidth = 150.0f;
    if (pixel::PixelIconButton("##audio_refresh", pixel::Icon::Refresh, ImVec2(32.0f, 30.0f),
            pixel::ButtonStyle::Secondary, "Refresh audio devices")) {
        app.audio().refreshDevices();
        app.audio().configure(app.config().audio);
    }
    ImGui::SameLine();
    const bool anyUnmuted = !app.config().audio.desktopMuted || !app.config().audio.micMuted;
    if (pixel::PixelButton(anyUnmuted ? "MUTE ALL" : "UNMUTE ALL",
            ImVec2(refreshWidth, 30.0f),
            anyUnmuted ? pixel::ButtonStyle::Danger : pixel::ButtonStyle::Secondary,
            pixel::Icon::Speaker)) {
        app.config().audio.desktopMuted = anyUnmuted;
        app.config().audio.micMuted = anyUnmuted;
        app.audio().configure(app.config().audio);
        app.markDirty();
    }
    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 7.0f);
    ImGui::TextColored(Muted, "PULSEAUDIO / PIPEWIRE  //  48 KHZ");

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

            pixel::DrawIcon(ImGui::GetWindowDrawList(), microphone ? pixel::Icon::Mic : pixel::Icon::Speaker,
                ImGui::GetCursorScreenPos(), 16.0f, pixel::color(microphone ? Accent : Accent2));
            ImGui::Dummy(ImVec2(20.0f, 16.0f));
            ImGui::SameLine();
            ImGui::PushFont(pixel::fonts().heading);
            ImGui::TextColored(microphone ? Accent : Accent2, "%s", microphone ? "MICROPHONE" : "DESKTOP");
            ImGui::PopFont();

            const bool connected = microphone ? app.audio().micConnected() : app.audio().desktopConnected();
            ImGui::SameLine();
            pixel::PixelBadge(connected ? "CONNECTED" : "NO SIGNAL", connected ? Accent : Muted, connected);

            std::string& selectedDevice = microphone
                ? app.config().audio.micDevice
                : app.config().audio.desktopDevice;
            if (deviceCombo("##device", selectedDevice, devices, microphone, selectedDevice)) {
                configureNow();
            }

            pixel::PixelLevelMeter(microphone ? app.audio().micLevel() : app.audio().desktopLevel());

            float& volume = microphone ? app.config().audio.micVolume : app.config().audio.desktopVolume;
            float percent = volume * 100.0f;
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::SliderFloat("##volume", &percent, 0.0f, 100.0f, "VOL % .0f%%")) {
                volume = percent / 100.0f;
                configureNow();
            }

            bool muted = microphone ? app.config().audio.micMuted : app.config().audio.desktopMuted;
            if (pixel::PixelButton(muted ? "UNMUTE" : "MUTE", ImVec2(96.0f, 28.0f),
                    muted ? pixel::ButtonStyle::Warning : pixel::ButtonStyle::Secondary,
                    muted ? pixel::Icon::EyeOff : pixel::Icon::Speaker)) {
                if (microphone)
                    app.config().audio.micMuted = !muted;
                else
                    app.config().audio.desktopMuted = !muted;
                configureNow();
            }

            if (microphone) {
                ImGui::SameLine();
                const bool denoiseAvailable = app.audio().denoiseAvailable();
                ImGui::BeginDisabled(!denoiseAvailable);
                bool denoise = app.config().audio.micDenoise;
                if (pixel::PixelToggle("NOISE SUPPRESSION", &denoise)) {
                    app.config().audio.micDenoise = denoise;
                    configureNow();
                }
                ImGui::EndDisabled();
            }

            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    ImGui::PopStyleVar();
    ImGui::End();
}

void UI::drawSettings(Application& app)
{
    if (settingsRequested_) {
        settingsRequested_ = false;
        ImGui::OpenPopup("SETTINGS");
    }

    if (settingsCategoryRequest_ >= 0 && ImGui::IsPopupOpen("SETTINGS")) {
        settingsCategory_ = settingsCategoryRequest_;
        settingsCategoryRequest_ = -1;
    }

    ImGui::SetNextWindowSize(ImVec2(920.0f, 620.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("SETTINGS", nullptr, ImGuiWindowFlags_NoSavedSettings))
        return;

    ImGui::BeginChild("##settings_nav", ImVec2(214.0f, 0.0f), ImGuiChildFlags_Borders);
    ImGui::PushFont(pixel::fonts().heading);
    ImGui::TextColored(Accent, "SETTINGS");
    ImGui::PopFont();
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0.0f, 2.0f));

    const char* categories[] = { "VIDEO", "AUDIO", "ENCODER", "STREAM", "RECORDING", "CONTROLS", "ABOUT" };
    const pixel::Icon icons[] = { pixel::Icon::Screen, pixel::Icon::Speaker, pixel::Icon::Gear,
        pixel::Icon::Link, pixel::Icon::Record, pixel::Icon::Key, pixel::Icon::Play };
    for (int i = 0; i < 7; ++i) {
        if (pixel::PixelSelectable(categories[i], settingsCategory_ == i, ImVec2(0.0f, 32.0f), icons[i]))
            settingsCategory_ = i;
    }

    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    pixel::PixelHelp("Changes are applied immediately where possible and saved automatically.");
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##settings_content", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);

    switch (settingsCategory_) {
    case 0: settingsVideo(app); break;
    case 1: settingsAudio(app); break;
    case 2: settingsEncoder(app); break;
    case 3: settingsStream(app); break;
    case 4: settingsRecording(app); break;
    case 5: settingsControls(app); break;
    case 6: settingsAbout(app); break;
    default: break;
    }

    ImGui::EndChild();

    ImGui::Separator();
    if (pixel::PixelButton("SAVE NOW", ImVec2(130.0f, 32.0f), pixel::ButtonStyle::Primary, pixel::Icon::Check)) {
        app.saveConfig();
        notify("Settings saved", false);
    }
    ImGui::SameLine();
    if (pixel::PixelButton("CLOSE", ImVec2(120.0f, 32.0f), pixel::ButtonStyle::Secondary))
        ImGui::CloseCurrentPopup();

    ImGui::EndPopup();
}

void UI::settingsVideo(Application& app)
{
    pixel::PixelSection("VIDEO");
    const bool outputActive = app.streaming() || app.recording();
    if (outputActive)
        ImGui::TextColored(Warning, "Stop streaming or recording to change video settings.");
    ImGui::BeginDisabled(outputActive);

    ImGui::TextColored(Muted, "QUICK PRESETS");
    const float presetWidth = (ImGui::GetContentRegionAvail().x - 24.0f) / 4.0f;
    struct Preset {
        const char* label;
        int width;
        int height;
        int fps;
    };
    const Preset presets[] = {
        { "720P30", 1280, 720, 30 },
        { "1080P30", 1920, 1080, 30 },
        { "1080P60", 1920, 1080, 60 },
        { "1440P60", 2560, 1440, 60 }
    };
    for (int i = 0; i < 4; ++i) {
        if (pixel::PixelButton(presets[i].label, ImVec2(presetWidth, 30.0f), pixel::ButtonStyle::Secondary)) {
            app.config().video.canvasWidth = presets[i].width;
            app.config().video.canvasHeight = presets[i].height;
            app.config().video.outputWidth = presets[i].width;
            app.config().video.outputHeight = presets[i].height;
            app.config().video.fps = presets[i].fps;
            app.markDirty();
        }
        if (i < 3)
            ImGui::SameLine();
    }

    ImGui::Dummy(ImVec2(0.0f, 4.0f));
    pixel::PixelSection("CANVAS");
    int canvasWidth = app.config().video.canvasWidth;
    int canvasHeight = app.config().video.canvasHeight;
    ImGui::SetNextItemWidth(170.0f);
    bool changed = ImGui::InputInt("WIDTH##canvas", &canvasWidth, 2, 16);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(170.0f);
    changed |= ImGui::InputInt("HEIGHT##canvas", &canvasHeight, 2, 16);

    pixel::PixelSection("OUTPUT");
    int outputWidth = app.config().video.outputWidth;
    int outputHeight = app.config().video.outputHeight;
    ImGui::SetNextItemWidth(170.0f);
    changed |= ImGui::InputInt("WIDTH##output", &outputWidth, 2, 16);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(170.0f);
    changed |= ImGui::InputInt("HEIGHT##output", &outputHeight, 2, 16);

    const int rates[] = { 30, 60, 120, 144 };
    int rateIndex = 0;
    for (int i = 0; i < 4; ++i) {
        if (rates[i] == app.config().video.fps) {
            rateIndex = i;
            break;
        }
    }
    ImGui::SetNextItemWidth(170.0f);
    if (ImGui::Combo("FRAME RATE", &rateIndex, "30 FPS\0" "60 FPS\0" "120 FPS\0" "144 FPS\0")) {
        app.config().video.fps = rates[rateIndex];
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

    ImGui::Dummy(ImVec2(0.0f, 6.0f));
    pixel::PixelHelp("Canvas is the coordinate space used by scenes. Output is what gets encoded and sent to Twitch.");
    ImGui::EndDisabled();
}

void UI::settingsAudio(Application& app)
{
    pixel::PixelSection("AUDIO");
    const AudioDevices devices = app.audio().devices();

    auto configureNow = [&app]() {
        app.audio().configure(app.config().audio);
        app.markDirty();
    };

    bool changed = false;
    ImGui::TextColored(Accent2, "DESKTOP AUDIO");
    ImGui::TextColored(Muted, "DEVICE MONITOR");
    changed |= deviceCombo("##settings_desktop", app.config().audio.desktopDevice, devices, false,
        app.config().audio.desktopDevice);

    float desktopVolume = app.config().audio.desktopVolume * 100.0f;
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##settings_desktop_volume", &desktopVolume, 0.0f, 100.0f, "VOL % .0f%%")) {
        app.config().audio.desktopVolume = desktopVolume / 100.0f;
        changed = true;
    }
    changed |= pixel::PixelToggle("MUTE DESKTOP", &app.config().audio.desktopMuted);

    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    ImGui::TextColored(Accent, "MICROPHONE");
    ImGui::TextColored(Muted, "INPUT DEVICE");
    changed |= deviceCombo("##settings_mic", app.config().audio.micDevice, devices, true,
        app.config().audio.micDevice);

    float micVolume = app.config().audio.micVolume * 100.0f;
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##settings_mic_volume", &micVolume, 0.0f, 100.0f, "VOL % .0f%%")) {
        app.config().audio.micVolume = micVolume / 100.0f;
        changed = true;
    }
    changed |= pixel::PixelToggle("MUTE MICROPHONE", &app.config().audio.micMuted);

    ImGui::BeginDisabled(!app.audio().denoiseAvailable());
    changed |= pixel::PixelToggle("NOISE SUPPRESSION", &app.config().audio.micDenoise);
    ImGui::EndDisabled();
    if (!app.audio().denoiseAvailable())
        ImGui::TextColored(Warning, "RNNoise is not available in this build.");
    else
        pixel::PixelHelp("RNNoise removes steady background noise such as fans and keyboards. It works best on speech.");

    ImGui::Dummy(ImVec2(0.0f, 6.0f));
    if (pixel::PixelButton("REFRESH DEVICES", ImVec2(180.0f, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Refresh)) {
        app.audio().refreshDevices();
        configureNow();
    }

    if (changed)
        configureNow();
}

void UI::settingsEncoder(Application& app)
{
    pixel::PixelSection("ENCODER");

    const std::vector<EncoderOption> options = encoderOptions();
    std::string codec = app.config().encoder.codec.empty() ? "auto" : app.config().encoder.codec;
    const std::string currentLabel = codec == "auto" ? "AUTO (RECOMMENDED)" : encoderLabel(codec);
    bool changed = false;

    ImGui::TextColored(Muted, "VIDEO ENCODER");
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##video_encoder", currentLabel.c_str())) {
        if (ImGui::Selectable("AUTO (RECOMMENDED)", codec == "auto")) {
            app.config().encoder.codec = "auto";
            changed = true;
        }
        for (const EncoderOption& option : options) {
            if (!option.available)
                continue;
            const std::string label = option.label + (option.hardware ? " [HW]" : " [CPU]");
            if (ImGui::Selectable(label.c_str(), codec == option.id)) {
                app.config().encoder.codec = option.id;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    std::string detected;
    for (const EncoderOption& option : options) {
        if (!option.hardware || !option.available)
            continue;
        if (!detected.empty())
            detected += " + ";
        detected += option.label;
    }
    if (detected.empty())
        ImGui::TextColored(Muted, "No hardware encoder detected. x264 will be used.");
    else
        ImGui::TextColored(Accent, "Detected hardware: %s", detected.c_str());

    ImGui::SameLine();
    if (pixel::PixelButton("DETECT###detect_encoders", ImVec2(94.0f, 24.0f),
            pixel::ButtonStyle::Ghost, pixel::Icon::Refresh)) {
        encoderOptions(true);
        notify("Encoder detection refreshed", false);
    }

    if (codec != "auto" && !encoderAvailable(codec))
        ImGui::TextColored(Warning, "Selected encoder is not available; x264 will be used.");

    const int suggested = std::clamp(
        static_cast<int>(std::lround((static_cast<double>(app.config().video.outputWidth)
            * app.config().video.outputHeight * app.config().video.fps * 7.0) / 100000.0 / 500.0) * 500),
        1000, 12000);

    ImGui::TextColored(Muted, "SUGGESTED FOR %dx%d @ %d FPS",
        app.config().video.outputWidth, app.config().video.outputHeight, app.config().video.fps);
    ImGui::PushFont(pixel::fonts().heading);
    ImGui::TextColored(Accent, "%d KBPS", suggested);
    ImGui::PopFont();
    ImGui::SameLine();
    if (pixel::PixelButton("USE###use_suggested", ImVec2(80.0f, 28.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Check)) {
        app.config().encoder.videoBitrateKbps = suggested;
        app.markDirty();
    }

    const float presetWidth = (ImGui::GetContentRegionAvail().x - 16.0f) / 3.0f;
    if (pixel::PixelButton("BATTERY", ImVec2(presetWidth, 30.0f), pixel::ButtonStyle::Secondary)) {
        app.config().encoder.videoBitrateKbps = std::clamp(static_cast<int>(suggested * 0.65), 1000, 12000);
        app.markDirty();
    }
    ImGui::SameLine();
    if (pixel::PixelButton("BALANCED", ImVec2(presetWidth, 30.0f), pixel::ButtonStyle::Secondary)) {
        app.config().encoder.videoBitrateKbps = suggested;
        app.markDirty();
    }
    ImGui::SameLine();
    if (pixel::PixelButton("QUALITY", ImVec2(presetWidth, 30.0f), pixel::ButtonStyle::Secondary)) {
        app.config().encoder.videoBitrateKbps = std::clamp(static_cast<int>(suggested * 1.3), 1000, 12000);
        app.markDirty();
    }

    ImGui::Dummy(ImVec2(0.0f, 4.0f));

    const bool hardwareSelected = codec == "nvenc" || codec == "vaapi";
    const char* presets[] = { "ultrafast", "superfast", "veryfast", "faster", "fast", "medium", "slow", "slower" };
    int presetIndex = 2;
    for (int i = 0; i < 8; ++i) {
        if (app.config().encoder.preset == presets[i]) {
            presetIndex = i;
            break;
        }
    }
    ImGui::BeginDisabled(hardwareSelected);
    ImGui::TextColored(Muted, "X264 PRESET (CPU FALLBACK)");
    ImGui::SetNextItemWidth(200.0f);
    if (ImGui::Combo("##x264_preset", &presetIndex, presets, 8)) {
        app.config().encoder.preset = presets[presetIndex];
        changed = true;
    }
    ImGui::EndDisabled();

    ImGui::TextColored(Muted, "VIDEO BITRATE");
    ImGui::SetNextItemWidth(-1.0f);
    changed |= ImGui::SliderInt("##video_bitrate", &app.config().encoder.videoBitrateKbps, 1000, 20000, "%d KBPS");

    ImGui::TextColored(Muted, "KEYFRAME INTERVAL");
    ImGui::SetNextItemWidth(-1.0f);
    changed |= ImGui::SliderInt("##keyframe_interval", &app.config().encoder.keyframeInterval, 1, 10, "%d SEC");

    ImGui::TextColored(Muted, "AUDIO BITRATE");
    ImGui::SetNextItemWidth(-1.0f);
    changed |= ImGui::SliderInt("##audio_bitrate", &app.config().encoder.audioBitrateKbps, 64, 320, "%d KBPS");

    if (changed)
        app.markDirty();

    ImGui::Dummy(ImVec2(0.0f, 6.0f));
    pixel::PixelHelp("Encoder changes apply to the next stream or recording. Twitch recommends a keyframe interval of 2 seconds.");
}

void UI::settingsStream(Application& app)
{
    pixel::PixelSection("TWITCH / RTMP");
    bool changed = false;

    const auto& servers = twitch::ingests();
    const twitch::IngestServer* current = twitch::findIngest(app.config().stream.ingest);
    const char* preview = current ? current->label.c_str() : "Automatic";

    ImGui::TextColored(Muted, "INGEST SERVER");
    ImGui::SetNextItemWidth(320.0f);
    if (ImGui::BeginCombo("##ingest_server", preview)) {
        for (const twitch::IngestServer& server : servers) {
            if (ImGui::Selectable(server.label.c_str(), server.id == app.config().stream.ingest)) {
                app.config().stream.ingest = server.id;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    if (app.config().stream.ingest == "custom") {
        ImGui::TextColored(Muted, "CUSTOM INGEST URL");
        if (inputString("##custom_ingest", app.config().stream.customIngest))
            changed = true;
        ImGui::TextColored(Muted, "The stream key is appended to this URL.");
    }

    ImGui::TextColored(Muted, "STREAM KEY");
    ImGui::SetNextItemWidth(-1.0f);
    const ImGuiInputTextFlags keyFlags = showStreamKey_ ? 0 : ImGuiInputTextFlags_Password;
    if (inputString("##stream_key", app.config().stream.streamKey, keyFlags, "live_xxxxxxxx_xxxxxxxx"))
        changed = true;

    changed |= pixel::PixelToggle("SHOW KEY", &showStreamKey_);

    if (pixel::PixelButton("OPEN DASHBOARD", ImVec2(170.0f, 28.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Link))
        twitch::openStreamDashboard();
    ImGui::SameLine();
    if (pixel::PixelButton("PASTE KEY", ImVec2(140.0f, 28.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Key)) {
        char* clipboard = SDL_GetClipboardText();
        if (clipboard) {
            app.config().stream.streamKey = trimCopy(clipboard);
            SDL_free(clipboard);
            changed = true;
        }
    }
    ImGui::SameLine();
    if (pixel::PixelButton("CLEAR KEY", ImVec2(140.0f, 28.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Trash)) {
        app.config().stream.streamKey.clear();
        changed = true;
    }

    if (app.config().stream.streamKey.empty()) {
        ImGui::TextColored(Muted, "A stream key is required to go live.");
    } else if (twitch::looksLikeStreamKey(app.config().stream.streamKey)) {
        ImGui::TextColored(Accent, "KEY FORMAT OK  //  %s",
            twitch::maskStreamKey(app.config().stream.streamKey).c_str());
    } else {
        ImGui::TextColored(Warning, "KEY FORMAT LOOKS UNUSUAL");
    }

    ImGui::TextColored(Muted, "CHANNEL NAME (OPTIONAL)");
    if (inputString("##channel_name", app.config().stream.channel))
        changed = true;
    ImGui::TextColored(Muted, "Used for the Twitch chat shortcut.");

    ImGui::Dummy(ImVec2(0.0f, 4.0f));
    if (pixel::PixelButton("COPY INGEST URL", ImVec2(170.0f, 28.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Copy)) {
        SDL_SetClipboardText(twitch::ingestUrl(app.config().stream).c_str());
        notify("Ingest URL copied", false);
    }
    ImGui::SameLine();
    if (pixel::PixelButton("OPEN CHAT", ImVec2(140.0f, 28.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Link))
        twitch::openChat(app.config().stream.channel);

    if (changed)
        app.markDirty();

    if (!app.streaming()) {
        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        if (pixel::PixelButton("GO LIVE NOW", ImVec2(200.0f, 34.0f), pixel::ButtonStyle::Primary, pixel::Icon::Play)) {
            app.config().stream.streamKey = trimCopy(app.config().stream.streamKey);
            std::string error;
            app.startStream(error);
            if (error.empty()) {
                notify("Streaming to Twitch", false);
                ImGui::CloseCurrentPopup();
            } else {
                notify(error, true);
            }
        }
    }

    ImGui::Dummy(ImVec2(0.0f, 4.0f));
    pixel::PixelHelp("The key is stored in config.json with mode 0600 and is redacted from logs, errors and the stream URL display.");
    ImGui::TextColored(Muted, "INGEST  %s", twitch::ingestUrl(app.config().stream).c_str());
}

void UI::settingsRecording(Application& app)
{
    pixel::PixelSection("RECORDING");
    bool changed = false;

    ImGui::TextColored(Muted, "OUTPUT FOLDER");
    ImGui::SetNextItemWidth(-230.0f);
    if (inputString("##record_folder", app.config().record.directory))
        changed = true;
    ImGui::SameLine();
    if (pixel::PixelButton("BROWSE###browse_record", ImVec2(100.0f, 28.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Folder)) {
        const std::string start = app.config().record.directory.empty()
            ? paths::recordingsDir()
            : app.config().record.directory;
        browser_.openDirectory(start, "Select Recording Folder",
            [&app](const std::string& path) {
                app.config().record.directory = path;
                app.markDirty();
            });
    }
    ImGui::SameLine();
    if (pixel::PixelButton("OPEN###open_record", ImVec2(110.0f, 28.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Folder))
        paths::openPath(app.config().record.directory.empty() ? paths::recordingsDir() : app.config().record.directory);

    const char* formats[] = { "mkv", "mp4", "flv" };
    int formatIndex = 0;
    for (int i = 0; i < 3; ++i) {
        if (app.config().record.format == formats[i]) {
            formatIndex = i;
            break;
        }
    }
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::Combo("FORMAT", &formatIndex, formats, 3)) {
        app.config().record.format = formats[formatIndex];
        changed = true;
    }

    ImGui::Dummy(ImVec2(0.0f, 6.0f));
    pixel::PixelHelp("MKV is the safe default. A crash will not corrupt the file. MP4 is easier to upload but more fragile while recording.");
    ImGui::TextColored(Muted, "FILES USE A TIMESTAMP IN THE NAME");

    if (!app.stream().recordPath().empty()) {
        ImGui::Dummy(ImVec2(0.0f, 4.0f));
        ImGui::TextColored(Muted, "LAST FILE");
        ImGui::TextWrapped("%s", app.stream().recordPath().c_str());
        if (pixel::PixelButton("OPEN LAST FILE", ImVec2(170.0f, 28.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Folder))
            paths::openPath(app.stream().recordPath());
    }

    if (changed)
        app.markDirty();
}

void UI::settingsControls(Application& app)
{
    pixel::PixelSection("CONTROLS");

    const auto keyRow = [](const char* key, const char* description) {
        pixel::PixelBadge(key, Accent2, false);
        ImGui::SameLine();
        ImGui::TextColored(Text, "%s", description);
    };
    keyRow("F9", "Start or stop streaming");
    keyRow("F10", "Start or stop recording");
    keyRow("CTRL+S", "Save settings");

    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    pixel::PixelSection("WORKSPACE");

    if (pixel::PixelButton("RESET WINDOW LAYOUT", ImVec2(210.0f, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Refresh)) {
        std::error_code error;
        std::filesystem::remove(paths::imguiIni(), error);
        layoutInitialized_ = false;
        notify("Window layout will be rebuilt", false);
    }
    ImGui::SameLine();
    if (pixel::PixelButton("SAVE NOW", ImVec2(130.0f, 30.0f), pixel::ButtonStyle::Primary, pixel::Icon::Check)) {
        app.saveConfig();
        notify("Settings saved", false);
    }

    ImGui::Dummy(ImVec2(0.0f, 4.0f));
    if (pixel::PixelButton("OPEN CONFIG FOLDER", ImVec2(200.0f, 30.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Folder))
        paths::openPath(paths::configDir());
    ImGui::SameLine();
    if (pixel::PixelButton("OPEN LOG", ImVec2(130.0f, 30.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Folder))
        paths::openPath(paths::logFile());
    ImGui::SameLine();
    if (pixel::PixelButton("OPEN RECORDINGS", ImVec2(190.0f, 30.0f), pixel::ButtonStyle::Ghost, pixel::Icon::Folder))
        paths::openPath(paths::recordingsDir());

    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    pixel::PixelSection("SETUP");
    if (pixel::PixelButton("RUN SETUP WIZARD", ImVec2(210.0f, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Gear)) {
        app.config().setupCompleted = false;
        app.markDirty();
        setupOpened_ = false;
        setupRequested_ = true;
        setupStep_ = 0;
        setupApplied_ = false;
        ImGui::CloseCurrentPopup();
    }
    pixel::PixelHelp("Reopens the first-run wizard for encoder detection, Twitch, video and audio.");

    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    pixel::PixelSection("CONSOLE MODE");
    pixel::PixelHelp("Vela also has a terminal setup screen: vela --console. It can edit the video, stream, audio and recording settings without starting the GUI.");
}

void UI::settingsAbout(Application& app)
{
    (void)app;
    ImGui::Dummy(ImVec2(0.0f, 4.0f));
    const ImVec2 logoPosition = ImGui::GetCursorScreenPos();
    pixel::PixelLogo(ImGui::GetWindowDrawList(), logoPosition, 64.0f);
    ImGui::Dummy(ImVec2(72.0f, 64.0f));
    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4.0f);
    ImGui::PushFont(pixel::fonts().logo);
    ImGui::TextColored(Accent, "VELA");
    ImGui::PopFont();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 2.0f);
    ImGui::TextColored(Muted, "STREAM STUDIO  //  %s", VELA_VERSION);

    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    pixel::PixelSection("BUILD");
    ImGui::BulletText("C++20, SDL2, OpenGL 3.3, Dear ImGui");
    ImGui::BulletText("FFmpeg H.264/AAC, RTMP/RTMPS");
    ImGui::BulletText("X11 XComposite / XShm capture");
    ImGui::BulletText("PulseAudio / PipeWire, optional RNNoise");

    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    pixel::PixelSection("LINKS");
    if (pixel::PixelButton("GITHUB REPOSITORY", ImVec2(220.0f, 32.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Link))
        SDL_OpenURL("https://github.com/dqn480999/vela-stream-studio");
    ImGui::SameLine();
    if (pixel::PixelButton("TWITCH DASHBOARD", ImVec2(210.0f, 32.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Link))
        twitch::openStreamDashboard();

    ImGui::Dummy(ImVec2(0.0f, 8.0f));
    pixel::PixelHelp("Vela is MIT licensed. FFmpeg, x264, SDL2, Dear ImGui and the bundled fonts keep their own licenses. A binary linked with libx264 is GPL.");
}

void UI::drawSetupWizard(Application& app)
{
    if ((!app.config().setupCompleted || setupRequested_) && !setupOpened_) {
        setupOpened_ = true;
        setupFirstRun_ = !app.config().setupCompleted;
        setupStep_ = 0;
        setupApplied_ = false;
        setupKey_ = app.config().stream.streamKey;
        encoderOptions();
        ImGui::OpenPopup("WELCOME TO VELA");
    }

    if (!setupOpened_)
        return;

    ImGui::SetNextWindowSize(ImVec2(720.0f, 610.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("WELCOME TO VELA", nullptr, ImGuiWindowFlags_NoSavedSettings))
        return;

    if (!setupApplied_) {
        setupApplied_ = true;
        if (setupFirstRun_) {
            app.config().encoder.codec = "auto";
            const int suggested = std::clamp(
                static_cast<int>(std::lround((static_cast<double>(app.config().video.outputWidth)
                    * app.config().video.outputHeight * app.config().video.fps * 7.0) / 100000.0 / 500.0) * 500),
                1000, 12000);
            app.config().encoder.videoBitrateKbps = suggested;
            app.markDirty();
        }
        setupKey_ = app.config().stream.streamKey;
    }

    const ImVec2 logoPosition = ImGui::GetCursorScreenPos();
    pixel::PixelLogo(ImGui::GetWindowDrawList(), logoPosition, 56.0f);
    ImGui::Dummy(ImVec2(64.0f, 56.0f));
    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 2.0f);
    ImGui::PushFont(pixel::fonts().logo);
    ImGui::TextColored(Accent, "VELA");
    ImGui::PopFont();
    ImGui::SameLine();
    const std::string stepLabel = "STEP " + std::to_string(setupStep_ + 1) + " / 5";
    pixel::PixelBadge(stepLabel.c_str(), Accent2, false);
    ImGui::TextColored(Muted, "FIRST RUN SETUP");

    ImGui::Separator();

    const float footerHeight = 46.0f;
    ImGui::BeginChild("##setup_content", ImVec2(0.0f, -footerHeight), ImGuiChildFlags_None);

    if (setupStep_ == 0) {
        pixel::PixelSection("WELCOME");
        ImGui::TextWrapped("Vela can detect a hardware encoder, pick a sensible bitrate, connect Twitch, "
                           "and set up your audio before the first stream.");
        ImGui::Dummy(ImVec2(0.0f, 4.0f));
        ImGui::BulletText("NVIDIA NVENC or AMD/Intel VAAPI when available");
        ImGui::BulletText("x264 fallback if hardware encoding is not usable");
        ImGui::BulletText("Twitch stream key and channel");
        ImGui::BulletText("Desktop and microphone devices");
        ImGui::BulletText("1080p30 as a safe starting point");
        ImGui::Dummy(ImVec2(0.0f, 8.0f));
        pixel::PixelHelp("You can change every setting later. This wizard is only shown on the first run.");
    } else if (setupStep_ == 1) {
        pixel::PixelSection("VIDEO AND ENCODER");

        const std::vector<EncoderOption> options = encoderOptions();
        std::string codec = app.config().encoder.codec.empty() ? "auto" : app.config().encoder.codec;
        const std::string currentLabel = codec == "auto" ? "AUTO (RECOMMENDED)" : encoderLabel(codec);

        ImGui::TextColored(Muted, "VIDEO ENCODER");
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##setup_encoder", currentLabel.c_str())) {
            if (ImGui::Selectable("AUTO (RECOMMENDED)", codec == "auto")) {
                app.config().encoder.codec = "auto";
                app.markDirty();
            }
            for (const EncoderOption& option : options) {
                if (!option.available)
                    continue;
                const std::string label = option.label + (option.hardware ? " [HW]" : " [CPU]");
                if (ImGui::Selectable(label.c_str(), codec == option.id)) {
                    app.config().encoder.codec = option.id;
                    app.markDirty();
                }
            }
            ImGui::EndCombo();
        }

        std::string detected;
        for (const EncoderOption& option : options) {
            if (!option.hardware || !option.available)
                continue;
            if (!detected.empty())
                detected += " + ";
            detected += option.label;
        }
        if (detected.empty())
            ImGui::TextColored(Muted, "No hardware encoder detected on this machine. x264 will be used.");
        else
            ImGui::TextColored(Accent, "Detected: %s", detected.c_str());

        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        ImGui::TextColored(Muted, "RESOLUTION");
        const float presetWidth = (ImGui::GetContentRegionAvail().x - 16.0f) / 3.0f;
        struct Preset {
            const char* label;
            int width;
            int height;
            int fps;
        };
        const Preset presets[] = {
            { "720P30", 1280, 720, 30 },
            { "1080P30", 1920, 1080, 30 },
            { "1080P60", 1920, 1080, 60 }
        };
        for (int i = 0; i < 3; ++i) {
            if (pixel::PixelButton(presets[i].label, ImVec2(presetWidth, 30.0f), pixel::ButtonStyle::Secondary)) {
                app.config().video.canvasWidth = presets[i].width;
                app.config().video.canvasHeight = presets[i].height;
                app.config().video.outputWidth = presets[i].width;
                app.config().video.outputHeight = presets[i].height;
                app.config().video.fps = presets[i].fps;
                app.config().encoder.videoBitrateKbps = std::clamp(
                    static_cast<int>(std::lround((static_cast<double>(presets[i].width)
                        * presets[i].height * presets[i].fps * 7.0) / 100000.0 / 500.0) * 500),
                    1000, 12000);
                app.markDirty();
            }
            if (i < 2)
                ImGui::SameLine();
        }

        ImGui::Dummy(ImVec2(0.0f, 4.0f));
        ImGui::Text("OUTPUT  %dx%d @ %d FPS", app.config().video.outputWidth,
            app.config().video.outputHeight, app.config().video.fps);
        ImGui::Text("BITRATE %d KBPS", app.config().encoder.videoBitrateKbps);
        pixel::PixelHelp("Auto tries NVENC, then VAAPI, then x264. The encoder is opened for real before streaming starts, so a broken driver does not leave you with a black stream.");
    } else if (setupStep_ == 2) {
        pixel::PixelSection("TWITCH");
        ImGui::TextWrapped("Connect your Twitch channel now, or skip and add the key later in Settings > Stream.");

        if (pixel::PixelButton("OPEN TWITCH DASHBOARD", ImVec2(220.0f, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Link))
            twitch::openStreamDashboard();
        ImGui::SameLine();
        if (pixel::PixelButton("PASTE KEY", ImVec2(140.0f, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Key)) {
            char* clipboard = SDL_GetClipboardText();
            if (clipboard) {
                setupKey_ = trimCopy(clipboard);
                SDL_free(clipboard);
            }
        }

        ImGui::TextColored(Muted, "STREAM KEY");
        ImGui::SetNextItemWidth(-1.0f);
        inputString("##setup_stream_key", setupKey_,
            showStreamKey_ ? 0 : ImGuiInputTextFlags_Password, "live_xxxxxxxx_xxxxxxxx");
        pixel::PixelToggle("SHOW KEY", &showStreamKey_);

        if (setupKey_.empty()) {
            ImGui::TextColored(Muted, "No key yet. You can skip this step.");
        } else if (twitch::looksLikeStreamKey(setupKey_)) {
            ImGui::TextColored(Accent, "KEY FORMAT OK");
        } else {
            ImGui::TextColored(Warning, "KEY FORMAT LOOKS UNUSUAL");
        }

        ImGui::TextColored(Muted, "CHANNEL NAME (OPTIONAL)");
        ImGui::SetNextItemWidth(-1.0f);
        inputString("##setup_channel", app.config().stream.channel);
        pixel::PixelHelp("The key is stored with owner-only permissions and is masked in logs and error messages.");
    } else if (setupStep_ == 3) {
        pixel::PixelSection("AUDIO");
        const AudioDevices devices = app.audio().devices();
        bool changed = false;

        ImGui::TextColored(Accent2, "DESKTOP AUDIO");
        changed |= deviceCombo("##setup_desktop", app.config().audio.desktopDevice, devices, false,
            app.config().audio.desktopDevice);
        float desktopVolume = app.config().audio.desktopVolume * 100.0f;
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##setup_desktop_volume", &desktopVolume, 0.0f, 100.0f, "VOL % .0f%%")) {
            app.config().audio.desktopVolume = desktopVolume / 100.0f;
            changed = true;
        }

        ImGui::TextColored(Accent, "MICROPHONE");
        changed |= deviceCombo("##setup_mic", app.config().audio.micDevice, devices, true,
            app.config().audio.micDevice);
        float micVolume = app.config().audio.micVolume * 100.0f;
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##setup_mic_volume", &micVolume, 0.0f, 100.0f, "VOL % .0f%%")) {
            app.config().audio.micVolume = micVolume / 100.0f;
            changed = true;
        }

        ImGui::BeginDisabled(!app.audio().denoiseAvailable());
        changed |= pixel::PixelToggle("NOISE SUPPRESSION", &app.config().audio.micDenoise);
        ImGui::EndDisabled();

        if (pixel::PixelButton("REFRESH DEVICES", ImVec2(180.0f, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Refresh)) {
            app.audio().refreshDevices();
            changed = true;
        }

        if (changed) {
            app.audio().configure(app.config().audio);
            app.markDirty();
        }
        pixel::PixelHelp("Desktop audio captures the monitor of the selected output. The microphone is mixed on top. Levels are shown in the mixer after setup.");
    } else {
        pixel::PixelSection("READY");
        const std::string codec = app.config().encoder.codec == "auto"
            ? "AUTO (" + autoEncoder() + ")"
            : encoderLabel(app.config().encoder.codec);
        ImGui::Text("ENCODER  %s", codec.c_str());
        ImGui::Text("VIDEO    %dx%d @ %d FPS", app.config().video.outputWidth,
            app.config().video.outputHeight, app.config().video.fps);
        ImGui::Text("BITRATE  %d KBPS", app.config().encoder.videoBitrateKbps);
        ImGui::Text("TWITCH   %s", setupKey_.empty() ? "not connected yet" : "key ready");
        ImGui::Text("DESKTOP  %s", app.config().audio.desktopDevice.empty() ? "system default" : app.config().audio.desktopDevice.c_str());
        ImGui::Text("MIC      %s", app.config().audio.micDevice.empty() ? "system default" : app.config().audio.micDevice.c_str());
        ImGui::Dummy(ImVec2(0.0f, 8.0f));
        ImGui::TextWrapped("You can change everything later in Settings. Press START VELA to open the main window.");
    }

    ImGui::EndChild();

    ImGui::Separator();
    auto finishSetup = [&](bool skipped) {
        app.config().stream.streamKey = trimCopy(setupKey_);
        app.config().setupCompleted = true;
        SceneData* scene = app.activeScene();
        if (scene && scene->sources.empty()) {
            SourceData source = ConfigStore::makeSource(SourceType::Screen,
                app.config().video.canvasWidth, app.config().video.canvasHeight);
            source.settings.captureFps = app.config().video.fps;
            scene->sources.push_back(std::move(source));
        }
        app.audio().configure(app.config().audio);
        app.markDirty();
        app.saveConfig();
        setupOpened_ = false;
        setupRequested_ = false;
        notify(skipped ? "Setup skipped. You can run it again in Settings > Controls." : "Setup complete", false);
        ImGui::CloseCurrentPopup();
    };

    if (setupStep_ > 0) {
        if (pixel::PixelButton("BACK", ImVec2(100.0f, 32.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Up))
            --setupStep_;
        ImGui::SameLine();
    }

    if (setupStep_ < 4) {
        if (pixel::PixelButton("NEXT", ImVec2(130.0f, 32.0f), pixel::ButtonStyle::Primary, pixel::Icon::Play)) {
            if (setupStep_ == 2)
                app.config().stream.streamKey = trimCopy(setupKey_);
            ++setupStep_;
        }
    } else {
        if (pixel::PixelButton("START VELA", ImVec2(170.0f, 32.0f), pixel::ButtonStyle::Primary, pixel::Icon::Check))
            finishSetup(false);
    }

    ImGui::SameLine();
    if (pixel::PixelButton("SKIP SETUP", ImVec2(140.0f, 32.0f), pixel::ButtonStyle::Ghost))
        finishSetup(true);

    ImGui::SameLine();
    ImGui::TextColored(Muted, "Saved automatically");

    ImGui::EndPopup();
}

void UI::drawGoLive(Application& app)
{
    if (goLiveRequested_) {
        goLiveRequested_ = false;
        goLiveKeyLoaded_ = false;
        ImGui::OpenPopup("GO LIVE");
    }

    ImGui::SetNextWindowSize(ImVec2(600.0f, 0.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("GO LIVE", nullptr, ImGuiWindowFlags_NoSavedSettings))
        return;

    if (!goLiveKeyLoaded_) {
        streamKeyEdit_ = app.config().stream.streamKey;
        goLiveKeyLoaded_ = true;
    }

    if (app.streaming()) {
        pixel::PixelSection("LIVE NOW");
        ImGui::TextColored(Pink, "STREAMING TO TWITCH");
        ImGui::Text("DURATION   %s", formatDuration(app.stream().streamDuration()).c_str());
        ImGui::Text("BITRATE    %.0f KBPS", app.stream().streamBitrateKbps());
        ImGui::Text("FRAMES     %lld", static_cast<long long>(app.stream().streamFrames()));
        ImGui::Text("DROPPED    %d", app.stream().droppedFrames());

        if (pixel::PixelButton("STOP STREAM", ImVec2(170.0f, 34.0f), pixel::ButtonStyle::Danger, pixel::Icon::Stop)) {
            app.stopStream();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (pixel::PixelButton("CLOSE", ImVec2(120.0f, 34.0f), pixel::ButtonStyle::Secondary))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
        return;
    }

    pixel::PixelSection("CONNECT");
    pixel::PixelHelp("Open the Twitch dashboard, copy the primary stream key, and paste it here. "
                     "Vela only sends it to the selected ingest server.");

    if (pixel::PixelButton("OPEN DASHBOARD", ImVec2(180.0f, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Link))
        twitch::openStreamDashboard();
    ImGui::SameLine();
    if (pixel::PixelButton("PASTE KEY", ImVec2(140.0f, 30.0f), pixel::ButtonStyle::Secondary, pixel::Icon::Key)) {
        char* clipboard = SDL_GetClipboardText();
        if (clipboard) {
            streamKeyEdit_ = trimCopy(clipboard);
            SDL_free(clipboard);
        }
    }

    ImGui::TextColored(Muted, "STREAM KEY");
    ImGui::SetNextItemWidth(-1.0f);
    inputString("##go_live_stream_key", streamKeyEdit_, ImGuiInputTextFlags_Password, "live_xxxxxxxx_xxxxxxxx");

    if (streamKeyEdit_.empty()) {
        ImGui::TextColored(Muted, "PASTE YOUR STREAM KEY TO CONTINUE");
    } else if (twitch::looksLikeStreamKey(streamKeyEdit_)) {
        ImGui::TextColored(Accent, "KEY FORMAT OK");
    } else {
        ImGui::TextColored(Warning, "KEY FORMAT LOOKS UNUSUAL");
    }

    ImGui::Dummy(ImVec2(0.0f, 4.0f));
    pixel::PixelSection("OUTPUT");
    const twitch::IngestServer* ingest = twitch::findIngest(app.config().stream.ingest);
    ImGui::Text("INGEST     %s", ingest ? ingest->label.c_str() : "Automatic");
    ImGui::Text("VIDEO      %dx%d @ %d FPS", app.config().video.outputWidth,
        app.config().video.outputHeight, app.config().video.fps);
    ImGui::Text("BITRATE    %d KBPS", app.config().encoder.videoBitrateKbps);

    const bool canStart = !streamKeyEdit_.empty();
    ImGui::BeginDisabled(!canStart);
    if (pixel::PixelButton("SAVE KEY AND GO LIVE", ImVec2(240.0f, 34.0f), pixel::ButtonStyle::Primary, pixel::Icon::Play)) {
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
    if (pixel::PixelButton("CANCEL", ImVec2(120.0f, 34.0f), pixel::ButtonStyle::Secondary))
        ImGui::CloseCurrentPopup();

    ImGui::EndPopup();
}

void UI::drawRenameDialog(Application& app)
{
    if (renameRequested_) {
        renameRequested_ = false;
        ImGui::OpenPopup("RENAME");
    }

    if (!ImGui::BeginPopupModal("RENAME", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;

    ImGui::TextColored(Muted, renameKind_ == 0 ? "SCENE NAME" : "SOURCE NAME");
    ImGui::SetNextItemWidth(380.0f);
    inputString("##rename_name", renameBuffer_);

    if (pixel::PixelButton("OK", ImVec2(120.0f, 32.0f), pixel::ButtonStyle::Primary, pixel::Icon::Check)) {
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
    if (pixel::PixelButton("CANCEL", ImVec2(120.0f, 32.0f), pixel::ButtonStyle::Secondary))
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

    const ImVec2 textSize = ImGui::CalcTextSize(message_.c_str());
    const ImVec2 position(viewport->WorkPos.x + (viewport->WorkSize.x - textSize.x) * 0.5f,
        viewport->WorkPos.y + 76.0f);
    const ImVec2 minimum(position.x - 18.0f, position.y - 10.0f);
    const ImVec2 maximum(position.x + textSize.x + 18.0f, position.y + textSize.y + 10.0f);

    const ImU32 background = messageIsError_
        ? IM_COL32(80, 20, 32, static_cast<int>(240 * alpha))
        : IM_COL32(18, 16, 30, static_cast<int>(240 * alpha));
    const ImU32 border = messageIsError_
        ? IM_COL32(255, 73, 95, static_cast<int>(255 * alpha))
        : IM_COL32(52, 230, 168, static_cast<int>(255 * alpha));

    draw->AddRectFilled(ImVec2(minimum.x + 4.0f, minimum.y + 4.0f),
        ImVec2(maximum.x + 4.0f, maximum.y + 4.0f), IM_COL32(0, 0, 0, static_cast<int>(160 * alpha)));
    draw->AddRectFilled(minimum, maximum, background);
    draw->AddRect(minimum, maximum, border, 0.0f, 0, 2.0f);
    draw->AddRectFilled(minimum, ImVec2(minimum.x + 4.0f, maximum.y), border);
    draw->AddText(position, IM_COL32(245, 243, 255, static_cast<int>(255 * alpha)), message_.c_str());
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
