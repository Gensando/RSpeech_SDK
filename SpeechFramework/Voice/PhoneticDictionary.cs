using Newtonsoft.Json;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;

namespace SpeechFramework.Voice;

public static class PhoneticDictionary
{
    private static List<(Regex Pattern, string Replacement)> _phoneticReplacements;

    private static readonly object _lock = new();

    private static readonly Regex _cleanRegex =
        new(@"[\""“”«»「」『』„\n\r\t]", RegexOptions.Compiled);

    private static readonly Regex _dateRegex =
        new(@"([0-9]{2})/([0-9]{2})/([0-9]{4})", RegexOptions.Compiled);

    public static string PrepareText(this string text)
    {
        if (string.IsNullOrWhiteSpace(text)) return text;

        EnsureDictionaryLoaded();

        text = text.ToLower();
        text = _cleanRegex.Replace(text, "");
        text = text.Trim();

        text = _dateRegex.Replace(text, "$1 / $2 / $3");

        foreach (var entry in _phoneticReplacements)
        {
            text = entry.Pattern.Replace(text, entry.Replacement);
        }

        return text;
    }

    private static void EnsureDictionaryLoaded()
    {
        if (_phoneticReplacements != null) return;

        lock (_lock)
        {
            if (_phoneticReplacements == null)
            {
                LoadDictionary();
            }
        }
    }

    public static void LoadDictionary()
    {
        Utility.Log("Loading phonetic dictionary...");
        Dictionary<string, string> rawDictionary;

        try
        {
            var file = Path.Combine(Main.ModFolderPath!, "PhoneticDictionary.json");

            if (File.Exists(file))
            {
                var json = File.ReadAllText(file, Encoding.UTF8);
                rawDictionary = JsonConvert.DeserializeObject<Dictionary<string, string>>(json)
                                ?? GetBackupDictionary();
            }
            else
            {
                Utility.LogWarning("PhoneticDictionary.json not found! Loading backup dictionary.");
                rawDictionary = GetBackupDictionary();
            }
        }
        catch (Exception ex)
        {
            Utility.LogException(ex);
            Utility.LogWarning("Loading backup dictionary due to exception!");
            rawDictionary = GetBackupDictionary();
        }

        var compiledList = new List<(Regex, string)>();

        foreach (var kvp in rawDictionary)
        {
            try
            {
                var regex = new Regex(kvp.Key.ToLower(), RegexOptions.Compiled | RegexOptions.IgnoreCase);
                compiledList.Add((regex, kvp.Value));
            }
            catch (ArgumentException ex)
            {
                Utility.LogWarning($"Invalid regex in Phonetic Dictionary key '{kvp.Key}': {ex.Message}");
            }
        }

        _phoneticReplacements = compiledList;

        PrintDictionary();
    }

    [Conditional("DEBUG")]
    private static void PrintDictionary()
    {
        foreach (var entry in _phoneticReplacements)
        {
            Utility.Log($"{entry.Pattern}={entry.Replacement}");
        }
    }

    private static Dictionary<string, string> GetBackupDictionary()
    {
        return new Dictionary<string, string>
        {
            { "servitor", "servitur" }
        };
    }
}