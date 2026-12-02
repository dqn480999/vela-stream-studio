#include "cli/ConsoleApp.hpp"

#include "audio/PulseDevices.hpp"
#include "capture/X11Info.hpp"
#include "core/Log.hpp"
#include "core/Paths.hpp"
#include "encode/Encoders.hpp"
#include "stream/Twitch.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <termios.h>
#include <unistd.h>
#include <vector>

namespace vela {

namespace {

const char* kReset = "\033[0m";
const char* kMint = "\033[38;5;49m";
const char* kCyan = "\033[38;5;45m";
const char* kPurple = "\033[38;5;99m";
const char* kPink = "\033[38;5;205m";
const char* kYellow = "\033[38;5;220m";
const char* kDim = "\033[38;5;244m";
const char* kBold = "\033[1m";

bool g_ansi = true;

const char* tint(const char* code)
{
    return g_ansi ? code : "";
}

const char* clearScreen()
{
    return g_ansi ? "\033[2J\033[H" : "";
}

std::string trim(const std::string& value)
{
    size_t begin = 0;
    size_t end = value.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(value[begin])))
        ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])))
        --end;
    return value.substr(begin, end - begin);
}

std::string maskKey(const std::string& key)
{
    if (key.empty())
        return "not set";
    return twitch::maskStreamKey(key);
}

std::string durationLabel(const AppConfig& config)
{
    std::ostringstream stream;
    stream << config.video.outputWidth << "x" << config.video.outputHeight
           << " @ " << config.video.fps;
    return stream.str();
}

const char* activeSceneName(const AppConfig& config)
{
    for (const SceneData& scene : config.scenes) {
        if (scene.id == config.activeSceneId)
            return scene.name.c_str();
    }
    return nullptr;
}

int suggestedBitrate(const AppConfig& config)
{
    const double value = static_cast<double>(config.video.outputWidth)
        * config.video.outputHeight * config.video.fps * 7.0 / 100000.0;
    const int rounded = static_cast<int>(std::lround(value / 500.0) * 500);
    return std::clamp(rounded, 1000, 12000);
}

void line(char character = '-')
{
    std::cout << tint(kDim) << std::string(66, character) << tint(kReset) << "\n";
}

}

ConsoleResult ConsoleApp::run()
{
    g_ansi = ::isatty(STDOUT_FILENO) != 0;
    config_ = ConfigStore::load();

    while (true) {
        printBanner();
        printMenu();
        printSummary();

        const int choice = readInt("Select", 1, 0, 9);
        switch (choice) {
        case 1:
            if (!std::getenv("DISPLAY")) {
                std::cout << tint(kPink) << "No DISPLAY is set. Start an X11 session first.\n" << tint(kReset);
                pause();
                break;
            }
            ConfigStore::save(config_);
            return ConsoleResult::LaunchGui;
        case 2: videoMenu(); break;
        case 3: encoderMenu(); break;
        case 4: streamMenu(); break;
        case 5: audioMenu(); break;
        case 6: recordingMenu(); break;
        case 7: scenesMenu(); break;
        case 8: diagnostics(); break;
        case 9:
            ConfigStore::save(config_);
            std::cout << tint(kMint) << "\nSettings saved. Bye.\n" << tint(kReset);
            return ConsoleResult::Exit;
        case 0:
            std::cout << tint(kDim) << "\nExited without saving changes.\n" << tint(kReset);
            return ConsoleResult::Exit;
        default:
            break;
        }
    }
}

void ConsoleApp::printBanner()
{
    static const char* banner[] = {
        " ██╗   ██╗███████╗██╗      █████╗ ",
        " ██║   ██║██╔════╝██║     ██╔══██╗",
        " ██║   ██║█████╗  ██║     ███████║",
        " ╚██╗ ██╔╝██╔══╝  ██║     ██╔══██║",
        "  ╚████╔╝ ███████╗███████╗██║  ██║",
        "   ╚═══╝  ╚══════╝╚══════╝╚═╝  ╚═╝"
    };

    std::cout << clearScreen();
    std::cout << tint(kPurple);
    std::cout << "  " << banner[0] << "\n";
    std::cout << tint(kPurple) << "  " << banner[1] << "\n";
    std::cout << tint(kCyan) << "  " << banner[2] << "\n";
    std::cout << tint(kCyan) << "  " << banner[3] << "\n";
    std::cout << tint(kMint) << "  " << banner[4] << "\n";
    std::cout << tint(kMint) << "  " << banner[5] << "\n";
    std::cout << tint(kReset);
    std::cout << tint(kDim) << "  NATIVE LINUX STREAMING STUDIO  //  CONSOLE SETUP\n\n" << tint(kReset);
}

void ConsoleApp::printMenu()
{
    std::cout << tint(kBold) << "  MAIN MENU\n" << tint(kReset);
    line();
    std::cout << "  " << tint(kMint) << "[1]" << tint(kReset) << " Start GUI\n";
    std::cout << "  " << tint(kMint) << "[2]" << tint(kReset) << " Video and resolution\n";
    std::cout << "  " << tint(kMint) << "[3]" << tint(kReset) << " Encoder and bitrate\n";
    std::cout << "  " << tint(kMint) << "[4]" << tint(kReset) << " Stream / Twitch\n";
    std::cout << "  " << tint(kMint) << "[5]" << tint(kReset) << " Audio devices\n";
    std::cout << "  " << tint(kMint) << "[6]" << tint(kReset) << " Recording\n";
    std::cout << "  " << tint(kMint) << "[7]" << tint(kReset) << " Scenes\n";
    std::cout << "  " << tint(kMint) << "[8]" << tint(kReset) << " Diagnostics\n";
    std::cout << "  " << tint(kMint) << "[9]" << tint(kReset) << " Save and exit\n";
    std::cout << "  " << tint(kMint) << "[0]" << tint(kReset) << " Exit without saving\n";
    line();
}

void ConsoleApp::printSummary()
{
    std::cout << "  " << tint(kDim) << "VIDEO    " << tint(kReset) << durationLabel(config_) << "\n";
    std::cout << "  " << tint(kDim) << "ENCODER  " << tint(kReset)
              << encoderLabel(config_.encoder.codec) << " / " << config_.encoder.preset
              << " / " << config_.encoder.videoBitrateKbps << " kbps\n";
    std::cout << "  " << tint(kDim) << "STREAM   " << tint(kReset)
              << twitch::ingestUrl(config_.stream) << "  //  key " << maskKey(config_.stream.streamKey) << "\n";
    std::cout << "  " << tint(kDim) << "SCENES   " << tint(kReset) << config_.scenes.size()
              << "  //  active " << (activeSceneName(config_) ? activeSceneName(config_) : "none") << "\n";
    line('=');
}

void ConsoleApp::videoMenu()
{
    while (true) {
        std::cout << tint(kBold) << "\n  VIDEO\n" << tint(kReset);
        line();
        std::cout << "  " << tint(kMint) << "[1]" << tint(kReset) << " 1280x720 @ 30\n";
        std::cout << "  " << tint(kMint) << "[2]" << tint(kReset) << " 1920x1080 @ 30\n";
        std::cout << "  " << tint(kMint) << "[3]" << tint(kReset) << " 1920x1080 @ 60\n";
        std::cout << "  " << tint(kMint) << "[4]" << tint(kReset) << " 2560x1440 @ 60\n";
        std::cout << "  " << tint(kMint) << "[5]" << tint(kReset) << " Custom\n";
        std::cout << "  " << tint(kMint) << "[0]" << tint(kReset) << " Back\n";
        line();

        const int choice = readInt("Select", 0, 0, 5);
        if (choice == 0)
            return;
        if (choice == 5) {
            int width = readInt("Canvas width", config_.video.canvasWidth, 320, 7680);
            int height = readInt("Canvas height", config_.video.canvasHeight, 240, 4320);
            int fps = readInt("Frame rate", config_.video.fps, 1, 240);
            width = std::max(2, width - (width % 2));
            height = std::max(2, height - (height % 2));
            config_.video.canvasWidth = width;
            config_.video.canvasHeight = height;
            config_.video.outputWidth = width;
            config_.video.outputHeight = height;
            config_.video.fps = fps;
            break;
        }

        const int widths[] = { 1280, 1920, 1920, 2560 };
        const int heights[] = { 720, 1080, 1080, 1440 };
        const int fps[] = { 30, 30, 60, 60 };
        config_.video.canvasWidth = widths[choice - 1];
        config_.video.canvasHeight = heights[choice - 1];
        config_.video.outputWidth = widths[choice - 1];
        config_.video.outputHeight = heights[choice - 1];
        config_.video.fps = fps[choice - 1];
        break;
    }

    ConfigStore::save(config_);
    std::cout << tint(kMint) << "  Saved: " << durationLabel(config_) << "\n" << tint(kReset);
    pause();
}

void ConsoleApp::encoderMenu()
{
    std::cout << tint(kBold) << "\n  ENCODER\n" << tint(kReset);
    line();
    std::cout << "  Suggested for " << durationLabel(config_) << ": "
              << suggestedBitrate(config_) << " kbps\n";
    std::cout << "  " << tint(kMint) << "[1]" << tint(kReset) << " Battery (lighter)\n";
    std::cout << "  " << tint(kMint) << "[2]" << tint(kReset) << " Balanced\n";
    std::cout << "  " << tint(kMint) << "[3]" << tint(kReset) << " Quality (heavier)\n";
    std::cout << "  " << tint(kMint) << "[4]" << tint(kReset) << " Custom\n";
    std::cout << "  " << tint(kMint) << "[0]" << tint(kReset) << " Back\n";
    line();

    const int choice = readInt("Select", 0, 0, 4);
    if (choice == 0)
        return;
    if (choice == 1)
        config_.encoder.videoBitrateKbps = std::clamp(static_cast<int>(suggestedBitrate(config_) * 0.65), 1000, 12000);
    else if (choice == 2)
        config_.encoder.videoBitrateKbps = suggestedBitrate(config_);
    else if (choice == 3)
        config_.encoder.videoBitrateKbps = std::clamp(static_cast<int>(suggestedBitrate(config_) * 1.3), 1000, 12000);
    else
        config_.encoder.videoBitrateKbps = readInt("Video bitrate (kbps)",
            config_.encoder.videoBitrateKbps, 1000, 20000);

    const std::vector<EncoderOption> encoders = encoderOptions();
    std::cout << "  Video encoder:\n";
    std::cout << "    " << tint(kMint) << "[0]" << tint(kReset) << " Auto (recommended)\n";
    for (size_t i = 0; i < encoders.size(); ++i) {
        const EncoderOption& option = encoders[i];
        if (!option.available)
            continue;
        std::cout << "    " << tint(kMint) << "[" << (i + 1) << "]" << tint(kReset)
                  << " " << option.label << (option.hardware ? " [HW]" : " [CPU]") << "\n";
    }
    const int encoderChoice = readInt("Encoder", 0, 0, static_cast<int>(encoders.size()));
    if (encoderChoice == 0) {
        config_.encoder.codec = "auto";
    } else if (static_cast<size_t>(encoderChoice) <= encoders.size()) {
        const EncoderOption& option = encoders[static_cast<size_t>(encoderChoice - 1)];
        if (option.available)
            config_.encoder.codec = option.id;
    }

    std::cout << "  Presets: ultrafast, superfast, veryfast, faster, fast, medium, slow, slower\n";
    const std::string preset = readLine("x264 preset [" + config_.encoder.preset + "]: ");
    if (!preset.empty())
        config_.encoder.preset = preset;
    config_.encoder.keyframeInterval = readInt("Keyframe interval (seconds)",
        config_.encoder.keyframeInterval, 1, 10);
    config_.encoder.audioBitrateKbps = readInt("Audio bitrate (kbps)",
        config_.encoder.audioBitrateKbps, 64, 320);

    ConfigStore::save(config_);
    std::cout << tint(kMint) << "  Saved.\n" << tint(kReset);
    pause();
}

void ConsoleApp::streamMenu()
{
    std::cout << tint(kBold) << "\n  STREAM / TWITCH\n" << tint(kReset);
    line();

    const auto& servers = twitch::ingests();
    for (size_t i = 0; i < servers.size(); ++i) {
        std::cout << "  " << tint(kMint) << "[" << (i + 1) << "]" << tint(kReset)
                  << " " << servers[i].label << "\n";
    }
    std::cout << "  " << tint(kMint) << "[0]" << tint(kReset) << " Keep current\n";
    line();

    const int choice = readInt("Ingest", 0, 0, static_cast<int>(servers.size()));
    if (choice > 0) {
        config_.stream.ingest = servers[static_cast<size_t>(choice - 1)].id;
        if (config_.stream.ingest == "custom") {
            const std::string url = readLine("Custom ingest URL [" + config_.stream.customIngest + "]: ");
            if (!url.empty())
                config_.stream.customIngest = url;
        }
    }

    std::cout << "  Current key: " << maskKey(config_.stream.streamKey) << "\n";
    const std::string key = readSecret("Stream key (Enter to keep, '-' to clear): ");
    if (key == "-")
        config_.stream.streamKey.clear();
    else if (!key.empty())
        config_.stream.streamKey = key;

    const std::string channel = readLine("Channel name [" + config_.stream.channel + "]: ");
    if (!channel.empty())
        config_.stream.channel = channel;

    if (!config_.stream.streamKey.empty() && !twitch::looksLikeStreamKey(config_.stream.streamKey))
        std::cout << tint(kYellow) << "  Warning: the key looks unusual.\n" << tint(kReset);

    ConfigStore::save(config_);
    std::cout << tint(kMint) << "  Saved. Key: " << maskKey(config_.stream.streamKey) << "\n" << tint(kReset);
    pause();
}

void ConsoleApp::audioMenu()
{
    std::cout << tint(kBold) << "\n  AUDIO\n" << tint(kReset);
    std::cout << tint(kDim) << "  Querying PulseAudio / PipeWire...\n" << tint(kReset);
    const AudioDevices devices = queryAudioDevices();

    std::cout << "\n  Sinks (desktop audio):\n";
    for (size_t i = 0; i < devices.sinks.size(); ++i) {
        const AudioEndpoint& sink = devices.sinks[i];
        std::cout << "    " << tint(kMint) << "[" << (i + 1) << "]" << tint(kReset)
                  << " " << sink.description << "\n";
    }
    std::cout << "    " << tint(kMint) << "[0]" << tint(kReset) << " System default\n";
    const int sinkChoice = readInt("Desktop sink", 0, 0, static_cast<int>(devices.sinks.size()));
    if (sinkChoice > 0)
        config_.audio.desktopDevice = devices.sinks[static_cast<size_t>(sinkChoice - 1)].monitorSource;
    else
        config_.audio.desktopDevice.clear();

    std::cout << "\n  Sources (microphone):\n";
    for (size_t i = 0; i < devices.sources.size(); ++i) {
        const AudioEndpoint& source = devices.sources[i];
        std::cout << "    " << tint(kMint) << "[" << (i + 1) << "]" << tint(kReset)
                  << " " << source.description << (source.monitor ? " (monitor)" : "") << "\n";
    }
    std::cout << "    " << tint(kMint) << "[0]" << tint(kReset) << " System default\n";
    const int sourceChoice = readInt("Microphone source", 0, 0, static_cast<int>(devices.sources.size()));
    if (sourceChoice > 0)
        config_.audio.micDevice = devices.sources[static_cast<size_t>(sourceChoice - 1)].name;
    else
        config_.audio.micDevice.clear();

    config_.audio.desktopVolume = readFloat("Desktop volume", config_.audio.desktopVolume, 0.0f, 1.0f);
    config_.audio.micVolume = readFloat("Microphone volume", config_.audio.micVolume, 0.0f, 1.0f);
    config_.audio.desktopMuted = readYesNo("Mute desktop", config_.audio.desktopMuted);
    config_.audio.micMuted = readYesNo("Mute microphone", config_.audio.micMuted);
    config_.audio.micDenoise = readYesNo("Noise suppression", config_.audio.micDenoise);

    ConfigStore::save(config_);
    std::cout << tint(kMint) << "  Saved.\n" << tint(kReset);
    pause();
}

void ConsoleApp::recordingMenu()
{
    std::cout << tint(kBold) << "\n  RECORDING\n" << tint(kReset);
    const std::string folder = readLine("Folder [" + config_.record.directory + "]: ");
    if (!folder.empty())
        config_.record.directory = folder;

    std::cout << "  Formats: mkv (safe), mp4, flv\n";
    const std::string format = readLine("Format [" + config_.record.format + "]: ");
    if (format == "mkv" || format == "mp4" || format == "flv")
        config_.record.format = format;

    ConfigStore::save(config_);
    std::cout << tint(kMint) << "  Saved.\n" << tint(kReset);
    pause();
}

void ConsoleApp::scenesMenu()
{
    std::cout << tint(kBold) << "\n  SCENES\n" << tint(kReset);
    for (size_t i = 0; i < config_.scenes.size(); ++i) {
        const SceneData& scene = config_.scenes[i];
        std::cout << "  " << tint(kMint) << "[" << (i + 1) << "]" << tint(kReset)
                  << " " << scene.name << (scene.id == config_.activeSceneId ? "  (active)" : "") << "\n";
        for (const SourceData& source : scene.sources) {
            std::cout << "      " << tint(kDim) << "- " << sourceTypeName(source.type)
                      << "  " << source.name << tint(kReset) << "\n";
        }
    }
    std::cout << "  " << tint(kMint) << "[0]" << tint(kReset) << " Back\n";
    const int choice = readInt("Active scene", 0, 0, static_cast<int>(config_.scenes.size()));
    if (choice > 0) {
        config_.activeSceneId = config_.scenes[static_cast<size_t>(choice - 1)].id;
        ConfigStore::save(config_);
        std::cout << tint(kMint) << "  Active scene saved.\n" << tint(kReset);
    }
    pause();
}

void ConsoleApp::diagnostics()
{
    std::cout << tint(kBold) << "\n  DIAGNOSTICS\n" << tint(kReset);
    line();
    std::cout << "  Vela        " << VELA_VERSION << "\n";
    std::cout << "  Display     " << (std::getenv("DISPLAY") ? std::getenv("DISPLAY") : "not set") << "\n";
    std::cout << "  Config      " << paths::configFile() << "\n";
    std::cout << "  Log         " << paths::logFile() << "\n";
    std::cout << "  Recordings  " << (config_.record.directory.empty() ? paths::recordingsDir() : config_.record.directory) << "\n";

    const std::vector<MonitorInfo> monitors = listMonitors();
    std::cout << "  Monitors    " << monitors.size() << "\n";
    for (const MonitorInfo& monitor : monitors) {
        std::cout << "              " << (monitor.name.empty() ? "DISPLAY" : monitor.name)
                  << "  " << monitor.width << "x" << monitor.height
                  << " at " << monitor.x << "," << monitor.y << "\n";
    }

    std::cout << "  Audio\n";
    const AudioDevices devices = queryAudioDevices();
    std::cout << "              sinks: " << devices.sinks.size()
              << "  sources: " << devices.sources.size() << "\n";
    for (const AudioEndpoint& sink : devices.sinks)
        std::cout << "              out  " << sink.description << "\n";
    for (const AudioEndpoint& source : devices.sources)
        std::cout << "              in   " << source.description << "\n";

    line();
    pause();
}

std::string ConsoleApp::readLine(const std::string& prompt)
{
    std::cout << "  " << prompt;
    std::string value;
    if (!std::getline(std::cin, value))
        return {};
    return trim(value);
}

std::string ConsoleApp::readSecret(const std::string& prompt)
{
    std::cout << "  " << prompt;
    std::cout.flush();

    termios oldSettings {};
    bool changed = false;
    if (g_ansi && ::tcgetattr(STDIN_FILENO, &oldSettings) == 0) {
        termios newSettings = oldSettings;
        newSettings.c_lflag &= static_cast<tcflag_t>(~ECHO);
        if (::tcsetattr(STDIN_FILENO, TCSANOW, &newSettings) == 0)
            changed = true;
    }

    std::string value;
    std::getline(std::cin, value);

    if (changed)
        ::tcsetattr(STDIN_FILENO, TCSANOW, &oldSettings);
    std::cout << "\n";
    return trim(value);
}

int ConsoleApp::readInt(const std::string& prompt, int current, int minimum, int maximum)
{
    const std::string value = readLine(prompt + " [" + std::to_string(current) + "]: ");
    if (value.empty())
        return current;
    try {
        return std::clamp(std::stoi(value), minimum, maximum);
    } catch (...) {
        return current;
    }
}

float ConsoleApp::readFloat(const std::string& prompt, float current, float minimum, float maximum)
{
    const std::string value = readLine(prompt + " [" + std::to_string(current) + "]: ");
    if (value.empty())
        return current;
    try {
        return std::clamp(std::stof(value), minimum, maximum);
    } catch (...) {
        return current;
    }
}

bool ConsoleApp::readYesNo(const std::string& prompt, bool current)
{
    const std::string value = readLine(prompt + (current ? " [Y/n]: " : " [y/N]: "));
    if (value.empty())
        return current;
    return value == "y" || value == "Y" || value == "yes" || value == "YES";
}

void ConsoleApp::pause()
{
    readLine("Press Enter to continue...");
}

}
