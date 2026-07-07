#ifndef VOICEAPI_MODELMETADATA_H
#define VOICEAPI_MODELMETADATA_H

#include <unordered_map>
#include <string>
#include <vector>
#include <filesystem>
#include <string_view>
#include <utility>
#include <unordered_set>

namespace VoiceAPI
{
    struct ModelMetadata
    {
        std::string name;

        std::string modelType;
        std::string VAPIModelType;
        std::string modelFolder;
        std::string modelFilename;
        std::string modelBasePath;

        std::string language; // Contains primary language code, e.g. "en-us" or "multi"

        std::string modelUrl;
        std::string comment;

        std::unordered_set<std::string> supportedLanguages; // Contains strictly language codes
        std::vector<int> styleDim;
        std::vector<std::string> speakerNames;
        std::unordered_map<std::string, int> speakerToId;
        std::unordered_map<int, std::string> idToSpeaker;
        std::unordered_map<int, std::string> idToDisplayName;
        std::unordered_map<int, std::string> idToLanguage;

        int version{0};
        int sampleRate{0};
        int numSpeakers{0};

        bool isMultiLang{false};
        bool hasEspeak{false};

        std::string rawLanguage; // Temporary for parsing
        std::string rawVoice; // Temporary for parsing

        [[nodiscard]] bool IsLanguageSupported(std::string_view langCode) const;
        [[nodiscard]] static std::string GetLanguage(std::string_view langCode);
        [[nodiscard]] std::vector<std::pair<int, std::string>> GetSpeakersByLanguage(std::string_view langCode) const;

        void Print() const;
        void TryParseMeta(const std::unordered_map<std::string, std::string>& meta);
        void PostProcess();

    private:
        void TryParseKeyValue(std::string_view key, std::string_view value);


        static const std::unordered_map<std::string, std::string> _languageCodes;
        static const std::unordered_map<char, std::string> _speakerPrefixToLanguageCode;
    };
} // VoiceAPI

#endif //VOICEAPI_MODELMETADATA_H
