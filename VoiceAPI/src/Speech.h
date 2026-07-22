#ifndef VOICEAPI_SPEECH_H
#define VOICEAPI_SPEECH_H

#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <list>
#include <string>
#include <thread>
#include <vector>
#include <condition_variable>
#include <atomic>

namespace VoiceAPI
{
    class ISpeechEngine;
    class AudioArchiveManager;
    class ModelMetadataManager;
    class AudioPlaybackEngine;
    struct AudioData;
    struct VoiceData;
    enum class EngineType;

    enum class TaskType
    {
        TextToSpeech,
        AudioFile,
        ChangeEngine,
        SetOption
    };

    template <TaskType T> concept IsTTSTask = (T == TaskType::TextToSpeech);
    template <TaskType T> concept IsAudioFileTask = (T == TaskType::AudioFile);
    template <TaskType T> concept IsChangeEngineTask = (T == TaskType::ChangeEngine);
    template <TaskType T> concept IsSetOptionTask = (T == TaskType::SetOption);

    struct SpeechTask
    {
        TaskType type;
        std::string data;
        EngineType targetEngine;
        std::string key; // optional used for SetOption tasks
        std::unordered_map<std::string, std::string> options; // optional used for ChangeEngine to set default options
    };

    using EngineOptions = const std::unordered_map<std::string, std::string>&;
    using SpeechCompleteCallback = std::function<void()>;

    class Speech
    {
    public:
        enum class SpeechState
        {
            Uninitialized,
            Ready,
            Speaking,
            Terminated,
            Error,
            Stopped
        };

        static bool Initialize(std::string_view rootFilepath, EngineType engine, std::string_view model);
        static Speech* Get();
        const std::unique_ptr<AudioArchiveManager>& GetAudioArchiveManager();

        bool SwitchEngine(EngineType newEngine, std::string_view model);
        bool SwitchModel(std::string_view newModel);

        void QueueTask(SpeechTask task);
        void SetVolume(float volume);
        void SetOption(std::string_view key, std::string_view value);
        void SetSpeechCompleteCallback(SpeechCompleteCallback cb);
        void ClearQueue();
        void Stop(bool isBlocking = false);
        void Destroy();

        [[nodiscard]] static bool IsInitialized();
        [[nodiscard]] std::vector<VoiceData> GetVoices();
        [[nodiscard]] std::vector<std::string> GetModels();
        [[nodiscard]] std::vector<std::string> GetSupportedFeatures();
        [[nodiscard]] std::string GetCurrentModel();
        [[nodiscard]] EngineType GetCurrentEngine();
        [[nodiscard]] const std::string& GetStatusMessage() const;
        [[nodiscard]] SpeechState GetState() const;
        [[nodiscard]] float GetTotalEstimatedDuration();

        ~Speech();

        Speech() = delete;
        Speech(const Speech& other) = delete;
        Speech(Speech&& other) noexcept = delete;
        Speech& operator=(const Speech& other) = delete;
        Speech& operator=(Speech&& other) noexcept = delete;

    private:
        Speech(std::string_view rootFilepath, EngineType engine, std::string_view model);

        void ThreadWork(std::stop_token stoken);

        template <TaskType T> requires IsTTSTask<T>
        void ProcessTask(const SpeechTask& task, const std::stop_token& stoken);

        template <TaskType T> requires IsAudioFileTask<T>
        void ProcessTask(const SpeechTask& task, const std::stop_token& stoken);

        template <TaskType T> requires IsSetOptionTask<T>
        void ProcessTask(const SpeechTask& task, const std::stop_token& stoken);

        void Cleanup();

        std::unique_ptr<ISpeechEngine> CreateEngine(EngineType type, std::string_view rootFilepath, std::string_view mode, EngineOptions options);

        float GetBufferedAudioDuration();
        float EstimateTextDuration(std::string_view text, float speed) const;
        float CalculateTaskDuration(const SpeechTask& task) const;

        [[nodiscard]] bool ShouldBreak(uint32_t taskGeneration, const std::stop_token& stoken) const;

    private:
        std::unique_ptr<AudioArchiveManager> _audioArchiveManager;
        std::unique_ptr<ModelMetadataManager> _modelsMetadataManager;
        std::unique_ptr<AudioPlaybackEngine> _audioEngine;

        std::unique_ptr<std::jthread> _thread;
        std::list<SpeechTask> _tasks;
        mutable std::mutex _mutex;
        SpeechCompleteCallback _speechCompleteCallback;

        std::string _statusMessage;
        std::string _rootFilePath;

        std::unique_ptr<ISpeechEngine> _engine;

        std::atomic<uint32_t> _taskGeneration{0};
        std::atomic<SpeechState> _state{SpeechState::Uninitialized};
        std::atomic<float> _activeTaskEstimatedSeconds{0.0f};
        std::atomic<bool> _initialized{false};
        std::atomic<bool> _stopped{false};

        std::condition_variable_any _cv;
    };
} // VoiceAPI

#endif //VOICEAPI_SPEECH_H
