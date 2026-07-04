#ifndef VOICEAPI_SHERPASPEECHENGINE_H
#define VOICEAPI_SHERPASPEECHENGINE_H

#include "ISpeechEngine.h"
#include "sherpa-onnx/c-api/cxx-api.h"
#include <vector>
#include <string>
#include <memory>

namespace VoiceAPI
{
    enum class SherpaModelType
    {
        None,
        Vits,
        Kokoro,
        Piper,
        PiperEnsemble,
        Pocket,
        Kitten,
        Matcha,
        Supertonic
    };

    template <SherpaModelType T> concept IsVits = (T == SherpaModelType::Vits);
    template <SherpaModelType T> concept IsKokoro = (T == SherpaModelType::Kokoro);
    template <SherpaModelType T> concept IsPiper = (T == SherpaModelType::Piper);
    template <SherpaModelType T> concept IsPocket = (T == SherpaModelType::Pocket);
    template <SherpaModelType T> concept IsKitten = (T == SherpaModelType::Kitten);
    template <SherpaModelType T> concept IsMatcha = (T == SherpaModelType::Matcha);
    template <SherpaModelType T> concept IsSupertonic = (T == SherpaModelType::Supertonic);
    template <SherpaModelType T> concept IsPiperEnsemble = (T == SherpaModelType::PiperEnsemble);

    class SherpaSpeechEngine : public ISpeechEngine
    {
    public:
        SherpaSpeechEngine(std::string_view rootFilepath, std::string_view model, EngineOptions options, const ModelMetadataManager& metaData);

        AudioData Synthesize(SpeechSegment segment, ProgressCallback progressCallback) override;

        void SwitchModel(SherpaModelType newModel);

        void SetOption(std::string_view key, std::string_view value) override;

        [[nodiscard]] std::vector<VoiceData> GetVoices(bool evaluate) override;
        [[nodiscard]] std::vector<std::string> GetModels() const override;
        [[nodiscard]] std::vector<std::string> GetSupportedFeatures() const override;
        [[nodiscard]] std::string GetCurrentModel() const override;
        [[nodiscard]] EngineType GetEngineType() const override;
        [[nodiscard]] bool SwitchModel(std::string_view newModel) override;

        ~SherpaSpeechEngine() noexcept override;

    private:

        void DestroyModel();
        void PopulateVoiceCache();

        template <SherpaModelType Model> requires IsVits<Model>
        void InitModel();

        template <SherpaModelType Model> requires IsKokoro<Model>
        void InitModel();

        template <SherpaModelType Model> requires IsPiper<Model>
        void InitModel();

        template <SherpaModelType Model> requires IsPocket<Model>
        void InitModel();

        template <SherpaModelType Model> requires IsKitten<Model>
        void InitModel();

        template <SherpaModelType Model> requires IsMatcha<Model>
        void InitModel();

        template <SherpaModelType Model> requires IsSupertonic<Model>
        void InitModel();

        template <SherpaModelType Model> requires IsPiperEnsemble<Model>
        void InitModel();

        [[nodiscard]] std::string GetLexiconsString(std::string_view modelFolder) const;

    private:
        std::vector<std::unique_ptr<sherpa_onnx::cxx::OfflineTts>> _offlineTtsPool;
        std::vector<VoiceData> _cachedVoices;
        std::unordered_map<std::string, int> _voiceIdToEngineId;

        std::unordered_map<int, int> _ensembleInternalSpeakerMap;
        std::unordered_map<int, size_t> _ensemblePoolIndexMap;

        SherpaModelType _currentModel = SherpaModelType::None;
        int _currentVoiceId = 0;
        float _currentSpeed = 1.0f;
    };
} // VoiceAPI

#endif //VOICEAPI_SHERPASPEECHENGINE_H