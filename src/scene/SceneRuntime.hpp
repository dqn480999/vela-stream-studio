#pragma once

#include "core/Config.hpp"
#include "scene/Sources.hpp"

#include <memory>
#include <string>
#include <unordered_map>

namespace vela {

class SceneRuntime {
public:
    ~SceneRuntime();

    void sync(const SceneData& scene);
    void shutdown();
    void tick();

    ISource* find(const std::string& id);

private:
    struct Entry {
        SourceType type = SourceType::Color;
        std::unique_ptr<ISource> source;
    };

    std::unordered_map<std::string, Entry> sources_;
};

}
