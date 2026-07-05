using BepInEx;
using System;
using System.Collections.Concurrent;
using UnityEngine;
using static UnifromCheat_REPO.Utils.FireboxConsole;

namespace UnifromCheat_REPO
{
    [BepInPlugin("ru.morkamo.unifrom", "Unifrom", "4.5.0")]
    public class BepInExEntry : BaseUnityPlugin
    {
        private static readonly ConcurrentQueue<Action> MainThreadActions = new ConcurrentQueue<Action>();

        internal static void EnqueueMainThread(Action action)
        {
            if (action != null)
                MainThreadActions.Enqueue(action);
        }

        private void Awake()
        {
            FireLog("[Unifrom] BepInEx entry awake.");
            InjectionBootstrapper.Load();
            ExternalControlWindow.Start();
        }

        private void Update()
        {
            ExternalControlWindow.PollHotkeys();

            while (MainThreadActions.TryDequeue(out Action action))
            {
                try
                {
                    action();
                }
                catch (Exception ex)
                {
                    FireLog("[Unifrom] Main-thread action failed: " + ex);
                    Debug.LogException(ex);
                }
            }
        }

        private void OnDestroy()
        {
            ExternalControlWindow.Shutdown();

            if (Core.Instance != null)
                return;

            if (InjectionBootstrapper.LoaderObject != null)
            {
                UnityEngine.Object.Destroy(InjectionBootstrapper.LoaderObject);
                InjectionBootstrapper.LoaderObject = null;
            }
        }
    }
}
