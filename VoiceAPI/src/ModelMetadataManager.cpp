#include "ModelMetadataManager.h"
#include "ModelMetadata.h"
#include "Helpers.h"
#include "Logger.h"
#include <filesystem>
#include <algorithm>
#include <cctype>

#ifdef USE_SHERPA
#include "onnxruntime_cxx_api.h"
#endif

namespace VoiceAPI
{
    std::vector<ModelMetadata> ModelMetadataManager::LoadMetadata(const std::filesystem::path& baseFolder)
    {
#ifndef USE_SHERPA
        return {};
#endif

        if (baseFolder.empty())
        {
            Log("Load Metadata baseFolder is empty");
            return {};
        }

        auto base = baseFolder / "data" / "engines" / "sherpa" / "models";

        if (!std::filesystem::exists(baseFolder))
        {
            Log("Provided mod folder does not exist");
            return {};
        }

        std::vector<ModelMetadata> result{};
#ifdef USE_SHERPA
        try
        {
            Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "MetadataExtractor");
            Ort::SessionOptions session_options;

            session_options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_DISABLE_ALL);

            auto modelFiles = FindAllModels(base);

            for (const auto& modelFile : modelFiles)
            {
                std::unordered_map<std::string, std::string> meta;
                ModelMetadata tempModel{};

                auto modelPath = modelFile.parent_path();

                Ort::Session session(env, modelFile.c_str(), session_options);

                Ort::ModelMetadata metadata = session.GetModelMetadata();
                Ort::AllocatorWithDefaultOptions allocator;

                std::vector<Ort::AllocatedStringPtr> keys = metadata.GetCustomMetadataMapKeysAllocated(allocator);
                for (const auto& keyPtr : keys)
                {
                    if (const char* key = keyPtr.get())
                    {
                        Ort::AllocatedStringPtr value_ptr = metadata.LookupCustomMetadataMapAllocated(key, allocator);
                        if (value_ptr)
                        {
                            meta[key] = value_ptr.get();
                        }
                    }
                }

                tempModel.TryParseMeta(meta);

                tempModel.modelBasePath = reinterpret_cast<const char*>(modelPath.generic_u8string().c_str());
                tempModel.modelFolder = reinterpret_cast<const char*>(modelPath.filename().generic_u8string().c_str());
                tempModel.modelFilename = reinterpret_cast<const char*>(modelFile.filename().generic_u8string().c_str());
                tempModel.PostProcess();

                Log<LogType::Info>("Found correct model of type: ", tempModel.modelType, " at: ", tempModel.modelBasePath);

                result.push_back(std::move(tempModel));
            }
        }
        catch (const Ort::Exception& e)
        {
            Log("Failed to extract metadata", e.what());
        }
#endif
        return result;
    }

    std::vector<std::filesystem::path> ModelMetadataManager::FindAllModels(const std::filesystem::path& engineFolder)
    {
        std::vector<std::filesystem::path> result{};

        for (auto it = std::filesystem::recursive_directory_iterator(engineFolder); const auto& entry : it)
        {
            if (it.depth() >= 2) continue;

            if (entry.is_regular_file() && entry.path().extension() == ".onnx")
            {
                result.push_back(entry);
            }
        }

        return result;
    }

    const std::vector<ModelMetadata>& ModelMetadataManager::GetMetadata() const
    {
        return _models;
    }

    ModelMetadataManager::ModelMetadataManager(const std::filesystem::path& baseFolder)
    {
        Log<LogType::Info>("Loading Models Metadata");
        _models = LoadMetadata(baseFolder);
    }

    bool ModelMetadataManager::HasModelOfType(std::string_view vapiModelType) const
    {
        return std::ranges::find_if(_models, [&vapiModelType](const auto& model) { return model.VAPIModelType == vapiModelType; }) != _models.cend();
    }
} // VoiceAPI
