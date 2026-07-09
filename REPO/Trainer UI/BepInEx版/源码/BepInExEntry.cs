using System;
using System.IO;
using System.Reflection;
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
            WriteEntryLog("Awake entered. Plugin=" + SafeValue(Info?.Location));
            FireLog("[Unifrom] BepInEx entry awake.");
            InvokeLoaderMethod("Load");
        }

        private void OnDestroy()
        {
            WriteEntryLog("OnDestroy entered.");
            WriteEntryLog("BepInEx entry destroyed; leaving UnifromLoader alive.");
        }

        private void InvokeLoaderMethod(string methodName)
        {
            try
            {
                Assembly assembly = typeof(BepInExEntry).Assembly;
                WriteEntryLog("Resolving Loader." + methodName + " from " + assembly.FullName);

                Type loaderType = assembly.GetType("UnifromCheat_REPO.Loader", throwOnError: false);
                if (loaderType == null)
                {
                    WriteEntryLog("Loader type not found.");
                    return;
                }

                MethodInfo method = loaderType.GetMethod(methodName, BindingFlags.Public | BindingFlags.Static);
                if (method == null)
                {
                    WriteEntryLog("Loader method not found: " + methodName);
                    return;
                }

                WriteEntryLog("Invoking Loader." + methodName + "().");
                method.Invoke(null, null);
                WriteEntryLog("Loader." + methodName + "() returned. Core.Instance=" + (Core.Instance != null));
            }
            catch (TargetInvocationException ex)
            {
                LogEntryException("Loader." + methodName + "() threw", ex.InnerException ?? ex);
            }
            catch (Exception ex)
            {
                LogEntryException("Failed to invoke Loader." + methodName + "()", ex);
            }
        }

        private void LogEntryException(string prefix, Exception ex)
        {
            string message = prefix + ": " + ex;
            WriteEntryLog(message);
            try { Logger.LogError(message); } catch { }
            try { Debug.LogError("[Unifrom:BepInExEntry] " + message); } catch { }
        }

        private void WriteEntryLog(string message)
        {
            string line = "[" + DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss") + "] " + message + Environment.NewLine;

            try { Logger.LogInfo(message); } catch { }
            try { Debug.Log("[Unifrom:BepInExEntry] " + message); } catch { }

            WriteEntryLogFile(Path.Combine(Path.GetTempPath(), "UnifromBepInExEntry.log"), line);

            try
            {
                string pluginDir = Path.GetDirectoryName(Info?.Location);
                if (!string.IsNullOrEmpty(pluginDir))
                    WriteEntryLogFile(Path.Combine(pluginDir, "UnifromBepInExEntry.log"), line);
            }
            catch
            {
            }
        }

        private static void WriteEntryLogFile(string path, string line)
        {
            try
            {
                string directory = Path.GetDirectoryName(path);
                if (!string.IsNullOrEmpty(directory))
                    Directory.CreateDirectory(directory);

                File.AppendAllText(path, line);
            }
            catch
            {
            }
        }

        private static string SafeValue(string value)
        {
            return string.IsNullOrEmpty(value) ? "<empty>" : value;
        }
    }
}
