using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Reflection;
using BepInEx;
using UnityEngine;
using static UnifromCheat_REPO.Utils.FireboxConsole;

namespace UnifromCheat_REPO
{
    internal static class ExternalControlBridge
    {
        private const int VK_INSERT = 0x2D;
        private const int VK_RMENU = 0xA5;
        private const int VK_F11 = 0x7A;

        private static readonly string StateDirectory = Path.Combine(Path.GetTempPath(), "UnifromCheat_REPO");
        private static readonly string CommandDirectory = Path.Combine(StateDirectory, "commands");
        private static readonly string WindowCommandDirectory = Path.Combine(StateDirectory, "window");
        private static readonly string DiagnosticLogPath = Path.Combine(StateDirectory, "UnifromBridge.log");

        private static Process controlProcess;
        private static string pluginLocation;
        private static string controlWindowPath;
        private static float nextPollTime;
        private static bool wasHotkeyDown;

        public static void Start(string loadedPluginLocation)
        {
            pluginLocation = loadedPluginLocation;
            Directory.CreateDirectory(StateDirectory);
            Directory.CreateDirectory(CommandDirectory);
            Directory.CreateDirectory(WindowCommandDirectory);
            ClearOldCommands();
            ClearOldWindowCommands();

            controlWindowPath = ResolveControlWindowPath();
            WriteDiagnosticLog("Bridge start");
            WriteDiagnosticLog("Plugin location: " + SafeValue(pluginLocation));
            WriteDiagnosticLog("Assembly location: " + SafeValue(Assembly.GetExecutingAssembly().Location));
            WriteDiagnosticLog("BepInEx plugin path: " + SafeValue(Paths.PluginPath));
            WriteDiagnosticLog("Resolved control window: " + SafeValue(controlWindowPath));

            if (string.IsNullOrEmpty(controlWindowPath))
            {
                FireLog("[Unifrom] External control window missing. See " + DiagnosticLogPath);
                return;
            }

            EnsureControlWindow(false);
        }

        public static void Shutdown()
        {
            WriteWindowCommand("close");

            try
            {
                if (controlProcess != null && !controlProcess.HasExited)
                    controlProcess.CloseMainWindow();
            }
            catch
            {
            }
        }

        public static void PollCommands()
        {
            PollWindowHotkeys();

            if (Time.unscaledTime < nextPollTime)
                return;

            nextPollTime = Time.unscaledTime + 0.05f;
            if (!Directory.Exists(CommandDirectory))
                return;

            foreach (string file in Directory.GetFiles(CommandDirectory, "*.cmd"))
            {
                try
                {
                    string command = File.ReadAllText(file).Trim();
                    File.Delete(file);
                    ApplyCommand(command);
                }
                catch (Exception ex)
                {
                    FireLog("[Unifrom] Failed to process external command: " + ex.Message);
                }
            }
        }

        private static void PollWindowHotkeys()
        {
            bool isHotkeyDown =
                IsKeyDown(VK_INSERT) ||
                IsKeyDown(VK_RMENU) ||
                IsKeyDown(VK_F11);

            if (isHotkeyDown && !wasHotkeyDown)
                ToggleControlWindow();

            wasHotkeyDown = isHotkeyDown;
        }

        private static bool IsKeyDown(int virtualKeyCode)
        {
            return (Core.GetAsyncKeyStateForEntry(virtualKeyCode) & 0x8000) != 0;
        }

        private static void ToggleControlWindow()
        {
            if (!IsControlWindowRunning())
            {
                EnsureControlWindow(true);
                return;
            }

            WriteWindowCommand("toggle");
            FireLog("[Unifrom] External control window toggle requested.");
        }

        private static bool EnsureControlWindow(bool showOnStart)
        {
            if (!string.IsNullOrEmpty(controlWindowPath) && IsControlWindowRunning())
                return true;

            if (string.IsNullOrEmpty(controlWindowPath) || !File.Exists(controlWindowPath))
            {
                controlWindowPath = ResolveControlWindowPath();
                if (string.IsNullOrEmpty(controlWindowPath))
                    return false;
            }

            string pluginDir = Path.GetDirectoryName(controlWindowPath);
            try
            {
                controlProcess = Process.Start(new ProcessStartInfo
                {
                    FileName = controlWindowPath,
                    Arguments = showOnStart ? "--show" : "--hidden",
                    WorkingDirectory = pluginDir,
                    UseShellExecute = true
                });

                FireLog("[Unifrom] External control window process started: " + controlWindowPath);
                WriteDiagnosticLog("Started control window: " + controlWindowPath + " args=" + (showOnStart ? "--show" : "--hidden"));
                return true;
            }
            catch (Exception ex)
            {
                FireLog("[Unifrom] Failed to start external control window: " + ex.Message);
                WriteDiagnosticLog("Failed to start control window: " + ex);
                return false;
            }
        }

        private static bool IsControlWindowRunning()
        {
            try
            {
                if (controlProcess != null && !controlProcess.HasExited)
                    return true;

                foreach (Process process in Process.GetProcessesByName("UnifromControlWindow"))
                {
                    try
                    {
                        if (!process.HasExited)
                            return true;
                    }
                    catch
                    {
                    }
                }
            }
            catch (Exception ex)
            {
                WriteDiagnosticLog("Failed to inspect control window process: " + ex.Message);
            }

            return false;
        }

        private static string ResolveControlWindowPath()
        {
            foreach (string directory in GetCandidateDirectories())
            {
                if (string.IsNullOrWhiteSpace(directory))
                    continue;

                string candidate = Path.Combine(directory, "UnifromControlWindow.exe");
                WriteDiagnosticLog("Checking control window candidate: " + candidate);
                if (File.Exists(candidate))
                    return candidate;
            }

            return null;
        }

        private static IEnumerable<string> GetCandidateDirectories()
        {
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            AddCandidate(seen, Path.GetDirectoryName(pluginLocation));
            AddCandidate(seen, Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location));
            AddCandidate(seen, Path.Combine(Paths.PluginPath, "UniformCheat"));
            AddCandidate(seen, Paths.PluginPath);

            foreach (string candidate in seen)
                yield return candidate;
        }

        private static void AddCandidate(HashSet<string> candidates, string path)
        {
            if (string.IsNullOrWhiteSpace(path))
                return;

            try
            {
                candidates.Add(Path.GetFullPath(path));
            }
            catch
            {
                candidates.Add(path);
            }
        }

        private static void WriteWindowCommand(string command)
        {
            try
            {
                Directory.CreateDirectory(WindowCommandDirectory);
                string path = Path.Combine(WindowCommandDirectory, DateTime.UtcNow.Ticks + "-" + Guid.NewGuid().ToString("N") + ".win");
                File.WriteAllText(path, command);
                WriteDiagnosticLog("Window command: " + command);
            }
            catch (Exception ex)
            {
                WriteDiagnosticLog("Failed to write window command: " + ex.Message);
            }
        }

        private static void ApplyCommand(string command)
        {
            if (string.IsNullOrWhiteSpace(command))
                return;

            string[] parts = command.Split('|');
            string action = parts[0];

            if (action == "save")
            {
                Core.Instance?.SaveConfig();
                return;
            }

            if (action == "load")
            {
                Core.Instance?.LoadConfig();
                return;
            }

            if (action == "reset")
            {
                Core.Instance?.ResetConfig();
                return;
            }

            if (action == "unload")
            {
                Core.Instance?.UnloadCheatFromGame();
                return;
            }

            if (parts.Length < 3 || action != "set")
                return;

            string name = parts[1];
            string value = parts[2];

            if (bool.TryParse(value, out bool boolValue))
            {
                SetBoolean(name, boolValue);
                return;
            }

            if (float.TryParse(value, NumberStyles.Float, CultureInfo.InvariantCulture, out float floatValue))
                SetFloat(name, floatValue);
        }

        private static void SetBoolean(string name, bool value)
        {
            switch (name)
            {
                case "isGodModeEnabled": Core.isGodModeEnabled = value; break;
                case "isInfiniteSprint": Core.isInfiniteSprint = value; break;
                case "isInfiniteHeadEnergy": Core.isInfiniteHeadEnergy = value; break;
                case "isInfiniteAmmo": Core.isInfiniteAmmo = value; break;
                case "isSpeedHackEnabled": Core.isSpeedHackEnabled = value; break;
                case "isCustomJumpForceEnabled": Core.isCustomJumpForceEnabled = value; break;
                case "isFreecamEnabled": Core.isFreecamEnabled = value; break;
                case "isCustomFovEnabled": Core.isCustomFovEnabled = value; break;
                case "isItemsWallHackEnabled": Core.isItemsWallHackEnabled = value; break;
                case "showItemName": Core.showItemName = value; break;
                case "showItemPrice": Core.showItemPrice = value; break;
                case "showSurplusValuable": Core.showSurplusValuable = value; break;
                case "showExtractionPoints": Core.showExtractionPoints = value; break;
                case "isCosmeticBoxesWallHackEnabled": Core.isCosmeticBoxesWallHackEnabled = value; break;
                case "isEnemyWallHackEnabled": Core.isEnemyWallHackEnabled = value; break;
                case "showEnemyName": Core.showEnemyName = value; break;
                case "showEnemyHealth": Core.showEnemyHealth = value; break;
                case "showEnemyGlow": Core.showEnemyGlow = value; break;
                case "isPlayerWallHackEnabled": Core.isPlayerWallHackEnabled = value; break;
                case "showPlayerName": Core.showPlayerName = value; break;
                case "showPlayerHealth": Core.showPlayerHealth = value; break;
                case "isShowPlayerGlow": Core.isShowPlayerGlow = value; break;
                case "isShowPlayerDeadHead": Core.isShowPlayerDeadHead = value; break;
                case "isNoclipEnabled": Core.isNoclipEnabled = value; break;
                case "isHideMeEnabled": Core.isHideMeEnabled = value; break;
                case "isFullbrightEnabled": Core.isFullbrightEnabled = value; break;
                case "multiJumps": Core.multiJumps = value; break;
                case "isNoTokenHudEnabled": Core.isNoTokenHudEnabled = value; break;
                case "enableProceduralSnowfall": Core.enableProceduralSnowfall = value; break;
            }
        }

        private static void SetFloat(string name, float value)
        {
            switch (name)
            {
                case "walkSpeed": Core.walkSpeed = value; break;
                case "sprintSpeed": Core.sprintSpeed = value; break;
                case "jumpForce": Core.jumpForce = value; break;
                case "fovValue": Core.fovValue = value; break;
                case "wallHackCameraFarClipPlane": Core.wallHackCameraFarClipPlane = Core.ValidateRenderDistance(value); break;
                case "noclipSpeed": Core.noclipSpeed = value; break;
            }
        }

        private static void ClearOldCommands()
        {
            foreach (string file in Directory.GetFiles(CommandDirectory, "*.cmd"))
            {
                try
                {
                    File.Delete(file);
                }
                catch
                {
                }
            }
        }

        private static void ClearOldWindowCommands()
        {
            foreach (string file in Directory.GetFiles(WindowCommandDirectory, "*.win"))
            {
                try
                {
                    File.Delete(file);
                }
                catch
                {
                }
            }
        }

        private static void WriteDiagnosticLog(string message)
        {
            try
            {
                Directory.CreateDirectory(StateDirectory);
                File.AppendAllText(
                    DiagnosticLogPath,
                    DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss.fff", CultureInfo.InvariantCulture) + " " + message + Environment.NewLine);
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
