#include "capture/X11Info.hpp"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>

#include <algorithm>
#include <cstring>

namespace vela {

namespace {

std::string windowTitle(Display* display, Window window)
{
    Atom utf8 = XInternAtom(display, "UTF8_STRING", False);
    Atom netName = XInternAtom(display, "_NET_WM_NAME", False);

    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long remaining = 0;
    unsigned char* data = nullptr;

    if (XGetWindowProperty(display, window, netName, 0, 1024, False, utf8,
            &type, &format, &count, &remaining, &data) == Success
        && data && count > 0) {
        std::string title(reinterpret_cast<char*>(data), count);
        XFree(data);
        return title;
    }
    if (data)
        XFree(data);

    char* legacy = nullptr;
    if (XFetchName(display, window, &legacy) && legacy) {
        std::string title(legacy);
        XFree(legacy);
        return title;
    }
    return {};
}

std::string windowClass(Display* display, Window window)
{
    XClassHint hint {};
    std::string result;
    if (XGetClassHint(display, window, &hint)) {
        if (hint.res_class)
            result = hint.res_class;
        else if (hint.res_name)
            result = hint.res_name;
        if (hint.res_name)
            XFree(hint.res_name);
        if (hint.res_class)
            XFree(hint.res_class);
    }
    return result;
}

}

std::vector<MonitorInfo> listMonitors()
{
    std::vector<MonitorInfo> result;
    Display* display = XOpenDisplay(nullptr);
    if (!display)
        return result;

    Window root = DefaultRootWindow(display);
    int count = 0;
    XRRMonitorInfo* monitors = XRRGetMonitors(display, root, True, &count);

    if (monitors) {
        for (int i = 0; i < count; ++i) {
            MonitorInfo info;
            info.index = i;
            info.x = monitors[i].x;
            info.y = monitors[i].y;
            info.width = monitors[i].width;
            info.height = monitors[i].height;
            char* atomName = XGetAtomName(display, monitors[i].name);
            if (atomName) {
                info.name = atomName;
                XFree(atomName);
            }
            result.push_back(std::move(info));
        }
        XRRFreeMonitors(monitors);
    }

    if (result.empty()) {
        XWindowAttributes attributes {};
        if (XGetWindowAttributes(display, root, &attributes)) {
            MonitorInfo info;
            info.index = 0;
            info.width = attributes.width;
            info.height = attributes.height;
            info.name = "Display";
            result.push_back(std::move(info));
        }
    }

    XCloseDisplay(display);
    return result;
}

std::vector<WindowInfo> listWindows()
{
    std::vector<WindowInfo> result;
    Display* display = XOpenDisplay(nullptr);
    if (!display)
        return result;

    Window root = DefaultRootWindow(display);
    Window parent = 0;
    Window* children = nullptr;
    unsigned int count = 0;
    if (!XQueryTree(display, root, &root, &parent, &children, &count))
        return result;

    for (unsigned int i = 0; i < count; ++i) {
        Window window = children[i];
        XWindowAttributes attributes {};
        if (!XGetWindowAttributes(display, window, &attributes))
            continue;
        if (attributes.map_state != IsViewable || attributes.override_redirect)
            continue;
        if (attributes.width < 64 || attributes.height < 64)
            continue;

        const std::string title = windowTitle(display, window);
        if (title.empty())
            continue;

        const std::string className = windowClass(display, window);
        if (className == "vela" || className == "Vela")
            continue;

        WindowInfo info;
        info.id = window;
        info.title = title;
        info.className = className;
        info.width = attributes.width;
        info.height = attributes.height;
        result.push_back(std::move(info));
    }

    if (children)
        XFree(children);
    XCloseDisplay(display);

    std::sort(result.begin(), result.end(), [](const WindowInfo& a, const WindowInfo& b) {
        return a.title < b.title;
    });
    return result;
}

}
