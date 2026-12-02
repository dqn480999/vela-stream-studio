#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace vela {

enum class SourceType {
    Color,
    Image,
    Screen,
    Window
};

const char* sourceTypeName(SourceType type);
SourceType sourceTypeFromString(const std::string& value);

struct SourceSettings {
    std::string imagePath;
    std::string imageMode = "stretch";
    uint32_t color = 0x1E1E28FF;
    int monitor = 0;
    unsigned long windowId = 0;
    std::string windowTitle;
    bool showCursor = true;
    int captureFps = 60;
};

struct SourceTransform {
    float x = 0.0f;
    float y = 0.0f;
    float width = 1920.0f;
    float height = 1080.0f;
    float rotation = 0.0f;
    float opacity = 1.0f;
    bool visible = true;
    bool flipH = false;
    bool flipV = false;
};

struct SourceData {
    std::string id;
    std::string name;
    SourceType type = SourceType::Color;
    SourceTransform transform;
    SourceSettings settings;
};

struct SceneData {
    std::string id;
    std::string name;
    std::vector<SourceData> sources;
    uint32_t background = 0x0E0E16FF;
};

struct VideoSettings {
    int canvasWidth = 1920;
    int canvasHeight = 1080;
    int outputWidth = 1920;
    int outputHeight = 1080;
    int fps = 30;
};

struct EncoderSettings {
    std::string codec = "auto";
    std::string preset = "veryfast";
    int videoBitrateKbps = 6000;
    int keyframeInterval = 2;
    int audioBitrateKbps = 160;
};

struct StreamSettings {
    std::string service = "twitch";
    std::string ingest = "auto";
    std::string customIngest;
    std::string streamKey;
    std::string channel;
};

struct RecordSettings {
    std::string directory;
    std::string format = "mkv";
};

struct AudioSettings {
    std::string desktopDevice;
    std::string micDevice;
    float desktopVolume = 1.0f;
    float micVolume = 1.0f;
    bool desktopMuted = false;
    bool micMuted = false;
    bool micDenoise = true;
};

struct AppConfig {
    int version = 1;
    VideoSettings video;
    EncoderSettings encoder;
    StreamSettings stream;
    RecordSettings record;
    AudioSettings audio;
    std::vector<SceneData> scenes;
    std::string activeSceneId;
    bool setupCompleted = false;
    bool saveOnExit = true;
};

class ConfigStore {
public:
    static AppConfig defaults();
    static AppConfig load();
    static bool save(const AppConfig& config);
    static SourceData makeSource(SourceType type, int canvasWidth, int canvasHeight);
    static SceneData makeScene(const std::string& name, int canvasWidth, int canvasHeight);
    static std::string newId();
};

uint32_t packColor(float r, float g, float b, float a);
void unpackColor(uint32_t color, float& r, float& g, float& b, float& a);

}
