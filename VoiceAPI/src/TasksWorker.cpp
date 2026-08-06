#include "TasksWorker.h"
#include "ISpeechEngine.h"
#include "AudioPlaybackEngine.h"
#include "AudioArchiveManager.h"
#include "Logger.h"
#include "ThreadAssertions.h"

using namespace std::literals::chrono_literals;

namespace VoiceAPI
{
    TasksWorker::TasksWorker(Speech& speech) : _speech(speech), _queueProxy()
    {
        _thread = std::jthread([this](std::stop_token stoken)
        {
            ThreadWork(std::move(stoken));
        });
    }

    TasksWorker::~TasksWorker()
    {
        _thread.request_stop();
        _queueProxy.Terminate();

        if (_thread.joinable())
        {
            _thread.join();
            Log("Worker thread joined");
        }
    }

    void TasksWorker::PushTask(SpeechTask&& task)
    {
        ASSERT_MAIN_THREAD();
        task.generation = _taskGeneration.load(std::memory_order_relaxed);
        _queueProxy.Push(std::move(task));
    }

    void TasksWorker::Drip()
    {
        ASSERT_MAIN_THREAD();
        _queueProxy.Drip();
    }

    bool TasksWorker::HasSpillover() const
    {
        ASSERT_MAIN_THREAD();
        return _queueProxy.HasSpillover();
    }

    void TasksWorker::Stop(bool isBlocking)
    {
        _stopped.store(true, std::memory_order_release);
        ++_taskGeneration;

        if (auto* audioEngine = _speech.GetAudioEngine())
        {
            audioEngine->ResetRingBuffer();
        }

        if (isBlocking)
        {
            while (_speech.GetState() == Speech::SpeechState::Speaking)
            {
                std::this_thread::sleep_for(2ms);
            }
        }
    }

    void TasksWorker::ClearQueue()
    {
        ASSERT_MAIN_THREAD();
        _queueProxy.Clear();
        ++_taskGeneration;
    }

    void TasksWorker::SetSpeechCompleteCallback(SpeechCompleteCallback cb)
    {
        std::lock_guard lock(_callbackMutex);
        _speechCompleteCallback = std::move(cb);
    }

    float TasksWorker::GetActiveTaskEstimatedSeconds() const
    {
        return _activeTaskEstimatedSeconds.load(std::memory_order_acquire);
    }

    bool TasksWorker::ShouldBreak(uint32_t taskGeneration, const std::stop_token& stoken) const
    {
        return stoken.stop_requested() ||
            _stopped.load(std::memory_order_acquire) ||
            (_taskGeneration.load(std::memory_order_acquire) != taskGeneration);
    }

    void TasksWorker::ThreadWork(std::stop_token stoken)
    {
        Log("Entering ThreadWork");

        while (!stoken.stop_requested())
        {
            auto taskOpt = _queueProxy.TryPop();

            if (!taskOpt)
            {
                if (stoken.stop_requested()) break;
                continue;
            }

            Log("Found available task proceeding...");

            SpeechTask& task = *taskOpt;

            if (task.generation != _taskGeneration.load(std::memory_order_acquire))
            {
                continue;
            }

            _speech.SetState(Speech::SpeechState::Speaking);
            _activeTaskEstimatedSeconds.store(_speech.CalculateTaskDuration(task), std::memory_order_release);
            _stopped.store(false, std::memory_order_release);

            switch (task.type)
            {
            case TaskType::TextToSpeech:
                ProcessTask<TaskType::TextToSpeech>(task, stoken);
                break;
            case TaskType::AudioFile:
                ProcessTask<TaskType::AudioFile>(task, stoken);
                break;
            case TaskType::SetOption:
                ProcessTask<TaskType::SetOption>(task, stoken);
                break;
            default: break;
            }

            Log("Task processed");

            _activeTaskEstimatedSeconds.store(0.0f, std::memory_order_release);

            auto* audioEngine = _speech.GetAudioEngine();
            while (audioEngine && audioEngine->IsPlaying() && !stoken.stop_requested() && !_stopped.load(std::memory_order_acquire))
            {
                std::this_thread::sleep_for(2ms);
            }

            if (!stoken.stop_requested() && !_stopped.load(std::memory_order_acquire) &&
                (task.type == TaskType::AudioFile || task.type == TaskType::TextToSpeech))
            {
                Log("Trying to call callback...");
                SpeechCompleteCallback cb = nullptr;
                {
                    std::lock_guard lock(_callbackMutex);
                    cb = _speechCompleteCallback;
                }
                if (cb) cb();
            }

            Log("Speech is ready...");
            _speech.SetState(Speech::SpeechState::Ready);
            _speech.SetStatusMessage("Ready");
        }
        Log("Exiting ThreadWork");
    }

    template <TaskType T> requires IsTTSTask<T>
    void TasksWorker::ProcessTask(const SpeechTask& task, const std::stop_token& stoken)
    {
        _speech.SetStatusMessage("TTS: " + task.data);

        auto* engine = _speech.GetEngine();
        auto* audioEngine = _speech.GetAudioEngine();

        if (!engine)
        {
            Log<LogType::Warn>("TTS Engine is disabled/None. Skipping synthesis.");
            return;
        }

        if (!audioEngine)
        {
            Log<LogType::Warn>("Audio Engine is disabled/None. Skipping synthesis.");
            return;
        }

        audioEngine->PrepareForNewAudio();

        std::vector<SpeechSegment> segments;
        SpeechSegment::Serialize<SerializeMode::Read>(task.data, segments);

        bool isFirst = true;
        uint32_t currentGeneration = task.generation; // Bind the task to the current generation

        for (auto& speechSegment : segments)
        {
            if (ShouldBreak(currentGeneration, stoken)) break;

            _speech.SetVolume(speechSegment.volume);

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

            engine->Synthesize(std::move(speechSegment), [this, currentGeneration, stoken, audioEngine](AudioData&& audioData)
            {
                Log("Synthesize callback");
                if (ShouldBreak(currentGeneration, stoken)) return 0;
                if (audioData.pcmData.empty()) return 1;

                auto shouldBreak = [this, currentGeneration, stoken]()
                {
                    return ShouldBreak(currentGeneration, stoken);
                };
                audioEngine->PushAudio(std::move(audioData), _activeTaskEstimatedSeconds, shouldBreak);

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

                auto shouldBreak = [this, currentGeneration, stoken]()
                {
                    return ShouldBreak(currentGeneration, stoken);
                };
                audioEngine->PushAudio(silence, _activeTaskEstimatedSeconds, shouldBreak);
            }
        }
        Log("Finished synthesizing speech");
    }

    template <TaskType T> requires IsAudioFileTask<T>
    void TasksWorker::ProcessTask(const SpeechTask& task, const std::stop_token& stoken)
    {
        _speech.SetStatusMessage("VO: " + task.data);

        // Speech segments are used for audio files as there is no difference in metadata as of right now
        // File path is parsed into segment.text field
        std::vector<SpeechSegment> segments;
        SpeechSegment::Serialize<SerializeMode::Read>(task.data, segments);
        Log(task.data);

        uint32_t currentGeneration = task.generation;
        auto* audioEngine = _speech.GetAudioEngine();

        if (!audioEngine)
        {
            return;
        }

        audioEngine->PrepareForNewAudio();

        for (const auto& speechSegment : segments)
        {
            if (ShouldBreak(currentGeneration, stoken)) break;

            _speech.SetVolume(speechSegment.volume);
            Log(speechSegment.text);

            auto shouldBreak = [this, currentGeneration, stoken]()
            {
                return ShouldBreak(currentGeneration, stoken);
            };
            audioEngine->PushAudioFileToRingBuffer(speechSegment.text, _speech.GetAudioArchiveManager().get(), shouldBreak);
        }
    }

    template <TaskType T> requires IsSetOptionTask<T>
    void TasksWorker::ProcessTask(const SpeechTask& task, const std::stop_token& stoken)
    {
        _speech.SetStatusMessage("Setting option: " + task.key);

        auto* engine = _speech.GetEngine();
        if (engine)
        {
            engine->SetOption(task.key, task.data);
        }
    }
} // VoiceAPI
