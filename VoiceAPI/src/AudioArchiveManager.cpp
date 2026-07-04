#include "AudioArchiveManager.h"
#include "Helpers.h"
#include "Logger.h"

#include <fstream>
#include <mutex>
#include <unordered_map>
#include <cstring>
#include <memory>

namespace VoiceAPI
{
    AudioArchiveManager::AudioArchiveManager(const std::filesystem::path& baseFolder)
    {
        Init(baseFolder);
    }

    bool AudioArchiveManager::LoadAudioArchive(const std::filesystem::path& packPath)
    {
        std::lock_guard lock(_bankMutex);

        const auto u8Path = packPath.generic_u8string();
        const auto u8PathView = std::string_view(reinterpret_cast<const char*>(u8Path.c_str()), u8Path.size());

        auto stream = std::make_unique<std::ifstream>(packPath, std::ios::binary);
        if (!stream->is_open())
        {
            Log<LogType::Warn>("Failed to open audio pack: ", u8PathView);
            return false;
        }

        char signature[4];
        stream->read(signature, 4);
        if (std::strncmp(signature, "RPCY", 4) != 0)
        {
            Log("Invalid RPCY signature bytes in pack.");
            return false;
        }

        uint16_t scriptVersion;
        stream->read(reinterpret_cast<char*>(&scriptVersion), sizeof(scriptVersion));

        if (scriptVersion != 1)
        {
            Log("Unsupported audio pack format version: " + std::to_string(scriptVersion));
            return false;
        }

        uint32_t packVersion;
        uint32_t fileCount;
        stream->read(reinterpret_cast<char*>(&packVersion), sizeof(packVersion));
        stream->read(reinterpret_cast<char*>(&fileCount), sizeof(fileCount));

        size_t currentStreamIndex = _bankStreams.size();

        for (uint32_t i = 0; i < fileCount; i++)
        {
            uint16_t nameLen;
            stream->read(reinterpret_cast<char*>(&nameLen), sizeof(nameLen));
            std::string name(nameLen, '\0');
            stream->read(name.data(), nameLen);

            uint16_t extLen;
            stream->read(reinterpret_cast<char*>(&extLen), sizeof(extLen));
            std::string ext(extLen, '\0');
            stream->read(ext.data(), extLen);

            uint64_t offset, size;
            uint32_t durationMs;
            stream->read(reinterpret_cast<char*>(&offset), sizeof(offset));
            stream->read(reinterpret_cast<char*>(&size), sizeof(size));
            stream->read(reinterpret_cast<char*>(&durationMs), sizeof(durationMs));

            _audioArchiveMap[name] = {ext, offset, size, durationMs, currentStreamIndex};
        }

        _bankStreams.push_back(std::move(stream));

        Log<LogType::Info>("Successfully loaded audio pack: ", u8PathView,
                                  " | Pack Version: ", std::to_string(packVersion),
                                  " | Files: ", std::to_string(fileCount));
        return true;
    }

    bool AudioArchiveManager::HasAudioInArchive(std::string_view id)
    {
        std::lock_guard lock(_bankMutex);
        Log("Trying to find archive audio with id: ", id);
        return _audioArchiveMap.contains(id);
    }

    bool AudioArchiveManager::GetPackedAudio(std::string_view id, std::vector<std::byte>& outBuffer)
    {
        std::lock_guard lock(_bankMutex);
        auto it = _audioArchiveMap.find(id);
        if (it == _audioArchiveMap.end()) return false;

        auto& stream = _bankStreams[it->second.streamIndex];
        if (!stream->is_open()) return false;

        outBuffer.resize(it->second.size);
        stream->seekg(it->second.offset);
        stream->read(reinterpret_cast<char*>(outBuffer.data()), it->second.size);
        return true;
    }

    void AudioArchiveManager::CloseAudioArchive()
    {
        std::lock_guard lock(_bankMutex);
        _bankStreams.clear();
        _audioArchiveMap.clear();
    }

    float AudioArchiveManager::GetPackedAudioDurationSeconds(std::string_view id)
    {
        std::lock_guard lock(_bankMutex);
        auto it = _audioArchiveMap.find(id);
        if (it != _audioArchiveMap.end())
        {
            return static_cast<float>(it->second.durationMs) / 1000.0f;
        }
        return 0.0f;
    }

    void AudioArchiveManager::Init(const std::filesystem::path& baseFolder)
    {
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(baseFolder / "data", ec))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".rpcy")
            {
                LoadAudioArchive(entry);
            }
        }

        if (ec)
        {
            Log<LogType::Warn>("Error loading audio arhives ", ec.message());
        }
    }
}
