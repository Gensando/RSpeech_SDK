using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using SpeechFramework.Unity;
using SpeechFramework.XMLData;
using UnityEngine;

namespace SpeechFramework;

public class SpeechFramework
{
    public static VoicesData AvailableVoices = new();
    public static List<string> CachedEngines = [];
    public static List<string> CachedModels = [];
    public static List<string> CachedFeatures = [];
    public static bool CachedEngineSupportsModels = false;
    public static bool CachedEngineSupportsVolume = false;
    public static bool CachedEngineSupportsPitch = false;
    public static bool CachedEngineSupportsSpeed = false;

    public delegate void SpeechCompleteDelegate();

    private static SpeechFramework _instance;
    private static bool _initialized;
    private static GameObject _speechFrameworkObject;
    private static SpeechFrameworkBehaviour _speechFrameworkBehavior;
    private static SpeechCompleteDelegate _speechCompleteCallback;
    private static bool _isDripping;

    private SpeechFramework()
    {
    }

    public static SpeechFramework Instance
    {
        get
        {
            if (_instance != null)
                return _instance;
            _instance = new SpeechFramework();
            return _instance;
        }
    }

    public bool Initialize()
    {
        if (_initialized)
            return true;

        Utility.Log("Initializing SpeechFramework Core");

        (_speechFrameworkObject, _speechFrameworkBehavior) = Utility.GetOrCreateGameObjectWithBehaviour<SpeechFrameworkBehaviour>("SpeechFramework");

        if (!_speechFrameworkObject || !_speechFrameworkBehavior)
        {
            Utility.Log("Could not create framework behaviour");
            return false;
        }

        _speechFrameworkBehavior.OnStartCallback += OnBehaviourStarted;
        _speechFrameworkBehavior.OnDestroyCallback += OnBehaviourDestroyed;
        _speechFrameworkBehavior.OnCoroutine = DripRoutine;

        var currentEngineData = Main.Settings.GetCurrentEngineSettings();
        // GetEngineNames should be available without initialization
        var engines = VoiceAPI.GetEngineNames()?.Items ?? [];
        var isEngineAvailable = engines.Exists(f => string.Equals(f, Main.Settings.CurrentEngine.ToString(), StringComparison.OrdinalIgnoreCase));
        
        if (!isEngineAvailable)
        {
            if (engines.Count != 0)
            {
                Utility.Log("Unavailable engine detected, switching to first available engine.");
                Enum.TryParse(engines[0], true, out EngineType singleEngine);
                Main.Settings.CurrentEngine = singleEngine;
            }
            else
            {
                Utility.Log("No speech engines available, probably light build. Defaulting to Audio Files only.");
                Main.Settings.CurrentEngine = EngineType.None;
            }
        }
        
        Utility.Log("Initializing VoiceAPI start");
        try
        {
            if (!VoiceAPI.InitSpeech(Main.ModFolderPath, Main.Settings.CurrentEngine, currentEngineData.CurrentModel))
            {
                Utility.Log("Failed to initialize VoiceAPI");
                return false;
            }

            RefreshCaches(isInit: true);
        }
        catch (Exception ex)
        {
            Utility.Log($"ERROR: {ex.GetType().Name} - {ex.Message}");
        }

        Utility.Log("Initializing VoiceAPI end");
        
        _initialized = true;
        return true;
    }

    public static void RefreshCaches(bool isInit = false)
    {
        if (isInit)
        {
            CachedEngines = VoiceAPI.GetEngineNames()?.Items ?? [];
        }

        CachedFeatures = VoiceAPI.GetSupportedFeatures()?.Items;
        CachedFeatures ??= [];
        
        CachedEngineSupportsModels = CachedFeatures.Exists(f => string.Equals(f, "models", StringComparison.OrdinalIgnoreCase));
        CachedEngineSupportsVolume = CachedFeatures.Exists(f => string.Equals(f, "volume", StringComparison.OrdinalIgnoreCase));
        CachedEngineSupportsSpeed = CachedFeatures.Exists(f => string.Equals(f, "speed", StringComparison.OrdinalIgnoreCase));
        CachedEngineSupportsPitch = CachedFeatures.Exists(f => string.Equals(f, "pitch", StringComparison.OrdinalIgnoreCase));

        if (CachedEngineSupportsModels)
            CachedModels = VoiceAPI.GetModels()?.Items ?? [];
        else
            CachedModels.Clear();

        SetAvailableVoices();
    }

    public static void ChangeEngine(EngineType newEngine, string currentModel)
    {
        VoiceAPI.SwitchEngine(newEngine, currentModel);
        RefreshCaches();
    }

    public static void ChangeModel(string newModel)
    {
        VoiceAPI.SwitchModel(newModel);
        RefreshCaches();
    }

    public void OnSpeechComplete()
    {
        _speechFrameworkBehavior?.AddDelayedAction(() => { _speechCompleteCallback?.Invoke(); }, Main.Settings.AutoContinueDelay);
    }

    private void OnBehaviourStarted()
    {
        Utility.Log("SpeechFramework behaviour started");
        VoiceAPI.SetOnCompleteCallback(OnSpeechComplete);
    }

    private void OnBehaviourDestroyed()
    {
        Utility.Log("SpeechFramework behaviour destroyed");
        VoiceAPI.DestroySpeech();
    }

    private static bool SetAvailableVoices()
    {
        var availableVoices = VoiceAPI.GetVoices();

        if (availableVoices == null || availableVoices.Voices.Count == 0)
        {
            Utility.LogWarning("No available voices found!");
            AvailableVoices = new VoicesData();
            return false;
        }
        
        PrintAvailableVoices();

        var currentEngineData = Main.Settings?.GetCurrentEngineSettings();
        var currentVoices = currentEngineData?.GetCurrentVoiceSettings();

        if (currentEngineData == null || currentVoices == null)
        {
            Utility.LogWarning("Current settings was null!");
            return false;
        }

        // Ensure that the selected voice index falls within the available voices range
        if (!availableVoices.Voices.Exists(voice => voice.ID == currentVoices.NarratorVoice))
        {
            Utility.Log("NarratorVoice was out of range, resetting to first voice available.");
            currentVoices.NarratorVoice = availableVoices.Voices.First().ID;
        }

        if (!availableVoices.Voices.Exists(voice => voice.ID == currentVoices.FemaleVoice))
        {
            Utility.Log("FemaleVoice was out of range, resetting to first voice available.");
            currentVoices.FemaleVoice = availableVoices.Voices.First().ID;
        }

        if (!availableVoices.Voices.Exists(voice => voice.ID == currentVoices.MaleVoice))
        {
            Utility.Log("MaleVoice was out of range, resetting to first voice available.");
            currentVoices.MaleVoice = availableVoices.Voices.First().ID;
        }

        AvailableVoices = availableVoices;
        
        return true;
    }

    public void Bark(Dialog dialog, bool isManualBark = false)
    {
        if (isManualBark && Main.Settings.InterruptPlaybackOnPlay)
        {
            StopSpeech();
            Utility.Log("Stopping previous speech for manual bark");
        }
        else if (VoiceAPI.IsSpeaking && Main.Settings.PlaybackBarkOnlyIfSilence)
        {
            return;
        }

        _speechFrameworkBehavior?.ClearDelayedActions();
        VoiceAPI.AddToSpeechQueue(dialog.ProcessedDialogString);
        TryStartDripping();
    }

    public void Speak(Dialog dialog)
    {
        if (Main.Settings.InterruptPlaybackOnPlay)
        {
            StopSpeech();
            Utility.Log("Stopping previous speech");
        }

        _speechFrameworkBehavior?.ClearDelayedActions();
        VoiceAPI.AddToSpeechQueue(dialog.ProcessedDialogString);
        TryStartDripping();
    }

    public void PlayCustomVO(string path)
    {
        if (Main.Settings.InterruptPlaybackOnPlay)
        {
            StopSpeech();
            Utility.Log("Stopping previous custom VO");
        }

        VoiceAPI.AddCustomVOToQueue(path);
        TryStartDripping();
    }

    public void StopSpeech()
    {
        _speechFrameworkBehavior?.ClearDelayedActions();
        VoiceAPI.StopSpeech();
    }

    public void SetSpeechCompleteCallback(SpeechCompleteDelegate callback)
    {
        _speechCompleteCallback = callback;
    }

    public bool HasAudioInArchive(string id)
    {
        return VoiceAPI.HasAudioInArchive(id);
    }

    [Conditional("DEBUG")]
    private static void PrintAvailableVoices()
    {
        Utility.Log("Available voices:");
        foreach (var availableVoice in AvailableVoices.Voices)
        {
            Utility.Log(availableVoice.ID);
        }
    }
    
    private static IEnumerator DripRoutine()
    {
        while (VoiceAPI.HasSpilloverTasks())
        {
            yield return null;
            VoiceAPI.DripTasks();
        }
    }

    private void TryStartDripping()
    {
        if (VoiceAPI.HasSpilloverTasks()) _speechFrameworkBehavior.StartRoutine();
    }

    public bool IsSpeaking => VoiceAPI.IsSpeaking;
    public float TotalEstimatedDuration => VoiceAPI.GetTotalEstimatedDuration();
}