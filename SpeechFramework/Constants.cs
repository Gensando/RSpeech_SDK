using System;
using System.IO;

namespace SpeechFramework;

internal static class Constants
{
    public const string VOICE_DLL = "VoiceAPI";
    public const string SETTINGS_PREFIX = "ripcy.speechframework";

    public static bool IsDebug
    {
        get
        {
#if DEBUG
            return true;
#else
            return false;
#endif
        }
    }
}
