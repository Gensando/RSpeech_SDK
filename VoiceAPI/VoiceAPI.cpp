#include "VoiceAPI.h"
#include "src/Extra.h"
#include "src/Speech.h"
#include "src/AudioArchiveManager.h"

#include <cstring>
#include <system_error>

#include "ThreadAssertions.h"

namespace VoiceAPI
{
    inline int32_t StringHelper(char* buffer, int32_t bufferSize, const std::string& str)
    {
        if (str.empty() || bufferSize <= 0) return 0;

        if (str.size() >= static_cast<size_t>(std::numeric_limits<int32_t>::max()))
        {
            throw std::runtime_error("String is too large to fit");
        }

        auto requiredSize = static_cast<int32_t>(str.size());
        if (requiredSize > bufferSize)
        {
            return -requiredSize;
        }

        std::copy_n(str.data(), requiredSize, buffer);
        return static_cast<int32_t>(str.length());
    }

    extern "C" {
    bool __cdecl HasAudioInArchive(const char* id)
    {
        if (!Speech::IsInitialized()) return false;

        try { return Speech::Get()->GetAudioArchiveManager()->HasAudioInArchive(std::string(id)); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in HasAudioInArchive ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in HasAudioInArchive "); }
        return false;
    }

    void __cdecl SetVolume(float volume)
    {
        if (!Speech::IsInitialized()) return;

        try { Speech::Get()->SetVolume(volume); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in SetVolume ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in SetVolume "); }
    }

    void SetSpeechCompleteCallback(RawSpeechCallback cb)
    {
        if (!Speech::IsInitialized()) return;

        try { Speech::Get()->SetSpeechCompleteCallback(cb); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in SetSpeechCompleteCallback ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in SetSpeechCompleteCallback "); }
    }

    bool __cdecl InitSpeech(const char* basePath, int32_t engine, const char* model)
    {
        if (Speech::IsInitialized()) return true;

        try
        {
            InitializeMainThreadId();

            auto engineType = static_cast<EngineType>(engine);
            if (basePath == nullptr || model == nullptr) return false;

            // basePath is ALWAYS expected as utf-8 string
            auto basePathFs = std::filesystem::path(reinterpret_cast<const char8_t*>(basePath));

            Logger::Initialize(basePathFs / "voice_debug.log");

            Speech::Initialize(std::string(reinterpret_cast<const char*>(basePathFs.generic_u8string().c_str())), engineType, std::string(model));

            return Speech::IsInitialized();
        }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in InitSpeech ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in InitSpeech "); }
        return false;
    }

    void __cdecl QueueSpeech(const char* xml)
    {
        if (!Speech::IsInitialized()) return;

        try { Speech::Get()->QueueTask({TaskType::TextToSpeech, std::string(xml)}); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in QueueSpeech ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in QueueSpeech "); }
    }

    void __cdecl QueueFile(const char* xml)
    {
        if (!Speech::IsInitialized()) return;

        try { Speech::Get()->QueueTask({TaskType::AudioFile, std::string(xml)}); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in QueueFile ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in QueueFile "); }
    }

    void __cdecl ClearQueue()
    {
        if (!Speech::IsInitialized()) return;

        try { Speech::Get()->ClearQueue(); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in ClearQueue ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in ClearQueue "); }
    }

    void __cdecl DestroySpeech()
    {
        if (!Speech::IsInitialized()) return;

        try
        {
            Log<LogType::Warn>("DestroySpeech called");
            Speech::Get()->Destroy();
        }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in DestroySpeech ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in DestroySpeech "); }
    }

    void __cdecl StopSpeech()
    {
        if (!Speech::IsInitialized()) return;

        try { Speech::Get()->Stop(); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in StopSpeech ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in StopSpeech "); }
    }

    int32_t __cdecl GetVoices(char* buffer, int32_t bufferSize)
    {
        if (!Speech::IsInitialized()) return 0;

        try { return StringHelper(buffer, bufferSize, VoiceData::Serialize<SerializeMode::Write>(Speech::Get()->GetVoices())); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in GetVoices ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in GetVoices "); }
        return 0;
    }

    int32_t __cdecl GetEngineNames(char* buffer, int32_t bufferSize)
    {
        try
        {
            std::vector<std::string> engines;
#ifdef USE_SAPI
            engines.emplace_back("SAPI");
#endif
#ifdef USE_SHERPA
            engines.emplace_back("Sherpa");
#endif
            return StringHelper(buffer, bufferSize, GenericList{std::move(engines)}.Serialize<SerializeMode::Write>());
        }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in GetEngineNames ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in GetEngineNames "); }
        return 0;
    }

    int32_t __cdecl GetSpeechState()
    {
        if (!Speech::IsInitialized()) return 0;

        try
        {
            Log<LogType::Warn>("Asking for state, state is " + std::to_string(static_cast<int32_t>(Speech::Get()->GetState())));
            return static_cast<int32_t>(Speech::Get()->GetState());
        }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in GetSpeechState ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in GetSpeechState "); }
        return 0;
    }

    int32_t __cdecl GetStatusMessage(char* buffer, int32_t bufferSize)
    {
        if (!Speech::IsInitialized()) return 0;

        try { return StringHelper(buffer, bufferSize, Speech::Get()->GetStatusMessage()); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in GetStatusMessage ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in GetStatusMessage "); }
        return 0;
    }

    int32_t __cdecl GetModels(char* buffer, int32_t bufferSize)
    {
        if (!Speech::IsInitialized()) return 0;

        try { return StringHelper(buffer, bufferSize, GenericList{Speech::Get()->GetModels()}.Serialize<SerializeMode::Write>()); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in GetModels ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in GetModels "); }
        return 0;
    }

    int32_t __cdecl GetCurrentModel(char* buffer, int32_t bufferSize)
    {
        if (!Speech::IsInitialized()) return 0;

        try { return StringHelper(buffer, bufferSize, Speech::Get()->GetCurrentModel()); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in GetCurrentModel ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in GetCurrentModel "); }
        return 0;
    }

    int32_t __cdecl GetCurrentEngine()
    {
        if (!Speech::IsInitialized()) return 0;

        try { return static_cast<int32_t>(Speech::Get()->GetCurrentEngine()); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in GetCurrentEngine ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in GetCurrentEngine "); }
        return 0;
    }

    bool __cdecl SwitchEngine(int32_t engine, const char* model)
    {
        if (!Speech::IsInitialized()) return false;

        try { return Speech::Get()->SwitchEngine(static_cast<EngineType>(engine), std::string(model)); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in SwitchEngine ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in SwitchEngine "); }
        return false;
    }

    bool __cdecl SwitchModel(const char* model)
    {
        if (!Speech::IsInitialized()) return false;

        try { return Speech::Get()->SwitchModel(std::string(model)); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in SwitchModel ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in SwitchModel "); }
        return false;
    }

    int32_t __cdecl GetSupportedFeatures(char* buffer, int32_t bufferSize)
    {
        if (!Speech::IsInitialized()) return 0;

        try { return StringHelper(buffer, bufferSize, GenericList{Speech::Get()->GetSupportedFeatures()}.Serialize<SerializeMode::Write>()); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in GetSupportedFeatures ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in GetSupportedFeatures "); }
        return 0;
    }

    float __cdecl GetTotalEstimatedDuration()
    {
        if (!Speech::IsInitialized()) return 0.0f;

        try { return Speech::Get()->GetTotalEstimatedDuration(); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in GetTotalEstimatedDuration ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in GetTotalEstimatedDuration "); }
        return 0.0f;
    }

    bool __cdecl HasSpilloverTasks()
    {
        if (!Speech::IsInitialized()) return false;

        try { return Speech::Get()->HasSpilloverTasks(); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in HasSpilloverTasks ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in HasSpilloverTasks "); }
        return false;
    }

    void __cdecl DripTasks()
    {
        if (!Speech::IsInitialized()) return;

        try { return Speech::Get()->DripTasks(); }
        catch (const std::exception& e) { Log<LogType::Warn>("Exception caught in DripTasks ", e.what()); }
        catch (...) { Log<LogType::Warn>("Exception caught in DripTasks "); }
    }

    } // extern "C"
} // namespace VoiceAPI
