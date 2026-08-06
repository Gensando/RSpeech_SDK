#ifndef VOICEAPI_AUDIOPLAYBACKENGINE_H
#define VOICEAPI_AUDIOPLAYBACKENGINE_H

#include <string>
#include <atomic>
#include <functional>
#include <memory>

namespace VoiceAPI
{
    struct AudioData;
    class AudioArchiveManager;

    class AudioPlaybackEngine
    {
    public:
        static constexpr int TARGET_SAMPLE_RATE = 48000;
        static constexpr int TARGET_CHANNELS = 2;
        static constexpr int BYTES_PER_FRAME = TARGET_CHANNELS * sizeof(float); // 2 channels * 4 bytes = 8 bytes per frame

        AudioPlaybackEngine();
        ~AudioPlaybackEngine();

        AudioPlaybackEngine(const AudioPlaybackEngine& other) = delete;
        AudioPlaybackEngine(AudioPlaybackEngine&& other) noexcept = delete;
        AudioPlaybackEngine& operator=(const AudioPlaybackEngine& other) = delete;
        AudioPlaybackEngine& operator=(AudioPlaybackEngine&& other) noexcept = delete;

        bool Initialize() const;
        void Cleanup() const;

        void PushAudio(const AudioData& audioData, std::atomic<float>& activeTaskDuration, const std::function<bool()>& shouldBreak) const;
        void PushAudio(AudioData&& audioData, std::atomic<float>& activeTaskDuration, const std::function<bool()>& shouldBreak) const;

        void PushAudioFileToRingBuffer(const std::string& filepathOrId, AudioArchiveManager* archiveManager, const std::function<bool()>& shouldBreak);

        float GetBufferedAudioDuration() const;

        void SetVolume(float volume) const;

        void PrepareForNewAudio();
        void ResetRingBuffer();

        bool IsInitialized() const;
        bool IsPlaying() const;

    private:
        void WriteToRingBuffer(const std::byte* data, size_t numBytes, const std::function<bool()>& shouldBreak) const;
        template <typename T>
        void PushAudioImpl(T&& audioData, std::atomic<float>& activeTaskDuration, const std::function<bool()>& shouldBreak) const;

        struct Impl;
        std::unique_ptr<Impl> _impl;
    };
} // VoiceAPI

#endif //VOICEAPI_AUDIOPLAYBACKENGINE_H
