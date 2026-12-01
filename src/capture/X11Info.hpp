#pragma once

#include <string>
#include <vector>

namespace vela {

struct MonitorInfo {
    int index = 0;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    std::string name;
};

struct WindowInfo {
    unsigned long id = 0;
    std::string title;
    std::string className;
    int width = 0;
    int height = 0;
};

std::vector<MonitorInfo> listMonitors();
std::vector<WindowInfo> listWindows();

}
