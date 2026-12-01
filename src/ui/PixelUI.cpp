#include "ui/PixelUI.hpp"

#include "core/Log.hpp"
#include "core/Paths.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <unistd.h>
#include <vector>

namespace vela::pixel {

const ImVec4 Ink(0.047f, 0.039f, 0.078f, 1.00f);
const ImVec4 Panel(0.086f, 0.075f, 0.137f, 1.00f);
const ImVec4 Panel2(0.125f, 0.106f, 0.196f, 1.00f);
const ImVec4 Border(0.243f, 0.204f, 0.369f, 1.00f);
const ImVec4 Text(0.925f, 0.918f, 0.965f, 1.00f);
const ImVec4 Muted(0.514f, 0.478f, 0.612f, 1.00f);
const ImVec4 Accent(0.204f, 0.902f, 0.647f, 1.00f);
const ImVec4 Accent2(0.337f, 0.804f, 0.976f, 1.00f);
const ImVec4 Pink(1.000f, 0.369f, 0.573f, 1.00f);
const ImVec4 Danger(1.000f, 0.286f, 0.373f, 1.00f);
const ImVec4 Warning(1.000f, 0.804f, 0.365f, 1.00f);

namespace {

Fonts g_fonts;

ImU32 rgba(const ImVec4& value)
{
    return ImGui::ColorConvertFloat4ToU32(value);
}

ImU32 withAlpha(ImU32 value, int alpha)
{
    return (value & 0x00FFFFFFu) | (static_cast<ImU32>(alpha) << 24);
}

ImVec4 lighten(ImVec4 value, float amount)
{
    value.x = std::min(1.0f, value.x * amount + 0.04f);
    value.y = std::min(1.0f, value.y * amount + 0.04f);
    value.z = std::min(1.0f, value.z * amount + 0.04f);
    return value;
}

ImVec4 darken(ImVec4 value, float amount)
{
    value.x *= amount;
    value.y *= amount;
    value.z *= amount;
    return value;
}

float luminance(const ImVec4& value)
{
    return value.x * 0.299f + value.y * 0.587f + value.z * 0.114f;
}

struct Palette {
    ImU32 background;
    ImU32 hovered;
    ImU32 active;
    ImU32 border;
    ImU32 text;
    ImU32 icon;
    bool shadow = true;
};

Palette buttonPalette(ButtonStyle style)
{
    Palette palette;
    switch (style) {
    case ButtonStyle::Primary:
        palette.background = rgba(Accent);
        palette.hovered = rgba(lighten(Accent, 1.1f));
        palette.active = rgba(darken(Accent, 0.82f));
        palette.border = rgba(darken(Accent, 0.48f));
        palette.text = rgba(Ink);
        palette.icon = rgba(Ink);
        break;
    case ButtonStyle::Danger:
        palette.background = rgba(Danger);
        palette.hovered = rgba(lighten(Danger, 1.08f));
        palette.active = rgba(darken(Danger, 0.80f));
        palette.border = rgba(darken(Danger, 0.45f));
        palette.text = rgba(Ink);
        palette.icon = rgba(Ink);
        break;
    case ButtonStyle::Warning:
        palette.background = rgba(Warning);
        palette.hovered = rgba(lighten(Warning, 1.06f));
        palette.active = rgba(darken(Warning, 0.82f));
        palette.border = rgba(darken(Warning, 0.45f));
        palette.text = rgba(Ink);
        palette.icon = rgba(Ink);
        break;
    case ButtonStyle::Ghost:
        palette.background = withAlpha(rgba(Panel2), 90);
        palette.hovered = withAlpha(rgba(Panel2), 180);
        palette.active = withAlpha(rgba(Border), 180);
        palette.border = withAlpha(rgba(Border), 120);
        palette.text = rgba(Muted);
        palette.icon = rgba(Muted);
        palette.shadow = false;
        break;
    case ButtonStyle::Secondary:
    default:
        palette.background = rgba(Panel2);
        palette.hovered = rgba(lighten(Panel2, 1.35f));
        palette.active = rgba(lighten(Panel2, 0.75f));
        palette.border = rgba(Border);
        palette.text = rgba(Text);
        palette.icon = rgba(Text);
        break;
    }
    return palette;
}

const uint8_t* iconMask(Icon icon)
{
    static const uint8_t play[8] = { 0x18, 0x1C, 0x1E, 0x1F, 0x1F, 0x1E, 0x1C, 0x18 };
    static const uint8_t stop[8] = { 0x00, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C, 0x00 };
    static const uint8_t record[8] = { 0x00, 0x3C, 0x7E, 0x7E, 0x7E, 0x7E, 0x3C, 0x00 };
    static const uint8_t plus[8] = { 0x00, 0x18, 0x18, 0x7E, 0x7E, 0x18, 0x18, 0x00 };
    static const uint8_t gear[8] = { 0x00, 0x24, 0x7E, 0x5A, 0x5A, 0x7E, 0x24, 0x00 };
    static const uint8_t folder[8] = { 0x00, 0x38, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x00 };
    static const uint8_t refresh[8] = { 0x00, 0x3C, 0x42, 0x40, 0x4E, 0x42, 0x3C, 0x00 };
    static const uint8_t eye[8] = { 0x00, 0x18, 0x3C, 0x7E, 0x7E, 0x3C, 0x18, 0x00 };
    static const uint8_t trash[8] = { 0x18, 0x7E, 0x7E, 0x5A, 0x5A, 0x5A, 0x7E, 0x00 };
    static const uint8_t copyIcon[8] = { 0x00, 0x78, 0x48, 0x4E, 0x42, 0x42, 0x3C, 0x00 };
    static const uint8_t up[8] = { 0x00, 0x18, 0x3C, 0x7E, 0x18, 0x18, 0x18, 0x00 };
    static const uint8_t down[8] = { 0x00, 0x18, 0x18, 0x18, 0x7E, 0x3C, 0x18, 0x00 };
    static const uint8_t closeIcon[8] = { 0x00, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x00 };
    static const uint8_t check[8] = { 0x00, 0x02, 0x06, 0x0C, 0x18, 0x30, 0x20, 0x00 };
    static const uint8_t mic[8] = { 0x18, 0x3C, 0x3C, 0x18, 0x5A, 0x3C, 0x18, 0x00 };
    static const uint8_t speaker[8] = { 0x04, 0x0E, 0x3F, 0x3F, 0x3F, 0x0E, 0x04, 0x00 };
    static const uint8_t scene[8] = { 0x00, 0x7E, 0x42, 0x5A, 0x42, 0x7E, 0x00, 0x00 };
    static const uint8_t image[8] = { 0x00, 0x7E, 0x42, 0x5A, 0x66, 0x42, 0x7E, 0x00 };
    static const uint8_t screen[8] = { 0x00, 0x7E, 0x42, 0x42, 0x42, 0x7E, 0x18, 0x18 };
    static const uint8_t window[8] = { 0x00, 0x7F, 0x41, 0x41, 0x41, 0x41, 0x7F, 0x00 };
    static const uint8_t key[8] = { 0x00, 0x18, 0x24, 0x18, 0x24, 0x18, 0x08, 0x00 };
    static const uint8_t link[8] = { 0x00, 0x3C, 0x42, 0xA5, 0x81, 0xA5, 0x42, 0x3C };

    switch (icon) {
    case Icon::Play: return play;
    case Icon::Stop: return stop;
    case Icon::Record: return record;
    case Icon::Plus: return plus;
    case Icon::Gear: return gear;
    case Icon::Folder: return folder;
    case Icon::Refresh: return refresh;
    case Icon::Eye: return eye;
    case Icon::EyeOff: return eye;
    case Icon::Trash: return trash;
    case Icon::Copy: return copyIcon;
    case Icon::Up: return up;
    case Icon::Down: return down;
    case Icon::Close: return closeIcon;
    case Icon::Check: return check;
    case Icon::Mic: return mic;
    case Icon::Speaker: return speaker;
    case Icon::Scene: return scene;
    case Icon::Image: return image;
    case Icon::Screen: return screen;
    case Icon::Window: return window;
    case Icon::Key: return key;
    case Icon::Link: return link;
    case Icon::None: break;
    }
    return nullptr;
}

bool buttonImpl(const char* id, const char* label, ImVec2 size, ButtonStyle style, Icon icon)
{
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return false;

    const ImGuiStyle& styleRef = ImGui::GetStyle();
    const char* labelEnd = label ? ImGui::FindRenderedTextEnd(label) : nullptr;
    const ImVec2 labelSize = label ? ImGui::CalcTextSize(label, labelEnd) : ImVec2(0.0f, 0.0f);

    if (size.x <= 0.0f) {
        size.x = labelSize.x + 26.0f;
        if (icon != Icon::None)
            size.x += 24.0f;
    }
    if (size.y <= 0.0f)
        size.y = std::max(32.0f, labelSize.y + styleRef.FramePadding.y * 2.0f + 4.0f);

    const bool pressed = ImGui::InvisibleButton(id, size);
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    const ImVec2 minimum = ImGui::GetItemRectMin();
    const ImVec2 maximum = ImGui::GetItemRectMax();
    const Palette palette = buttonPalette(style);
    ImDrawList* draw = ImGui::GetWindowDrawList();

    const ImVec2 shift = held ? ImVec2(1.0f, 1.0f) : ImVec2(0.0f, 0.0f);
    if (palette.shadow) {
        const float offset = held ? 1.0f : 3.0f;
        draw->AddRectFilled(ImVec2(minimum.x + offset, minimum.y + offset),
            ImVec2(maximum.x + offset, maximum.y + offset), IM_COL32(0, 0, 0, 150));
    }

    const ImU32 background = held ? palette.active : (hovered ? palette.hovered : palette.background);
    draw->AddRectFilled(minimum, maximum, background);
    draw->AddRect(minimum, maximum, palette.border, 0.0f, 0, 2.0f);
    draw->AddLine(ImVec2(minimum.x + 2.0f, minimum.y + 2.0f),
        ImVec2(maximum.x - 2.0f, minimum.y + 2.0f), IM_COL32(255, 255, 255, 36), 1.0f);
    draw->AddLine(ImVec2(minimum.x + 2.0f, maximum.y - 2.0f),
        ImVec2(maximum.x - 2.0f, maximum.y - 2.0f), IM_COL32(0, 0, 0, 70), 1.0f);

    const float iconSize = std::min(16.0f, size.y - 12.0f);
    const float gap = (icon != Icon::None && label) ? 8.0f : 0.0f;
    const float contentWidth = (icon != Icon::None ? iconSize : 0.0f) + gap + labelSize.x;
    float x = minimum.x + (size.x - contentWidth) * 0.5f + shift.x;
    const float textY = minimum.y + (size.y - labelSize.y) * 0.5f + shift.y;

    if (icon != Icon::None) {
        DrawIcon(draw, icon, ImVec2(x, minimum.y + (size.y - iconSize) * 0.5f + shift.y), iconSize, palette.icon);
        x += iconSize + gap;
    }
    if (label)
        draw->AddText(ImVec2(x, textY), palette.text, label, labelEnd);

    if (hovered && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
        if (label) {
            const std::string tooltip(label, labelEnd);
            ImGui::SetTooltip("%s", tooltip.c_str());
        } else {
            ImGui::SetTooltip("%s", id);
        }
    }

    return pressed;
}

}

ImU32 color(const ImVec4& value)
{
    return rgba(value);
}

Fonts& fonts()
{
    return g_fonts;
}

void applyTheme()
{
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 0.0f;
    style.PopupRounding = 0.0f;
    style.ScrollbarRounding = 0.0f;
    style.GrabRounding = 0.0f;
    style.TabRounding = 0.0f;

    style.WindowBorderSize = 2.0f;
    style.ChildBorderSize = 2.0f;
    style.FrameBorderSize = 2.0f;
    style.PopupBorderSize = 2.0f;
    style.TabBorderSize = 1.0f;

    style.WindowPadding = ImVec2(12.0f, 10.0f);
    style.FramePadding = ImVec2(9.0f, 5.0f);
    style.CellPadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 8.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 6.0f);
    style.ScrollbarSize = 14.0f;
    style.GrabMinSize = 12.0f;
    style.WindowTitleAlign = ImVec2(0.0f, 0.5f);
    style.ButtonTextAlign = ImVec2(0.5f, 0.5f);
    style.SelectableTextAlign = ImVec2(0.0f, 0.5f);
    style.DisplayWindowPadding = ImVec2(16.0f, 16.0f);
    style.DisplaySafeAreaPadding = ImVec2(4.0f, 4.0f);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = Text;
    colors[ImGuiCol_TextDisabled] = Muted;
    colors[ImGuiCol_WindowBg] = Panel;
    colors[ImGuiCol_ChildBg] = Ink;
    colors[ImGuiCol_PopupBg] = Panel2;
    colors[ImGuiCol_Border] = Border;
    colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_FrameBg] = Ink;
    colors[ImGuiCol_FrameBgHovered] = Panel2;
    colors[ImGuiCol_FrameBgActive] = Border;
    colors[ImGuiCol_TitleBg] = Panel;
    colors[ImGuiCol_TitleBgActive] = Panel2;
    colors[ImGuiCol_TitleBgCollapsed] = Ink;
    colors[ImGuiCol_MenuBarBg] = Ink;
    colors[ImGuiCol_ScrollbarBg] = Ink;
    colors[ImGuiCol_ScrollbarGrab] = Border;
    colors[ImGuiCol_ScrollbarGrabHovered] = lighten(Border, 1.3f);
    colors[ImGuiCol_ScrollbarGrabActive] = Accent;
    colors[ImGuiCol_CheckMark] = Accent;
    colors[ImGuiCol_SliderGrab] = Accent;
    colors[ImGuiCol_SliderGrabActive] = Accent2;
    colors[ImGuiCol_Button] = Panel2;
    colors[ImGuiCol_ButtonHovered] = lighten(Panel2, 1.3f);
    colors[ImGuiCol_ButtonActive] = Border;
    colors[ImGuiCol_Header] = Panel2;
    colors[ImGuiCol_HeaderHovered] = Border;
    colors[ImGuiCol_HeaderActive] = Accent;
    colors[ImGuiCol_Separator] = Border;
    colors[ImGuiCol_SeparatorHovered] = Accent;
    colors[ImGuiCol_SeparatorActive] = Accent2;
    colors[ImGuiCol_ResizeGrip] = ImVec4(Border.x, Border.y, Border.z, 0.63f);
    colors[ImGuiCol_ResizeGripHovered] = Accent;
    colors[ImGuiCol_ResizeGripActive] = Accent2;
    colors[ImGuiCol_Tab] = Panel;
    colors[ImGuiCol_TabHovered] = Panel2;
    colors[ImGuiCol_TabSelected] = Panel2;
    colors[ImGuiCol_TabDimmed] = Ink;
    colors[ImGuiCol_TabDimmedSelected] = Panel;
    colors[ImGuiCol_DockingPreview] = ImVec4(Accent.x, Accent.y, Accent.z, 0.59f);
    colors[ImGuiCol_DockingEmptyBg] = Ink;
    colors[ImGuiCol_PlotLines] = Accent;
    colors[ImGuiCol_PlotLinesHovered] = Accent2;
    colors[ImGuiCol_PlotHistogram] = Accent;
    colors[ImGuiCol_PlotHistogramHovered] = Accent2;
    colors[ImGuiCol_TableHeaderBg] = Panel2;
    colors[ImGuiCol_TableBorderStrong] = Border;
    colors[ImGuiCol_TableBorderLight] = darken(Border, 0.7f);
    colors[ImGuiCol_TextSelectedBg] = ImVec4(Accent.x, Accent.y, Accent.z, 0.35f);
    colors[ImGuiCol_NavCursor] = Accent;
    colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.02f, 0.015f, 0.04f, 0.76f);
}

namespace {

std::string findFontDirectory()
{
    std::vector<std::filesystem::path> candidates;
    if (const char* environment = std::getenv("VELA_FONT_DIR"))
        candidates.emplace_back(environment);

    char executable[4096] = {};
    const ssize_t length = ::readlink("/proc/self/exe", executable, sizeof(executable) - 1);
    if (length > 0) {
        executable[length] = '\0';
        const std::filesystem::path directory = std::filesystem::path(executable).parent_path();
        candidates.push_back(directory / "fonts");
        candidates.push_back(directory / ".." / "third_party" / "fonts");
        candidates.push_back(directory / ".." / "share" / "vela" / "fonts");
    }

    candidates.emplace_back("third_party/fonts");
    candidates.emplace_back("/usr/share/vela/fonts");
    candidates.emplace_back("/usr/local/share/vela/fonts");

    for (const auto& candidate : candidates) {
        std::error_code error;
        if (std::filesystem::exists(candidate / "PixelifySans.ttf", error)
            && std::filesystem::exists(candidate / "PressStart2P.ttf", error))
            return candidate.string();
    }
    return {};
}

ImFont* addFont(const std::string& directory, const char* file, float size)
{
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig config;
    config.OversampleH = 1;
    config.OversampleV = 1;
    config.PixelSnapH = true;
    const std::string path = directory + "/" + file;
    return io.Fonts->AddFontFromFileTTF(path.c_str(), size, &config, io.Fonts->GetGlyphRangesCyrillic());
}

}

bool loadFonts()
{
    const std::string directory = findFontDirectory();
    ImGuiIO& io = ImGui::GetIO();

    if (directory.empty()) {
        log::warn("Pixel fonts not found, using the default font");
        ImFont* fallback = io.Fonts->AddFontDefault();
        g_fonts.body = fallback;
        g_fonts.small = fallback;
        g_fonts.heading = fallback;
        g_fonts.display = fallback;
        g_fonts.logo = fallback;
        io.FontDefault = fallback;
        return false;
    }

    g_fonts.body = addFont(directory, "PixelifySans.ttf", 17.0f);
    g_fonts.small = addFont(directory, "PixelifySans.ttf", 14.0f);
    g_fonts.heading = addFont(directory, "PixelifySans.ttf", 21.0f);
    g_fonts.display = addFont(directory, "PixelifySans.ttf", 30.0f);
    g_fonts.logo = addFont(directory, "PressStart2P.ttf", 20.0f);

    if (!g_fonts.body) {
        ImFont* fallback = io.Fonts->AddFontDefault();
        g_fonts.body = fallback;
        g_fonts.small = fallback;
        g_fonts.heading = fallback;
        g_fonts.display = fallback;
        g_fonts.logo = fallback;
    }
    if (!g_fonts.small)
        g_fonts.small = g_fonts.body;
    if (!g_fonts.heading)
        g_fonts.heading = g_fonts.body;
    if (!g_fonts.display)
        g_fonts.display = g_fonts.body;
    if (!g_fonts.logo)
        g_fonts.logo = g_fonts.body;

    io.FontDefault = g_fonts.body;
    log::info("Loaded pixel fonts from %s", directory.c_str());
    return true;
}

bool PixelButton(const char* label, const ImVec2& size, ButtonStyle style, Icon icon)
{
    ImGui::PushID(label);
    const bool pressed = buttonImpl("##pixel_button", label, size, style, icon);
    ImGui::PopID();
    return pressed;
}

bool PixelIconButton(const char* id, Icon icon, const ImVec2& size, ButtonStyle style, const char* tooltip)
{
    ImGui::PushID(id);
    const bool pressed = buttonImpl("##pixel_icon", nullptr, size, style, icon);
    if (tooltip && ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tooltip);
    ImGui::PopID();
    return pressed;
}

bool PixelSelectable(const char* label, bool selected, const ImVec2& sizeArg, Icon icon)
{
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImVec2 size = sizeArg;
    if (size.x <= 0.0f)
        size.x = ImGui::GetContentRegionAvail().x;
    if (size.y <= 0.0f)
        size.y = 30.0f;

    ImGui::PushID(label);
    const bool pressed = ImGui::InvisibleButton("##pixel_selectable", size);
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 minimum = ImGui::GetItemRectMin();
    const ImVec2 maximum = ImGui::GetItemRectMax();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    ImU32 background = withAlpha(rgba(Panel), 0);
    if (selected)
        background = withAlpha(rgba(Accent), 34);
    else if (hovered)
        background = withAlpha(rgba(Panel2), 220);
    draw->AddRectFilled(minimum, maximum, background);
    draw->AddRect(minimum, maximum, withAlpha(rgba(Border), 110), 0.0f, 0, 1.0f);
    if (selected)
        draw->AddRectFilled(minimum, ImVec2(minimum.x + 4.0f, maximum.y), rgba(Accent));

    const float textX = minimum.x + (icon != Icon::None ? 38.0f : 14.0f);
    if (icon != Icon::None)
        DrawIcon(draw, icon, ImVec2(minimum.x + 14.0f, minimum.y + (size.y - 16.0f) * 0.5f), 16.0f,
            selected ? rgba(Accent) : rgba(Muted));

    draw->PushClipRect(minimum, maximum, true);
    const char* labelEnd = ImGui::FindRenderedTextEnd(label);
    const ImVec2 textSize = ImGui::CalcTextSize(label, labelEnd);
    draw->AddText(ImVec2(textX, minimum.y + (size.y - textSize.y) * 0.5f),
        selected ? rgba(Text) : rgba(Muted), label, labelEnd);
    draw->PopClipRect();

    ImGui::PopID();
    return pressed;
}

bool PixelToggle(const char* label, bool* value)
{
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return false;

    const char* labelEnd = label ? ImGui::FindRenderedTextEnd(label) : nullptr;
    const ImVec2 labelSize = label ? ImGui::CalcTextSize(label, labelEnd) : ImVec2(0.0f, 0.0f);
    const ImVec2 size(38.0f + (label && *label ? labelSize.x + 10.0f : 0.0f), 22.0f);

    ImGui::PushID(label);
    ImGui::InvisibleButton("##pixel_toggle", size);
    const bool clicked = ImGui::IsItemClicked();
    const ImVec2 minimum = ImGui::GetItemRectMin();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    const ImVec2 boxMin(minimum.x, minimum.y + 2.0f);
    const ImVec2 boxMax(minimum.x + 36.0f, minimum.y + 20.0f);
    draw->AddRectFilled(boxMin, boxMax, *value ? rgba(Accent) : rgba(Ink));
    draw->AddRect(boxMin, boxMax, *value ? rgba(darken(Accent, 0.55f)) : rgba(Border), 0.0f, 0, 2.0f);
    const float knobX = *value ? boxMax.x - 16.0f : boxMin.x + 2.0f;
    draw->AddRectFilled(ImVec2(knobX, boxMin.y + 2.0f), ImVec2(knobX + 14.0f, boxMax.y - 2.0f),
        *value ? rgba(Ink) : rgba(Muted));

    if (label && *label) {
        const ImVec2 textSize = ImGui::CalcTextSize(label, labelEnd);
        draw->AddText(ImVec2(minimum.x + 46.0f, minimum.y + (22.0f - textSize.y) * 0.5f),
            rgba(Text), label, labelEnd);
    }

    ImGui::PopID();

    if (clicked) {
        *value = !*value;
        return true;
    }
    return false;
}

void PixelBadge(const char* label, const ImVec4& tone, bool filled)
{
    if (!label || !*label)
        return;

    const ImVec2 textSize = ImGui::CalcTextSize(label);
    const ImVec2 size(textSize.x + 16.0f, textSize.y + 8.0f);
    const ImVec2 position = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    draw->AddRectFilled(ImVec2(position.x + 2.0f, position.y + 2.0f),
        ImVec2(position.x + size.x + 2.0f, position.y + size.y + 2.0f), IM_COL32(0, 0, 0, 110));
    draw->AddRectFilled(position, ImVec2(position.x + size.x, position.y + size.y),
        filled ? rgba(tone) : withAlpha(rgba(tone), 30));
    draw->AddRect(position, ImVec2(position.x + size.x, position.y + size.y),
        filled ? rgba(darken(tone, 0.55f)) : rgba(tone), 0.0f, 0, 2.0f);
    draw->AddText(ImVec2(position.x + 8.0f, position.y + 4.0f),
        filled && luminance(tone) > 0.55f ? rgba(Ink) : rgba(tone), label);
    ImGui::Dummy(size);
}

void PixelSection(const char* label)
{
    ImGui::PushFont(fonts().heading);
    ImGui::TextColored(Accent, "%s", label);
    ImGui::PopFont();
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0.0f, 2.0f));
}

void PixelDivider()
{
    ImGui::Dummy(ImVec2(0.0f, 2.0f));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0.0f, 2.0f));
}

void PixelHelp(const char* text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, Muted);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

void DrawIcon(ImDrawList* draw, Icon icon, ImVec2 position, float size, ImU32 tint)
{
    const uint8_t* mask = iconMask(icon);
    if (!mask)
        return;

    const float block = size / 8.0f;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            if ((mask[y] & (0x80u >> x)) == 0)
                continue;
            const ImVec2 point(position.x + x * block, position.y + y * block);
            draw->AddRectFilled(point, ImVec2(point.x + block, point.y + block), tint);
        }
    }

    if (icon == Icon::EyeOff) {
        draw->AddLine(ImVec2(position.x + 2.0f, position.y + size - 2.0f),
            ImVec2(position.x + size - 2.0f, position.y + 2.0f), tint, std::max(1.0f, block));
    }
}

void PixelLogo(ImDrawList* draw, ImVec2 position, float size)
{
    const float band = size / 4.0f;
    const ImU32 colors[4] = {
        rgba(ImVec4(0.486f, 0.361f, 1.000f, 1.0f)),
        rgba(ImVec4(0.373f, 0.541f, 1.000f, 1.0f)),
        rgba(Accent2),
        rgba(Accent)
    };

    draw->AddRectFilled(ImVec2(position.x + 3.0f, position.y + 3.0f),
        ImVec2(position.x + size + 3.0f, position.y + size + 3.0f), IM_COL32(0, 0, 0, 150));
    for (int i = 0; i < 4; ++i) {
        draw->AddRectFilled(ImVec2(position.x + band * i, position.y),
            ImVec2(position.x + band * (i + 1), position.y + size), colors[i]);
    }
    draw->AddRect(position, ImVec2(position.x + size, position.y + size), rgba(Ink), 0.0f, 0, 3.0f);
    DrawIcon(draw, Icon::Play, ImVec2(position.x + size * 0.24f, position.y + size * 0.22f),
        size * 0.54f, IM_COL32(255, 255, 255, 255));
}

void PixelLevelMeter(float linearLevel, int segments)
{
    if (segments < 4)
        segments = 4;

    const float decibels = 20.0f * std::log10(std::max(linearLevel, 1e-6f));
    const float normalized = std::clamp((decibels + 60.0f) / 60.0f, 0.0f, 1.0f);
    const int lit = static_cast<int>(std::lround(normalized * segments));

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float width = std::max(ImGui::GetContentRegionAvail().x, 40.0f);
    const float gap = 2.0f;
    const float height = 14.0f;
    const float segmentWidth = std::max(1.0f, (width - gap * (segments - 1)) / segments);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    for (int i = 0; i < segments; ++i) {
        const float x = position.x + i * (segmentWidth + gap);
        ImU32 background = withAlpha(rgba(Panel2), 190);
        ImU32 litColor = rgba(Accent);
        if (i >= segments * 0.85f)
            litColor = rgba(Danger);
        else if (i >= segments * 0.62f)
            litColor = rgba(Warning);
        draw->AddRectFilled(ImVec2(x, position.y), ImVec2(x + segmentWidth, position.y + height),
            i < lit ? litColor : background);
        draw->AddRect(ImVec2(x, position.y), ImVec2(x + segmentWidth, position.y + height),
            withAlpha(rgba(Border), 120), 0.0f, 0, 1.0f);
    }

    ImGui::Dummy(ImVec2(width, height));
}

}
