using System;
using System.Collections.Generic;
using System.Linq;
using SpeechFramework.Unity;
using UnityEngine;
using UnityModManagerNet;

namespace SpeechFramework;

[EnableReloading]
public static class Main
{
    public static Settings Settings;
    public static bool Enabled;
    public static string ModFolderPath;

    public static bool Load(UnityModManager.ModEntry modEntry)
    {
        Utility.Logger = modEntry.Logger;
        Utility.Log("Loading Speech Framework mod");

        ModFolderPath = modEntry.Path;

        modEntry!.OnToggle = OnToggle;
        modEntry!.OnSaveGUI = OnSaveGui;
        modEntry!.OnGUI = OnGui;
        modEntry!.OnUpdate = OnUpdate;
        
        modEntry!.OnShowGUI = OnShowGUI;
        modEntry!.OnHideGUI = OnHideGUI;
        
        Settings = UnityModManager.ModSettings.Load<Settings>(modEntry);
        
        if (Utility.IsNonWindows() && Settings.CurrentEngine == EngineType.SAPI)
        {
            modEntry.Logger.Log("Invalid engine loaded from XML for Proton.");
            Settings.CurrentEngine = EngineType.Sherpa; 
            Settings.Save(modEntry);
        }

        try
        {
            NativeLibLoader.Init(modEntry.Path);
            
            return SpeechFramework.Instance.Initialize();
        }
        catch (Exception ex)
        {
            modEntry.Logger.Log($"ERROR: {ex.Message}");
            return false;
        }


        return true;
    }

    private static void OnGui(UnityModManager.ModEntry modEntry)
    {
        if (Enabled)
            MenuGUI.OnGui();
    }

    private static bool OnToggle(UnityModManager.ModEntry modEntry, bool value)
    {
        Enabled = value;
        return true;
    }

    private static void OnSaveGui(UnityModManager.ModEntry modEntry)
    {
        Settings?.Save(modEntry);
    }

    private static void OnUpdate(UnityModManager.ModEntry modEntry, float dt)
    {
        if (Settings?.PlaybackStopHotkey.Up() == true)
            SpeechFramework.Instance.StopSpeech();
    }

    private static void OnShowGUI(UnityModManager.ModEntry modEntry)
    {
        UMMClickBlocker.Show();
    }

    private static void OnHideGUI(UnityModManager.ModEntry modEntry)
    {
        UMMClickBlocker.Hide();
    }
}