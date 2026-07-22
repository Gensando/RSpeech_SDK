#ifndef VOICEAPI_LOGGER_H
#define VOICEAPI_LOGGER_H
#include <filesystem>
#include <fstream>
#include <syncstream>
#include <iomanip>
#include <atomic>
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
            _stream.open(path, std::ios::app);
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
            auto usec = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()) % (10 * 6);

            std::osyncstream syncOut{_stream};

            syncOut << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %H:%M:%S")<< '.' << std::setfill('0') << std::setw(6) << usec.count() << " ";
            syncOut << " [Thread #" << GetThreadId() << "] ";
            syncOut << base;
            ((syncOut << args), ...);
            syncOut << std::endl;
        }

        static int GetThreadId()
        {
            static std::atomic<int> counter{0};
            thread_local const int thread_num = counter++;
            return thread_num;
        }

    private:
        inline static std::ofstream _stream;
    };

    template <LogType level = LogType::Verbose, typename... Args> requires (IsString<Args> && ...)
    void Log(const Args&... args)
    {
        Logger::LogMessage<level>(args...);
    }
} // VoiceAPI

#endif //VOICEAPI_LOGGER_H
