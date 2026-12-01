#pragma once

#include <functional>
#include <string>
#include <vector>

namespace vela {

class FileBrowser {
public:
    void openFile(const std::string& startDirectory, const std::string& title,
        const std::vector<std::string>& extensions,
        std::function<void(const std::string&)> onSelect);

    void openDirectory(const std::string& startDirectory, const std::string& title,
        std::function<void(const std::string&)> onSelect);

    void draw();
    bool isOpen() const { return open_; }

private:
    void pick(const std::string& path);

    bool open_ = false;
    bool popupOpened_ = false;
    bool directoryMode_ = false;
    std::string title_ = "Select";
    std::string currentDirectory_;
    std::string selectedPath_;
    std::vector<std::string> extensions_;
    std::function<void(const std::string&)> onSelect_;
};

}
