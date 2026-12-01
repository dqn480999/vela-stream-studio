#include "scene/SceneRuntime.hpp"

#include <unordered_set>

namespace vela {

SceneRuntime::~SceneRuntime()
{
    shutdown();
}

void SceneRuntime::sync(const SceneData& scene)
{
    std::unordered_set<std::string> seen;
    seen.reserve(scene.sources.size());

    for (const SourceData& data : scene.sources) {
        seen.insert(data.id);

        auto it = sources_.find(data.id);
        if (it == sources_.end() || it->second.type != data.type) {
            Entry entry;
            entry.type = data.type;
            entry.source = createSource(data.type);
            it = sources_.insert_or_assign(data.id, std::move(entry)).first;
        }
        if (it->second.source)
            it->second.source->configure(data);
    }

    for (auto it = sources_.begin(); it != sources_.end();) {
        if (seen.count(it->first) == 0)
            it = sources_.erase(it);
        else
            ++it;
    }
}

void SceneRuntime::shutdown()
{
    sources_.clear();
}

void SceneRuntime::tick()
{
    for (auto& [id, entry] : sources_) {
        if (entry.source)
            entry.source->tick();
    }
}

ISource* SceneRuntime::find(const std::string& id)
{
    auto it = sources_.find(id);
    if (it == sources_.end() || !it->second.source)
        return nullptr;
    return it->second.source.get();
}

}
