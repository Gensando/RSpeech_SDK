#include "Speech.h"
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
        _stopped = false;

        _thread = std::make_unique<std::jthread>([this](std::stop_token stoken)
        {
            ThreadWork(std::move(stoken));
        });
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

    Speech::~Speech()
    {
        // Destroy();
    }

    void Speech::SetSpeechCompleteCallback(SpeechCompleteCallback cb)
    {
        std::lock_guard lock(_mutex);
        _speechCompleteCallback = std::move(cb);
    }

    void Speech::ThreadWork(std::stop_token stoken)
    {
        Log("Entering ThreadWork");
        while (!stoken.stop_requested())
        {
            SpeechTask task{};

            {
                std::unique_lock lock(_mutex);
                Log("Getting Tasks");
                _state = SpeechState::Ready;
                _statusMessage = "Ready";

                _cv.wait(lock, stoken, [this] { return !_tasks.empty(); });

                if (stoken.stop_requested()) break;

                Log("Found available task proceeding...");

                task = std::move(_tasks.front());
                _tasks.pop_front();

                _activeTaskEstimatedSeconds.store(CalculateTaskDuration(task));

                _stopped = false;
                _state = SpeechState::Speaking;
            }

            switch (task.type)
            {
            case TaskType::TextToSpeech: ProcessTask<TaskType::TextToSpeech>(task, stoken);
                break;
            case TaskType::AudioFile: ProcessTask<TaskType::AudioFile>(task, stoken);
                break;
            case TaskType::SetOption: ProcessTask<TaskType::SetOption>(task, stoken);
                break;
            default: continue;
            }
            Log("Task processed");

            _activeTaskEstimatedSeconds.store(0.0f);

            while (_audioEngine && _audioEngine->IsPlaying()
                && !stoken.stop_requested()
                && !_stopped)
            {
                std::this_thread::sleep_for(2ms);
            }

            if (!stoken.stop_requested() && !_stopped && (task.type == TaskType::AudioFile || task.type == TaskType::TextToSpeech))
            {
                Log("Trying to call callback...");
                SpeechCompleteCallback cb = nullptr;
                {
                    std::lock_guard lock(_mutex);
                    cb = _speechCompleteCallback;
                }
                if (cb) cb();
            }

            {
                Log("Speech is ready...");
                std::lock_guard lock(_mutex);
                _state = SpeechState::Ready;
                _statusMessage = "Ready";
            }
        }
        Log("Exiting ThreadWork");
    }

    // Single unified cancellation check
    bool Speech::ShouldBreak(uint32_t taskGeneration, const std::stop_token& stoken) const
    {
        return stoken.stop_requested() || _stopped.load() || (_taskGeneration.load() != taskGeneration);
    }

    void Speech::Stop(bool isBlocking)
    {
        {
            std::lock_guard lock(_mutex);
            _tasks.clear();
            _stopped = true;
            ++_taskGeneration; // Invalidate current background processing
            if (_audioEngine) _audioEngine->ResetRingBuffer();
        }

        if (_engine) _engine->Abort();

        if (isBlocking)
        {
            while (_state.load() == SpeechState::Speaking)
            {
                std::this_thread::sleep_for(2ms);
            }
        }
    }

    void Speech::Destroy()
    {
        _initialized = false;

        if (_thread)
        {
            _thread->request_stop();

            if (_thread->joinable())
            {
                _thread->join();
                Log("Worker thread joined");
            }
            _thread = nullptr;
        }

        Cleanup();
        Log("Everything cleaned");
    }

    void Speech::QueueTask(SpeechTask task)
    {
        {
            std::lock_guard lock(_mutex);
            _tasks.push_back(std::move(task));
        }
        _cv.notify_one();
    }

    void Speech::Cleanup()
    {
        if (_audioEngine)
        {
            _audioEngine->Cleanup();
        }
    }

    template <TaskType T> requires IsTTSTask<T>
    void Speech::ProcessTask(const SpeechTask& task, const std::stop_token& stoken)
    {
        {
            std::lock_guard lock(_mutex);
            _statusMessage = "TTS: " + task.data;
        }

        if (!_engine)
        {
            Log<LogType::Warn>("TTS Engine is disabled/None. Skipping synthesis.");
            return;
        }

        if (_audioEngine)
        {
            _audioEngine->PrepareForNewAudio();
        }

        std::vector<SpeechSegment> segments;
        SpeechSegment::Serialize<SerializeMode::Read>(task.data, segments);

        bool isFirst = true;
        uint32_t currentGeneration = _taskGeneration.load(); // Bind the task to the current generation

        for (auto& speechSegment : segments)
        {
            if (ShouldBreak(currentGeneration, stoken)) break;

            SetVolume(speechSegment.volume);

            int currentDelayMs = 0;
            if (!isFirst)
            {
                currentDelayMs = speechSegment.delay;
            }
            isFirst = false;

            Log("Synthesizing speech");
            Log(speechSegment.text);
            Log(speechSegment.speaker);
            Log(std::to_string(speechSegment.speed));
            Log(std::to_string(speechSegment.pitch));
            Log(std::to_string(speechSegment.volume));
            Log(std::to_string(speechSegment.delay));

            _engine->Synthesize(std::move(speechSegment), [this, currentGeneration, stoken](auto&& audioData)
            {
                Log("Synthesize callback");
                if (ShouldBreak(currentGeneration, stoken)) return 0;
                if (audioData.pcmData.empty()) return 1;

                if (_audioEngine)
                {
                    auto shouldBreak = [this, currentGeneration, &stoken]() { return ShouldBreak(currentGeneration, stoken); };
                    _audioEngine->PushAudio(audioData, _activeTaskEstimatedSeconds, shouldBreak);
                }

                if (ShouldBreak(currentGeneration, stoken)) return 0;

                return 1;
            });

            if (currentDelayMs > 0 && !ShouldBreak(currentGeneration, stoken))
            {
                AudioData silence;
                silence.sampleRate = AudioPlaybackEngine::TARGET_SAMPLE_RATE;
                silence.channels = AudioPlaybackEngine::TARGET_CHANNELS;

                auto samples = static_cast<size_t>((currentDelayMs / 1000.0) * silence.sampleRate * silence.channels);

                silence.pcmData.assign(samples, 0.0f);

                if (_audioEngine)
                {
                    auto shouldBreak = [this, currentGeneration, &stoken]() { return ShouldBreak(currentGeneration, stoken); };
                    _audioEngine->PushAudio(silence, _activeTaskEstimatedSeconds, shouldBreak);
                }
            }
        }
        Log("Finished synthesizing speech");
    }

    template <TaskType T> requires IsAudioFileTask<T>
    void Speech::ProcessTask(const SpeechTask& task, const std::stop_token& stoken)
    {
        {
            std::lock_guard lock(_mutex);
            _statusMessage = "VO: " + task.data;
        }

        // Speech segments are used for audio files as there is no difference in metadata as of right now
        // File path is parsed into segment.text field
        std::vector<SpeechSegment> segments;
        SpeechSegment::Serialize<SerializeMode::Read>(task.data, segments);
        Log(task.data);

        uint32_t currentGeneration = _taskGeneration.load();

        if (_audioEngine)
        {
            _audioEngine->PrepareForNewAudio();
        }

        for (const auto& speechSegment : segments)
        {
            if (ShouldBreak(currentGeneration, stoken)) break;

            SetVolume(speechSegment.volume);
            Log(speechSegment.text);

            if (_audioEngine)
            {
                auto shouldBreak = [this, currentGeneration, &stoken]() { return ShouldBreak(currentGeneration, stoken); };
                _audioEngine->PushAudioFileToRingBuffer(speechSegment.text, _audioArchiveManager.get(), shouldBreak);
            }
        }
    }

    template <TaskType T> requires IsSetOptionTask<T>
    void Speech::ProcessTask(const SpeechTask& task, const std::stop_token& stoken)
    {
        {
            std::lock_guard lock(_mutex);
            _statusMessage = "Setting option: " + task.key;
        }

        if (_engine)
        {
            _engine->SetOption(task.key, task.data);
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
        std::lock_guard lock(_mutex);

        if (volume > 1.0f)
            volume = std::min<float>(1.0f, volume / 100.f);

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

        std::lock_guard lock(_mutex);
        _tasks.push_back({
            .type = TaskType::SetOption,
            .data = std::string(value),
            .targetEngine = EngineType::None /* not used in SetOption task */,
            .key = std::string(key),
            .options{}
        });
    }

    void Speech::ClearQueue()
    {
        std::lock_guard lock(_mutex);
        _tasks.clear();
    }

    std::vector<VoiceData> Speech::GetVoices()
    {
        std::lock_guard lock(_mutex);
        if (_engine) return _engine->GetVoices(true);
        static std::vector<VoiceData> emptyVoices;
        return emptyVoices;
    }

    const std::string& Speech::GetStatusMessage() const
    {
        std::lock_guard lock(_mutex);
        return _statusMessage;
    }

    Speech::SpeechState Speech::GetState() const
    {
        return _state.load();
    }

    std::vector<std::string> Speech::GetModels()
    {
        std::lock_guard lock(_mutex);
        if (_engine) return _engine->GetModels();
        return {};
    }

    std::string Speech::GetCurrentModel()
    {
        std::lock_guard lock(_mutex);
        if (_engine) return _engine->GetCurrentModel();
        return {};
    }

    EngineType Speech::GetCurrentEngine()
    {
        std::lock_guard lock(_mutex);
        if (_engine) return _engine->GetEngineType();
        return EngineType::None;
    }

    bool Speech::SwitchEngine(EngineType newEngine, std::string_view model)
    {
        Stop(true);

        std::lock_guard lock(_mutex);
        _statusMessage = "Swapping Engines...";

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
        Stop();

        std::lock_guard lock(_mutex);
        _statusMessage = "Swapping Models...";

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

    std::vector<std::string> Speech::GetSupportedFeatures()
    {
        std::lock_guard lock(_mutex);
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
        std::lock_guard lock(_mutex);

        float totalSeconds = GetBufferedAudioDuration() + _activeTaskEstimatedSeconds.load();

        for (const auto& task : _tasks)
        {
            totalSeconds += CalculateTaskDuration(task);
        }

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
} // VoiceAPI
