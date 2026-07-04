#ifndef VOICEAPI_AUDIOARCHIVE_H
#define VOICEAPI_AUDIOARCHIVE_H

#include "Helpers.h"

#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>
#include <unordered_map>
#include <mutex>

namespace VoiceAPI
{
    class AudioArchiveManager
    {
    public:
        AudioArchiveManager() = delete;
        AudioArchiveManager(const AudioArchiveManager& other) = delete;
        AudioArchiveManager& operator=(const AudioArchiveManager& other) = delete;
        AudioArchiveManager(AudioArchiveManager&& other) noexcept = delete;
        AudioArchiveManager& operator=(AudioArchiveManager&& other) noexcept = delete;

        AudioArchiveManager(const std::filesystem::path& baseFolder);

        bool HasAudioInArchive(std::string_view id);

        float GetPackedAudioDurationSeconds(std::string_view id);

        bool GetPackedAudio(std::string_view id, std::vector<std::byte>& outBuffer);

        void CloseAudioArchive();

    private:
        struct AudioOffsetData
        {
            std::string extension;
            uint64_t offset;
            uint64_t size;
            uint32_t durationMs;
            size_t streamIndex;
        };

    private:
        void Init(const std::filesystem::path& baseFolder);

        bool LoadAudioArchive(const std::filesystem::path& packPath);

    private:
        std::unordered_map<std::string, AudioOffsetData, string_hash, std::equal_to<>> _audioArchiveMap;
        std::vector<std::unique_ptr<std::ifstream>> _bankStreams;
        std::mutex _bankMutex;
    };
}

#endif // VOICEAPI_AUDIOARCHIVE_H
