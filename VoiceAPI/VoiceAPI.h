#ifndef VOICEAPI_H_
#define VOICEAPI_H_
#include <cstdint>

#ifdef _WIN32
#ifdef DLL_EXPORTS
#define DLL_API __declspec(dllexport)
#else
#define DLL_API __declspec(dllimport)
#endif
#else
#ifdef DLL_EXPORTS
#define DLL_API __attribute__((visibility("default")))
#else
#define DLL_API
#endif
#endif

#ifndef _WIN32
#ifndef __stdcall
#define __stdcall
#endif
#ifndef __cdecl
#define __cdecl
#endif
#endif

typedef void (__stdcall *RawSpeechCallback)();

namespace VoiceAPI
{
    extern "C" {
    // Core Lifecycle
    DLL_API bool __cdecl InitSpeech(const char* basePath, int32_t engine, const char* model);

    DLL_API void __cdecl DestroySpeech();
    DLL_API void __cdecl SetVolume(float volume);
    DLL_API void __cdecl StopSpeech();

    // Queue Management
    DLL_API void __cdecl QueueSpeech(const char* xml);
    DLL_API void __cdecl QueueFile(const char* xml);
    DLL_API void __cdecl ClearQueue();
    DLL_API bool __cdecl HasSpilloverTasks();
    DLL_API void __cdecl DripTasks();

    // Status and Metadata
    DLL_API int32_t __cdecl GetVoices(char* buffer, int32_t bufferSize);
    DLL_API int32_t __cdecl GetEngineNames(char* buffer, int32_t bufferSize);
    DLL_API int32_t __cdecl GetModels(char* buffer, int32_t bufferSize);
    DLL_API int32_t __cdecl GetCurrentModel(char* buffer, int32_t bufferSize);
    DLL_API int32_t __cdecl GetSupportedFeatures(char* buffer, int32_t bufferSize);
    DLL_API int32_t __cdecl GetStatusMessage(char* buffer, int32_t bufferSize);
    DLL_API int32_t __cdecl GetSpeechState();
    DLL_API bool __cdecl HasAudioInArchive(const char* id);
    DLL_API float __cdecl GetTotalEstimatedDuration();

    // Returns EngineType
    DLL_API int32_t __cdecl GetCurrentEngine();
    DLL_API bool __cdecl SwitchEngine(int32_t engine, const char* model);
    DLL_API bool __cdecl SwitchModel(const char* model);

    // Callbacks
    DLL_API void __cdecl SetSpeechCompleteCallback(RawSpeechCallback cb);
    } // extern "C"
} // namespace VoiceAPI

#endif  // VOICEAPI_H_
