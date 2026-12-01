#include "cli/ConsoleApp.hpp"
#include "core/Application.hpp"
#include "core/Log.hpp"
#include "core/Paths.hpp"

#include <X11/Xlib.h>

#include <iostream>
#include <string>

namespace {

void printHelp()
{
    std::cout <<
        "  VELA STREAM STUDIO\n"
        "  Native Linux streaming studio for Twitch\n\n"
        "  Usage: vela [options]\n\n"
        "    --console, -c   Start the terminal setup menu\n"
        "    --help, -h      Show this help\n"
        "    --version, -v   Show the version\n\n"
        "  Without options Vela starts the graphical interface.\n";
}

}

int main(int argc, char** argv)
{
    bool consoleMode = false;

    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--console" || argument == "-c" || argument == "--tui") {
            consoleMode = true;
        } else if (argument == "--help" || argument == "-h") {
            printHelp();
            return 0;
        } else if (argument == "--version" || argument == "-v") {
            std::cout << "Vela " << VELA_VERSION << "\n";
            return 0;
        } else {
            std::cerr << "Unknown option: " << argument << "\n\n";
            printHelp();
            return 1;
        }
    }

    XInitThreads();

    if (consoleMode) {
        vela::paths::ensureDirs();
        vela::log::init(vela::paths::logFile());
        vela::log::info("Console mode started");

        vela::ConsoleApp console;
        const vela::ConsoleResult result = console.run();

        vela::log::shutdown();

        if (result == vela::ConsoleResult::LaunchGui) {
            vela::Application application;
            return application.run();
        }
        return 0;
    }

    vela::Application application;
    return application.run();
}
