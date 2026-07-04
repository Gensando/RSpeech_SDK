#ifndef VOICEAPI_EXTRA_H
#define VOICEAPI_EXTRA_H
#include <vector>
#include <string>
#include "XMLUtils.h"
#include "Logger.h"


namespace VoiceAPI
{
    struct AudioData
    {
        std::vector<float> pcmData;
        int sampleRate;
        int channels;
    };

    struct EngineOption : XMLSerializable<EngineOption>
    {
        friend struct XMLSerializable;

        std::string key;
        std::string value;

        EngineOption() = default;

        EngineOption(std::string key, std::string value)
            : key(std::move(key)), value(std::move(value))
        {
        }

        // -------------------------------------------------------------
        // READ IMPLEMENTATION
        // -------------------------------------------------------------
        template <SerializeMode Mode> requires IsRead<Mode>
        static void SerializeImpl(std::string_view xml, std::vector<EngineOption>& options)
        {
            try
            {
                pugi::xml_document doc;
                pugi::xml_parse_result result = doc.load_buffer(xml.data(), xml.size());

                if (!result) return;

                // Assuming the XML looks like: <options><option key="..." value="..." /></options>
                for (pugi::xml_node node : doc.child(_rootTag).children("option"))
                {
                    EngineOption opt;

                    SerializeField<Mode>("key", opt.key, node, "");
                    SerializeField<Mode>("value", opt.value, node, "");

                    options.push_back(std::move(opt));
                }
            }
            catch (const std::exception& e)
            {
                Log<LogType::Critical>("Failed to parse EngineOptions ", e.what());
            }
        }

        // -------------------------------------------------------------
        // WRITE IMPLEMENTATION
        // -------------------------------------------------------------
        template <SerializeMode Mode> requires IsWrite<Mode>
        void SerializeImpl(pugi::xml_node rootNode) const
        {
            try
            {
                pugi::xml_node node = rootNode.append_child("option");

                SerializeField<Mode>("key", key, node);
                SerializeField<Mode>("value", value, node);
            }
            catch (const std::exception& e)
            {
                Log<LogType::Critical>("Failed to serialize EngineOption ", e.what());
            }
        }

    protected:
        inline static std::string _rootTag = "options";
    };


    struct VoiceData : XMLSerializable<VoiceData>
    {
        friend struct XMLSerializable;

        [[nodiscard]] std::string ID() const
        {
            return name + "_" + nationality;
        }

        int engineID;
        std::string name;
        std::string nationality;

        VoiceData() = default;

        VoiceData(int engineID, std::string name, std::string nationality)
            : engineID(engineID), name(std::move(name)), nationality(std::move(nationality))
        {
        }

        // -------------------------------------------------------------
        // READ IMPLEMENTATION
        // -------------------------------------------------------------
        template <SerializeMode Mode> requires IsRead<Mode>
        static void SerializeImpl(std::string_view xml, std::vector<VoiceData>& voices)
        {
            try
            {
                pugi::xml_document doc;
                pugi::xml_parse_result result = doc.load_buffer(xml.data(), xml.size());

                if (!result) return;

                for (pugi::xml_node node : doc.child(_rootTag).children("voice"))
                {
                    VoiceData voice;

                    SerializeField<Mode>("engine_id", voice.engineID, node, 0);
                    SerializeField<Mode>("name", voice.name, node, "");
                    SerializeField<Mode>("nationality", voice.nationality, node, "");

                    voices.push_back(std::move(voice));
                }
            }
            catch (const std::exception& e)
            {
                Log<LogType::Critical>("Failed to parse VoiceData ", e.what());
            }
        }

        // -------------------------------------------------------------
        // WRITE IMPLEMENTATION
        // -------------------------------------------------------------
        template <SerializeMode Mode> requires IsWrite<Mode>
        void SerializeImpl(pugi::xml_node rootNode) const
        {
            try
            {
                pugi::xml_node node = rootNode.append_child("voice");

                SerializeField<Mode>("engine_id", engineID, node);
                SerializeField<Mode>("name", name, node);
                SerializeField<Mode>("nationality", nationality, node);
            }
            catch (const std::exception& e)
            {
                Log<LogType::Critical>("Failed to serialize VoiceData ", e.what());
            }
        }

    protected:
        inline static std::string _rootTag = "voices";
    };

    struct GenericList : XMLSerializable<GenericList>
    {
        friend struct XMLSerializable;

        std::vector<std::string> items;

        GenericList() = default;

        GenericList(std::vector<std::string> items)
            : items(std::move(items))
        {
        }

        template <SerializeMode Mode> requires IsRead<Mode>
        static GenericList SerializeImpl(std::string_view xml)
        {
            GenericList list;
            try
            {
                pugi::xml_document doc;
                pugi::xml_parse_result result = doc.load_buffer(xml.data(), xml.size());

                if (!result) return list;

                for (pugi::xml_node node : doc.child(_rootTag).children("item"))
                {
                    list.items.emplace_back(node.text().as_string());
                }
            }
            catch (const std::exception& e)
            {
                Log<LogType::Critical>("Failed to parse GenericList ", e.what());
            }
            return list;
        }

        template <SerializeMode Mode> requires IsWrite<Mode>
        void SerializeImpl(pugi::xml_node root) const
        {
            try
            {
                for (const auto& item : items)
                {
                    if (item.empty()) continue;

                    pugi::xml_node node = root.append_child("item");
                    node.append_child(pugi::node_pcdata).set_value(item.c_str());
                }
            }
            catch (const std::exception& e)
            {
                Log<LogType::Critical>("Failed to parse GenericList ", e.what());
            }
        }

    protected:
        inline static std::string _rootTag = "items";
    };

    struct SpeechSegment : XMLSerializable<SpeechSegment>
    {
        friend struct XMLSerializable;

        std::string text;
        std::string speaker;
        float speed;
        float volume;
        int pitch;
        int delay;

        SpeechSegment() = default;

        SpeechSegment(std::string text, std::string speaker, float speed, float volume, int pitch, int delay)
            : text(std::move(text)), speaker(std::move(speaker)), speed(speed), volume(volume), pitch(pitch), delay(delay)
        {
        }

        template <SerializeMode Mode> requires IsRead<Mode>
        static void SerializeImpl(std::string_view xml, std::vector<SpeechSegment>& segments)
        {
            try
            {
                pugi::xml_document doc;
                pugi::xml_parse_result result = doc.load_buffer(xml.data(), xml.size());

                if (!result) return;

                for (pugi::xml_node node : doc.child(_rootTag).children("voice"))
                {
                    SpeechSegment segment;


                    SerializeField<Mode>("speaker", segment.speaker, node, "");
                    SerializeField<Mode>("pitch", segment.pitch, node, 1);
                    SerializeField<Mode>("speed", segment.speed, node, 1.f);
                    SerializeField<Mode>("volume", segment.volume, node, 1.f);
                    SerializeField<Mode>("delay", segment.delay, node, 0);

                    segment.speed = segment.speed / 10.0f + 1.f;
                    segment.volume = segment.volume / 100.f;
                    segment.text = node.text().as_string();

                    segments.push_back(std::move(segment));
                }
            }
            catch (const std::exception& e)
            {
                Log<LogType::Critical>("Failed to parse speech segments ", e.what());
            }
        }

        template <SerializeMode Mode> requires IsWrite<Mode>
        void SerializeImpl(pugi::xml_node rootNode) const
        {
            try
            {
                pugi::xml_node node = rootNode.append_child("voice");

                SerializeField<Mode>("speaker", speaker, node);
                SerializeField<Mode>("pitch", pitch, node);
                SerializeField<Mode>("speed", speed, node);
                SerializeField<Mode>("volume", volume, node);
                SerializeField<Mode>("delay", delay, node);

                if (!text.empty())
                {
                    node.append_child(pugi::node_pcdata).set_value(text.c_str());
                }
            }
            catch (const std::exception& e)
            {
                Log<LogType::Critical>("Failed to parse speech segments ", e.what());
            }
        }

    protected:
        inline static std::string _rootTag = "dialogue";
    };
} // VoiceAPI

#endif //VOICEAPI_EXTRA_H
