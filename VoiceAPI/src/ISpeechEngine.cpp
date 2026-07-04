#include "ISpeechEngine.h"
#include "ModelMetadataManager.h"

namespace VoiceAPI
{
    bool ISpeechEngine::ValidateSegment(const SpeechSegment& segment) const
    {
        bool result = true;
        result = result && !segment.text.empty();
        return result;
    }

    bool ISpeechEngine::IsFeatureSupported(std::string_view feature) const
    {
        auto features = GetSupportedFeatures();
        auto it = std::ranges::find_if(features, [feature](const auto& elem) { return elem == feature; });
        return it != features.end();
    }

    ISpeechEngine::ISpeechEngine(std::string_view rootFilepath, std::string_view model, EngineOptions options, const ModelMetadataManager& metaData) : _rootFilepath(rootFilepath),
                                                                                                                                                       _model(model),
                                                                                                                                                       _modelsMetadata(metaData)
    {
    }
} // VoiceAPI
