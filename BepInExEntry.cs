using BepInEx;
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
        }

        private void OnDestroy()
        {
            if (Core.Instance != null)
                return;

            if (InjectionBootstrapper.LoaderObject != null)
            {
                Object.Destroy(InjectionBootstrapper.LoaderObject);
                InjectionBootstrapper.LoaderObject = null;
            }
        }
    }
}
