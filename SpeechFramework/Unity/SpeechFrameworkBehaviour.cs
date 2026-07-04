using System;
using System.Collections.Generic;
using UnityEngine;

namespace SpeechFramework.Unity;

public class SpeechFrameworkBehaviour : MonoBehaviour
{
    public delegate void Callback();

    public Callback OnStartCallback;
    public Callback OnDestroyCallback;

    public readonly List<(Action action, float executionTime)> ExecutionQueue = [];

    private void Awake()
    {
        DontDestroyOnLoad(gameObject);
    }

    public void Start()
    {
        OnStartCallback();
    }

    public void OnDestroy()
    {
        OnDestroyCallback();
    }

    public void ClearDelayedActions()
    {
        lock (ExecutionQueue)
        {
            ExecutionQueue.Clear();
        }
    }

    public void AddDelayedAction(Action action, float delayInSeconds)
    {
        Utility.Log("Adding delayed callback");
        lock (ExecutionQueue)
        {
            ExecutionQueue.Clear();
            var timestamp = Time.unscaledTime + delayInSeconds;
            ExecutionQueue.Add((action, timestamp));
        }
    }

    private void Update()
    {
        var actionsToRun = new List<Action>();
        lock (ExecutionQueue)
        {
            for (var i = ExecutionQueue.Count - 1; i >= 0; i--)
            {
                if (!(Time.unscaledTime >= ExecutionQueue[i].executionTime)) continue;

                actionsToRun.Add(ExecutionQueue[i].action);
                ExecutionQueue.RemoveAt(i);
                Utility.Log("Invoking delayed callback");
            }
        }

        foreach (var action in actionsToRun)
        {
            action?.Invoke();
        }
    }
}