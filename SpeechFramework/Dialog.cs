using System;
using System.Collections.Generic;
using System.Text;

namespace SpeechFramework;

public class Dialog
{
    private const string _dialogueBegin = "<dialogue>";
    private const string _dialogueEnd = "</dialogue>";
    private const string _voiceEnd = "</voice>";
    
    private static readonly System.Text.RegularExpressions.Regex _cleanRegex = 
        new(@"[\""“”«»「」『』„\n\r\t]", System.Text.RegularExpressions.RegexOptions.Compiled);

    private List<(SpeakerType, string)> _dialog = [];

    public enum SpeakerType
    {
        Narrator,
        Male,
        Female
    }

    public string ProcessedDialogString => ProcessDialog();

    public Dialog()
    {
    }

    public Dialog((SpeakerType, string)[] dialog)
    {
        foreach (var element in dialog)
        {
            _dialog.Add(element);
        }
    }

    public void AddLine(SpeakerType speakerType, string text)
    {
        _dialog.Add((speakerType, text));
    }

    private string BuildVoiceTag(string speaker, int speed, int pitch, int volume, int delay)
    {
        return $"<voice speaker=\"{speaker}\" speed=\"{speed}\" pitch=\"{pitch}\" volume=\"{volume}\" delay=\"{delay}\">";
    }

    private string ProcessDialog()
    {
        if (_dialog.Count == 0)
            return "";

        var hasDirectSpeech = _dialog.Exists(x => x.Item1 != SpeakerType.Narrator);
        var skipNarrator = false;

        if (Main.Settings.SkipNarratorLines)
        {
            if (hasDirectSpeech || !Main.Settings.PlayNarratorOnlyDialogs)
            {
                skipNarrator = true;
            }
        }

        if (skipNarrator && !hasDirectSpeech)
            return "";
        
        var engineConfig = Main.Settings.GetCurrentEngineSettings();
        var voiceConfig = engineConfig.GetVoiceSettings(engineConfig.CurrentModel);
        var delayMs = Main.Settings.DelayBetweenSegments;

        var stringBuilder = new StringBuilder();
        stringBuilder.Append(_dialogueBegin);

        foreach (var (speakerType, text) in _dialog)
        {
            if (skipNarrator && speakerType == SpeakerType.Narrator)
                continue;
            
            string voiceStart;

            if (Main.Settings.UseGenderSpecificVoices)
            {
                voiceStart = speakerType switch
                {
                    SpeakerType.Narrator => BuildVoiceTag(voiceConfig.NarratorVoice, voiceConfig.NarratorRate, voiceConfig.NarratorPitch, voiceConfig.NarratorVolume, delayMs),
                    SpeakerType.Female => BuildVoiceTag(voiceConfig.FemaleVoice, voiceConfig.FemaleRate, voiceConfig.FemalePitch, voiceConfig.FemaleVolume, delayMs),
                    SpeakerType.Male => BuildVoiceTag(voiceConfig.MaleVoice, voiceConfig.MaleRate, voiceConfig.MalePitch, voiceConfig.MaleVolume, delayMs),
                    _ => throw new ArgumentOutOfRangeException(nameof(SpeakerType), speakerType, null)
                };
            }
            else
            {
                voiceStart = BuildVoiceTag(voiceConfig.NarratorVoice, voiceConfig.NarratorRate, voiceConfig.NarratorPitch, voiceConfig.NarratorVolume, delayMs);
            }

            stringBuilder.Append(voiceStart);
            
            stringBuilder.Append(Voice.PhoneticDictionary.PrepareText(text));
            
            stringBuilder.Append(_voiceEnd);
        }

        stringBuilder.Append(_dialogueEnd);

        return stringBuilder.ToString();
    }

    public override string ToString()
    {
        var stringBuilder = new StringBuilder();
        foreach (var (speakerType, text) in _dialog)
        {
            stringBuilder.Append(speakerType);
            stringBuilder.Append(":");
            stringBuilder.Append(text);
            stringBuilder.Append("\n");
        }

        return stringBuilder.ToString();
    }

    public static implicit operator string(Dialog instance)
    {
        return instance.ToString();
    }
}

public static class DialogHelpers
{
    public static void Speak(this Dialog dialog)
    {
#if DEBUG
        Utility.TimeIt(() => SpeechFramework.Instance.Speak(dialog), "Speak");
#else
        SpeechFramework.Instance.Speak(dialog);
#endif
    }

    public static void Bark(this Dialog dialog, bool isManualBark = false)
    {
#if DEBUG
        Utility.TimeIt(() => SpeechFramework.Instance.Bark(dialog, isManualBark), "Bark");
#else
        SpeechFramework.Instance.Bark(dialog, isManualBark);
#endif
    }
}