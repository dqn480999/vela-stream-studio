#pragma once

#include <imgui.h>
#include <string>

namespace vela::pixel {

enum class Icon {
    None,
    Play,
    Stop,
    Record,
    Plus,
    Gear,
    Folder,
    Refresh,
    Eye,
    EyeOff,
    Trash,
    Copy,
    Up,
    Down,
    Close,
    Check,
    Mic,
    Speaker,
    Scene,
    Image,
    Screen,
    Window,
    Key,
    Link
};

enum class ButtonStyle {
    Secondary,
    Primary,
    Danger,
    Warning,
    Ghost
};

struct Fonts {
    ImFont* body = nullptr;
    ImFont* small = nullptr;
    ImFont* heading = nullptr;
    ImFont* display = nullptr;
    ImFont* logo = nullptr;
};

extern const ImVec4 Ink;
extern const ImVec4 Panel;
extern const ImVec4 Panel2;
extern const ImVec4 Border;
extern const ImVec4 Text;
extern const ImVec4 Muted;
extern const ImVec4 Accent;
extern const ImVec4 Accent2;
extern const ImVec4 Pink;
extern const ImVec4 Danger;
extern const ImVec4 Warning;

void applyTheme();
bool loadFonts();
Fonts& fonts();

ImU32 color(const ImVec4& value);

bool PixelButton(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f),
    ButtonStyle style = ButtonStyle::Secondary, Icon icon = Icon::None);
bool PixelIconButton(const char* id, Icon icon, const ImVec2& size = ImVec2(32.0f, 32.0f),
    ButtonStyle style = ButtonStyle::Secondary, const char* tooltip = nullptr);

bool PixelSelectable(const char* label, bool selected, const ImVec2& size = ImVec2(0.0f, 30.0f),
    Icon icon = Icon::None);
bool PixelToggle(const char* label, bool* value);
void PixelBadge(const char* label, const ImVec4& tone, bool filled = true);
void PixelSection(const char* label);
void PixelDivider();
void PixelHelp(const char* text);
void PixelLogo(ImDrawList* draw, ImVec2 position, float size);
void DrawIcon(ImDrawList* draw, Icon icon, ImVec2 position, float size, ImU32 tint);
void PixelLevelMeter(float linearLevel, int segments = 18);

}
