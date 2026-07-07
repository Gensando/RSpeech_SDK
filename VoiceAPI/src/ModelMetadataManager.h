#ifndef VOICEAPI_MODELMETADATAMANAGER_H
#define VOICEAPI_MODELMETADATAMANAGER_H

#include <vector>
#include <filesystem>

namespace VoiceAPI
{
    struct ModelMetadata;

    class ModelMetadataManager
    {
    public:
        ModelMetadataManager(const std::filesystem::path& baseFolder);

        ModelMetadataManager() = delete;
        ModelMetadataManager(const ModelMetadataManager& other) = delete;
        ModelMetadataManager(ModelMetadataManager&& other) noexcept = delete;
        ModelMetadataManager& operator=(const ModelMetadataManager& other) = delete;
        ModelMetadataManager& operator=(ModelMetadataManager&& other) noexcept = delete;

        [[nodiscard]] const std::vector<ModelMetadata>& GetMetadata() const;
        [[nodiscard]] bool HasModelOfType(std::string_view vapiModelType) const;

    private:
        std::vector<std::filesystem::path> FindAllModels(const std::filesystem::path& engineFolder);
        [[nodiscard]] std::vector<ModelMetadata> LoadMetadata(const std::filesystem::path& baseFolder);

        std::vector<ModelMetadata> _models;
    };
} // VoiceAPI

#endif //VOICEAPI_MODELMETADATAMANAGER_H
