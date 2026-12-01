#include "core/Application.hpp"

#include <X11/Xlib.h>

int main()
{
    XInitThreads();
    vela::Application application;
    return application.run();
}
