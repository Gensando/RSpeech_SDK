#ifndef VOICEAPI_XMLUTILS_H
#define VOICEAPI_XMLUTILS_H

#include <string>
#include <vector>

#include "Helpers.h"
#include "pugixml.hpp"

namespace VoiceAPI
{
    enum class SerializeMode
    {
        Read,
        Write
    };

    template <SerializeMode T> concept IsRead = (T == SerializeMode::Read);
    template <SerializeMode T> concept IsWrite = (T == SerializeMode::Write);

    struct XMLStringWriter : pugi::xml_writer
    {
        std::string result;

        void write(const void* data, size_t size) override
        {
            result.append(static_cast<const char*>(data), size);
        }
    };

    template <typename Derived>
    struct XMLSerializable
    {
        // -------------------------------------------------------------
        // READ
        // -------------------------------------------------------------
        template <SerializeMode Mode> requires IsRead<Mode>
        static Derived Serialize(std::string_view xml)
        {
            return Derived::template SerializeImpl<Mode>(xml);
        }

        template <SerializeMode Mode> requires IsRead<Mode>
        static void Serialize(std::string_view xml, std::vector<Derived>& segments)
        {
            Derived::template SerializeImpl<Mode>(xml, segments);
        }

        // -------------------------------------------------------------
        // WRITE
        // -------------------------------------------------------------
        template <SerializeMode Mode> requires IsWrite<Mode>
        [[nodiscard]] std::string Serialize() const
        {
            pugi::xml_document doc;
            static_cast<const Derived*>(this)->template Serialize<Mode>(doc);

            XMLStringWriter writer;
            doc.save(writer, "", pugi::format_raw);

            return writer.result;
        }

        template <SerializeMode Mode> requires IsWrite<Mode>
        void Serialize(pugi::xml_node root) const
        {
            static_cast<const Derived*>(this)->template SerializeImpl<Mode>(root);
        }

        template <SerializeMode Mode> requires IsWrite<Mode>
        void Serialize(pugi::xml_document& doc) const
        {
            pugi::xml_node root = doc.child(Derived::_rootTag);
            if (!root)
            {
                root = doc.append_child(Derived::_rootTag);
            }

            Serialize<Mode>(root);
        }

        template <SerializeMode Mode> requires IsWrite<Mode>
        static std::string Serialize(const std::vector<Derived>& elements)
        {
            pugi::xml_document doc;
            pugi::xml_node rootNode = doc.append_child(Derived::_rootTag);

            for (const auto& element : elements)
            {
                element.template Serialize<Mode>(rootNode);
            }

            XMLStringWriter writer;
            doc.save(writer, "", pugi::format_raw);

            return writer.result;
        }

    protected:
        // -------------------------------------------------------------
        // READ
        // -------------------------------------------------------------
        template <SerializeMode Mode, IsInt T> requires IsRead<Mode>
        static void SerializeField(const char* fieldName, T& value, pugi::xml_node node, T defaultValue = 0)
        {
            value = node.attribute(fieldName).as_int(defaultValue);
        }

        template <SerializeMode Mode, IsFloat T> requires IsRead<Mode>
        static void SerializeField(const char* fieldName, T& value, pugi::xml_node node, T defaultValue = 0.0f)
        {
            value = node.attribute(fieldName).as_float(defaultValue);
        }

        template <SerializeMode Mode, IsString T> requires IsRead<Mode>
        static void SerializeField(const char* fieldName, T& value, pugi::xml_node node, const char* defaultValue = "")
        {
            value = node.attribute(fieldName).as_string(defaultValue);
        }

        // -------------------------------------------------------------
        // WRITE
        // -------------------------------------------------------------
        template <SerializeMode Mode, IsInt T> requires IsWrite<Mode>
        void SerializeField(const char* fieldName, const T& value, pugi::xml_node& node) const
        {
            node.append_attribute(fieldName) = value;
        }

        template <SerializeMode Mode, IsFloat T> requires IsWrite<Mode>
        void SerializeField(const char* fieldName, const T& value, pugi::xml_node& node) const
        {
            node.append_attribute(fieldName) = value;
        }

        template <SerializeMode Mode, IsString T> requires IsWrite<Mode>
        void SerializeField(const char* fieldName, const T& value, pugi::xml_node& node) const
        {
            node.append_attribute(fieldName) = value.c_str();
        }
    };

    namespace XMLUtils
    {

    }

}// VoiceAPI

#endif //VOICEAPI_XMLUTILS_H
