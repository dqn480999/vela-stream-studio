#include "capture/X11Capture.hpp"

#include "core/Log.hpp"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/Xrandr.h>

#include <sys/ipc.h>
#include <sys/shm.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <vector>

namespace vela {

namespace {

int ignoreXError(Display*, XErrorEvent*)
{
    return 0;
}

void convertImage(XImage* image, std::vector<uint8_t>& output)
{
    if (!image)
        return;

    const int width = image->width;
    const int height = image->height;
    if (width <= 0 || height <= 0)
        return;

    output.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);

    const unsigned long redMask = image->red_mask ? image->red_mask : 0x00FF0000UL;
    const unsigned long greenMask = image->green_mask ? image->green_mask : 0x0000FF00UL;
    const unsigned long blueMask = image->blue_mask ? image->blue_mask : 0x000000FFUL;

    const bool fast = image->bits_per_pixel == 32
        && redMask == 0x00FF0000UL
        && greenMask == 0x0000FF00UL
        && blueMask == 0x000000FFUL;

    for (int y = 0; y < height; ++y) {
        const auto* src = reinterpret_cast<const uint8_t*>(image->data) + static_cast<size_t>(y) * image->bytes_per_line;
        uint8_t* dst = output.data() + static_cast<size_t>(y) * width * 4u;

        if (fast) {
            const auto* pixels = reinterpret_cast<const uint32_t*>(src);
            for (int x = 0; x < width; ++x) {
                const uint32_t value = pixels[x];
                dst[x * 4 + 0] = static_cast<uint8_t>((value >> 16) & 0xFF);
                dst[x * 4 + 1] = static_cast<uint8_t>((value >> 8) & 0xFF);
                dst[x * 4 + 2] = static_cast<uint8_t>(value & 0xFF);
                dst[x * 4 + 3] = 255;
            }
        } else {
            for (int x = 0; x < width; ++x) {
                const unsigned long pixel = XGetPixel(image, x, y);
                dst[x * 4 + 0] = static_cast<uint8_t>((pixel & redMask) >> 16);
                dst[x * 4 + 1] = static_cast<uint8_t>((pixel & greenMask) >> 8);
                dst[x * 4 + 2] = static_cast<uint8_t>(pixel & blueMask);
                dst[x * 4 + 3] = 255;
            }
        }
    }
}

bool resolveMonitor(Display* display, int monitor, int& x, int& y, int& width, int& height)
{
    Window root = DefaultRootWindow(display);

    int count = 0;
    XRRMonitorInfo* monitors = XRRGetMonitors(display, root, True, &count);
    if (monitors) {
        bool resolved = false;
        if (monitor >= 0 && monitor < count) {
            x = monitors[monitor].x;
            y = monitors[monitor].y;
            width = monitors[monitor].width;
            height = monitors[monitor].height;
            resolved = true;
        }
        XRRFreeMonitors(monitors);
        if (resolved)
            return true;
    }

    XWindowAttributes attributes {};
    if (!XGetWindowAttributes(display, root, &attributes))
        return false;

    x = 0;
    y = 0;
    width = attributes.width;
    height = attributes.height;
    return true;
}

void overlayCursor(Display* display, std::vector<uint8_t>& frame, int frameWidth, int frameHeight, int originX, int originY)
{
    int eventBase = 0;
    int errorBase = 0;
    if (!XFixesQueryExtension(display, &eventBase, &errorBase))
        return;

    XFixesCursorImage* cursor = XFixesGetCursorImage(display);
    if (!cursor)
        return;

    const int left = cursor->x - static_cast<int>(cursor->xhot) - originX;
    const int top = cursor->y - static_cast<int>(cursor->yhot) - originY;
    const int cursorWidth = cursor->width;
    const int cursorHeight = cursor->height;

    for (int y = 0; y < cursorHeight; ++y) {
        const int dy = top + y;
        if (dy < 0 || dy >= frameHeight)
            continue;
        for (int x = 0; x < cursorWidth; ++x) {
            const int dx = left + x;
            if (dx < 0 || dx >= frameWidth)
                continue;

            const unsigned long pixel = cursor->pixels[y * cursorWidth + x];
            const uint32_t alpha = static_cast<uint32_t>((pixel >> 24) & 0xFF);
            if (alpha == 0)
                continue;

            const uint32_t sourceR = static_cast<uint32_t>((pixel >> 16) & 0xFF);
            const uint32_t sourceG = static_cast<uint32_t>((pixel >> 8) & 0xFF);
            const uint32_t sourceB = static_cast<uint32_t>(pixel & 0xFF);

            uint8_t* dst = frame.data() + (static_cast<size_t>(dy) * frameWidth + dx) * 4u;
            const uint32_t inverse = 255u - alpha;
            dst[0] = static_cast<uint8_t>((sourceR * alpha + dst[0] * inverse) / 255u);
            dst[1] = static_cast<uint8_t>((sourceG * alpha + dst[1] * inverse) / 255u);
            dst[2] = static_cast<uint8_t>((sourceB * alpha + dst[2] * inverse) / 255u);
            dst[3] = 255;
        }
    }

    XFree(cursor);
}

}

X11Capture::X11Capture() = default;

X11Capture::~X11Capture()
{
    stop();
}

bool X11Capture::startScreen(int monitor, int fps, bool cursor)
{
    stop();
    mode_ = Mode::Screen;
    monitor_ = monitor;
    fps_ = std::clamp(fps, 1, 240);
    cursor_ = cursor;
    windowId_ = 0;
    running_ = true;
    thread_ = std::thread(&X11Capture::run, this);
    return true;
}

bool X11Capture::startWindow(unsigned long window, int fps, bool cursor)
{
    stop();
    if (window == 0)
        return false;
    mode_ = Mode::Window;
    windowId_ = window;
    fps_ = std::clamp(fps, 1, 240);
    cursor_ = cursor;
    monitor_ = 0;
    running_ = true;
    thread_ = std::thread(&X11Capture::run, this);
    return true;
}

void X11Capture::stop()
{
    if (!running_.exchange(false)) {
        if (thread_.joinable())
            thread_.join();
        mode_ = Mode::Idle;
        return;
    }
    wake_.notify_all();
    if (thread_.joinable())
        thread_.join();
    mode_ = Mode::Idle;
}

void X11Capture::sleepUntilNext()
{
    const auto interval = std::chrono::microseconds(1000000 / std::max(1, fps_));
    std::unique_lock lock(mutex_);
    wake_.wait_for(lock, interval, [this] { return !running_.load(); });
}

void X11Capture::run()
{
    XSetErrorHandler(ignoreXError);
    if (mode_ == Mode::Screen)
        runScreen();
    else if (mode_ == Mode::Window)
        runWindow();
}

void X11Capture::runScreen()
{
    Display* display = XOpenDisplay(nullptr);
    if (!display) {
        log::error("Screen capture: cannot open X display");
        running_ = false;
        return;
    }

    const int screen = DefaultScreen(display);
    Window root = RootWindow(display, screen);

    bool shmAvailable = XShmQueryExtension(display);
    XImage* shmImage = nullptr;
    XShmSegmentInfo shmInfo {};
    shmInfo.shmid = -1;
    int shmWidth = 0;
    int shmHeight = 0;
    bool shmAttached = false;

    int regionX = 0;
    int regionY = 0;
    int regionWidth = 0;
    int regionHeight = 0;
    resolveMonitor(display, monitor_, regionX, regionY, regionWidth, regionHeight);

    std::vector<uint8_t> frame;
    int frameCounter = 0;

    auto releaseShm = [&]() {
        if (shmImage) {
            if (shmAttached)
                XShmDetach(display, &shmInfo);
            shmImage->data = nullptr;
            XDestroyImage(shmImage);
            shmImage = nullptr;
        }
        if (shmInfo.shmid >= 0) {
            if (shmAttached && shmInfo.shmaddr && shmInfo.shmaddr != reinterpret_cast<char*>(-1))
                shmdt(shmInfo.shmaddr);
            shmctl(shmInfo.shmid, IPC_RMID, nullptr);
        }
        shmInfo = {};
        shmInfo.shmid = -1;
        shmAttached = false;
        shmWidth = 0;
        shmHeight = 0;
    };

    while (running_) {
        if (++frameCounter >= 120) {
            frameCounter = 0;
            resolveMonitor(display, monitor_, regionX, regionY, regionWidth, regionHeight);
        }

        if (regionWidth <= 0 || regionHeight <= 0 || !resolveMonitor(display, monitor_, regionX, regionY, regionWidth, regionHeight)) {
            sleepUntilNext();
            continue;
        }

        bool captured = false;

        if (shmAvailable) {
            if (!shmImage || shmWidth != regionWidth || shmHeight != regionHeight) {
                releaseShm();
                shmImage = XShmCreateImage(display, DefaultVisual(display, screen), static_cast<unsigned>(DefaultDepth(display, screen)),
                    ZPixmap, nullptr, &shmInfo, regionWidth, regionHeight);
                if (shmImage) {
                    shmInfo.shmid = shmget(IPC_PRIVATE, static_cast<size_t>(shmImage->bytes_per_line) * shmImage->height, IPC_CREAT | 0600);
                    if (shmInfo.shmid >= 0) {
                        shmInfo.shmaddr = shmImage->data = static_cast<char*>(shmat(shmInfo.shmid, nullptr, 0));
                        shmInfo.readOnly = False;
                        if (shmInfo.shmaddr != reinterpret_cast<char*>(-1) && XShmAttach(display, &shmInfo)) {
                            shmAttached = true;
                            shmWidth = regionWidth;
                            shmHeight = regionHeight;
                        } else {
                            releaseShm();
                            shmAvailable = false;
                        }
                    } else {
                        releaseShm();
                        shmAvailable = false;
                    }
                } else {
                    shmAvailable = false;
                }
            }

            if (shmImage && shmAttached) {
                if (XShmGetImage(display, root, shmImage, regionX, regionY, AllPlanes)) {
                    convertImage(shmImage, frame);
                    captured = true;
                }
            }
        }

        if (!captured) {
            XImage* image = XGetImage(display, root, regionX, regionY,
                static_cast<unsigned>(regionWidth), static_cast<unsigned>(regionHeight), AllPlanes, ZPixmap);
            if (image) {
                convertImage(image, frame);
                XDestroyImage(image);
                captured = !frame.empty();
            }
        }

        if (captured && !frame.empty()) {
            if (cursor_)
                overlayCursor(display, frame, regionWidth, regionHeight, regionX, regionY);
            mailbox_.publish(regionWidth, regionHeight, frame.data());
        }

        sleepUntilNext();
    }

    releaseShm();
    XCloseDisplay(display);
}

void X11Capture::runWindow()
{
    Display* display = XOpenDisplay(nullptr);
    if (!display) {
        log::error("Window capture: cannot open X display");
        running_ = false;
        return;
    }

    int eventBase = 0;
    int errorBase = 0;
    if (!XCompositeQueryExtension(display, &eventBase, &errorBase)) {
        log::error("Window capture: XComposite is not available");
        XCloseDisplay(display);
        running_ = false;
        return;
    }

    Window redirected = 0;
    std::vector<uint8_t> frame;
    bool loggedPixmapFailure = false;
    bool loggedAttributeFailure = false;

    while (running_) {
        Window window = windowId_;
        XWindowAttributes attributes {};
        if (!XGetWindowAttributes(display, window, &attributes)) {
            if (!loggedAttributeFailure) {
                log::warn("Window capture: cannot read attributes for window %lu", window);
                loggedAttributeFailure = true;
            }
            sleepUntilNext();
            continue;
        }

        if (attributes.map_state != IsViewable || attributes.width <= 0 || attributes.height <= 0) {
            sleepUntilNext();
            continue;
        }

        if (redirected != window) {
            if (redirected != 0)
                XCompositeUnredirectWindow(display, redirected, CompositeRedirectAutomatic);
            XCompositeRedirectWindow(display, window, CompositeRedirectAutomatic);
            redirected = window;
        }

        Pixmap pixmap = XCompositeNameWindowPixmap(display, window);
        if (pixmap) {
            XImage* image = XGetImage(display, pixmap, 0, 0,
                static_cast<unsigned>(attributes.width), static_cast<unsigned>(attributes.height), AllPlanes, ZPixmap);
            XFreePixmap(display, pixmap);

            if (image) {
                convertImage(image, frame);
                XDestroyImage(image);
                if (!frame.empty())
                    mailbox_.publish(attributes.width, attributes.height, frame.data());
            }
        } else if (!loggedPixmapFailure) {
            log::warn("Window capture: XCompositeNameWindowPixmap failed for window %lu", window);
            loggedPixmapFailure = true;
        }

        sleepUntilNext();
    }

    if (redirected != 0)
        XCompositeUnredirectWindow(display, redirected, CompositeRedirectAutomatic);
    XCloseDisplay(display);
}

}
