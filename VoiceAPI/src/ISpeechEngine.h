#ifndef VOICEAPI_ISPEECHENGINE_H
#define VOICEAPI_ISPEECHENGINE_H
#include <functional>
#include <string>
#include <vector>
#include <filesystem>
#include "XMLUtils.h"
#include "Extra.h"

namespace VoiceAPI
{
    using EngineOptions = const std::unordered_map<std::string, std::string>&;
    using ProgressCallback = std::function<int(AudioData)>;

    class ModelMetadataManager;

    enum class EngineType : int
    {
        None = 0,
        SAPI = 1,
        Sherpa = 2,
    };

    class ISpeechEngine
    {
    public:
        virtual AudioData Synthesize(VoiceAPI::SpeechSegment segment, ProgressCallback progressCallback) = 0;
        virtual void Abort() {}

        ISpeechEngine(std::string_view rootFilepath, std::string_view model, EngineOptions options, const ModelMetadataManager& metaData);

        virtual ~ISpeechEngine() = default;

        virtual void SetOption(std::string_view key, std::string_view value) = 0;

        [[nodiscard]] virtual std::vector<VoiceData> GetVoices(bool evaluate) = 0;
        [[nodiscard]] virtual std::vector<std::string> GetModels() const = 0;
        [[nodiscard]] virtual std::vector<std::string> GetSupportedFeatures() const = 0;
        [[nodiscard]] virtual bool SwitchModel(std::string_view newModel) = 0;
        [[nodiscard]] virtual std::string GetCurrentModel() const = 0;
        [[nodiscard]] virtual EngineType GetEngineType() const = 0;
        [[nodiscard]] virtual bool IsFeatureSupported(std::string_view feature) const;

    protected:
        std::string _rootFilepath;
        std::string _model;
        const ModelMetadataManager& _modelsMetadata;

        [[nodiscard]] bool ValidateSegment(const VoiceAPI::SpeechSegment& segment) const;

        template <typename... Args> requires (IsString<Args> && ...)
        [[nodiscard]] std::optional<std::string> ValidatePaths(const Args&... args)
        {
            std::optional<std::string> missingPath;

            auto check = [&missingPath](const auto& path)
            {
                if (!std::filesystem::exists(path))
                {
                    missingPath = path;
                    return false;
                }
                return true;
            };

            (... && check(args));

            return missingPath;
        }
    };
} // VoiceAPI

#endif //VOICEAPI_ISPEECHENGINE_H
