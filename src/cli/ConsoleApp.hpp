#pragma once

#include "core/Config.hpp"

#include <string>

namespace vela {

enum class ConsoleResult {
    Exit,
    LaunchGui
};

class ConsoleApp {
public:
    ConsoleResult run();

private:
    void printBanner();
    void printMenu();
    void printSummary();
    void videoMenu();
    void encoderMenu();
    void streamMenu();
    void audioMenu();
    void recordingMenu();
    void scenesMenu();
    void diagnostics();

    std::string readLine(const std::string& prompt);
    std::string readSecret(const std::string& prompt);
    int readInt(const std::string& prompt, int current, int minimum, int maximum);
    float readFloat(const std::string& prompt, float current, float minimum, float maximum);
    bool readYesNo(const std::string& prompt, bool current);
    void pause();

    AppConfig config_;
};

}
