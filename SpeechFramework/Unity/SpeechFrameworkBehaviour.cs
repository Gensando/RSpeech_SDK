using System;
using System.Collections;
using System.Collections.Generic;
using UnityEngine;

namespace SpeechFramework.Unity;

public class SpeechFrameworkBehaviour : MonoBehaviour
{
    public delegate void Callback();
    public delegate IEnumerator Coroutine();

    public Callback OnStartCallback;
    public Callback OnDestroyCallback;
    public Coroutine OnCoroutine;

    public readonly List<(Action action, float executionTime)> ExecutionQueue = [];
    
    private bool _coroutineRunning;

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

    public void StartRoutine()
    {
        if (!_coroutineRunning) StartCoroutine(Routine());
    }
    
    private IEnumerator Routine()
    {
        if (OnCoroutine == null) yield break;

        _coroutineRunning = true;
    
        try
        {
            yield return OnCoroutine(); 
        }
        finally
        {
            _coroutineRunning = false;
        }
    }
}