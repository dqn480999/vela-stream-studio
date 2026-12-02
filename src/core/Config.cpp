#include "core/Config.hpp"
#include "core/Log.hpp"
#include "core/Paths.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <random>
#include <sys/stat.h>
#include <unistd.h>

using json = nlohmann::json;

namespace vela {

const char* sourceTypeName(SourceType type)
{
    switch (type) {
    case SourceType::Color: return "color";
    case SourceType::Image: return "image";
    case SourceType::Screen: return "screen";
    case SourceType::Window: return "window";
    }
    return "color";
}

SourceType sourceTypeFromString(const std::string& value)
{
    if (value == "image")
        return SourceType::Image;
    if (value == "screen")
        return SourceType::Screen;
    if (value == "window")
        return SourceType::Window;
    return SourceType::Color;
}

uint32_t packColor(float r, float g, float b, float a)
{
    auto channel = [](float v) {
        return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    return (channel(r) << 24) | (channel(g) << 16) | (channel(b) << 8) | channel(a);
}

void unpackColor(uint32_t color, float& r, float& g, float& b, float& a)
{
    r = static_cast<float>((color >> 24) & 0xFF) / 255.0f;
    g = static_cast<float>((color >> 16) & 0xFF) / 255.0f;
    b = static_cast<float>((color >> 8) & 0xFF) / 255.0f;
    a = static_cast<float>(color & 0xFF) / 255.0f;
}

static std::string randomHex(size_t length)
{
    static thread_local std::mt19937_64 rng(std::random_device {}());
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(length);
    for (size_t i = 0; i < length; ++i)
        out.push_back(digits[rng() % 16]);
    return out;
}

std::string ConfigStore::newId()
{
    return randomHex(12);
}

SourceData ConfigStore::makeSource(SourceType type, int canvasWidth, int canvasHeight)
{
    SourceData source;
    source.id = newId();
    source.type = type;
    source.transform.width = static_cast<float>(canvasWidth);
    source.transform.height = static_cast<float>(canvasHeight);

    switch (type) {
    case SourceType::Color:
        source.name = "Color Source";
        source.settings.color = 0x2A2A40FF;
        break;
    case SourceType::Image:
        source.name = "Image";
        source.settings.imageMode = "fit";
        break;
    case SourceType::Screen:
        source.name = "Display Capture";
        source.settings.captureFps = 30;
        source.settings.showCursor = true;
        source.settings.imageMode = "stretch";
        break;
    case SourceType::Window:
        source.name = "Window Capture";
        source.settings.captureFps = 30;
        source.settings.imageMode = "fit";
        break;
    }
    return source;
}

SceneData ConfigStore::makeScene(const std::string& name, int canvasWidth, int canvasHeight)
{
    SceneData scene;
    scene.id = newId();
    scene.name = name;
    scene.background = 0x0E0E16FF;

    SourceData display = makeSource(SourceType::Screen, canvasWidth, canvasHeight);
    display.name = "Display 1";
    display.transform.width = static_cast<float>(canvasWidth);
    display.transform.height = static_cast<float>(canvasHeight);
    scene.sources.push_back(display);
    return scene;
}

AppConfig ConfigStore::defaults()
{
    AppConfig config;
    config.video = VideoSettings {};
    config.encoder = EncoderSettings {};
    config.stream = StreamSettings {};
    config.record.directory = paths::recordingsDir();
    config.record.format = "mkv";
    config.audio = AudioSettings {};

    SceneData main = makeScene("Main", config.video.canvasWidth, config.video.canvasHeight);
    config.scenes.push_back(main);
    config.activeSceneId = main.id;
    return config;
}

static json sourceToJson(const SourceData& source)
{
    json j;
    j["id"] = source.id;
    j["name"] = source.name;
    j["type"] = sourceTypeName(source.type);

    json t;
    t["x"] = source.transform.x;
    t["y"] = source.transform.y;
    t["width"] = source.transform.width;
    t["height"] = source.transform.height;
    t["rotation"] = source.transform.rotation;
    t["opacity"] = source.transform.opacity;
    t["visible"] = source.transform.visible;
    t["flipH"] = source.transform.flipH;
    t["flipV"] = source.transform.flipV;
    j["transform"] = std::move(t);

    json s;
    s["imagePath"] = source.settings.imagePath;
    s["imageMode"] = source.settings.imageMode;
    s["color"] = source.settings.color;
    s["monitor"] = source.settings.monitor;
    s["windowId"] = static_cast<uint64_t>(source.settings.windowId);
    s["windowTitle"] = source.settings.windowTitle;
    s["showCursor"] = source.settings.showCursor;
    s["captureFps"] = source.settings.captureFps;
    j["settings"] = std::move(s);
    return j;
}

static SourceData sourceFromJson(const json& j)
{
    SourceData source;
    source.id = j.value("id", ConfigStore::newId());
    source.name = j.value("name", "Source");
    source.type = sourceTypeFromString(j.value("type", "color"));

    if (j.contains("transform")) {
        const json& t = j["transform"];
        source.transform.x = t.value("x", 0.0f);
        source.transform.y = t.value("y", 0.0f);
        source.transform.width = t.value("width", 1920.0f);
        source.transform.height = t.value("height", 1080.0f);
        source.transform.rotation = t.value("rotation", 0.0f);
        source.transform.opacity = t.value("opacity", 1.0f);
        source.transform.visible = t.value("visible", true);
        source.transform.flipH = t.value("flipH", false);
        source.transform.flipV = t.value("flipV", false);
    }

    if (j.contains("settings")) {
        const json& s = j["settings"];
        source.settings.imagePath = s.value("imagePath", "");
        source.settings.imageMode = s.value("imageMode", "stretch");
        source.settings.color = s.value("color", 0x1E1E28FFu);
        source.settings.monitor = s.value("monitor", 0);
        source.settings.windowId = static_cast<unsigned long>(s.value("windowId", 0ULL));
        source.settings.windowTitle = s.value("windowTitle", "");
        source.settings.showCursor = s.value("showCursor", true);
        source.settings.captureFps = s.value("captureFps", 60);
    }
    return source;
}

AppConfig ConfigStore::load()
{
    AppConfig config = defaults();
    std::ifstream in(paths::configFile());
    if (!in.is_open()) {
        log::info("No configuration found, using defaults");
        return config;
    }

    json j;
    try {
        in >> j;
    } catch (const std::exception& e) {
        log::error("Failed to parse configuration: %s", e.what());
        return config;
    }

    config.version = j.value("version", 1);

    if (j.contains("video")) {
        const json& v = j["video"];
        config.video.canvasWidth = v.value("canvasWidth", 1920);
        config.video.canvasHeight = v.value("canvasHeight", 1080);
        config.video.outputWidth = v.value("outputWidth", 1920);
        config.video.outputHeight = v.value("outputHeight", 1080);
        config.video.fps = v.value("fps", 30);
    }

    if (j.contains("encoder")) {
        const json& e = j["encoder"];
        config.encoder.codec = e.value("codec", "auto");
        config.encoder.preset = e.value("preset", "veryfast");
        config.encoder.videoBitrateKbps = e.value("videoBitrateKbps", 6000);
        config.encoder.keyframeInterval = e.value("keyframeInterval", 2);
        config.encoder.audioBitrateKbps = e.value("audioBitrateKbps", 160);
    }

    if (j.contains("stream")) {
        const json& s = j["stream"];
        config.stream.service = s.value("service", "twitch");
        config.stream.ingest = s.value("ingest", "auto");
        config.stream.customIngest = s.value("customIngest", "");
        config.stream.streamKey = s.value("streamKey", "");
        config.stream.channel = s.value("channel", "");
    }

    if (j.contains("record")) {
        const json& r = j["record"];
        config.record.directory = r.value("directory", paths::recordingsDir());
        config.record.format = r.value("format", "mkv");
    }

    if (j.contains("audio")) {
        const json& a = j["audio"];
        config.audio.desktopDevice = a.value("desktopDevice", "");
        config.audio.micDevice = a.value("micDevice", "");
        config.audio.desktopVolume = a.value("desktopVolume", 1.0f);
        config.audio.micVolume = a.value("micVolume", 1.0f);
        config.audio.desktopMuted = a.value("desktopMuted", false);
        config.audio.micMuted = a.value("micMuted", false);
        config.audio.micDenoise = a.value("micDenoise", true);
    }

    config.scenes.clear();
    if (j.contains("scenes") && j["scenes"].is_array()) {
        for (const json& sj : j["scenes"]) {
            SceneData scene;
            scene.id = sj.value("id", newId());
            scene.name = sj.value("name", "Scene");
            scene.background = sj.value("background", 0x0E0E16FFu);
            if (sj.contains("sources") && sj["sources"].is_array()) {
                for (const json& src : sj["sources"])
                    scene.sources.push_back(sourceFromJson(src));
            }
            config.scenes.push_back(std::move(scene));
        }
    }

    if (config.scenes.empty())
        config.scenes.push_back(makeScene("Main", config.video.canvasWidth, config.video.canvasHeight));

    config.setupCompleted = j.value("setupCompleted", true);
    config.activeSceneId = j.value("activeSceneId", "");
    bool found = false;
    for (const auto& scene : config.scenes)
        found = found || scene.id == config.activeSceneId;
    if (!found)
        config.activeSceneId = config.scenes.front().id;

    if (config.record.directory.empty())
        config.record.directory = paths::recordingsDir();

    log::info("Configuration loaded from %s", paths::configFile().c_str());
    return config;
}

bool ConfigStore::save(const AppConfig& config)
{
    paths::ensureDirs();

    json j;
    j["version"] = config.version;

    j["video"] = {
        {"canvasWidth", config.video.canvasWidth},
        {"canvasHeight", config.video.canvasHeight},
        {"outputWidth", config.video.outputWidth},
        {"outputHeight", config.video.outputHeight},
        {"fps", config.video.fps}
    };

    j["encoder"] = {
        {"codec", config.encoder.codec},
        {"preset", config.encoder.preset},
        {"videoBitrateKbps", config.encoder.videoBitrateKbps},
        {"keyframeInterval", config.encoder.keyframeInterval},
        {"audioBitrateKbps", config.encoder.audioBitrateKbps}
    };

    j["stream"] = {
        {"service", config.stream.service},
        {"ingest", config.stream.ingest},
        {"customIngest", config.stream.customIngest},
        {"streamKey", config.stream.streamKey},
        {"channel", config.stream.channel}
    };

    j["record"] = {
        {"directory", config.record.directory},
        {"format", config.record.format}
    };

    j["audio"] = {
        {"desktopDevice", config.audio.desktopDevice},
        {"micDevice", config.audio.micDevice},
        {"desktopVolume", config.audio.desktopVolume},
        {"micVolume", config.audio.micVolume},
        {"desktopMuted", config.audio.desktopMuted},
        {"micMuted", config.audio.micMuted},
        {"micDenoise", config.audio.micDenoise}
    };

    j["scenes"] = json::array();
    for (const auto& scene : config.scenes) {
        json sj;
        sj["id"] = scene.id;
        sj["name"] = scene.name;
        sj["background"] = scene.background;
        sj["sources"] = json::array();
        for (const auto& source : scene.sources)
            sj["sources"].push_back(sourceToJson(source));
        j["scenes"].push_back(std::move(sj));
    }

    j["activeSceneId"] = config.activeSceneId;
    j["setupCompleted"] = config.setupCompleted;

    const std::string target = paths::configFile();
    const std::string temporary = target + ".tmp";

    {
        std::ofstream out(temporary, std::ios::trunc);
        if (!out.is_open()) {
            log::error("Cannot write configuration to %s", temporary.c_str());
            return false;
        }
        out << j.dump(2) << '\n';
        if (!out.good()) {
            log::error("Failed while writing configuration");
            return false;
        }
    }

    ::chmod(temporary.c_str(), S_IRUSR | S_IWUSR);
    if (std::rename(temporary.c_str(), target.c_str()) != 0) {
        log::error("Cannot replace configuration file");
        return false;
    }
    return true;
}

}
