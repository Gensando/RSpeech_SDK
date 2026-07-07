#include "ModelMetadata.h"
#include "Helpers.h"
#include "Logger.h"

namespace VoiceAPI
{
    // (ISO 639-1 / BCP 47)
    const std::unordered_map<std::string, std::string> ModelMetadata::_languageCodes = {
        {"en", "English"}, {"en-us", "American English"}, {"en-gb", "British English"},
        {"zh", "Chinese"}, {"zh-cn", "Mandarin Chinese"},
        {"ja", "Japanese"}, {"ja-jp", "Japanese"},
        {"fr", "French"}, {"fr-fr", "French"},
        {"es", "Spanish"}, {"es-es", "Spanish"},
        {"de", "German"}, {"de-de", "German"},
        {"it", "Italian"}, {"it-it", "Italian"},
        {"pt", "Portuguese"}, {"pt-br", "Brazilian Portuguese"},
        {"hi", "Hindi"}, {"hi-in", "Hindi"},
        {"ko", "Korean"}, {"ko-kr", "Korean"},
        {"ru", "Russian"}, {"ru-ru", "Russian"},
        {"ar", "Arabic"}, {"ar-sa", "Arabic"},
        {"nl", "Dutch"}, {"nl-nl", "Dutch"},
        {"tr", "Turkish"}, {"tr-tr", "Turkish"},
        {"pl", "Polish"}, {"pl-pl", "Polish"},
        {"sv", "Swedish"}, {"sv-se", "Swedish"},
        {"vi", "Vietnamese"}, {"vi-vn", "Vietnamese"},
        {"id", "Indonesian"}, {"id-id", "Indonesian"},
        {"th", "Thai"}, {"th-th", "Thai"},
        {"el", "Greek"}, {"el-gr", "Greek"},
        {"cs", "Czech"}, {"cs-cz", "Czech"},
        {"multi", "Multilingual"}
    };

    // Kokoro specific mappings based on the 1st character of speaker name mapped to Language Codes
    const std::unordered_map<char, std::string> ModelMetadata::_speakerPrefixToLanguageCode = {
        {'a', "en-us"},
        {'b', "en-gb"},
        {'e', "es"},
        {'f', "fr"},
        {'h', "hi"},
        {'i', "it"},
        {'j', "ja"},
        {'p', "pt-br"},
        {'z', "zh"}
    };

    void ModelMetadata::Print() const
    {
        Log("--- Model Metadata ---");
        Log("Name: " + name);
        Log("Model Type: " + modelType);
        Log("Version: " + std::to_string(version));
        Log("Language Code: " + language + " (" + GetLanguage(language) + ")");
        Log("Is Multi-Lang: " + std::string(isMultiLang ? "true" : "false"));
        Log("Has Espeak: " + std::string(hasEspeak ? "true" : "false"));

        std::string dims;
        for (size_t i = 0; i < styleDim.size(); ++i)
        {
            dims += std::to_string(styleDim[i]) + (i < styleDim.size() - 1 ? ", " : "");
        }
        Log("Style Dim: [" + dims + "]");

        Log("Sample Rate: " + std::to_string(sampleRate));
        Log("Num Speakers: " + std::to_string(numSpeakers));

        std::string langs;

        for (const auto& lang : supportedLanguages)
        {
            langs += lang + " (" + GetLanguage(lang) + "),";
        }

        Log("Supported Languages: [" + langs + "]");

        std::string spks;
        for (size_t i = 0; i < speakerNames.size(); ++i)
        {
            spks += speakerNames[i] + (i < speakerNames.size() - 1 ? ", " : "");
        }
        Log("Speaker Names: [" + spks + "]");
        Log("Model folder: ", modelFolder);
        Log("Model path: ", modelBasePath);
        Log("Model filename: ", modelFilename);

        Log("Model URL: " + modelUrl);
        Log("Comment: " + comment);
        Log("----------------------");
    }

    bool ModelMetadata::IsLanguageSupported(std::string_view langCode) const
    {
        return std::find(supportedLanguages.begin(), supportedLanguages.end(), langCode) != supportedLanguages.end();
    }

    std::string ModelMetadata::GetLanguage(std::string_view langCode)
    {
        auto code = ToLower(langCode);

        if (auto it = _languageCodes.find(code); it != _languageCodes.end())
        {
            return it->second;
        }
        return "Unknown";
    }

    std::vector<std::pair<int, std::string>> ModelMetadata::GetSpeakersByLanguage(std::string_view langCode) const
    {
        std::vector<std::pair<int, std::string>> result;
        for (const auto& [id, code] : idToLanguage)
        {
            if (code == langCode)
            {
                if (auto it = idToSpeaker.find(id); it != idToSpeaker.end())
                {
                    result.emplace_back(id, it->second);
                }
            }
        }
        return result;
    }

    void ModelMetadata::TryParseMeta(const std::unordered_map<std::string, std::string>& meta)
    {
        for (const auto& [key, value] : meta)
        {
            TryParseKeyValue(key, value);
        }
    }

    void ModelMetadata::PostProcess()
    {
        if (modelFolder.starts_with("piper_"))
        {
            VAPIModelType = "PiperEnsemble";
        }
        else if (modelFolder.starts_with("kokoro"))
        {
            VAPIModelType = "Kokoro";
        }

        std::string lowerLang = ToLower(rawLanguage);

        if (idToSpeaker.empty() && modelFolder.starts_with("piper_"))
        {
            idToSpeaker[0] = modelFolder;
        }

        isMultiLang = (lowerLang.find("multi-lang") != std::string::npos || lowerLang.find("multilingual") != std::string::npos);

        std::string lowerVoice = ToLower(rawVoice);
        if (!lowerVoice.empty())
        {
            language = lowerVoice;
        }
        else
        {
            language = lowerLang;
            for (const auto& [code, humanReadable] : _languageCodes)
            {
                if (ToLower(humanReadable) == lowerLang)
                {
                    language = code;
                    break;
                }
            }
        }


        if (isMultiLang)
        {
            language = "multi";
        }

        supportedLanguages.insert(language);

        for (const auto& [id, spk] : idToSpeaker)
        {
            std::string code = "unknown";
            if (!spk.empty())
            {
                char prefix = static_cast<char>(std::tolower(spk[0]));
                if (auto it = _speakerPrefixToLanguageCode.find(prefix); it != _speakerPrefixToLanguageCode.end())
                {
                    code = it->second;
                }
            }

            idToLanguage[id] = code;

            if (isMultiLang)
            {
                supportedLanguages.insert(code);
            }
        }

        for (const auto& [id, spk] : idToSpeaker)
        {
            std::string displayName = spk;

            if (modelFolder.starts_with("piper_"))
            {
                if (displayName.starts_with("piper_"))
                {
                    displayName = displayName.substr(6);
                }
            }
            else if (modelType == "kokoro" || modelFolder == "kokoro")
            {
                size_t underscorePos = displayName.find('_');
                // Strip prefixes like "af_" or "bf_" (usually length <= 3 before underscore)
                if (underscorePos != std::string::npos && underscorePos <= 3)
                {
                    displayName = displayName.substr(underscorePos + 1);
                }
            }

            if (!displayName.empty())
            {
                displayName[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(displayName[0])));
            }

            idToDisplayName[id] = displayName;
        }
    }

    void ModelMetadata::TryParseKeyValue(std::string_view key, std::string_view value)
    {
        if (key == "model_type") modelType = value;
        else if (key == "version")
        {
            version = ToNumber<decltype(version)>(value).value_or(0);
        }
        else if (key == "language") rawLanguage = value;
        else if (key == "voice") rawVoice = value;
        else if (key == "has_espeak") hasEspeak = (value == "1" || ToLower(value) == "true");
        else if (key == "sample_rate")
        {
            sampleRate = ToNumber<decltype(sampleRate)>(value).value_or(0);
        }
        else if (key == "n_speakers")
        {
            numSpeakers = ToNumber<decltype(numSpeakers)>(value).value_or(0);
        }
        else if (key == "speaker_names")
        {
            size_t start = 0;
            size_t end = value.find(',');
            while (end != std::string_view::npos)
            {
                speakerNames.emplace_back(value.substr(start, end - start));
                start = end + 1;
                end = value.find(',', start);
            }
            if (start < value.length())
            {
                speakerNames.emplace_back(value.substr(start));
            }
        }
        else if (key == "speaker2id")
        {
            size_t start = 0;
            size_t end = value.find(',');
            auto parsePair = [this](std::string_view pairStr)
            {
                size_t arrow = pairStr.find("->");
                if (arrow != std::string_view::npos)
                {
                    std::string_view spk = pairStr.substr(0, arrow);
                    std::string_view idStr = pairStr.substr(arrow + 2);
                    speakerToId[std::string(spk)] = ToNumber<decltype(speakerToId)::value_type::second_type>(idStr).value_or(0);
                }
            };

            while (end != std::string_view::npos)
            {
                parsePair(value.substr(start, end - start));
                start = end + 1;
                end = value.find(',', start);
            }
            if (start < value.length())
            {
                parsePair(value.substr(start));
            }
        }
        else if (key == "id2speaker")
        {
            size_t start = 0;
            size_t end = value.find(',');
            auto parsePair = [this](std::string_view pairStr)
            {
                size_t arrow = pairStr.find("->");
                if (arrow != std::string_view::npos)
                {
                    std::string_view idStr = pairStr.substr(0, arrow);
                    std::string_view spk = pairStr.substr(arrow + 2);
                    idToSpeaker[ToNumber<decltype(idToSpeaker)::key_type>(idStr).value_or(0)] = std::string(spk);
                }
            };

            while (end != std::string_view::npos)
            {
                parsePair(value.substr(start, end - start));
                start = end + 1;
                end = value.find(',', start);
            }
            if (start < value.length())
            {
                parsePair(value.substr(start));
            }
        }
        else if (key == "style_dim")
        {
            size_t start = 0;
            size_t end = value.find(',');
            while (end != std::string_view::npos)
            {
                styleDim.push_back(ToNumber<decltype(styleDim)::value_type>(value.substr(start, end - start)).value_or(0));
                start = end + 1;
                end = value.find(',', start);
            }
            if (start < value.length())
            {
                styleDim.push_back(ToNumber<decltype(styleDim)::value_type>(value.substr(start)).value_or(0));
            }
        }
        else if (key == "model_url") modelUrl = value;
        else if (key == "comment") comment = value;
    }
} // VoiceAPI
