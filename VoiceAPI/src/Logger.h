#ifndef VOICEAPI_LOGGER_H
#define VOICEAPI_LOGGER_H
#include <filesystem>
#include <fstream>
#include <syncstream>
#include <iomanip>
#include "Helpers.h"

namespace VoiceAPI
{
    enum class LogType
    {
        Verbose,
        Debug,
        Info,
        Warn,
        Error,
        Critical
    };

    struct Logger
    {
        Logger() = delete;
        Logger(const Logger& other) = delete;
        Logger(Logger&& other) noexcept = delete;
        Logger& operator=(const Logger& other) = delete;
        Logger& operator=(Logger&& other) noexcept = delete;


        static void Initialize(const std::filesystem::path& path)
        {
            _stream = std::ofstream(path, std::ios::app);
        }

        template <LogType level = LogType::Verbose, typename... Args> requires (IsString<Args> && ...)
        static void LogMessage(const Args&... args)
        {
#ifndef VERBOSE
            if constexpr (level == LogType::Verbose || level == LogType::Debug) return;
#endif

            if (!_stream.is_open()) return;

            constexpr std::string_view base = []()
            {
                switch (level)
                {
                case LogType::Verbose: return " [VERBOSE] ";
                case LogType::Debug: return " [DEBUG] ";
                case LogType::Info: return " [INFO] ";
                case LogType::Warn: return " [WARN] ";
                case LogType::Error: return " [ERROR] ";
                case LogType::Critical: return " [CRITICAL]";
                default: return "[UNKNOWN] ";
                }
            }();

            auto now = std::chrono::system_clock::now();
            auto in_time_t = std::chrono::system_clock::to_time_t(now);

            _syncStream << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %X");
            _syncStream << base;
            ((_syncStream << args), ...);
            _syncStream << std::endl;
        }

    private:
        inline static std::ofstream _stream;
        inline static std::osyncstream _syncStream{_stream};
    };

    template <LogType level = LogType::Verbose, typename... Args> requires (IsString<Args> && ...)
    void Log(const Args&... args)
    {
        Logger::LogMessage<level>(args...);
    }
} // VoiceAPI

#endif //VOICEAPI_LOGGER_H
