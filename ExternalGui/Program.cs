using System;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Threading;
using System.Windows.Forms;

namespace UnifromControlWindow
{
    internal static class Program
    {
        private const string MutexName = "UnifromCheat_REPO_ControlWindow";
        private static readonly string StateDirectory = Path.Combine(Path.GetTempPath(), "UnifromCheat_REPO");
        private static readonly string WindowCommandDirectory = Path.Combine(StateDirectory, "window");
        private static readonly string DiagnosticLogPath = Path.Combine(StateDirectory, "UnifromControlWindow.log");

        [STAThread]
        private static void Main(string[] args)
        {
            bool showOnStartup = !HasArgument(args, "--hidden");
            Directory.CreateDirectory(StateDirectory);
            Directory.CreateDirectory(WindowCommandDirectory);
            WriteDiagnosticLog("Process start. showOnStartup=" + showOnStartup);

            Application.ThreadException += (sender, eventArgs) =>
                WriteDiagnosticLog("UI thread exception: " + eventArgs.Exception);
            AppDomain.CurrentDomain.UnhandledException += (sender, eventArgs) =>
                WriteDiagnosticLog("Unhandled exception: " + eventArgs.ExceptionObject);

            using (var mutex = new Mutex(true, MutexName, out bool created))
            {
                if (!created)
                {
                    if (showOnStartup)
                        WriteWindowCommand("show");

                    WriteDiagnosticLog("Existing process detected; command forwarded.");
                    return;
                }

                Application.EnableVisualStyles();
                Application.SetCompatibleTextRenderingDefault(false);
                Application.Run(new ControlPanelForm(showOnStartup));
            }
        }

        private static bool HasArgument(string[] args, string name)
        {
            foreach (string arg in args)
            {
                if (string.Equals(arg, name, StringComparison.OrdinalIgnoreCase))
                    return true;
            }

            return false;
        }

        private static void WriteWindowCommand(string command)
        {
            Directory.CreateDirectory(WindowCommandDirectory);
            string path = Path.Combine(WindowCommandDirectory, DateTime.UtcNow.Ticks + "-" + Guid.NewGuid().ToString("N") + ".win");
            File.WriteAllText(path, command);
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
    }

    internal sealed class ControlPanelForm : Form
    {
        private static readonly string CommandDirectory = Path.Combine(Path.GetTempPath(), "UnifromCheat_REPO", "commands");
        private static readonly string StateDirectory = Path.Combine(Path.GetTempPath(), "UnifromCheat_REPO");
        private static readonly string WindowCommandDirectory = Path.Combine(StateDirectory, "window");
        private static readonly string DiagnosticLogPath = Path.Combine(StateDirectory, "UnifromControlWindow.log");
        private readonly FlowLayoutPanel content;
        private readonly bool showOnStartup;

        public ControlPanelForm(bool showOnStartup)
        {
            this.showOnStartup = showOnStartup;
            Text = "Unifrom 4.5.0";
            Width = 390;
            Height = 720;
            StartPosition = FormStartPosition.Manual;
            Location = new Point(32, 64);
            TopMost = true;
            ShowInTaskbar = showOnStartup;
            BackColor = Color.FromArgb(26, 30, 38);
            ForeColor = Color.White;
            FormBorderStyle = FormBorderStyle.FixedToolWindow;

            content = new FlowLayoutPanel
            {
                Dock = DockStyle.Fill,
                AutoScroll = true,
                FlowDirection = FlowDirection.TopDown,
                WrapContents = false,
                Padding = new Padding(12),
                BackColor = BackColor
            };

            Controls.Add(content);
            BuildControls();

            var timer = new System.Windows.Forms.Timer { Interval = 30 };
            timer.Tick += (sender, args) => PollWindowCommands();
            timer.Start();

            Shown += (sender, args) =>
            {
                if (!this.showOnStartup)
                    BeginInvoke(new Action(HidePanel));
            };
        }

        private void ToggleVisible()
        {
            if (Visible)
            {
                HidePanel();
            }
            else
            {
                ShowPanel();
            }
        }

        private void PollWindowCommands()
        {
            if (!Directory.Exists(WindowCommandDirectory))
                return;

            foreach (string file in Directory.GetFiles(WindowCommandDirectory, "*.win"))
            {
                try
                {
                    string command = File.ReadAllText(file).Trim();
                    File.Delete(file);
                    ApplyWindowCommand(command);
                }
                catch (Exception ex)
                {
                    WriteDiagnosticLog("Failed to process window command: " + ex.Message);
                }
            }
        }

        private void ApplyWindowCommand(string command)
        {
            if (string.Equals(command, "show", StringComparison.OrdinalIgnoreCase))
            {
                ShowPanel();
                return;
            }

            if (string.Equals(command, "hide", StringComparison.OrdinalIgnoreCase))
            {
                HidePanel();
                return;
            }

            if (string.Equals(command, "toggle", StringComparison.OrdinalIgnoreCase))
            {
                ToggleVisible();
                return;
            }

            if (string.Equals(command, "close", StringComparison.OrdinalIgnoreCase))
                Close();
        }

        private void ShowPanel()
        {
            if (WindowState == FormWindowState.Minimized)
                WindowState = FormWindowState.Normal;

            ShowInTaskbar = true;
            Show();
            Activate();
            WriteDiagnosticLog("Window shown.");
        }

        private void HidePanel()
        {
            Hide();
            ShowInTaskbar = false;
            WriteDiagnosticLog("Window hidden.");
        }

        private void BuildControls()
        {
            AddHeader("Player");
            AddCheck("God mode", "isGodModeEnabled", false);
            AddCheck("Infinite sprint", "isInfiniteSprint", false);
            AddCheck("Infinite head energy", "isInfiniteHeadEnergy", false);
            AddCheck("Infinite ammo", "isInfiniteAmmo", false);
            AddCheck("Speed hack", "isSpeedHackEnabled", true);
            AddTrack("Walk speed", "walkSpeed", 2f, 1, 10, 10);
            AddTrack("Sprint speed", "sprintSpeed", 5f, 1, 20, 10);
            AddCheck("Jump force", "isCustomJumpForceEnabled", true);
            AddTrack("Jump value", "jumpForce", 17f, 1, 40, 10);
            AddCheck("Freecam", "isFreecamEnabled", false);
            AddCheck("Custom FOV", "isCustomFovEnabled", false);
            AddTrack("FOV", "fovValue", 80f, 40, 140, 1);

            AddHeader("Wallhack");
            AddTrack("Render distance", "wallHackCameraFarClipPlane", 300f, 1, 600, 1);
            AddCheck("Show items", "isItemsWallHackEnabled", true);
            AddCheck("Item name", "showItemName", true);
            AddCheck("Item price", "showItemPrice", true);
            AddCheck("Money bags", "showSurplusValuable", true);
            AddCheck("Extraction points", "showExtractionPoints", true);
            AddCheck("Cosmetic boxes", "isCosmeticBoxesWallHackEnabled", true);
            AddCheck("Enemies", "isEnemyWallHackEnabled", true);
            AddCheck("Enemy name", "showEnemyName", true);
            AddCheck("Enemy health", "showEnemyHealth", true);
            AddCheck("Enemy glow", "showEnemyGlow", true);
            AddCheck("Players", "isPlayerWallHackEnabled", true);
            AddCheck("Player name", "showPlayerName", true);
            AddCheck("Player health", "showPlayerHealth", true);
            AddCheck("Player glow", "isShowPlayerGlow", true);
            AddCheck("Dead heads", "isShowPlayerDeadHead", true);

            AddHeader("Misc");
            AddCheck("Noclip", "isNoclipEnabled", false);
            AddTrack("Noclip speed", "noclipSpeed", 5f, 1, 20, 10);
            AddCheck("Hide Me", "isHideMeEnabled", false);
            AddCheck("Fullbright", "isFullbrightEnabled", false);
            AddCheck("Multi-jumps", "multiJumps", false);
            AddCheck("No Token HUD", "isNoTokenHudEnabled", false);
            AddCheck("Snowfall", "enableProceduralSnowfall", false);

            AddButtons();
        }

        private void AddHeader(string text)
        {
            content.Controls.Add(new Label
            {
                Text = text,
                ForeColor = Color.FromArgb(120, 205, 255),
                Font = new Font(Font.FontFamily, 10.5f, FontStyle.Bold),
                Width = 330,
                Height = 28,
                TextAlign = ContentAlignment.MiddleLeft
            });
        }

        private void AddCheck(string text, string commandName, bool initialValue)
        {
            var check = new CheckBox
            {
                Text = text,
                Checked = initialValue,
                Width = 330,
                Height = 25,
                ForeColor = Color.White,
                BackColor = BackColor,
                FlatStyle = FlatStyle.Flat
            };

            check.CheckedChanged += (sender, args) => WriteCommand("set|" + commandName + "|" + check.Checked);
            content.Controls.Add(check);
        }

        private void AddTrack(string text, string commandName, float initialValue, int min, int max, int multiplier)
        {
            var row = new Panel
            {
                Width = 330,
                Height = 56,
                BackColor = BackColor
            };

            var label = new Label
            {
                Text = text,
                Left = 0,
                Top = 0,
                Width = 210,
                Height = 20,
                ForeColor = Color.White,
                BackColor = BackColor
            };

            var valueLabel = new Label
            {
                Left = 220,
                Top = 0,
                Width = 100,
                Height = 20,
                ForeColor = Color.FromArgb(190, 225, 255),
                BackColor = BackColor,
                TextAlign = ContentAlignment.MiddleRight
            };

            var track = new TrackBar
            {
                Left = 0,
                Top = 20,
                Width = 320,
                Height = 32,
                Minimum = min * multiplier,
                Maximum = max * multiplier,
                TickStyle = TickStyle.None,
                Value = Clamp((int)(initialValue * multiplier), min * multiplier, max * multiplier)
            };

            valueLabel.Text = FormatTrack(track.Value, multiplier);
            track.Scroll += (sender, args) =>
            {
                float value = track.Value / (float)multiplier;
                valueLabel.Text = FormatTrack(track.Value, multiplier);
                WriteCommand("set|" + commandName + "|" + value.ToString(CultureInfo.InvariantCulture));
            };

            row.Controls.Add(label);
            row.Controls.Add(valueLabel);
            row.Controls.Add(track);
            content.Controls.Add(row);
        }

        private void AddButtons()
        {
            var row = new FlowLayoutPanel
            {
                Width = 330,
                Height = 38,
                FlowDirection = FlowDirection.LeftToRight,
                WrapContents = false,
                BackColor = BackColor
            };

            AddButton(row, "Save", "save");
            AddButton(row, "Load", "load");
            AddButton(row, "Reset", "reset");
            AddButton(row, "Unload", "unload");
            content.Controls.Add(row);
        }

        private static void AddButton(Control parent, string text, string command)
        {
            var button = new Button
            {
                Text = text,
                Width = 76,
                Height = 30,
                FlatStyle = FlatStyle.Flat,
                ForeColor = Color.White,
                BackColor = Color.FromArgb(38, 78, 96)
            };

            button.Click += (sender, args) => WriteCommand(command);
            parent.Controls.Add(button);
        }

        private static void WriteCommand(string command)
        {
            Directory.CreateDirectory(StateDirectory);
            Directory.CreateDirectory(CommandDirectory);
            string path = Path.Combine(CommandDirectory, DateTime.UtcNow.Ticks + "-" + Guid.NewGuid().ToString("N") + ".cmd");
            File.WriteAllText(path, command);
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

        private static int Clamp(int value, int min, int max)
        {
            if (value < min) return min;
            if (value > max) return max;
            return value;
        }

        private static string FormatTrack(int value, int multiplier)
        {
            return multiplier == 1 ? value.ToString() : (value / (float)multiplier).ToString("0.0");
        }
    }
}
