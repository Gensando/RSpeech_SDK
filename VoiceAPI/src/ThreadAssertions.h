#ifndef VOICEAPI_THREADASSERTIONS_H
#define VOICEAPI_THREADASSERTIONS_H

#include <thread>
#include <cassert>

namespace VoiceAPI
{
    inline std::thread::id g_mainThreadId;

    inline void InitializeMainThreadId()
    {
        g_mainThreadId = std::this_thread::get_id();
    }

    inline bool IsMainThread()
    {
        return std::this_thread::get_id() == g_mainThreadId;
    }
}

#ifndef NDEBUG
#define ASSERT_MAIN_THREAD() \
assert(::VoiceAPI::IsMainThread() && "CRITICAL: This function must be called on the Main Thread!")
#else
#define ASSERT_MAIN_THREAD() ((void)0)
#endif

#endif //VOICEAPI_THREADASSERTIONS_H
