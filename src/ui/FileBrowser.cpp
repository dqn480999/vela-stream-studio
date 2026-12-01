#include "ui/FileBrowser.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace vela {

namespace {

struct Entry {
    fs::path path;
    std::string name;
    bool directory = false;
};

std::string lower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool matchesExtension(const fs::path& path, const std::vector<std::string>& extensions)
{
    if (extensions.empty())
        return true;
    const std::string extension = lower(path.extension().string());
    return std::find(extensions.begin(), extensions.end(), extension) != extensions.end();
}

std::string initialDirectory(const std::string& requested)
{
    std::error_code ec;
    if (!requested.empty() && fs::is_directory(requested, ec))
        return fs::absolute(requested, ec).string();
    const char* home = std::getenv("HOME");
    if (home)
        return home;
    return "/";
}

}

void FileBrowser::openFile(const std::string& startDirectory, const std::string& title,
    const std::vector<std::string>& extensions,
    std::function<void(const std::string&)> onSelect)
{
    directoryMode_ = false;
    title_ = title;
    currentDirectory_ = initialDirectory(startDirectory);
    selectedPath_.clear();
    extensions_.clear();
    for (const std::string& extension : extensions) {
        if (extension.empty())
            continue;
        extensions_.push_back(lower(extension.front() == '.' ? extension : "." + extension));
    }
    onSelect_ = std::move(onSelect);
    open_ = true;
    popupOpened_ = false;
}

void FileBrowser::openDirectory(const std::string& startDirectory, const std::string& title,
    std::function<void(const std::string&)> onSelect)
{
    directoryMode_ = true;
    title_ = title;
    currentDirectory_ = initialDirectory(startDirectory);
    selectedPath_.clear();
    extensions_.clear();
    onSelect_ = std::move(onSelect);
    open_ = true;
    popupOpened_ = false;
}

void FileBrowser::pick(const std::string& path)
{
    if (onSelect_)
        onSelect_(path);
    open_ = false;
    popupOpened_ = false;
}

void FileBrowser::draw()
{
    if (!open_)
        return;

    if (!popupOpened_) {
        ImGui::OpenPopup(title_.c_str());
        popupOpened_ = true;
    }

    ImGui::SetNextWindowSize(ImVec2(760.0f, 520.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(title_.c_str(), nullptr, ImGuiWindowFlags_NoSavedSettings)) {
        open_ = false;
        popupOpened_ = false;
        return;
    }

    std::error_code ec;
    const fs::path current(currentDirectory_);

    if (ImGui::Button("Up")) {
        const fs::path parent = current.parent_path();
        if (!parent.empty() && parent != current)
            currentDirectory_ = parent.string();
        selectedPath_.clear();
    }
    ImGui::SameLine();
    if (ImGui::Button("Home")) {
        const char* home = std::getenv("HOME");
        if (home)
            currentDirectory_ = home;
        selectedPath_.clear();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%s", currentDirectory_.c_str());

    std::vector<Entry> entries;
    fs::directory_iterator iterator(current, fs::directory_options::skip_permission_denied, ec);
    if (!ec) {
        for (const fs::directory_entry& item : iterator) {
            std::error_code itemError;
            const bool isDirectory = item.is_directory(itemError);
            if (itemError)
                continue;
            if (directoryMode_ && !isDirectory)
                continue;
            const std::string name = item.path().filename().string();
            if (!name.empty() && name.front() == '.')
                continue;
            if (!isDirectory && !matchesExtension(item.path(), extensions_))
                continue;
            entries.push_back({ item.path(), name, isDirectory });
        }
    }

    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.directory != b.directory)
            return a.directory;
        return lower(a.name) < lower(b.name);
    });

    const float footerHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
    if (ImGui::BeginChild("##entries", ImVec2(0.0f, -footerHeight), ImGuiChildFlags_Borders)) {
        for (const Entry& entry : entries) {
            const std::string label = (entry.directory ? "[DIR]  " : "       ") + entry.name;
            const bool selected = selectedPath_ == entry.path.string();
            if (ImGui::Selectable(label.c_str(), selected)) {
                if (!entry.directory)
                    selectedPath_ = entry.path.string();
            }
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                if (entry.directory) {
                    currentDirectory_ = entry.path.string();
                    selectedPath_.clear();
                } else if (!directoryMode_) {
                    selectedPath_ = entry.path.string();
                    pick(selectedPath_);
                }
            }
        }
    }
    ImGui::EndChild();

    if (directoryMode_) {
        if (ImGui::Button("Select This Folder", ImVec2(190.0f, 0.0f)))
            pick(currentDirectory_);
    } else {
        ImGui::BeginDisabled(selectedPath_.empty());
        if (ImGui::Button("Select", ImVec2(120.0f, 0.0f)))
            pick(selectedPath_);
        ImGui::EndDisabled();
    }

    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f))) {
        open_ = false;
        popupOpened_ = false;
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

}
