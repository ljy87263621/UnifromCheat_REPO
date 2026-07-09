using System;
using System.IO;
using System.Reflection;

namespace UnifromCheat_REPO
{
    public class Loader
    {
        public static void Load()
        {
            WriteInjectLog("Loader.Load() entered.");

            try
            {
                var assembly = Assembly.GetExecutingAssembly();
                WriteInjectLog("Assembly loaded: " + assembly.FullName);

                var bootstrapperType = assembly.GetType("UnifromCheat_REPO.InjectionBootstrapper", throwOnError: true);
                var loadMethod = bootstrapperType.GetMethod("Load", BindingFlags.Public | BindingFlags.Static);
                if (loadMethod == null)
                {
                    WriteInjectLog("Bootstrapper Load method not found.");
                    return;
                }

                WriteInjectLog("Calling InjectionBootstrapper.Load().");
                loadMethod.Invoke(null, null);
                WriteInjectLog("InjectionBootstrapper.Load() returned.");
            }
            catch (Exception ex)
            {
                WriteInjectLog(ex.ToString());
            }
        }

        public static void Unload()
        {
            WriteInjectLog("Loader.Unload() entered.");

            try
            {
                var assembly = Assembly.GetExecutingAssembly();
                var bootstrapperType = assembly.GetType("UnifromCheat_REPO.InjectionBootstrapper", throwOnError: true);
                var unloadMethod = bootstrapperType.GetMethod("Unload", BindingFlags.Public | BindingFlags.Static);
                if (unloadMethod == null)
                {
                    WriteInjectLog("Bootstrapper Unload method not found.");
                    return;
                }

                unloadMethod.Invoke(null, null);
                WriteInjectLog("InjectionBootstrapper.Unload() returned.");
            }
            catch (Exception ex)
            {
                WriteInjectLog(ex.ToString());
            }
        }

        internal static void WriteInjectLog(string message)
        {
            try
            {
                UnityEngine.Debug.Log("[Unifrom:Loader] " + message);
            }
            catch
            {
            }

            try
            {
                File.AppendAllText(
                    Path.Combine(Path.GetTempPath(), "UnifromInject.log"),
                    $"[{DateTime.Now:yyyy-MM-dd HH:mm:ss}] {message}{Environment.NewLine}");
            }
            catch
            {
            }
        }
    }
}
