#include "Speech.h"
#include "TasksWorker.h"
#include "Helpers.h"
#include "ISpeechEngine.h"
#include "AudioArchiveManager.h"
#include "ModelMetadataManager.h"
#include "ModelMetadata.h"
#include "AudioPlaybackEngine.h"
#include "Logger.h"

#include <stdexcept>
#include <algorithm>
#include <cstring>
#include <charconv>

#ifdef USE_SAPI
#include "Engines/SAPISpeechEngine.h"
#endif

#ifdef USE_SHERPA
#include "Engines/SherpaSpeechEngine.h"
#endif

using namespace std::literals::chrono_literals;

namespace VoiceAPI
{
    inline std::unique_ptr<Speech> g_speech;

    Speech::Speech(std::string_view rootFilepath, EngineType engine, std::string_view model)
    {
        _statusMessage.store(std::make_shared<const std::string>("Uninitialized"), std::memory_order_release);

        Log("Initializing speech step 1");
        Log(rootFilepath);

        _rootFilePath = rootFilepath;

        _audioEngine = std::make_unique<AudioPlaybackEngine>();
        if (!_audioEngine->Initialize())
        {
            Log<LogType::Critical>("Failed to initialize audio engine.");
            Cleanup();
            return;
        }

        Log("Engine: ", std::to_string(static_cast<int>(engine)));
        Log("Root: ", rootFilepath);
        Log("Initializing speech step 2");
        try
        {
            _modelsMetadataManager = std::make_unique<ModelMetadataManager>(rootFilepath);
            _audioArchiveManager = std::make_unique<AudioArchiveManager>(rootFilepath);
            _engine = CreateEngine(engine, rootFilepath, model, {{"", ""}});
        }
        catch (const std::exception& e)
        {
            Log<LogType::Critical>("Failed to initialize Speech engine: ", e.what());
            Cleanup();
            return;
        }
        Log("Initializing speech step 3");

        _worker = std::make_unique<TasksWorker>(*this);

        Log("Initializing speech step 4");
        _initialized = true;
    }

    bool Speech::Initialize(std::string_view rootFilepath, EngineType engine, std::string_view model)
    {
        if (g_speech && g_speech->_initialized) return true;

        auto tmp = std::unique_ptr<Speech>(new Speech(rootFilepath, engine, model));

        if (tmp->_initialized)
        {
            g_speech = std::move(tmp);
            return true;
        }
        return false;
    }

    bool Speech::IsInitialized()
    {
        return g_speech &&
            g_speech->_initialized &&
            g_speech->_audioArchiveManager &&
            g_speech->_modelsMetadataManager;
    }

    Speech* Speech::Get()
    {
        return g_speech.get();
    }

    const std::unique_ptr<AudioArchiveManager>& Speech::GetAudioArchiveManager()
    {
        return _audioArchiveManager;
    }

    void Speech::QueueTask(SpeechTask task)
    {
        if (_worker) _worker->PushTask(std::move(task));
    }

    void Speech::DripTasks()
    {
        if (_worker) _worker->Drip();
    }

    void Speech::SetSpeechCompleteCallback(SpeechCompleteCallback cb)
    {
        if (_worker) _worker->SetSpeechCompleteCallback(std::move(cb));
    }

    void Speech::Stop(bool isBlocking)
    {
        if (_worker) _worker->Stop(isBlocking);
        if (_engine) _engine->Abort();
    }

    void Speech::ClearQueue()
    {
        if (_worker) _worker->ClearQueue();
    }

    bool Speech::HasSpilloverTasks() const
    {
        return _worker ? _worker->HasSpillover() : false;
    }

    void Speech::Destroy()
    {
        _initialized = false;

        _worker.reset();

        Cleanup();
        Log("Everything cleaned");
    }

    void Speech::Cleanup()
    {
        if (_audioEngine)
        {
            _audioEngine->Cleanup();
        }
    }

    std::unique_ptr<ISpeechEngine> Speech::CreateEngine(EngineType type, std::string_view rootFilepath, std::string_view model, EngineOptions options)
    {
        Log("CreateEngine");

        if (!_modelsMetadataManager) return nullptr;

        switch (type)
        {
        case EngineType::None:
            return nullptr;
        case EngineType::SAPI:
#ifdef USE_SAPI
            Log("CreateEngine SAPI");
            return std::make_unique<SAPISpeechEngine>(rootFilepath, model, options, *_modelsMetadataManager);
#else
            throw std::runtime_error("This DLL was compiled without SAPI support.");
#endif

        case EngineType::Sherpa:
#ifdef USE_SHERPA
            Log("CreateEngine Sherpa");
            return std::make_unique<SherpaSpeechEngine>(rootFilepath, model, options, *_modelsMetadataManager);
#else
            throw std::runtime_error("This DLL was compiled without Sherpa support (Lite Build).");
#endif

        default:
            throw std::invalid_argument("Unknown TTS Engine Type requested.");
        }
    }

    void Speech::SetVolume(float volume)
    {
        if (volume > 1.0f) volume = std::min<float>(1.0f, volume / 100.f);

        volume = std::max<float>(0.0f, volume);

        if (_audioEngine) _audioEngine->SetVolume(volume);
    }

    void Speech::SetOption(std::string_view key, std::string_view value)
    {
        if (key == "volume")
        {
            float volume = ToNumber<float>(value).value_or(0.0f);
            if (volume >= 0.0f)
            {
                SetVolume(volume);
                return;
            }
        }

        QueueTask({
            .type = TaskType::SetOption,
            .data = std::string(value),
            .key = std::string(key),
        });
    }

    std::vector<VoiceData> Speech::GetVoices() const
    {
        if (_engine) return _engine->GetVoices(true);
        return {};
    }

    std::string Speech::GetStatusMessage() const
    {
        auto ptr = _statusMessage.load(std::memory_order_acquire);
        return ptr ? *ptr : "";
    }

    Speech::SpeechState Speech::GetState() const
    {
        return _state.load(std::memory_order_acquire);
    }

    std::vector<std::string> Speech::GetModels() const
    {
        if (_engine) return _engine->GetModels();
        return {};
    }

    std::string Speech::GetCurrentModel() const
    {
        if (_engine) return _engine->GetCurrentModel();
        return {};
    }

    EngineType Speech::GetCurrentEngine() const
    {
        if (_engine) return _engine->GetEngineType();
        return EngineType::None;
    }

    bool Speech::SwitchEngine(EngineType newEngine, std::string_view model)
    {
        Stop(true);

        SetStatusMessage("Swapping Engines...");
        _engine = nullptr;

        try
        {
            _engine = CreateEngine(newEngine, _rootFilePath, model, {{"", ""}});
            return true;
        }
        catch (const std::exception& e)
        {
            Log<LogType::Critical>("Failed to initialize Speech engine ", e.what());
        }
        return false;
    }

    bool Speech::SwitchModel(std::string_view newModel)
    {
        Stop(true);

        SetStatusMessage("Swapping Models...");

        try
        {
            if (!_engine || !_engine->IsFeatureSupported("models")) return false;

            return _engine->SwitchModel(newModel);
        }
        catch (const std::exception& e)
        {
            Log<LogType::Critical>("Failed to initialize Speech engine ", e.what());
        }
        return false;
    }

    std::vector<std::string> Speech::GetSupportedFeatures() const
    {
        if (_engine) return _engine->GetSupportedFeatures();
        return {};
    }

    float Speech::GetBufferedAudioDuration()
    {
        if (!_initialized || !_audioEngine) return 0.f;

        return _audioEngine->GetBufferedAudioDuration();
    }

    float Speech::EstimateTextDuration(std::string_view text, float speed) const
    {
        if (text.empty()) return 0.0f;

        // Average reading speed is roughly 15 characters per second
        float baseDuration = static_cast<float>(text.length()) / 8.0f;
        float actualSpeed = (speed > 0.1f) ? speed : 1.0f;

        return baseDuration / actualSpeed;
    }

    float Speech::GetTotalEstimatedDuration()
    {
        float totalSeconds = GetBufferedAudioDuration();
        if (_worker) totalSeconds += _worker->GetActiveTaskEstimatedSeconds();

        return totalSeconds;
    }

    float Speech::CalculateTaskDuration(const SpeechTask& task) const
    {
        float totalSeconds = 0.0f;
        std::vector<SpeechSegment> segments;
        SpeechSegment::Serialize<SerializeMode::Read>(task.data, segments);

        if (task.type == TaskType::TextToSpeech)
        {
            for (const auto& segment : segments)
            {
                totalSeconds += EstimateTextDuration(segment.text, segment.speed);
                if (segment.delay > 0) totalSeconds += (segment.delay / 1000.0f);
            }
        }
        else if (task.type == TaskType::AudioFile)
        {
            for (const auto& segment : segments)
            {
                totalSeconds += _audioArchiveManager->GetPackedAudioDurationSeconds(segment.text);
                if (segment.delay > 0) totalSeconds += (segment.delay / 1000.0f);
            }
        }

        return totalSeconds;
    }

    ISpeechEngine* Speech::GetEngine() const
    {
        return _engine.get();
    }

    AudioPlaybackEngine* Speech::GetAudioEngine() const
    {
        return _audioEngine.get();
    }

    void Speech::SetState(SpeechState state)
    {
        _state.store(state, std::memory_order_release);
    }

    void Speech::SetStatusMessage(const std::string& message)
    {
        _statusMessage.store(std::make_shared<const std::string>(message), std::memory_order_release);
    }
} // VoiceAPI
