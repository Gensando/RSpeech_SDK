#ifndef VOICEAPI_HELPERS_H
#define VOICEAPI_HELPERS_H

#include <string>
#include <chrono>
#include <filesystem>
#include <algorithm>
#include <ranges>
#include <charconv>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace VoiceAPI
{
    template <typename T> concept IsFloat = std::floating_point<T>;
    template <typename T> concept IsInt = std::integral<T>;
    template <typename T> concept IsString = std::convertible_to<T, std::string_view>;

    struct string_hash
    {
        using is_transparent = void;

        size_t operator()(std::string_view sv) const
        {
            return std::hash<std::string_view>{}(sv);
        }

        size_t operator()(const std::string& s) const
        {
            return std::hash<std::string>{}(s);
        }
    };

    inline std::string ToLower(std::string_view sv)
    {
        if (sv.empty()) return "";
        std::string out;
        std::ranges::copy(std::views::transform(sv, [](unsigned char c) { return std::tolower(c); }), std::back_inserter(out));
        return out;
    }

    template <typename Number> requires std::is_integral_v<Number> || std::is_floating_point_v<Number>
    static std::optional<Number> ToNumber(std::string_view sv)
    {
        if (sv.empty()) return std::nullopt;

        Number num{};
        auto [_, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), num);

        if (ec != std::errc{}) return std::nullopt;

        return num;
    }

    inline std::vector<std::string> SplitIntoSentences(std::string_view text)
    {
        std::vector<std::string> sentences{};
        std::string current{};

        for (char c : text)
        {
            current += c;
            if (c == '.' || c == '!' || c == '?' || c == ',')
            {
                size_t start = current.find_first_not_of(" \t\r\n");
                if (start != std::string::npos)
                {
                    auto subString = current.substr(start);
                    if (!sentences.empty() && sentences.back().size() + subString.length() <= 100)
                    {
                        sentences.back().append(subString);
                    }
                    else
                    {
                        sentences.push_back(subString);
                    }
                }
                current.clear();
            }
        }
        if (!current.empty())
        {
            size_t start = current.find_first_not_of(" \t\r\n");
            if (start != std::string::npos)
            {
                auto subString = current.substr(start);
                if (!sentences.empty() && sentences.back().size() + subString.length() <= 100)
                {
                    sentences.back().append(subString);
                }
                else
                {
                    sentences.push_back(subString);
                }
            }
        }
        return sentences;
    }

#define MA_OK(expr) ((expr) == MA_SUCCESS)

#ifdef _WIN32
    inline std::wstring Utf8ToWide(const std::string& utf8Str)
    {
        if (utf8Str.empty()) return L"";

        int size = MultiByteToWideChar(CP_UTF8, 0, utf8Str.c_str(), static_cast<int>(utf8Str.size()), nullptr, 0);
        std::wstring wideStr(size, 0);
        MultiByteToWideChar(CP_UTF8, 0, utf8Str.c_str(), static_cast<int>(utf8Str.size()), &wideStr[0], size);

        return wideStr;
    }

    inline std::string WideToUtf8(const std::wstring& wideStr)
    {
        if (wideStr.empty()) return "";

        int size = WideCharToMultiByte(CP_UTF8, 0, wideStr.c_str(), static_cast<int>(wideStr.size()), nullptr, 0, nullptr, nullptr);
        std::string utf8Str(size, 0);
        WideCharToMultiByte(CP_UTF8, 0, wideStr.c_str(), static_cast<int>(wideStr.size()), &utf8Str[0], size, nullptr, nullptr);

        return utf8Str;
    }

    typedef const char* (__cdecl *wine_get_version_t)(void);

    inline bool IsRunningInProton()
    {
        auto hNtdll = GetModuleHandleA("ntdll.dll");
        if (!hNtdll)
        {
            return false;
        }

        auto p_wine_get_version = reinterpret_cast<wine_get_version_t>(GetProcAddress(hNtdll, "wine_get_version"));

        return p_wine_get_version != nullptr;
    }
#endif
} // VoiceAPI

#endif //VOICEAPI_HELPERS_H
