#include "core/Log.hpp"

#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>
#include <sys/stat.h>

namespace vela::log {

static std::mutex g_mutex;
static FILE* g_file = nullptr;

void init(const std::string& filePath)
{
    std::lock_guard lock(g_mutex);
    if (g_file)
        return;
    g_file = std::fopen(filePath.c_str(), "a");
    if (g_file)
        ::chmod(filePath.c_str(), S_IRUSR | S_IWUSR);
}

void shutdown()
{
    std::lock_guard lock(g_mutex);
    if (g_file) {
        std::fclose(g_file);
        g_file = nullptr;
    }
}

static void writeLine(const char* level, const char* fmt, va_list args)
{
    std::lock_guard lock(g_mutex);

    char message[4096];
    vsnprintf(message, sizeof(message), fmt, args);

    std::time_t now = std::time(nullptr);
    std::tm tm {};
    localtime_r(&now, &tm);

    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &tm);

    std::fprintf(stderr, "[%s] %-5s %s\n", stamp, level, message);
    if (g_file) {
        std::fprintf(g_file, "[%s] %-5s %s\n", stamp, level, message);
        std::fflush(g_file);
    }
}

void info(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    writeLine("INFO", fmt, args);
    va_end(args);
}

void warn(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    writeLine("WARN", fmt, args);
    va_end(args);
}

void error(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    writeLine("ERROR", fmt, args);
    va_end(args);
}

void debug(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    writeLine("DEBUG", fmt, args);
    va_end(args);
}

}
