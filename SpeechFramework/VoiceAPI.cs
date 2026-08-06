using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Xml.Serialization;
using SpeechFramework.XMLData;

namespace SpeechFramework;

public enum EngineType
{
    None = 0,
    SAPI = 1,
    Sherpa = 2
}

internal static class VoiceAPI
{
    [ThreadStatic] private static byte[] _sharedBuffer;

    #region Enums

    public enum VoiceAPIStatus
    {
        Uninitialized,
        Ready,
        Speaking,
        Terminated,
        Error,
        Stopped
    }

    #endregion

    #region Delegates

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    public delegate void SpeechCompleteDelegate();

    #endregion

    #region Initialization Methods

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern void StopSpeech();

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern void DestroySpeech();

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern bool InitSpeech([MarshalAs(UnmanagedType.LPUTF8Str)] string basePath, EngineType engine, [MarshalAs(UnmanagedType.LPUTF8Str)] string model);

    #endregion

    #region Speech Queueing Methods

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern void QueueSpeech([MarshalAs(UnmanagedType.LPUTF8Str)] string xml);

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern void QueueFile([MarshalAs(UnmanagedType.LPUTF8Str)] string xml);
    
    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern bool HasSpilloverTasks();
    
    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern void DripTasks();

    public static void AddToSpeechQueue(string s)
    {
        QueueSpeech(s);
    }

    public static void AddCustomVOToQueue(string s)
    {
        var audioFiles = new AudioFilesData { AudioFiles = [new AudioFile { Path = s, Pitch = 1.0f, Speed = 1.0f, Volume = Main.Settings.PregeneratedVAVolume }] };
        var serializer = new XmlSerializer(typeof(AudioFilesData));
        using (StringWriter stream = new StringWriter())
        {
            serializer.Serialize(stream, audioFiles);
            QueueFile(stream.ToString());
        }
    }

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern void ClearQueue();

    #endregion

    #region Status and State Methods

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern int GetStatusMessage([Out] byte[] buffer, int bufferSize);

    public static string GetStatusMessage()
    {
        return StringBufferHelper(GetStatusMessage);
    }

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern VoiceAPIStatus GetSpeechState();

    public static VoiceAPIStatus State => GetSpeechState();

    #endregion

    #region Engine and Model Management

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern int GetEngineNames([Out] byte[] buffer, int bufferSize);

    public static GenericList GetEngineNames()
    {
        return Get<GenericList>(GetEngineNames);
    }

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern int GetModels([Out] byte[] buffer, int bufferSize);

    public static GenericList GetModels()
    {
        return Get<GenericList>(GetModels);
    }
    
    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern int GetSupportedFeatures([Out] byte[] buffer, int bufferSize);

    public static GenericList GetSupportedFeatures()
    {
        return Get<GenericList>(GetSupportedFeatures);
    }

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern int GetVoices([Out] byte[] buffer, int bufferSize);

    public static VoicesData GetVoices()
    {
        return Get<VoicesData>(GetVoices);
    }

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern int GetCurrentModel([Out] byte[] buffer, int bufferSize);

    public static string GetCurrentModel()
    {
        var str = StringBufferHelper(GetCurrentModel);

        if (string.IsNullOrEmpty(str)) return string.Empty;
        
        return str;
    }

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern EngineType GetCurrentEngine();


    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern bool SwitchEngine(EngineType engine, [MarshalAs(UnmanagedType.LPUTF8Str)] string model);


    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern bool SwitchModel([MarshalAs(UnmanagedType.LPUTF8Str)] string model);
    
    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern bool HasAudioInArchive([MarshalAs(UnmanagedType.LPUTF8Str)] string id);
    
    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    public static extern float GetTotalEstimatedDuration();

    #endregion
    
    #region Callback Management

    private static SpeechCompleteDelegate _speechCallbackReference;

    [DllImport(Constants.VOICE_DLL, CallingConvention = CallingConvention.Cdecl)]
    private static extern void SetSpeechCompleteCallback(SpeechCompleteDelegate callback);

    public static bool IsSpeaking => State == VoiceAPIStatus.Speaking;
    public static bool IsInitialized => State != VoiceAPIStatus.Uninitialized;

    public static void SetOnCompleteCallback(SpeechCompleteDelegate callback)
    {
        _speechCallbackReference = callback;
        SetSpeechCompleteCallback(_speechCallbackReference);
    }

    #endregion

    #region Helper Methods

    private static string StringBufferHelper(Func<byte[], int, int> nativeCall)
    {
        if (nativeCall == null) return string.Empty;

        _sharedBuffer ??= new byte[4096];

        var bytesWritten = nativeCall(_sharedBuffer, _sharedBuffer.Length);

        if (bytesWritten < 0)
        {
            var requiredSize = -bytesWritten;

            _sharedBuffer = new byte[requiredSize];

            bytesWritten = nativeCall(_sharedBuffer, _sharedBuffer.Length);
        }

        return bytesWritten <= 0 ? string.Empty : Encoding.UTF8.GetString(_sharedBuffer, 0, bytesWritten);
    }

    private static T Get<T>(Func<byte[], int, int> nativeCall) where T : new()
    {
        var xmlString = StringBufferHelper(nativeCall);

        if (string.IsNullOrEmpty(xmlString)) return new T();

        var serializer = new XmlSerializer(typeof(T));

        using (StringReader reader = new StringReader(xmlString))
        {
            return (T)serializer.Deserialize(reader) ?? new T();
        }
    }

    #endregion
}