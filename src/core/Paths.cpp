#include "core/Paths.hpp"

#include <cstdlib>
#include <filesystem>
#include <sys/wait.h>
#include <system_error>
#include <unistd.h>

namespace fs = std::filesystem;

namespace vela::paths {

static std::string envOr(const char* name, const std::string& fallback)
{
    const char* value = std::getenv(name);
    if (value && *value)
        return value;
    return fallback;
}

std::string home()
{
    return envOr("HOME", "/tmp");
}

std::string configDir()
{
    return envOr("XDG_CONFIG_HOME", home() + "/.config") + "/vela";
}

std::string stateDir()
{
    return envOr("XDG_STATE_HOME", home() + "/.local/state") + "/vela";
}

std::string configFile()
{
    return configDir() + "/config.json";
}

std::string logFile()
{
    return stateDir() + "/vela.log";
}

std::string imguiIni()
{
    return configDir() + "/imgui.ini";
}

std::string recordingsDir()
{
    fs::path videos = fs::path(home()) / "Videos";
    std::error_code ec;
    if (fs::exists(videos, ec))
        return (videos / "Vela").string();
    return (fs::path(home()) / "Vela").string();
}

std::string expand(const std::string& path)
{
    if (path.empty())
        return path;
    if (path[0] == '~')
        return home() + path.substr(1);
    return path;
}

void ensureDirs()
{
    std::error_code ec;
    fs::create_directories(configDir(), ec);
    fs::create_directories(stateDir(), ec);
    fs::create_directories(recordingsDir(), ec);
}

bool openPath(const std::string& path)
{
    if (path.empty())
        return false;

    const pid_t pid = ::fork();
    if (pid < 0)
        return false;
    if (pid == 0) {
        ::execlp("xdg-open", "xdg-open", path.c_str(), static_cast<char*>(nullptr));
        ::_exit(127);
    }

    int status = 0;
    ::waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

}
