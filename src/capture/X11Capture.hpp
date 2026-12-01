#pragma once

#include "util/FrameMailbox.hpp"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

namespace vela {

class X11Capture {
public:
    X11Capture();
    ~X11Capture();

    bool startScreen(int monitor, int fps, bool cursor);
    bool startWindow(unsigned long window, int fps, bool cursor);
    void stop();

    bool running() const { return running_.load(); }
    int fps() const { return fps_; }
    std::shared_ptr<VideoFrame> latest() { return mailbox_.latest(); }

private:
    enum class Mode {
        Idle,
        Screen,
        Window
    };

    void run();
    void runScreen();
    void runWindow();
    void sleepUntilNext();

    Mode mode_ = Mode::Idle;
    int monitor_ = 0;
    int fps_ = 60;
    bool cursor_ = true;
    unsigned long windowId_ = 0;

    std::atomic<bool> running_ { false };
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable wake_;
    FrameMailbox mailbox_;
};

}
