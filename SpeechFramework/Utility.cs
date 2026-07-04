using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Diagnostics;
using System.IO;
using UnityEngine;
using UnityModManagerNet;
using Debug = UnityEngine.Debug;
using Object = UnityEngine.Object;

namespace SpeechFramework;

public static class NativeLibLoader
{
    // --- Windows API ---
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr AddDllDirectory(string lpPathName);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool SetDefaultDllDirectories(uint directoryFlags);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr LoadLibraryEx(string lpLibFileName, IntPtr hFile, uint dwFlags);

    [DllImport("kernel32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    private static extern bool SetDllDirectory(string lpPathName);

    private const uint LOAD_LIBRARY_SEARCH_DEFAULT_DIRS = 0x00001000;
    private const uint LOAD_LIBRARY_SEARCH_USER_DIRS = 0x00000400;
    private const uint LOAD_WITH_ALTERED_SEARCH_PATH = 0x00000008;

    // --- Linux API ---
    private const int RTLD_NOW_GLOBAL = 0x00102;

    [DllImport("libdl.so.2", EntryPoint = "dlopen")]
    private static extern IntPtr linux_dlopen(string filename, int flags);

    [DllImport("libdl.so.2", EntryPoint = "dlerror")]
    private static extern IntPtr linux_dlerror();

    public static void Init(string absolutePath)
    {
        if (Application.platform == RuntimePlatform.WindowsPlayer)
        {
            LoadWindows(absolutePath);
        }
        else if (Application.platform == RuntimePlatform.LinuxPlayer)
        {
            LoadLinux(absolutePath);
        }
    }

    private static void LoadWindows(string absolutePath)
    {
        var isCudaBuild = File.Exists(Path.Combine(absolutePath, "onnxruntime_providers_cuda.dll"));
        Utility.Log($"[NativeLoader] Initializing Windows (Mode: {(isCudaBuild ? "CUDA" : "CPU")}) - PORTABLE MODE");

        var flags = LOAD_LIBRARY_SEARCH_USER_DIRS | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS;
        SetDefaultDllDirectories(flags);
        AddDllDirectory(absolutePath);
        AddDllDirectory(Path.Combine(absolutePath, "dependencies"));
    }

    private static void LoadLinux(string absolutePath)
    {
        bool isCudaBuild = File.Exists(Path.Combine(absolutePath, "libonnxruntime_providers_cuda.so"));


        var loadQueue = new List<string>();


        if (isCudaBuild)
        {
            string existingPath = Environment.GetEnvironmentVariable("LD_LIBRARY_PATH");

            string newPath = string.IsNullOrEmpty(existingPath) ? absolutePath : $"{absolutePath}:{existingPath}";

            Environment.SetEnvironmentVariable("LD_LIBRARY_PATH", newPath);
            
            loadQueue.AddRange([
                // 1. Core CUDA Runtimes
                "dependencies/libcudart.so.11",

                // 2. NVRTC Compiler
                "dependencies/libnvrtc-builtins.so.11.8",
                "dependencies/libnvrtc.so.11.2",

                // 3. Math Libraries
                "dependencies/libcublasLt.so.11",
                "dependencies/libcublas.so.11",
                "dependencies/libcurand.so.10",
                "dependencies/libcufft.so.10",
                
                // 4. cuDNN Libraries
                "dependencies/libcudnn_ops_infer.so.8",
                "dependencies/libcudnn_ops_train.so.8",
                "dependencies/libcudnn_cnn_infer.so.8",
                "dependencies/libcudnn_cnn_train.so.8",
                "dependencies/libcudnn_adv_infer.so.8",  
                "dependencies/libcudnn_adv_train.so.8",
                "dependencies/libcudnn.so.8",

                // 5. Main ONNX Runtime Library
                "libonnxruntime.so",

                // "libonnxruntime_providers_shared.so",
                // "libonnxruntime_providers_cuda.so"
            ]);
        }
        else
        {
            loadQueue.Add("libonnxruntime.so");
        }

        loadQueue.AddRange([
            "libsherpa-onnx-c-api.so",
            "libsherpa-onnx-cxx-api.so",
            "libVoiceAPI.so"
        ]);

        foreach (string so in loadQueue)
        {
            string fullPath = Path.Combine(absolutePath, so);
            if (!File.Exists(fullPath))
            {
                if (isCudaBuild && so.Contains("cuda")) throw new FileNotFoundException($"Missing: {so}");
                continue;
            }

            if (linux_dlopen(fullPath, RTLD_NOW_GLOBAL) == IntPtr.Zero)
            {
                string msg = Marshal.PtrToStringAnsi(linux_dlerror());
                throw new Exception($"dlopen failed: {so} -> {msg}");
            }
        }
    }
}

public static class Utility
{
    public static UnityModManager.ModEntry.ModLogger Logger = null;

    [Conditional("DEBUG")]
    public static void UnityLog(string message)
    {
        Debug.Log($"[SpeechFrameWork] {message}");
    }

    [Conditional("DEBUG")]
    public static void Log(string message)
    {
        Logger?.Log(message);
        // UnityLog(message);
    }

    public static void LogWarning(string message)
    {
        Logger?.Warning(message);
        // UnityLog(message);
    }

    public static void LogError(string message)
    {
        Logger?.Error(message);
        // UnityLog(message);
    }

    public static void LogCritical(string message)
    {
        Logger?.Critical(message);
        // UnityLog(message);
    }

    public static void LogException(Exception e)
    {
        Logger?.LogException(e);
        Debug.Log($"[SpeechFrameWork] {e.Message}");
    }

    [Conditional("DEBUG")]
    public static void TimeIt(Action func, string logName = "")
    {
        var st = new Stopwatch();
        st.Start();
        func();
        st.Stop();
        UnityLog($"Elapsed time of {logName} was {st.ElapsedMilliseconds}ms");
    }

    public static (GameObject, T) GetOrCreateGameObjectWithBehaviour<T>(string name) where T : MonoBehaviour
    {
        GameObject gameObject = null;
        try
        {
            gameObject = Object.FindObjectOfType<T>()?.gameObject;
        }
        catch
        {
            // Ignored
        }

        if (gameObject)
        {
            Log($"{typeof(T).Name} found, returning!");
            return (gameObject, gameObject.GetComponent<T>());
        }

        Log($"Adding {typeof(T).Name}.");

        gameObject = new GameObject(name);
        var component = gameObject.AddComponent<T>();
        return (gameObject, component);
    }


    [DllImport("kernel32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    private static extern IntPtr GetModuleHandle(string lpModuleName);

    [DllImport("kernel32.dll", CharSet = CharSet.Ansi, ExactSpelling = true, SetLastError = true)]
    private static extern IntPtr GetProcAddress(IntPtr hModule, string procName);

    public static bool IsNonWindows()
    {
        if (Application.platform != RuntimePlatform.WindowsPlayer &&
            Application.platform != RuntimePlatform.WindowsEditor)
        {
            return true;
        }

        try
        {
            IntPtr hModule = GetModuleHandle("ntdll.dll");
            if (hModule != IntPtr.Zero)
            {
                IntPtr procAddress = GetProcAddress(hModule, "wine_get_version");
                return procAddress != IntPtr.Zero;
            }
        }
        catch
        {
            // Failsafe: If the P/Invoke fails for any reason, assume we aren't in Wine
        }

        return false;
    }
}