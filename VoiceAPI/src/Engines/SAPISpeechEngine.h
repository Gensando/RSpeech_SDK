#ifndef VOICEAPI_SAPISPEECHENGINE_H
#define VOICEAPI_SAPISPEECHENGINE_H
#include "ISpeechEngine.h"
#include "pch.h"

namespace VoiceAPI
{
    class SAPISpeechEngine : public ISpeechEngine
    {
    public:
        SAPISpeechEngine(std::string_view rootFilepath, std::string_view model, EngineOptions options, const ModelMetadataManager& metaData);

        AudioData Synthesize(SpeechSegment segment, ProgressCallback progressCallback) override;

        void Abort() override;

        void SetOption(std::string_view key, std::string_view value) override;

        [[nodiscard]] std::vector<VoiceData> GetVoices(bool evaluate) override;
        [[nodiscard]] std::vector<std::string> GetModels() const override;
        [[nodiscard]] std::vector<std::string> GetSupportedFeatures() const override;
        [[nodiscard]] std::string GetCurrentModel() const override;
        [[nodiscard]] EngineType GetEngineType() const override;
        [[nodiscard]] bool SwitchModel(std::string_view newModel) override;

        ~SAPISpeechEngine() noexcept override;

    private:
        void EnsureInitialized();

        std::string ConvertToMSXml(const SpeechSegment& segment);

        ISpVoice* _voice = nullptr;
        bool _ownsCom = false;
        std::unordered_map<std::string, std::string> _voiceIdToEngineId;
        std::atomic<bool> _abortRequested{false};
    };
} // VoiceAPI

#endif //VOICEAPI_SAPISPEECHENGINE_H
