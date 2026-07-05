using System;
using System.Drawing;
using System.Threading;
using System.Windows.Forms;
using UnifromCheat_REPO.Utils;
using static UnifromCheat_REPO.Utils.FireboxConsole;

namespace UnifromCheat_REPO
{
    internal static class ExternalControlWindow
    {
        private const int VK_INSERT = 0x2D;
        private const int VK_RMENU = 0xA5;
        private const int VK_F11 = 0x7A;

        private static Thread uiThread;
        private static ControlPanelForm form;
        private static bool wasHotkeyDown;
        private static volatile bool started;

        public static void Start()
        {
            if (started)
                return;

            started = true;
            uiThread = new Thread(RunFormThread);
            uiThread.Name = "Unifrom external control window";
            uiThread.IsBackground = true;
            uiThread.SetApartmentState(ApartmentState.STA);
            uiThread.Start();
            FireLog("[Unifrom] External control window thread started.");
        }

        public static void Shutdown()
        {
            started = false;
            ControlPanelForm current = form;
            if (current != null && !current.IsDisposed)
                current.BeginInvoke((Action)(() => current.Close()));
        }

        public static void PollHotkeys()
        {
            bool isDown = IsKeyDown(VK_INSERT) || IsKeyDown(VK_RMENU) || IsKeyDown(VK_F11);
            if (isDown && !wasHotkeyDown)
                ToggleVisible();

            wasHotkeyDown = isDown;
        }

        private static void ToggleVisible()
        {
            ControlPanelForm current = form;
            if (current == null || current.IsDisposed)
                return;

            current.BeginInvoke((Action)(() => current.ToggleVisible()));
        }

        private static bool IsKeyDown(int virtualKeyCode)
        {
            return (Core.GetAsyncKeyStateForEntry(virtualKeyCode) & 0x8000) != 0;
        }

        private static void RunFormThread()
        {
            try
            {
                Application.EnableVisualStyles();
                Application.SetCompatibleTextRenderingDefault(false);
                form = new ControlPanelForm();
                Application.Run(form);
            }
            catch (Exception ex)
            {
                FireLog("[Unifrom] External control window failed: " + ex);
            }
        }

        private sealed class ControlPanelForm : Form
        {
            private readonly FlowLayoutPanel content;

            public ControlPanelForm()
            {
                Text = "Unifrom 4.5.0";
                Width = 390;
                Height = 720;
                StartPosition = FormStartPosition.Manual;
                Location = new Point(32, 64);
                TopMost = true;
                ShowInTaskbar = false;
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
                Hide();
                FireLog("[Unifrom] External control window created.");
            }

            public void ToggleVisible()
            {
                if (Visible)
                {
                    Hide();
                    FireLog("[Unifrom] External control window hidden.");
                }
                else
                {
                    RefreshControlValues();
                    Show();
                    Activate();
                    FireLog("[Unifrom] External control window shown.");
                }
            }

            private void BuildControls()
            {
                AddHeader("Player");
                AddCheck("God mode", () => Core.isGodModeEnabled, value => Core.isGodModeEnabled = value);
                AddCheck("Infinite sprint", () => Core.isInfiniteSprint, value => Core.isInfiniteSprint = value);
                AddCheck("Infinite head energy", () => Core.isInfiniteHeadEnergy, value => Core.isInfiniteHeadEnergy = value);
                AddCheck("Infinite ammo", () => Core.isInfiniteAmmo, value => Core.isInfiniteAmmo = value);
                AddCheck("Speed hack", () => Core.isSpeedHackEnabled, value => Core.isSpeedHackEnabled = value);
                AddTrack("Walk speed", () => Core.walkSpeed, value => Core.walkSpeed = value, 1, 10, 10);
                AddTrack("Sprint speed", () => Core.sprintSpeed, value => Core.sprintSpeed = value, 1, 20, 10);
                AddCheck("Jump force", () => Core.isCustomJumpForceEnabled, value => Core.isCustomJumpForceEnabled = value);
                AddTrack("Jump value", () => Core.jumpForce, value => Core.jumpForce = value, 1, 40, 10);
                AddCheck("Freecam", () => Core.isFreecamEnabled, value => Core.isFreecamEnabled = value);
                AddCheck("Custom FOV", () => Core.isCustomFovEnabled, value => Core.isCustomFovEnabled = value);
                AddTrack("FOV", () => Core.fovValue, value => Core.fovValue = value, 40, 140, 1);

                AddHeader("Wallhack");
                AddTrack("Render distance", () => Core.wallHackCameraFarClipPlane,
                    value => Core.wallHackCameraFarClipPlane = Core.ValidateRenderDistance(value),
                    (int)Core.MinRenderDistance, (int)Core.MaxRenderDistance, 1);
                AddCheck("Show items", () => Core.isItemsWallHackEnabled, value => Core.isItemsWallHackEnabled = value);
                AddCheck("Item name", () => Core.showItemName, value => Core.showItemName = value);
                AddCheck("Item price", () => Core.showItemPrice, value => Core.showItemPrice = value);
                AddCheck("Money bags", () => Core.showSurplusValuable, value => Core.showSurplusValuable = value);
                AddCheck("Extraction points", () => Core.showExtractionPoints, value => Core.showExtractionPoints = value);
                AddCheck("Cosmetic boxes", () => Core.isCosmeticBoxesWallHackEnabled, value => Core.isCosmeticBoxesWallHackEnabled = value);
                AddCheck("Enemies", () => Core.isEnemyWallHackEnabled, value => Core.isEnemyWallHackEnabled = value);
                AddCheck("Enemy name", () => Core.showEnemyName, value => Core.showEnemyName = value);
                AddCheck("Enemy health", () => Core.showEnemyHealth, value => Core.showEnemyHealth = value);
                AddCheck("Enemy glow", () => Core.showEnemyGlow, value => Core.showEnemyGlow = value);
                AddCheck("Players", () => Core.isPlayerWallHackEnabled, value => Core.isPlayerWallHackEnabled = value);
                AddCheck("Player name", () => Core.showPlayerName, value => Core.showPlayerName = value);
                AddCheck("Player health", () => Core.showPlayerHealth, value => Core.showPlayerHealth = value);
                AddCheck("Player glow", () => Core.isShowPlayerGlow, value => Core.isShowPlayerGlow = value);
                AddCheck("Dead heads", () => Core.isShowPlayerDeadHead, value => Core.isShowPlayerDeadHead = value);

                AddHeader("Misc");
                AddCheck("Noclip", () => Core.isNoclipEnabled, value => Core.isNoclipEnabled = value);
                AddTrack("Noclip speed", () => Core.noclipSpeed, value => Core.noclipSpeed = value, 1, 20, 10);
                AddCheck("Hide Me", () => Core.isHideMeEnabled, value => Core.isHideMeEnabled = value);
                AddCheck("Fullbright", () => Core.isFullbrightEnabled, value => Core.isFullbrightEnabled = value);
                AddCheck("Multi-jumps", () => Core.multiJumps, value => Core.multiJumps = value);
                AddCheck("No Token HUD", () => Core.isNoTokenHudEnabled, value => Core.isNoTokenHudEnabled = value);
                AddCheck("Snowfall", () => Core.enableProceduralSnowfall, value => Core.enableProceduralSnowfall = value);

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

            private void AddCheck(string text, Func<bool> getter, Action<bool> setter)
            {
                var check = new CheckBox
                {
                    Text = text,
                    Checked = getter(),
                    Width = 330,
                    Height = 25,
                    ForeColor = Color.White,
                    BackColor = BackColor,
                    FlatStyle = FlatStyle.Flat
                };

                check.CheckedChanged += (sender, args) =>
                {
                    bool value = check.Checked;
                    BepInExEntry.EnqueueMainThread(() => setter(value));
                };

                content.Controls.Add(check);
            }

            private void AddTrack(string text, Func<float> getter, Action<float> setter, int min, int max, int multiplier)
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
                    Value = Clamp((int)(getter() * multiplier), min * multiplier, max * multiplier)
                };

                valueLabel.Text = FormatTrack(track.Value, multiplier);
                track.Scroll += (sender, args) =>
                {
                    float value = track.Value / (float)multiplier;
                    valueLabel.Text = FormatTrack(track.Value, multiplier);
                    BepInExEntry.EnqueueMainThread(() => setter(value));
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

                AddButton(row, "Save", () => Core.Instance?.SaveConfig());
                AddButton(row, "Load", () => Core.Instance?.LoadConfig());
                AddButton(row, "Reset", () => Core.Instance?.ResetConfig());
                AddButton(row, "Unload", () => Core.Instance?.UnloadCheatFromGame());
                content.Controls.Add(row);
            }

            private static void AddButton(Control parent, string text, Action action)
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

                button.Click += (sender, args) => BepInExEntry.EnqueueMainThread(action);
                parent.Controls.Add(button);
            }

            private void RefreshControlValues()
            {
                foreach (Control control in content.Controls)
                {
                    if (control is CheckBox check)
                        check.Refresh();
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
}
