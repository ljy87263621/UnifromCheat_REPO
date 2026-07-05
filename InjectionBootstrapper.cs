using System;
using UnifromCheat_REPO.Utils;
using UnityEngine;

namespace UnifromCheat_REPO
{
    public static class InjectionBootstrapper
    {
        public static GameObject LoaderObject;

        public static void Load()
        {
            try
            {
                Loader.WriteInjectLog("InjectionBootstrapper.Load() entered.");

                AssemblyLoader.Init();
                FireboxConsole.Init();

                if (GameObject.Find("UnifromLoader") != null)
                {
                    FireboxConsole.FireLog("Unifrom can only be one :)");
                    Loader.WriteInjectLog("UnifromLoader already exists.");
                    return;
                }

                var coreType = Type.GetType("UnifromCheat_REPO.Core, UnifromCheat_REPO", throwOnError: true);
                Loader.WriteInjectLog("Core type resolved: " + coreType.FullName);

                LoaderObject = new GameObject("UnifromLoader");
                LoaderObject.AddComponent(coreType);

                UnityEngine.Object.DontDestroyOnLoad(LoaderObject);
                Loader.WriteInjectLog("UnifromLoader created.");
            }
            catch (Exception ex)
            {
                Loader.WriteInjectLog(ex.ToString());
                Debug.LogError("[Unifrom] Injection failed: " + ex);
            }
        }

        public static void Unload()
        {
            try
            {
                Loader.WriteInjectLog("InjectionBootstrapper.Unload() entered.");

                if (Core.Instance != null)
                {
                    Core.Instance.UnloadCheatFromGame();
                    return;
                }

                if (LoaderObject != null)
                {
                    UnityEngine.Object.Destroy(LoaderObject);
                    LoaderObject = null;
                }
            }
            catch (Exception ex)
            {
                Loader.WriteInjectLog(ex.ToString());
                Debug.LogError("[Unifrom] Injection unload failed: " + ex);
            }
        }
    }
}
