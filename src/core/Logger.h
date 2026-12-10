#pragma once

#include <chrono>
#include <cstdio>
#include <mutex>
#include <sstream>
#include <string>

namespace el {

class Logger
{
public:
    enum class Level
    {
        Info = 0,
        Warn,
        Error
    };

    static void setVerbose(bool verbose) { instance().verbose_ = verbose; }
    static void setFile(const std::string& path) { instance().openFile(path); }

    template <typename... Args>
    static void info(Args&&... args)
    {
        instance().write(Level::Info, stringify(std::forward<Args>(args)...));
    }

    template <typename... Args>
    static void warn(Args&&... args)
    {
        instance().write(Level::Warn, stringify(std::forward<Args>(args)...));
    }

    template <typename... Args>
    static void error(Args&&... args)
    {
        instance().write(Level::Error, stringify(std::forward<Args>(args)...));
    }

private:
    Logger() = default;

    static Logger& instance()
    {
        static Logger logger;
        return logger;
    }

    template <typename... Args>
    static std::string stringify(Args&&... args)
    {
        std::ostringstream out;
        (out << ... << std::forward<Args>(args));
        return out.str();
    }

    void write(Level level, const std::string& message)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const char* tag = level == Level::Error ? "ERR" : level == Level::Warn ? "WRN" : "INF";
        std::fprintf(stderr, "[%s] %s\n", tag, message.c_str());
        if (file_)
        {
            std::fprintf(file_, "[%s] %s\n", tag, message.c_str());
            std::fflush(file_);
        }
    }

    void openFile(const std::string& path)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (file_)
            std::fclose(file_);
        file_ = std::fopen(path.c_str(), "a");
    }

    bool verbose_ = false;
    std::FILE* file_ = nullptr;
    std::mutex mutex_;
};

} // namespace el
