using System;
using UnifromCheat_REPO.Utils;
using UnityEngine;
using UnityEngine.SceneManagement;

namespace UnifromCheat_REPO
{
    public static class InjectionBootstrapper
    {
        public static GameObject LoaderObject;
        private static Type coreType;
        private static bool sceneHookRegistered;

        public static void Load()
        {
            try
            {
                Loader.WriteInjectLog("InjectionBootstrapper.Load() entered.");

                AssemblyLoader.Init();
                FireboxConsole.Init();
                coreType = Type.GetType("UnifromCheat_REPO.Core, UnifromCheat_REPO", throwOnError: true);
                Loader.WriteInjectLog("Core type resolved: " + coreType.FullName);

                RegisterSceneHook();
                EnsureCoreHost("Load");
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

                if (sceneHookRegistered)
                {
                    SceneManager.sceneLoaded -= OnSceneLoaded;
                    sceneHookRegistered = false;
                }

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

        private static void RegisterSceneHook()
        {
            if (sceneHookRegistered)
                return;

            SceneManager.sceneLoaded += OnSceneLoaded;
            sceneHookRegistered = true;
            Loader.WriteInjectLog("Scene loaded self-heal hook registered.");
        }

        private static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
        {
            try
            {
                Loader.WriteInjectLog("Scene loaded: " + scene.name + " mode=" + mode + ". Core.Instance=" + (Core.Instance != null) + ", LoaderObject=" + (LoaderObject != null));
                EnsureCoreHost("SceneLoaded:" + scene.name);
            }
            catch (Exception ex)
            {
                Loader.WriteInjectLog("Scene self-heal failed: " + ex);
                Debug.LogError("[Unifrom] Scene self-heal failed: " + ex);
            }
        }

        private static void EnsureCoreHost(string source)
        {
            if (coreType == null)
                coreType = Type.GetType("UnifromCheat_REPO.Core, UnifromCheat_REPO", throwOnError: true);

            if (Core.Instance != null && LoaderObject != null)
            {
                Loader.WriteInjectLog("Core host already alive from " + source + ".");
                return;
            }

            GameObject existing = GameObject.Find("UnifromLoader");
            if (existing != null)
                LoaderObject = existing;

            if (LoaderObject == null)
            {
                LoaderObject = new GameObject("UnifromLoader");
                LoaderObject.hideFlags = HideFlags.DontSave;
                UnityEngine.Object.DontDestroyOnLoad(LoaderObject);
                Loader.WriteInjectLog("UnifromLoader object created from " + source + " and marked DontDestroyOnLoad.");
            }
            else
            {
                LoaderObject.hideFlags = HideFlags.DontSave;
                UnityEngine.Object.DontDestroyOnLoad(LoaderObject);
                Loader.WriteInjectLog("UnifromLoader object reused from " + source + ".");
            }

            Component existingCore = LoaderObject.GetComponent(coreType);
            if (existingCore == null)
                existingCore = LoaderObject.AddComponent(coreType);

            Loader.WriteInjectLog("Core component ensured from " + source + ": " + (existingCore != null));
        }
    }
}