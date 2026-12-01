#include "audio/PulseDevices.hpp"

#include "core/Log.hpp"

#include <pulse/pulseaudio.h>

#include <chrono>
#include <thread>

namespace vela {

namespace {

struct ServerState {
    bool done = false;
    std::string defaultSink;
    std::string defaultSource;
};

struct ListState {
    bool done = false;
    AudioDevices* devices = nullptr;
};

void serverInfoCallback(pa_context*, const pa_server_info* info, void* userdata)
{
    auto* state = static_cast<ServerState*>(userdata);
    if (info) {
        if (info->default_sink_name)
            state->defaultSink = info->default_sink_name;
        if (info->default_source_name)
            state->defaultSource = info->default_source_name;
    }
    state->done = true;
}

void sinkCallback(pa_context*, const pa_sink_info* info, int eol, void* userdata)
{
    auto* state = static_cast<ListState*>(userdata);
    if (eol != 0) {
        state->done = true;
        return;
    }
    if (!info)
        return;

    AudioEndpoint endpoint;
    endpoint.name = info->name ? info->name : "";
    endpoint.description = info->description ? info->description : endpoint.name;
    endpoint.monitorSource = info->monitor_source_name ? info->monitor_source_name : "";
    state->devices->sinks.push_back(std::move(endpoint));

    if (info->name && state->devices->defaultSink == info->name && info->monitor_source_name)
        state->devices->defaultMonitor = info->monitor_source_name;
}

void sourceCallback(pa_context*, const pa_source_info* info, int eol, void* userdata)
{
    auto* state = static_cast<ListState*>(userdata);
    if (eol != 0) {
        state->done = true;
        return;
    }
    if (!info)
        return;

    AudioEndpoint endpoint;
    endpoint.name = info->name ? info->name : "";
    endpoint.description = info->description ? info->description : endpoint.name;
    endpoint.monitor = info->monitor_of_sink != PA_INVALID_INDEX;
    state->devices->sources.push_back(std::move(endpoint));
}

bool pump(pa_mainloop* loop, bool& done, int timeoutMs)
{
    using namespace std::chrono;
    const auto deadline = steady_clock::now() + milliseconds(timeoutMs);
    while (!done && steady_clock::now() < deadline) {
        int result = 0;
        pa_mainloop_iterate(loop, 0, &result);
        std::this_thread::sleep_for(milliseconds(2));
    }
    return done;
}

}

AudioDevices queryAudioDevices()
{
    AudioDevices devices;

    pa_mainloop* loop = pa_mainloop_new();
    if (!loop)
        return devices;

    pa_context* context = pa_context_new(pa_mainloop_get_api(loop), "vela");
    if (!context) {
        pa_mainloop_free(loop);
        return devices;
    }

    struct ContextState {
        bool ready = false;
        bool failed = false;
    } contextState;

    pa_context_set_state_callback(context, [](pa_context* ctx, void* userdata) {
        auto* state = static_cast<ContextState*>(userdata);
        const pa_context_state_t status = pa_context_get_state(ctx);
        if (status == PA_CONTEXT_READY)
            state->ready = true;
        else if (!PA_CONTEXT_IS_GOOD(status))
            state->failed = true;
    }, &contextState);

    if (pa_context_connect(context, nullptr, PA_CONTEXT_NOFLAGS, nullptr) < 0) {
        log::warn("Cannot connect to the PulseAudio server");
        pa_context_unref(context);
        pa_mainloop_free(loop);
        return devices;
    }

    using namespace std::chrono;
    const auto deadline = steady_clock::now() + seconds(3);
    while (!contextState.ready && !contextState.failed && steady_clock::now() < deadline) {
        int result = 0;
        pa_mainloop_iterate(loop, 0, &result);
        std::this_thread::sleep_for(milliseconds(2));
    }

    if (!contextState.ready) {
        log::warn("Audio server did not become ready");
        pa_context_disconnect(context);
        pa_context_unref(context);
        pa_mainloop_free(loop);
        return devices;
    }

    ServerState serverState;
    if (pa_operation* operation = pa_context_get_server_info(context, serverInfoCallback, &serverState)) {
        pump(loop, serverState.done, 2000);
        pa_operation_unref(operation);
    }
    devices.defaultSink = serverState.defaultSink;
    devices.defaultSource = serverState.defaultSource;

    ListState sinkState;
    sinkState.devices = &devices;
    if (pa_operation* operation = pa_context_get_sink_info_list(context, sinkCallback, &sinkState)) {
        pump(loop, sinkState.done, 2000);
        pa_operation_unref(operation);
    }

    if (devices.defaultSink.empty() && !devices.sinks.empty())
        devices.defaultSink = devices.sinks.front().name;
    if (devices.defaultSource.empty() && !devices.sources.empty())
        devices.defaultSource = devices.sources.front().name;

    ListState sourceState;
    sourceState.devices = &devices;
    if (pa_operation* operation = pa_context_get_source_info_list(context, sourceCallback, &sourceState)) {
        pump(loop, sourceState.done, 2000);
        pa_operation_unref(operation);
    }

    if (devices.defaultMonitor.empty()) {
        for (const AudioEndpoint& sink : devices.sinks) {
            if (sink.name == devices.defaultSink) {
                devices.defaultMonitor = sink.monitorSource;
                break;
            }
        }
    }
    if (devices.defaultMonitor.empty() && !devices.sinks.empty())
        devices.defaultMonitor = devices.sinks.front().monitorSource;

    log::debug("Audio devices: %zu sinks, %zu sources, default monitor '%s'",
        devices.sinks.size(), devices.sources.size(), devices.defaultMonitor.c_str());

    pa_context_disconnect(context);
    pa_context_unref(context);
    pa_mainloop_free(loop);
    return devices;
}

}
