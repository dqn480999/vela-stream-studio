#pragma once

#include <string>

namespace vela::paths {

std::string home();
std::string configDir();
std::string stateDir();
std::string configFile();
std::string logFile();
std::string imguiIni();
std::string recordingsDir();
std::string expand(const std::string& path);
void ensureDirs();
bool openPath(const std::string& path);

}
