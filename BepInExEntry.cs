using BepInEx;
using System;
using UnityEngine;
using static UnifromCheat_REPO.Utils.FireboxConsole;

namespace UnifromCheat_REPO
{
    [BepInPlugin("ru.morkamo.unifrom", "Unifrom", "4.5.0")]
    public class BepInExEntry : BaseUnityPlugin
    {
        private void Awake()
        {
            FireLog("[Unifrom] BepInEx entry awake.");
            InjectionBootstrapper.Load();
            ExternalControlBridge.Start(Info.Location);
        }

        private void Update()
        {
            ExternalControlBridge.PollCommands();
        }

        private void OnDestroy()
        {
            ExternalControlBridge.Shutdown();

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
