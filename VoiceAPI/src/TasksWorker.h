#ifndef VOICEAPI_TASKSWORKER_H
#define VOICEAPI_TASKSWORKER_H

#include "Speech.h"
#include "SPSCQueueProxy.h"
#include <thread>
#include <atomic>
#include <mutex>
#include <functional>

namespace VoiceAPI
{
    class TasksWorker
    {
    public:
        explicit TasksWorker(Speech& speech);
        ~TasksWorker() noexcept;

        void PushTask(SpeechTask&& task);
        void Drip();

        void Stop(bool isBlocking = false);
        void ClearQueue();

        void SetSpeechCompleteCallback(SpeechCompleteCallback cb);
        float GetActiveTaskEstimatedSeconds() const;

        bool HasSpillover() const;

    private:
        void ThreadWork(std::stop_token stoken);

        template <TaskType T> requires IsTTSTask<T>
        void ProcessTask(const SpeechTask& task, const std::stop_token& stoken);

        template <TaskType T> requires IsAudioFileTask<T>
        void ProcessTask(const SpeechTask& task, const std::stop_token& stoken);

        template <TaskType T> requires IsSetOptionTask<T>
        void ProcessTask(const SpeechTask& task, const std::stop_token& stoken);

        [[nodiscard]] bool ShouldBreak(uint32_t taskGeneration, const std::stop_token& stoken) const;

    private:
        Speech& _speech;

        SPSCQueueProxy<SpeechTask, 8> _queueProxy;

        std::jthread _thread;

        std::atomic<uint32_t> _taskGeneration{0};
        std::atomic<float> _activeTaskEstimatedSeconds{0.0f};
        std::atomic<bool> _stopped{false};

        SpeechCompleteCallback _speechCompleteCallback;
        mutable std::mutex _callbackMutex;
    };
} // VoiceAPI

#endif //VOICEAPI_TASKSWORKER_H
