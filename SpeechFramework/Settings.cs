using System;
using System.Collections.Generic;
using UnityEngine;
using UnityModManagerNet;

namespace SpeechFramework;

public class Settings : UnityModManager.ModSettings
{
    /*
     * DEPRECATED, used for save migration
     */

    #region Deprecetad

    // public string NarratorVoice = "";
    // public string FemaleVoice = "";
    // public string MaleVoice = "";
    // public int NarratorRate = 0;
    // public int NarratorVolume = 100;
    // public int NarratorPitch = 0;
    //
    // public int FemaleRate = 0;
    // public int FemaleVolume = 100;
    // public int FemalePitch = 0;
    //
    // public int MaleRate = 0;
    // public int MaleVolume = 100;
    // public int MalePitch = 0;

    #endregion

    public int ConfigVersion = 2;

    public bool UseGenderSpecificVoices = true;

    public bool LogVoicedLines = false;

    public bool AutoPlay = true;
    public bool AutoPlayIgnoreVoice = false;
    public bool AutoContinue = true;


    public bool ColorOnHover = true;
    public float HoverColorR = 0f;
    public float HoverColorG = 0f;
    public float HoverColorB = 0.5f;
    public float HoverColorA = 1f;

    public bool FontStyleOnHover = true;
    public bool[] FontStyles = [false, false, false, true, false, false, false, false, false, false, false];

    public bool InterruptPlaybackOnPlay = true;
    public bool PlaybackBarks = true;
    public bool PlaybackExaminables = true;
    public bool PlaybackBarkOnlyIfSilence = true;
    public bool PlayOffscreenBarks = false; 
    
    public bool PlaybackBarksInVicinity = false;
    public bool ShowNotificationOnPlaybackStop = true;

    public bool ShowPlaybackOfDialogAnswers = true;
    public bool SayDialogAnswerNumber = false;
    public bool DialogAnswerColorOnHover = true;
    public float DialogAnswerHoverColorR = 0.15f;
    public float DialogAnswerHoverColorG = 0.75f;
    public float DialogAnswerHoverColorB = 0.75f;

    public bool AutoStopPlaybackOnLoading = false;
    public bool EnablePlayButtons = true;
    public bool StopPlaybackOnWindowClose = false;
    public bool OnlyCompanionsAndNarrator = false;
    public bool EnableFallbackTTS = true;

    public bool SkipNarratorLines = false;
    public bool PlayNarratorOnlyDialogs = true;
    
    public int PregeneratedVAVolume = 100;
    public float AutoContinueDelay = 0.5f;
    public int DelayBetweenSegments = 50;
    
    #region EngineSettings

    public EngineType CurrentEngine = Utility.IsNonWindows() ? EngineType.Sherpa : EngineType.SAPI;

    [Serializable]
    public class VoiceSettings
    {
        public string NarratorVoice = "";
        public string FemaleVoice = "";
        public string MaleVoice = "";

        public int NarratorRate = 0;
        public int NarratorVolume = 100;
        public int NarratorPitch = 0;

        public int FemaleRate = 0;
        public int FemaleVolume = 100;
        public int FemalePitch = 0;

        public int MaleRate = 0;
        public int MaleVolume = 100;
        public int MalePitch = 0;

        public VoiceSettings()
        {
        }
    }

    [Serializable]
    public class ModelKVPair
    {
        public string Key = ""; // Model Name
        public VoiceSettings Value = new();

        public ModelKVPair()
        {
        }

        public ModelKVPair(string key, VoiceSettings value)
        {
            Key = key;
            Value = value;
        }
    }

    public class EngineSettings
    {
        public string CurrentModel = "";
        public List<ModelKVPair> Models = []; // Stores voices per model

        public EngineSettings()
        {
        }

        public VoiceSettings GetVoiceSettings(string modelName)
        {
            modelName ??= "";

            var pair = Models.Find(x => x.Key == modelName);
            if (pair == null)
            {
                pair = new ModelKVPair(modelName, new VoiceSettings());
                Models.Add(pair);
            }

            return pair.Value;
        }
        
        public VoiceSettings GetCurrentVoiceSettings()
        {
            return GetVoiceSettings(CurrentModel);
        }
    }

    [Serializable]
    public class KVPair
    {
        public EngineType Key;
        public EngineSettings Value = new();

        public KVPair()
        {
        }

        public KVPair(EngineType key, EngineSettings value)
        {
            Key = key;
            Value = value;
        }
    }

    public List<KVPair> EnginesSettings = []; // Must start empty to prevent duplication!

    public EngineSettings GetEngineSettings(EngineType type)
    {
        var pair = EnginesSettings.Find(x => x.Key == type);
        if (pair == null)
        {
            pair = new KVPair(type, new EngineSettings());
            EnginesSettings.Add(pair);
        }

        return pair.Value;
    }

    public EngineSettings GetCurrentEngineSettings()
    {
        return GetEngineSettings(CurrentEngine);
    }

    #endregion

    public KeyBinding PlaybackStopHotkey = new() { keyCode = KeyCode.S, modifiers = 1 };

    public Color HoverColor
    {
        get => new(HoverColorR, HoverColorG, HoverColorB, HoverColorA);
        set => (HoverColorR, HoverColorG, HoverColorB, HoverColorA) = (value.r, value.g, value.b, value.a);
    }

    public override void Save(UnityModManager.ModEntry modEntry)
    {
        Save(this, modEntry);
    }
}