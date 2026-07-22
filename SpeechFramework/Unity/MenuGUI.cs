using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using SpeechFramework.Voice;
using SpeechFramework.XMLData;
using UnityEngine;
using UnityModManagerNet;

namespace SpeechFramework.Unity;

public static class MenuGUI
{
    private static string _narratorPreviewText = "Speech Framework Mod for unity games - Narrator voice speech test";
    private static string _femalePreviewText = "Speech Framework Mod for unity games - Female voice speech test";
    private static string _malePreviewText = "Speech Framework Mod for unity games - Male voice speech test";

    public delegate void CustomSettingsDelegate(bool isDebug);

    private static UMMColorPicker _hoverColorPicker = new UMMColorPicker(Main.Settings.HoverColor);

    private class DropdownState
    {
        public bool IsOpen = false;
        public float ScrollPosition = 0f;
        public string SearchQuery = "";
        public string LastSearchQuery = null;
        public List<int> FilteredIndices = new List<int>();
    }

    private static Dictionary<Dialog.SpeakerType, DropdownState> _dropdownStates = new Dictionary<Dialog.SpeakerType, DropdownState>();

    // public static event CustomSettingsDelegate OnCustomSettings;

    public static void OnGui()
    {
        if (SpeechFramework.CachedEngines.Count != 0)
        {
            var currentEngineSettings = Main.Settings.GetCurrentEngineSettings();

            AddEngineSelector("TTS Engine (Switching to Sherpa and between Sherpa models will freeze the game for couple of seconds to load models into memory", ref Main.Settings.CurrentEngine);

            currentEngineSettings = Main.Settings.GetCurrentEngineSettings();

            AddModelSelector("Voice Model", ref currentEngineSettings.CurrentModel);
        }
        else
        {
            GUILayout.BeginHorizontal("", GUI.skin.box);
            GUILayout.Label("No Available engines found", GUILayout.ExpandWidth(false));
            GUILayout.EndHorizontal();
        }


        if (SpeechFramework.AvailableVoices.Voices.Count != 0)
        {
            AddVoicesSection();
        }
        else
        {
            GUILayout.BeginHorizontal("", GUI.skin.box);
            GUILayout.Label("No Available voices found", GUILayout.ExpandWidth(false));
            GUILayout.EndHorizontal();
        }


        AddTogglesSection();

        AddColorPicker("Color on text hover", ref Main.Settings.ColorOnHover, "Hover color", ref Main.Settings.HoverColorR, ref Main.Settings.HoverColorG, ref Main.Settings.HoverColorB, ref Main.Settings.HoverColorA);


        GUILayout.BeginVertical("", GUI.skin.box);

        GUILayout.BeginHorizontal();
        GUILayout.Label("Phonetic dictionary", GUILayout.ExpandWidth(false));
        GUILayout.Space(10);
        if (GUILayout.Button("Reload", GUILayout.ExpandWidth(false)))
            PhoneticDictionary.LoadDictionary();
        GUILayout.EndHorizontal();

        GUILayout.EndVertical();


        GUILayout.BeginVertical("", GUI.skin.box);

        GUILayout.BeginHorizontal();
        GUILayout.Label("Playback stop hotkey", GUILayout.ExpandWidth(false));
        GUILayout.Space(10);
        UnityModManager.UI.DrawKeybindingSmart(Main.Settings.PlaybackStopHotkey, "Hotkey", null, GUILayout.ExpandWidth(false));
        GUILayout.EndHorizontal();
        GUILayout.Space(5f);

        GUILayout.EndVertical();

        AddPlayTestStringDialog();
    }

    private static void AddVoiceSelector(string label, ref string voiceId, ref string previewString, ref int rate, ref int volume, ref int pitch, Dialog.SpeakerType type)
    {
        GUILayout.BeginVertical("", GUI.skin.box);

        GUILayout.BeginHorizontal();
        GUILayout.Label(label, GUILayout.ExpandWidth(false));
        GUILayout.EndHorizontal();

        var voicesList = SpeechFramework.AvailableVoices.Voices;

        if (voicesList == null || voicesList.Count == 0)
        {
            GUILayout.Label("No voices available.");
            GUILayout.EndVertical();
            return;
        }

        var tmpId = voiceId;
        int selectedIndex = voicesList.FindIndex(v => v.ID == tmpId);

        if (selectedIndex < 0 || selectedIndex >= voicesList.Count)
        {
            selectedIndex = 0;
            voiceId = voicesList[selectedIndex].ID;
        }

        if (!_dropdownStates.TryGetValue(type, out var state))
        {
            state = new DropdownState();
            _dropdownStates[type] = state;
        }

        GUILayout.BeginHorizontal();
        GUILayout.Label("Selected Voice:", GUILayout.Width(110));

        GUILayout.BeginVertical();

        var currentVoice = voicesList[selectedIndex];
        if (GUILayout.Button($"{currentVoice.Name} | {currentVoice.Nationality}", GUILayout.Width(600)))
        {
            state.IsOpen = !state.IsOpen;
            if (state.IsOpen) state.LastSearchQuery = null;
        }

        if (state.IsOpen)
        {
            GUILayout.BeginVertical("box", GUILayout.Width(600));

            GUILayout.BeginHorizontal();
            GUILayout.Label("Search:", GUILayout.MinWidth(50));
            state.SearchQuery = GUILayout.TextField(state.SearchQuery, GUILayout.Width(450));
            GUILayout.EndHorizontal();

            if (state.SearchQuery != state.LastSearchQuery)
            {
                state.FilteredIndices.Clear();
                for (int i = 0; i < voicesList.Count; i++)
                {
                    if (string.IsNullOrEmpty(state.SearchQuery) ||
                        voicesList[i].Name.IndexOf(state.SearchQuery, StringComparison.OrdinalIgnoreCase) >= 0 ||
                        voicesList[i].Nationality.IndexOf(state.SearchQuery, StringComparison.OrdinalIgnoreCase) >= 0)
                    {
                        state.FilteredIndices.Add(i);
                    }
                }

                state.LastSearchQuery = state.SearchQuery;
                state.ScrollPosition = 0f;
            }

            int maxVisibleItems = 10;

            GUILayout.BeginHorizontal();

            GUILayout.BeginVertical();
            int startIndex = Mathf.FloorToInt(state.ScrollPosition);

            for (int i = 0; i < maxVisibleItems; i++)
            {
                int dataIndex = startIndex + i;

                if (dataIndex < state.FilteredIndices.Count)
                {
                    int realVoiceIndex = state.FilteredIndices[dataIndex];
                    var v = voicesList[realVoiceIndex];

                    if (GUILayout.Button($"{v.Name} | {v.Nationality}", "label"))
                    {
                        voiceId = v.ID;
                        state.IsOpen = false;
                        state.SearchQuery = "";
                    }

                    DrawUnderline(600);
                }
                else
                {
                    GUILayout.Space(22);
                }
            }

            GUILayout.EndVertical();

            if (state.FilteredIndices.Count > maxVisibleItems)
            {
                float maxScroll = state.FilteredIndices.Count - maxVisibleItems;

                state.ScrollPosition = GUILayout.VerticalScrollbar(
                    state.ScrollPosition, 
                    maxVisibleItems, 
                    0f, 
                    state.FilteredIndices.Count,
                    GUILayout.ExpandHeight(true)
                );

                if (Event.current.type == EventType.ScrollWheel)
                {
                    state.ScrollPosition += Event.current.delta.y * 1.5f;
                    Event.current.Use(); 
                }

                state.ScrollPosition = Mathf.Clamp(state.ScrollPosition, 0f, maxScroll);
            }

            GUILayout.EndHorizontal();
            GUILayout.EndVertical();
        }

        GUILayout.EndVertical();
        GUILayout.EndHorizontal();
        
        if (SpeechFramework.CachedEngineSupportsSpeed)
        {
            GUILayout.BeginHorizontal();
            GUILayout.Label("Speech rate", GUILayout.ExpandWidth(false));
            GUILayout.Space(10);
            rate = (int)GUILayout.HorizontalSlider(rate, -10, 10, GUILayout.Width(300f));
            GUILayout.Label($" {rate}", GUILayout.ExpandWidth(false));
            GUILayout.EndHorizontal();
        }

        if (SpeechFramework.CachedEngineSupportsVolume)
        {
            GUILayout.BeginHorizontal();
            GUILayout.Label("Speech volume", GUILayout.ExpandWidth(false));
            GUILayout.Space(10);
            volume = (int)GUILayout.HorizontalSlider(volume, 0, 100, GUILayout.Width(300f));
            GUILayout.Label($" {volume}", GUILayout.ExpandWidth(false));
            GUILayout.EndHorizontal();
        }

        if (SpeechFramework.CachedEngineSupportsPitch)
        {
            GUILayout.BeginHorizontal();
            GUILayout.Label("Speech pitch", GUILayout.ExpandWidth(false));
            pitch = (int)GUILayout.HorizontalSlider(pitch, -10, 10, GUILayout.Width(300f));
            GUILayout.Label($" {pitch}", GUILayout.ExpandWidth(false));
            GUILayout.EndHorizontal();
        }

        GUILayout.BeginHorizontal();
        GUILayout.Label("Preview voice", GUILayout.ExpandWidth(false));
        GUILayout.Space(10);
        previewString = GUILayout.TextField(previewString, GUILayout.Width(700f));

        if (GUILayout.Button("Play", GUILayout.ExpandWidth(true)))
            SpeechFramework.Instance.Speak(new Dialog([(type, previewString)]));

        GUILayout.EndHorizontal();

        GUILayout.EndVertical();
    }

    private static void AddEngineSelector(string label, ref EngineType currentEngine)
    {
        GUILayout.BeginVertical("", GUI.skin.box);

        GUILayout.BeginHorizontal();
        GUILayout.Label(label, GUILayout.ExpandWidth(false));
        GUILayout.EndHorizontal();

        var enginesList = SpeechFramework.CachedEngines;

        if (enginesList == null || enginesList.Count == 0)
        {
            GUILayout.Label("No engines available.");
            GUILayout.EndVertical();
            return;
        }

        if (enginesList.Count == 1)
        {
            GUILayout.Label(enginesList[0], GUILayout.ExpandWidth(false));

            if (Enum.TryParse(enginesList[0], true, out EngineType singleEngine))
            {
                if (currentEngine != singleEngine)
                {
                    currentEngine = singleEngine;
                    var model = Main.Settings.GetEngineSettings(singleEngine).CurrentModel;
                    SpeechFramework.ChangeEngine(currentEngine, model);
                }
            }
        }
        else
        {
            var currentEngineName = currentEngine.ToString();
            int selectedIndex = enginesList.FindIndex(e => string.Equals(e, currentEngineName, StringComparison.OrdinalIgnoreCase));
            if (selectedIndex < 0) selectedIndex = 0;

            GUILayout.BeginHorizontal();

            int newSelectedIndex = GUILayout.SelectionGrid(
                selectedIndex,
                enginesList.Select(e => new GUIContent(e)).ToArray(),
                Mathf.Min(4, enginesList.Count)
            );

            if (newSelectedIndex != selectedIndex)
            {
                if (Enum.TryParse(enginesList[newSelectedIndex], true, out EngineType parsedEngine))
                {
                    currentEngine = parsedEngine;
                    var model = Main.Settings.GetEngineSettings(parsedEngine).CurrentModel;
                    SpeechFramework.ChangeEngine(currentEngine, model);
                }
            }

            GUILayout.EndHorizontal();
        }

        GUILayout.EndVertical();
    }

    private static void AddModelSelector(string label, ref string currentModel)
    {
        if (!SpeechFramework.CachedEngineSupportsModels) return;

        GUILayout.BeginVertical("", GUI.skin.box);

        GUILayout.BeginHorizontal();
        GUILayout.Label(label, GUILayout.ExpandWidth(false));
        GUILayout.EndHorizontal();

        var modelsList = SpeechFramework.CachedModels;

        if (modelsList == null || modelsList.Count == 0)
        {
            GUILayout.Label("No models available.");
            GUILayout.EndVertical();
            return;
        }

        if (modelsList.Count == 1)
        {
            GUILayout.Label(modelsList[0], GUILayout.ExpandWidth(false));

            if (currentModel != modelsList[0])
            {
                currentModel = modelsList[0];
                SpeechFramework.ChangeModel(currentModel);
            }
        }
        else
        {
            var currentModelTmp = currentModel;
            int selectedIndex = modelsList.FindIndex(m => m == currentModelTmp);

            if (selectedIndex < 0)
            {
                selectedIndex = 0;
                currentModel = modelsList[selectedIndex];
                SpeechFramework.ChangeModel(currentModel);
            }

            GUILayout.BeginHorizontal();

            int newSelectedIndex = GUILayout.SelectionGrid(
                selectedIndex,
                modelsList.Select(m => new GUIContent(m)).ToArray(),
                Mathf.Min(4, modelsList.Count)
            );

            if (newSelectedIndex != selectedIndex)
            {
                currentModel = modelsList[newSelectedIndex];
                SpeechFramework.ChangeModel(currentModel);
            }

            GUILayout.EndHorizontal();
        }

        GUILayout.EndVertical();
    }

    private static void AddColorPicker(string enableLabel, ref bool enabledBool, string colorLabel, ref float r, ref float g, ref float b)
    {
        float a = 1;
        AddColorPicker(enableLabel, ref enabledBool, colorLabel, ref r, ref g, ref b, ref a, false);
    }

    private static void AddColorPicker(string enableLabel, ref bool enabledBool, string colorLabel, ref float r, ref float g, ref float b, ref float a, bool useAlpha = true)
    {
        GUILayout.BeginVertical("", GUI.skin.box);
        GUILayout.BeginHorizontal();
        GUILayout.Label(enableLabel, GUILayout.ExpandWidth(false));
        enabledBool = GUILayout.Toggle(enabledBool, "Enabled");
        GUILayout.EndHorizontal();

        if (Main.Settings.ColorOnHover && _hoverColorPicker.Draw())
        {
            Main.Settings.HoverColor = _hoverColorPicker.CurrentColor;
        }

        GUILayout.EndVertical();
    }

    private static Texture2D GetColorPreview(ref float r, ref float g, ref float b, ref float a)
    {
        var texture = new Texture2D(20, 20);
        for (var y = 0; y < texture.height; y++)
        {
            for (var x = 0; x < texture.width; x++)
            {
                texture.SetPixel(x, y, new Color(r, g, b, a));
            }
        }

        texture.Apply();
        return texture;
    }

    [Conditional("DEBUG")]
    private static void AddPlayTestStringDialog()
    {
        GUILayout.BeginVertical("", GUI.skin.box);
        GUILayout.BeginHorizontal();
        GUILayout.Label("Play test dialog", GUILayout.ExpandWidth(false));
        GUILayout.Space(10);
        if (GUILayout.Button("Play", GUILayout.ExpandWidth(true)))
            SpeechFramework.Instance.Speak(new Dialog([
                (Dialog.SpeakerType.Narrator, "Speech Framework Mod for unity games"),
                (Dialog.SpeakerType.Male, "Speech Framework Mod for unity games"),
                (Dialog.SpeakerType.Narrator, "Speech Framework Mod for unity games"),
                (Dialog.SpeakerType.Female, "Speech Framework Mod for unity games"),
            ]));
        GUILayout.EndHorizontal();
        GUILayout.EndVertical();

        GUILayout.BeginVertical("", GUI.skin.box);
        GUILayout.BeginHorizontal();
        GUILayout.Label("Log speech", GUILayout.ExpandWidth(false));
        Main.Settings.LogVoicedLines = GUILayout.Toggle(Main.Settings.LogVoicedLines, "Enabled");
        GUILayout.EndHorizontal();
        GUILayout.EndVertical();
    }

    private static void AddBoolToggle(string labelText, ref bool option, bool showCondition = true, string toggleText = "Enabled")
    {
        if (!showCondition) return;

        GUILayout.BeginHorizontal();
        GUILayout.Label(labelText, GUILayout.Width(800));
        option = GUILayout.Toggle(option, toggleText);
        GUILayout.EndHorizontal();

        DrawUnderline();
    }

    private static void AddSlider(string labelText, ref int value, int min = 0, int max = 100)
    {
        GUILayout.BeginHorizontal();
        GUILayout.Label(labelText, GUILayout.Width(800));
        value = (int)GUILayout.HorizontalSlider(value, min, max, GUILayout.Width(300f));
        GUILayout.Label($" {value}", GUILayout.ExpandWidth(false));
        GUILayout.EndHorizontal();
        DrawUnderline();
    }

    private static void AddSlider(string labelText, ref float value, float min = 0, float max = 100)
    {
        GUILayout.BeginHorizontal();
        GUILayout.Label(labelText, GUILayout.Width(800));
        value = GUILayout.HorizontalSlider(value, min, max, GUILayout.Width(300f));
        GUILayout.Label($" {value}", GUILayout.ExpandWidth(false));
        GUILayout.EndHorizontal();
        DrawUnderline();
    }

    private static void AddSliderWithStep(string labelText, ref float value, float min = 0, float max = 100)
    {
        GUILayout.BeginHorizontal();
        GUILayout.Label(labelText, GUILayout.Width(800));
        var rawValue = GUILayout.HorizontalSlider(value, min, max, GUILayout.Width(300f));
        value = Mathf.Round(rawValue * 10f) / 10f;
        GUILayout.Label($" {value:F1}", GUILayout.ExpandWidth(false));
        GUILayout.EndHorizontal();
        DrawUnderline();
    }

    private static void AddFloatBox(string labelText, ref float value)
    {
        GUILayout.BeginHorizontal();
        GUILayout.Label(labelText, GUILayout.ExpandWidth(false));
        GUILayout.Space(10);
        var inputText = GUILayout.TextField(value.ToString(), GUILayout.Width(100f));
        if (float.TryParse(inputText, out var parsedResult))
        {
            value = parsedResult;
        }

        GUILayout.EndHorizontal();
    }

    private static void AddVoicesSection()
    {
        var currentEngineData = Main.Settings.GetCurrentEngineSettings();
        var currentVoices = currentEngineData.GetCurrentVoiceSettings();

        AddVoiceSelector("Narrator Voice", ref currentVoices.NarratorVoice, ref _narratorPreviewText, ref currentVoices.NarratorRate, ref currentVoices.NarratorVolume, ref currentVoices.NarratorPitch, Dialog.SpeakerType.Narrator);

        GUILayout.BeginVertical("Playback voices", GUI.skin.box);

        GUILayout.BeginHorizontal();
        GUILayout.Label("Use gender specific voices", GUILayout.ExpandWidth(false));
        Main.Settings.UseGenderSpecificVoices = GUILayout.Toggle(Main.Settings.UseGenderSpecificVoices, "Enabled");
        GUILayout.EndHorizontal();

        GUILayout.EndVertical();

        if (!Main.Settings.UseGenderSpecificVoices) return;

        AddVoiceSelector("Female Voice", ref currentVoices.FemaleVoice, ref _femalePreviewText, ref currentVoices.FemaleRate, ref currentVoices.FemaleVolume, ref currentVoices.FemalePitch, Dialog.SpeakerType.Female);
        AddVoiceSelector("Male Voice", ref currentVoices.MaleVoice, ref _malePreviewText, ref currentVoices.MaleRate, ref currentVoices.MaleVolume, ref currentVoices.MalePitch, Dialog.SpeakerType.Male);
    }

    private static void DrawUnderline(float width = 900)
    {
        Rect lineRect = GUILayoutUtility.GetRect(1, 1, GUILayout.ExpandWidth(true));

        if (Event.current.type == EventType.Repaint)
        {
            Color defaultColor = GUI.color;
            GUI.color = new Color(1f, 1f, 1f, 0.1f);

            GUI.DrawTexture(lineRect, Texture2D.whiteTexture);

            GUI.color = defaultColor;
        }

        GUILayout.Space(4);
    }

    private static void AddTogglesSection()
    {
        GUILayout.BeginVertical("", GUI.skin.box);

        AddBoolToggle("Interrupt speech on play", ref Main.Settings.InterruptPlaybackOnPlay);
        AddBoolToggle("Stop playback on loading", ref Main.Settings.AutoStopPlaybackOnLoading);
        AddBoolToggle("Auto play dialog", ref Main.Settings.AutoPlay);
        AddBoolToggle("Auto continue dialog (if button available)", ref Main.Settings.AutoContinue);
        AddBoolToggle("Enable play buttons", ref Main.Settings.EnablePlayButtons);

        AddBoolToggle("Playback examinables", ref Main.Settings.PlaybackExaminables);
        AddBoolToggle("Playback barks", ref Main.Settings.PlaybackBarks);
        if (Main.Settings.PlaybackBarks)
        {
            AddBoolToggle("   └─ Play off-screen barks", ref Main.Settings.PlayOffscreenBarks);
        }

        AddBoolToggle("Stop playback on window close", ref Main.Settings.StopPlaybackOnWindowClose);
        AddBoolToggle("Only use cloned voice for companions and narrator", ref Main.Settings.OnlyCompanionsAndNarrator);
        AddBoolToggle("Enable fallback TTS if cloned voices do not exist", ref Main.Settings.EnableFallbackTTS, SpeechFramework.CachedEngines.Count > 0);

        AddBoolToggle("Skip narrator lines", ref Main.Settings.SkipNarratorLines, SpeechFramework.CachedEngines.Count > 0);
        if (Main.Settings.SkipNarratorLines)
        {
            AddBoolToggle("   └─ Don't skip if entire dialog is narrated", ref Main.Settings.PlayNarratorOnlyDialogs);
        }

        AddSlider("Pregenerated VA's volume", ref Main.Settings.PregeneratedVAVolume);
        AddSlider("Delay between speech segments (ms)", ref Main.Settings.DelayBetweenSegments, 0, 2000);
        AddSliderWithStep("Auto continue delay in seconds", ref Main.Settings.AutoContinueDelay, 0, 5);

        GUILayout.EndVertical();
    }
}