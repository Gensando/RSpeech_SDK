#include "SherpaSpeechEngine.h"
#include "ModelMetadataManager.h"
#include "ModelMetadata.h"

#include <charconv>
#include <stdexcept>
#include <iostream>
#ifdef VERBOSE
constexpr bool SHERPA_DEBUG = true;
#else
constexpr bool SHERPA_DEBUG = false;
#endif

#ifdef USE_CUDA
constexpr const char* SHERPA_PROVIDER = "cuda";
constexpr int SHERPA_THREADS = 1;
#elif defined(USE_DIRECTML)
constexpr const char* SHERPA_PROVIDER = "directml";
constexpr int SHERPA_THREADS = 1;
#else
constexpr const char* SHERPA_PROVIDER = "cpu";
constexpr int SHERPA_THREADS = 4;
#endif

namespace VoiceAPI
{
    SherpaSpeechEngine::SherpaSpeechEngine(std::string_view rootFilepath, std::string_view model, EngineOptions options, const ModelMetadataManager& metaData)
        : ISpeechEngine(rootFilepath, model, options, metaData)
    {
        for (const auto& [key, value] : options)
        {
            SherpaSpeechEngine::SetOption(key, value);
        }

        Log(_model);

        if (metaData.GetMetadata().empty()) throw std::runtime_error("Sherpa engine could not find any models");

        // Resetting model to first available in case player removed previously selected model.
        if (!metaData.HasModelOfType(_model))
        {
            _model = metaData.GetMetadata().front().VAPIModelType;
        }

        if (_model == "Piper") InitModel<SherpaModelType::Piper>();
        else if (_model == "PiperEnsemble") InitModel<SherpaModelType::PiperEnsemble>();
        else if (_model == "Vits") InitModel<SherpaModelType::Vits>();
        else if (_model == "Pocket") InitModel<SherpaModelType::Pocket>();
        else if (_model == "Kitten") InitModel<SherpaModelType::Kitten>();
        else if (_model == "Matcha") InitModel<SherpaModelType::Matcha>();
        else if (_model == "Supertonic") InitModel<SherpaModelType::Supertonic>();
        else
        {
            InitModel<SherpaModelType::Kokoro>();
        }
    }

    AudioData SherpaSpeechEngine::Synthesize(SpeechSegment segment, ProgressCallback progressCallback)
    {
        if (_offlineTtsPool.empty() || !ValidateSegment(segment)) return {};

        auto globalVoiceId = 0;

        if (auto elem = _voiceIdToEngineId.find(segment.speaker); elem != _voiceIdToEngineId.end())
        {
            globalVoiceId = elem->second;
        }

        size_t engineIndex = 0;
        int internalSpeakerId = globalVoiceId;

        if (_currentModel == SherpaModelType::PiperEnsemble)
        {
            if (_ensemblePoolIndexMap.contains(globalVoiceId))
            {
                engineIndex = _ensemblePoolIndexMap[globalVoiceId];
                internalSpeakerId = _ensembleInternalSpeakerMap[globalVoiceId];
            }
        }

        if (engineIndex >= _offlineTtsPool.size()) engineIndex = 0;

        auto& activeTts = _offlineTtsPool[engineIndex];

        if (!activeTts || !activeTts->Get()) return {};

        struct TtsContext
        {
            std::function<int(AudioData)> progressCallback;
            int32_t sampleRate;
        };

        TtsContext context{
            .progressCallback = progressCallback,
            .sampleRate = activeTts->SampleRate()
        };

        Log("Original audio sample rate: " + std::to_string(activeTts->SampleRate()));

        sherpa_onnx::cxx::OfflineTtsCallback callback = [](const float* samples,
                                                           int32_t num_samples, float progress,
                                                           void* arg) -> int32_t
        {
            const auto* cntxt = static_cast<TtsContext*>(arg);
            if (const auto cb = cntxt->progressCallback)
            {
                return (cb)({
                    .pcmData = std::vector<float>(samples, samples + num_samples),
                    .sampleRate = cntxt->sampleRate,
                    .channels = 1
                });
            }

            return 1;
        };

        Log("Internal sherpa voice id: " + std::to_string(internalSpeakerId));

        sherpa_onnx::cxx::GenerationConfig cfg{.silence_scale = 0.2f, .speed = segment.speed, .sid = internalSpeakerId};

        auto [samples, sample_rate] = activeTts->Generate(segment.text, cfg, callback, &context);

        return {samples, sample_rate, 1};
    }

    void SherpaSpeechEngine::SwitchModel(SherpaModelType newModel)
    {
        DestroyModel();

        switch (newModel)
        {
        case SherpaModelType::Vits:
            InitModel<SherpaModelType::Vits>();
            break;
        case SherpaModelType::Kokoro:
            InitModel<SherpaModelType::Kokoro>();
            break;
        case SherpaModelType::Piper:
            InitModel<SherpaModelType::Piper>();
            break;
        case SherpaModelType::PiperEnsemble:
            InitModel<SherpaModelType::PiperEnsemble>();
            break;
        case SherpaModelType::Pocket:
            InitModel<SherpaModelType::Pocket>();
            break;
        case SherpaModelType::Kitten:
            InitModel<SherpaModelType::Kitten>();
            break;
        case SherpaModelType::Matcha:
            InitModel<SherpaModelType::Matcha>();
            break;
        case SherpaModelType::Supertonic:
            InitModel<SherpaModelType::Supertonic>();
            break;
        default:
            throw std::invalid_argument("Unknown model type");
        }
    }

    void SherpaSpeechEngine::DestroyModel()
    {
        _offlineTtsPool.clear();
        _cachedVoices.clear();
        _ensembleInternalSpeakerMap.clear();
        _ensemblePoolIndexMap.clear();
    }

    template <SherpaModelType Model> requires IsKokoro<Model>
    void SherpaSpeechEngine::InitModel()
    {
        Log<LogType::Info>("Initializing Kokoro Model");
        _cachedVoices.clear();
        _offlineTtsPool.clear();

        auto it = std::ranges::find_if(_modelsMetadata.GetMetadata(), [](const ModelMetadata& meta)
        {
            return meta.modelType == "kokoro" && meta.modelFolder == "kokoro";
        });

        if (it == _modelsMetadata.GetMetadata().cend()) throw std::runtime_error("Kokoro metadata not found");

        const auto& meta = *it;
        std::string basePath = meta.modelBasePath + "/";

        sherpa_onnx::cxx::OfflineTtsConfig config;
        config.model.kokoro.model = basePath + meta.modelFilename;
        config.model.kokoro.voices = basePath + "voices.bin";
        config.model.kokoro.tokens = basePath + "tokens.txt";
        config.model.kokoro.data_dir = basePath + "espeak-ng-data/";
        config.model.kokoro.lexicon = GetLexiconsString(basePath);

        Log("Lexicons: ", config.model.kokoro.lexicon);

        // kokoro has a standing issue with DirectML, it is still not fixed on onnxruntime 1.24.4
#ifdef USE_DIRECTML
        config.model.num_threads = 4;
        config.model.provider = "cpu";
#else
        config.model.num_threads = SHERPA_THREADS;
        config.model.provider = SHERPA_PROVIDER;
#endif

        config.model.debug = SHERPA_DEBUG;

        std::string dictPath = basePath + "dict";
        if (std::filesystem::exists(dictPath))
        {
            config.model.kokoro.dict_dir = dictPath;
        }

        // For nexus mods their antivirus triggers to .bin files....
        if (!std::filesystem::exists(config.model.kokoro.voices))
        {
            config.model.kokoro.voices = basePath + "voices.txt";
        }

        if (auto invalidPath = ValidatePaths(config.model.kokoro.model, config.model.kokoro.tokens, config.model.kokoro.data_dir))
            throw std::runtime_error("Kokoro path validation failed: " + *invalidPath);

        auto tts = std::make_unique<sherpa_onnx::cxx::OfflineTts>(sherpa_onnx::cxx::OfflineTts::Create(config));
        if (!tts || !tts->Get()) throw std::runtime_error("Failed to initialize Kokoro model.");

        _offlineTtsPool.push_back(std::move(tts));
        _currentModel = Model;

        for (const auto& [id, speakerName] : meta.idToSpeaker)
        {
            std::string lang = "Unknown";
            if (auto langIt = meta.idToLanguage.find(id); langIt != meta.idToLanguage.end())
            {
                lang = meta.GetLanguage(langIt->second);
            }
            _cachedVoices.emplace_back(id, meta.idToDisplayName.at(id), lang);
        }

        for (const auto& element : _cachedVoices)
        {
            _voiceIdToEngineId[element.ID()] = element.engineID;
        }
    }

    template <SherpaModelType Model> requires IsPiper<Model>
    void SherpaSpeechEngine::InitModel()
    {
        sherpa_onnx::cxx::OfflineTtsConfig config;
        std::string basePath = _rootFilepath + "data/engines/sherpa/models/piper/";

        config.model.vits.model = basePath + "model.onnx";
        config.model.vits.tokens = basePath + "tokens.txt";
        config.model.vits.data_dir = basePath + "espeak-ng-data/";

        config.model.num_threads = SHERPA_THREADS;
        config.model.debug = SHERPA_DEBUG;
        config.model.provider = SHERPA_PROVIDER;

        auto tts = std::make_unique<sherpa_onnx::cxx::OfflineTts>(sherpa_onnx::cxx::OfflineTts::Create(config));
        if (!tts || !tts->Get()) throw std::runtime_error("Failed to initialize Piper model.");

        _offlineTtsPool.push_back(std::move(tts));
        _currentModel = Model;
        PopulateVoiceCache();
    }

    template <SherpaModelType Model> requires IsPiperEnsemble<Model>
    void SherpaSpeechEngine::InitModel()
    {
        Log<LogType::Info>("Initializing Piper Models");
        _cachedVoices.clear();
        _offlineTtsPool.clear();
        _ensembleInternalSpeakerMap.clear();
        _ensemblePoolIndexMap.clear();

        int engineIdCounter = 0;
        size_t poolIndex = 0;

        for (const auto& meta : _modelsMetadata.GetMetadata())
        {
            if (!meta.modelFolder.starts_with("piper_")) continue;
            if (meta.modelType != "vits") continue;

            std::string basePath = meta.modelBasePath + "/";

            sherpa_onnx::cxx::OfflineTtsConfig config;
            config.model.vits.model = basePath + meta.modelFilename;
            config.model.vits.tokens = basePath + "tokens.txt";
            config.model.vits.data_dir = basePath + "espeak-ng-data/";

            config.model.num_threads = SHERPA_THREADS;
            config.model.provider = SHERPA_PROVIDER;
            config.model.debug = SHERPA_DEBUG;


            if (ValidatePaths(config.model.vits.model, config.model.vits.tokens, config.model.vits.data_dir))
                continue;

            auto tts = std::make_unique<sherpa_onnx::cxx::OfflineTts>(sherpa_onnx::cxx::OfflineTts::Create(config));

            if (tts && tts->Get())
            {
                _offlineTtsPool.push_back(std::move(tts));

                int numSpeakers = meta.numSpeakers > 0 ? meta.numSpeakers : 1;
                std::string lang = meta.language.empty() ? "Unknown" : meta.GetLanguage(meta.language);

                for (int spkId = 0; spkId < numSpeakers; ++spkId)
                {
                    std::string niceName = "Unknown";

                    if (meta.idToDisplayName.contains(spkId))
                    {
                        niceName = meta.idToDisplayName.at(spkId);
                    }
                    else
                    {
                        std::string baseName = meta.idToDisplayName.contains(0) ? meta.idToDisplayName.at(0) : meta.modelFolder;
                        niceName = baseName + (numSpeakers > 1 ? " (Voice " + std::to_string(spkId) + ")" : "");
                    }

                    _cachedVoices.emplace_back(engineIdCounter, niceName, lang);

                    _ensembleInternalSpeakerMap[engineIdCounter] = spkId;
                    _ensemblePoolIndexMap[engineIdCounter] = poolIndex;

                    ++engineIdCounter;
                }

                ++poolIndex;
            }
        }

        if (_offlineTtsPool.empty()) throw std::runtime_error("Failed to initialize any Piper Ensemble models.");

        for (const auto& element : _cachedVoices)
        {
            _voiceIdToEngineId[element.ID()] = element.engineID;
        }
        Log("IsPiperEnsemble13");
        _currentModel = Model;
    }

    template <SherpaModelType Model> requires IsVits<Model>
    void SherpaSpeechEngine::InitModel()
    {
        sherpa_onnx::cxx::OfflineTtsConfig config;
        std::string basePath = _rootFilepath + "data/engines/sherpa/models/vits/";

        config.model.vits.model = basePath + "model.onnx";
        config.model.vits.tokens = basePath + "tokens.txt";
        config.model.vits.lexicon = basePath + "lexicon.txt";
        config.model.vits.data_dir = basePath + "espeak-ng-data/";

        config.model.num_threads = SHERPA_THREADS;
        config.model.debug = SHERPA_DEBUG;
        config.model.provider = SHERPA_PROVIDER;

        auto tts = std::make_unique<sherpa_onnx::cxx::OfflineTts>(sherpa_onnx::cxx::OfflineTts::Create(config));
        if (!tts || !tts->Get()) throw std::runtime_error("Failed to initialize VITS model.");

        _offlineTtsPool.push_back(std::move(tts));
        _currentModel = Model;
        PopulateVoiceCache();
    }

    template <SherpaModelType Model> requires IsPocket<Model>
    void SherpaSpeechEngine::InitModel()
    {
        sherpa_onnx::cxx::OfflineTtsConfig config;
        std::string basePath = _rootFilepath + "data/engines/sherpa/models/pocket/";

        config.model.pocket.lm_flow = basePath + "lm_flow.int8.onnx";
        config.model.pocket.lm_main = basePath + "lm_main.int8.onnx";
        config.model.pocket.encoder = basePath + "encoder.onnx";
        config.model.pocket.decoder = basePath + "decoder.int8.onnx";
        config.model.pocket.text_conditioner = basePath + "text_conditioner.onnx";
        config.model.pocket.vocab_json = basePath + "vocab.json";
        config.model.pocket.token_scores_json = basePath + "token_scores.json";

        config.model.num_threads = SHERPA_THREADS;
        config.model.debug = SHERPA_DEBUG;
        config.model.provider = SHERPA_PROVIDER;

        auto tts = std::make_unique<sherpa_onnx::cxx::OfflineTts>(sherpa_onnx::cxx::OfflineTts::Create(config));
        if (!tts || !tts->Get()) throw std::runtime_error("Failed to initialize Pocket model.");

        _offlineTtsPool.push_back(std::move(tts));
        _currentModel = Model;
        PopulateVoiceCache();
    }

    template <SherpaModelType Model> requires IsKitten<Model>
    void SherpaSpeechEngine::InitModel()
    {
        sherpa_onnx::cxx::OfflineTtsConfig config;
        std::string basePath = _rootFilepath + "data/engines/sherpa/models/kitten/";

        config.model.kitten.model = basePath + "model.onnx";
        config.model.kitten.voices = basePath + "voices.bin";
        config.model.kitten.tokens = basePath + "tokens.txt";
        config.model.kitten.data_dir = basePath + "espeak-ng-data/";

        config.model.num_threads = SHERPA_THREADS;
        config.model.debug = SHERPA_DEBUG;
        config.model.provider = SHERPA_PROVIDER;

        Log("Initi kitten");
        auto tts = std::make_unique<sherpa_onnx::cxx::OfflineTts>(sherpa_onnx::cxx::OfflineTts::Create(config));
        if (!tts || !tts->Get()) throw std::runtime_error("Failed to initialize Kitten model.");

        _offlineTtsPool.push_back(std::move(tts));
        _currentModel = Model;
        PopulateVoiceCache();
    }

    template <SherpaModelType Model> requires IsMatcha<Model>
    void SherpaSpeechEngine::InitModel()
    {
        sherpa_onnx::cxx::OfflineTtsConfig config;
        std::string basePath = _rootFilepath + "data/engines/sherpa/models/matcha/";

        config.model.matcha.data_dir = basePath + "espeak-ng-data/";
        config.model.matcha.acoustic_model = basePath + "model-steps-3.onnx";
        config.model.matcha.vocoder = basePath + "vocos-22khz-univ.onnx";
        config.model.matcha.tokens = basePath + "tokens.txt";
        // config.model.matcha.lexicon = basePath + "lexicon.txt";

        config.model.num_threads = SHERPA_THREADS;
        config.model.debug = SHERPA_DEBUG;
        config.model.provider = SHERPA_PROVIDER;

        auto tts = std::make_unique<sherpa_onnx::cxx::OfflineTts>(sherpa_onnx::cxx::OfflineTts::Create(config));
        if (!tts || !tts->Get()) throw std::runtime_error("Failed to initialize Matcha model.");

        _offlineTtsPool.push_back(std::move(tts));
        _currentModel = Model;
        PopulateVoiceCache();
    }

    template <SherpaModelType Model> requires IsSupertonic<Model>
    void SherpaSpeechEngine::InitModel()
    {
        sherpa_onnx::cxx::OfflineTtsConfig config;
        std::string basePath = _rootFilepath + "data/engines/sherpa/models/supertonic/";

        config.model.supertonic.duration_predictor = basePath + "duration_predictor.int8.onnx";
        config.model.supertonic.text_encoder = basePath + "text_encoder.int8.onnx";
        config.model.supertonic.vector_estimator = basePath + "vector_estimator.int8.onnx";
        config.model.supertonic.vocoder = basePath + "vocoder.int8.onnx";
        config.model.supertonic.tts_json = basePath + "tts.json";
        config.model.supertonic.unicode_indexer = basePath + "unicode_indexer.bin";
        config.model.supertonic.voice_style = basePath + "voice.bin";

        config.model.num_threads = SHERPA_THREADS;
        config.model.debug = SHERPA_DEBUG;
        config.model.provider = SHERPA_PROVIDER;

        auto tts = std::make_unique<sherpa_onnx::cxx::OfflineTts>(sherpa_onnx::cxx::OfflineTts::Create(config));
        if (!tts || !tts->Get()) throw std::runtime_error("Failed to initialize Supertonic model.");

        _offlineTtsPool.push_back(std::move(tts));
        _currentModel = Model;
        PopulateVoiceCache();
    }

    void SherpaSpeechEngine::SetOption(std::string_view key, std::string_view value)
    {
        if (key == "voice")
        {
            int voiceId = ToNumber<int>(value).value_or(-1);
            if (GetVoices(false).size() > voiceId && voiceId >= 0)
            {
                _currentVoiceId = voiceId;
            }
        }
    }

    void SherpaSpeechEngine::PopulateVoiceCache()
    {
        if (_currentModel == SherpaModelType::PiperEnsemble) return;

        _cachedVoices.clear();

        if (_offlineTtsPool.empty() || !_offlineTtsPool[0] || !_offlineTtsPool[0]->Get()) return;

        int numSpeakers = _offlineTtsPool[0]->NumSpeakers();

        if (numSpeakers > 0)
        {
            if (_currentModel == SherpaModelType::Kokoro && numSpeakers >= 11)
            {
                _cachedVoices =
                {
                    {0, "Default", "American"},
                    {1, "Bella", "American"},
                    {2, "Nicole", "American"},
                    {3, "Sarah", "American"},
                    {4, "Sky", "American"},
                    {5, "Adam", "American"},
                    {6, "Michael", "American"},
                    {7, "Emma", "British"},
                    {8, "Isabella", "British"},
                    {9, "George", "British"},
                    {10, "Lewis", "British"}
                };
            }
            else
            {
                for (int i = 0; i < numSpeakers; ++i)
                {
                    _cachedVoices.emplace_back(i, "Speaker " + std::to_string(i), "Built-in");
                }
            }
        }
        else if (_currentModel == SherpaModelType::Pocket)
        {
            _cachedVoices =
            {
                {0, "Clone Slot 1", "Generic"},
                {1, "Clone Slot 2", "Generic"}
            };
        }

        for (const auto& element : _cachedVoices)
        {
            _voiceIdToEngineId[element.ID()] = element.engineID;
        }
    }

    std::vector<VoiceData> SherpaSpeechEngine::GetVoices(bool evaluate)
    {
        return _cachedVoices;
    }

    std::vector<std::string> SherpaSpeechEngine::GetSupportedFeatures() const
    {
        return {
            "speed",
            "volume",
            "models"
        };
    }

    std::vector<std::string> SherpaSpeechEngine::GetModels() const
    {
        std::vector<std::string> available;
        bool hasKokoro = false;
        bool hasPiper = false;

        for (const auto& meta : _modelsMetadata.GetMetadata())
        {
            if (meta.modelType == "kokoro" && meta.modelFolder == "kokoro") hasKokoro = true;
            if (meta.modelFolder.starts_with("piper_")) hasPiper = true;
        }

        if (hasKokoro) available.emplace_back("Kokoro");
        if (hasPiper) available.emplace_back("PiperEnsemble");

        return available;
    }

    std::string SherpaSpeechEngine::GetCurrentModel() const
    {
        const static std::unordered_map<SherpaModelType, std::string> modelNames =
        {
            {SherpaModelType::None, "None"},
            {SherpaModelType::Vits, "Vits"},
            {SherpaModelType::Kokoro, "Kokoro"},
            {SherpaModelType::Piper, "Piper"},
            {SherpaModelType::PiperEnsemble, "PiperEnsemble"},
            {SherpaModelType::Pocket, "Pocket"},
            {SherpaModelType::Kitten, "Kitten"},
            {SherpaModelType::Matcha, "Matcha"},
            {SherpaModelType::Supertonic, "Supertonic"}
        };

        return modelNames.at(_currentModel);
    }

    EngineType SherpaSpeechEngine::GetEngineType() const
    {
        return EngineType::Sherpa;
    }

    bool SherpaSpeechEngine::SwitchModel(std::string_view newModel)
    {
        const static std::unordered_map<std::string_view, SherpaModelType> modelNames =
        {
            {"None", SherpaModelType::None},
            {"Vits", SherpaModelType::Vits},
            {"Kokoro", SherpaModelType::Kokoro},
            {"Piper", SherpaModelType::Piper},
            {"PiperEnsemble", SherpaModelType::PiperEnsemble},
            {"Pocket", SherpaModelType::Pocket},
            {"Kitten", SherpaModelType::Kitten},
            {"Matcha", SherpaModelType::Matcha},
            {"Supertonic", SherpaModelType::Supertonic}
        };

        SwitchModel(modelNames.at(newModel));
        return true;
    }

    std::string SherpaSpeechEngine::GetLexiconsString(std::string_view modelFolder) const
    {
        if (!std::filesystem::exists(modelFolder)) return {};

        std::string result;

        for (const auto& entry : std::filesystem::directory_iterator(modelFolder))
        {
            auto u8name = entry.path().filename().generic_u8string();
            std::string_view name(reinterpret_cast<const char*>(u8name.data()), u8name.size());

            if (entry.is_regular_file() && name.starts_with("lexicon"))
            {
                if (!result.empty()) result += ",";
                result += reinterpret_cast<const char*>(entry.path().generic_u8string().c_str());
            }
        }

        return result;
    }

    SherpaSpeechEngine::~SherpaSpeechEngine() noexcept = default;
} // VoiceAPI
