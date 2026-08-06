#ifndef VOICEAPI_SPEECH_H
#define VOICEAPI_SPEECH_H

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <atomic>
#include <unordered_map>

namespace VoiceAPI
{
    class ISpeechEngine;
    class AudioArchiveManager;
    class ModelMetadataManager;
    class AudioPlaybackEngine;
    class TasksWorker;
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
        std::string key; // optional used for SetOption tasks
        uint32_t generation = 0;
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
        bool HasSpilloverTasks() const;
        void DripTasks();
        void ClearQueue();

        void SetVolume(float volume);
        void SetOption(std::string_view key, std::string_view value);
        void SetSpeechCompleteCallback(SpeechCompleteCallback cb);

        void Stop(bool isBlocking = false);
        void Destroy();

        [[nodiscard]] static bool IsInitialized();
        [[nodiscard]] std::vector<VoiceData> GetVoices() const;
        [[nodiscard]] std::vector<std::string> GetModels() const;
        [[nodiscard]] std::vector<std::string> GetSupportedFeatures() const;
        [[nodiscard]] std::string GetCurrentModel() const;
        [[nodiscard]] EngineType GetCurrentEngine() const;
        [[nodiscard]] std::string GetStatusMessage() const;
        [[nodiscard]] SpeechState GetState() const;
        [[nodiscard]] float GetTotalEstimatedDuration();

        ISpeechEngine* GetEngine() const;
        AudioPlaybackEngine* GetAudioEngine() const;

        void SetState(SpeechState state);
        void SetStatusMessage(const std::string& message);
        float CalculateTaskDuration(const SpeechTask& task) const;

        Speech() = delete;
        ~Speech() noexcept = default;
        Speech(const Speech& other) = delete;
        Speech(Speech&& other) noexcept = delete;
        Speech& operator=(const Speech& other) = delete;
        Speech& operator=(Speech&& other) noexcept = delete;

    private:
        Speech(std::string_view rootFilepath, EngineType engine, std::string_view model);

        void Cleanup();

        std::unique_ptr<ISpeechEngine> CreateEngine(EngineType type, std::string_view rootFilepath, std::string_view model, EngineOptions options);

        float GetBufferedAudioDuration();
        float EstimateTextDuration(std::string_view text, float speed) const;

    private:
        std::unique_ptr<AudioArchiveManager> _audioArchiveManager;
        std::unique_ptr<ModelMetadataManager> _modelsMetadataManager;
        std::unique_ptr<AudioPlaybackEngine> _audioEngine;
        std::unique_ptr<ISpeechEngine> _engine;

        std::unique_ptr<TasksWorker> _worker;

        std::string _rootFilePath;

        std::atomic<SpeechState> _state{SpeechState::Uninitialized};
        std::atomic<std::shared_ptr<const std::string>> _statusMessage;
        std::atomic<bool> _initialized{false};
    };
} // VoiceAPI

#endif //VOICEAPI_SPEECH_H
