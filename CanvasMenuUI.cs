using System;
using System.Collections.Generic;
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;
using static UnifromCheat_REPO.Utils.FireboxConsole;

namespace UnifromCheat_REPO
{
    public class CanvasMenuUI : MonoBehaviour
    {
        private readonly List<ToggleBinding> toggles = new List<ToggleBinding>();
        private readonly List<SliderBinding> sliders = new List<SliderBinding>();
        private TextMeshProUGUI statusText;
        private bool refreshing;

        public static CanvasMenuUI Create(Transform parent)
        {
            EnsureEventSystem();

            var root = new GameObject("UnifromCanvasMenu");
            root.transform.SetParent(parent, false);

            var ui = root.AddComponent<CanvasMenuUI>();
            ui.Build();
            root.SetActive(false);
            return ui;
        }

        public void Refresh()
        {
            refreshing = true;

            foreach (ToggleBinding binding in toggles)
                binding.Toggle.isOn = binding.Getter();

            foreach (SliderBinding binding in sliders)
            {
                binding.Slider.value = binding.Getter();
                binding.ValueText.text = binding.Format(binding.Slider.value);
            }

            if (statusText != null)
            {
                statusText.text =
                    $"Insert / Right Alt / F11: {(Core.MenuState ? "Close" : "Open")} menu\n" +
                    $"Items: {OnOff(Core.isItemsWallHackEnabled)}  Enemies: {OnOff(Core.isEnemyWallHackEnabled)}  Players: {OnOff(Core.isPlayerWallHackEnabled)}\n" +
                    $"Render distance: {Core.wallHackCameraFarClipPlane:0}  Snowfall: {OnOff(Core.enableProceduralSnowfall)}";
            }

            refreshing = false;
        }

        private void Build()
        {
            var panelRect = gameObject.AddComponent<RectTransform>();
            panelRect.anchorMin = new Vector2(0f, 1f);
            panelRect.anchorMax = new Vector2(0f, 1f);
            panelRect.pivot = new Vector2(0f, 1f);
            panelRect.anchoredPosition = new Vector2(24f, -24f);
            panelRect.sizeDelta = new Vector2(620f, 760f);

            var panelImage = gameObject.AddComponent<Image>();
            panelImage.color = new Color(0.025f, 0.03f, 0.04f, 0.94f);

            var layout = gameObject.AddComponent<VerticalLayoutGroup>();
            layout.padding = new RectOffset(18, 18, 16, 16);
            layout.spacing = 8;
            layout.childControlHeight = true;
            layout.childControlWidth = true;
            layout.childForceExpandHeight = false;
            layout.childForceExpandWidth = true;

            AddText("Unifrom 4.5.0", 28, FontStyles.Bold, new Color(1f, 1f, 1f, 1f), 34);
            statusText = AddText(string.Empty, 15, FontStyles.Normal, new Color(0.76f, 0.86f, 1f, 1f), 58);

            AddSection("Player");
            AddToggle("God mode", () => Core.isGodModeEnabled, value => Core.isGodModeEnabled = value);
            AddToggle("Infinite sprint", () => Core.isInfiniteSprint, value => Core.isInfiniteSprint = value);
            AddToggle("Infinite head energy", () => Core.isInfiniteHeadEnergy, value => Core.isInfiniteHeadEnergy = value);
            AddToggle("Infinite ammo", () => Core.isInfiniteAmmo, value => Core.isInfiniteAmmo = value);
            AddToggle("Speed hack", () => Core.isSpeedHackEnabled, value => Core.isSpeedHackEnabled = value);
            AddSlider("Walk speed", () => Core.walkSpeed, value => Core.walkSpeed = value, 1f, 10f, "0.0");
            AddSlider("Sprint speed", () => Core.sprintSpeed, value => Core.sprintSpeed = value, 1f, 20f, "0.0");
            AddToggle("Jump force", () => Core.isCustomJumpForceEnabled, value => Core.isCustomJumpForceEnabled = value);
            AddSlider("Jump value", () => Core.jumpForce, value => Core.jumpForce = value, 1f, 40f, "0.0");
            AddToggle("Freecam", () => Core.isFreecamEnabled, value => Core.isFreecamEnabled = value);
            AddToggle("Custom FOV", () => Core.isCustomFovEnabled, value => Core.isCustomFovEnabled = value);
            AddSlider("FOV", () => Core.fovValue, value => Core.fovValue = value, 40f, 140f, "0");

            AddSection("Wallhack");
            AddSlider("Render distance", () => Core.wallHackCameraFarClipPlane,
                value => Core.wallHackCameraFarClipPlane = Core.ValidateRenderDistance(value),
                Core.MinRenderDistance, Core.MaxRenderDistance, "0");
            AddToggle("Show items", () => Core.isItemsWallHackEnabled, value => Core.isItemsWallHackEnabled = value);
            AddToggle("Item name", () => Core.showItemName, value => Core.showItemName = value);
            AddToggle("Item price", () => Core.showItemPrice, value => Core.showItemPrice = value);
            AddToggle("Money bags", () => Core.showSurplusValuable, value => Core.showSurplusValuable = value);
            AddToggle("Extraction points", () => Core.showExtractionPoints, value => Core.showExtractionPoints = value);
            AddToggle("Cosmetic boxes", () => Core.isCosmeticBoxesWallHackEnabled, value => Core.isCosmeticBoxesWallHackEnabled = value);
            AddToggle("Enemies", () => Core.isEnemyWallHackEnabled, value => Core.isEnemyWallHackEnabled = value);
            AddToggle("Enemy name", () => Core.showEnemyName, value => Core.showEnemyName = value);
            AddToggle("Enemy health", () => Core.showEnemyHealth, value => Core.showEnemyHealth = value);
            AddToggle("Enemy glow", () => Core.showEnemyGlow, value => Core.showEnemyGlow = value);
            AddToggle("Players", () => Core.isPlayerWallHackEnabled, value => Core.isPlayerWallHackEnabled = value);
            AddToggle("Player name", () => Core.showPlayerName, value => Core.showPlayerName = value);
            AddToggle("Player health", () => Core.showPlayerHealth, value => Core.showPlayerHealth = value);
            AddToggle("Player glow", () => Core.isShowPlayerGlow, value => Core.isShowPlayerGlow = value);
            AddToggle("Dead heads", () => Core.isShowPlayerDeadHead, value => Core.isShowPlayerDeadHead = value);

            AddSection("Misc");
            AddToggle("Noclip", () => Core.isNoclipEnabled, value => Core.isNoclipEnabled = value);
            AddSlider("Noclip speed", () => Core.noclipSpeed, value => Core.noclipSpeed = value, 1f, 20f, "0.0");
            AddToggle("Hide Me", () => Core.isHideMeEnabled, value => Core.isHideMeEnabled = value);
            AddToggle("Fullbright", () => Core.isFullbrightEnabled, value => Core.isFullbrightEnabled = value);
            AddToggle("Multi-jumps", () => Core.multiJumps, value => Core.multiJumps = value);
            AddToggle("No Token HUD", () => Core.isNoTokenHudEnabled, value => Core.isNoTokenHudEnabled = value);
            AddToggle("Snowfall", () => Core.enableProceduralSnowfall, value => Core.enableProceduralSnowfall = value);

            AddButtonRow();
            Refresh();
        }

        private TextMeshProUGUI AddText(string text, float fontSize, FontStyles style, Color color, float height)
        {
            var obj = new GameObject("Text");
            obj.transform.SetParent(transform, false);
            var label = obj.AddComponent<TextMeshProUGUI>();
            label.text = text;
            label.fontSize = fontSize;
            label.fontStyle = style;
            label.color = color;
            label.alignment = TextAlignmentOptions.Left;
            label.enableWordWrapping = true;
            SetLayout(obj, height);
            return label;
        }

        private void AddSection(string text)
        {
            var label = AddText(text, 17, FontStyles.Bold, new Color(0.56f, 0.8f, 1f, 1f), 24);
            label.margin = new Vector4(0, 4, 0, 0);
        }

        private void AddToggle(string label, Func<bool> getter, Action<bool> setter)
        {
            var row = CreateRow("ToggleRow", 28f);
            var toggleObj = new GameObject("Toggle");
            toggleObj.transform.SetParent(row.transform, false);
            var toggle = toggleObj.AddComponent<Toggle>();
            SetLayout(toggleObj, 26f, 32f);

            var background = new GameObject("Background");
            background.transform.SetParent(toggleObj.transform, false);
            var backgroundRect = background.AddComponent<RectTransform>();
            backgroundRect.anchorMin = new Vector2(0f, 0.5f);
            backgroundRect.anchorMax = new Vector2(0f, 0.5f);
            backgroundRect.pivot = new Vector2(0f, 0.5f);
            backgroundRect.anchoredPosition = Vector2.zero;
            backgroundRect.sizeDelta = new Vector2(22f, 22f);
            var backgroundImage = background.AddComponent<Image>();
            backgroundImage.color = new Color(0.18f, 0.21f, 0.27f, 1f);

            var checkmark = new GameObject("Checkmark");
            checkmark.transform.SetParent(background.transform, false);
            var checkRect = checkmark.AddComponent<RectTransform>();
            checkRect.anchorMin = new Vector2(0.5f, 0.5f);
            checkRect.anchorMax = new Vector2(0.5f, 0.5f);
            checkRect.pivot = new Vector2(0.5f, 0.5f);
            checkRect.sizeDelta = new Vector2(12f, 12f);
            var checkImage = checkmark.AddComponent<Image>();
            checkImage.color = new Color(0.3f, 0.95f, 0.58f, 1f);

            toggle.targetGraphic = backgroundImage;
            toggle.graphic = checkImage;
            toggle.isOn = getter();
            toggle.onValueChanged.AddListener(value =>
            {
                if (refreshing)
                    return;

                setter(value);
                Refresh();
            });

            var text = CreateText("Label", label, 15, FontStyles.Normal, Color.white);
            text.transform.SetParent(row.transform, false);
            SetLayout(text.gameObject, 26f);
            toggles.Add(new ToggleBinding(toggle, getter));
        }

        private void AddSlider(string label, Func<float> getter, Action<float> setter, float min, float max, string format)
        {
            var row = CreateRow("SliderRow", 32f);
            var labelText = CreateText("Label", label, 14, FontStyles.Normal, Color.white);
            labelText.transform.SetParent(row.transform, false);
            SetLayout(labelText.gameObject, 28f, 150f);

            var sliderObj = new GameObject("Slider");
            sliderObj.transform.SetParent(row.transform, false);
            var slider = sliderObj.AddComponent<Slider>();
            slider.minValue = min;
            slider.maxValue = max;
            slider.value = getter();
            SetLayout(sliderObj, 28f, 310f);
            BuildSliderVisuals(sliderObj, slider);

            var valueText = CreateText("Value", slider.value.ToString(format), 14, FontStyles.Normal, new Color(0.78f, 0.88f, 1f, 1f));
            valueText.transform.SetParent(row.transform, false);
            valueText.alignment = TextAlignmentOptions.Right;
            SetLayout(valueText.gameObject, 28f, 72f);

            slider.onValueChanged.AddListener(value =>
            {
                if (refreshing)
                    return;

                setter(value);
                valueText.text = value.ToString(format);
                Refresh();
            });

            sliders.Add(new SliderBinding(slider, valueText, getter, value => value.ToString(format)));
        }

        private void AddButtonRow()
        {
            var row = CreateRow("Buttons", 36f);
            AddButton(row.transform, "Save", () => Core.Instance?.SaveConfig());
            AddButton(row.transform, "Load", () => { Core.Instance?.LoadConfig(); Refresh(); });
            AddButton(row.transform, "Reset", () => { Core.Instance?.ResetConfig(); Refresh(); });
            AddButton(row.transform, "Close", () => Core.Instance?.ToggleMenu("CanvasCloseButton"));
        }

        private void AddButton(Transform parent, string text, Action action)
        {
            var obj = new GameObject(text + "Button");
            obj.transform.SetParent(parent, false);
            SetLayout(obj, 34f, 134f);
            var image = obj.AddComponent<Image>();
            image.color = new Color(0.13f, 0.29f, 0.38f, 1f);
            var button = obj.AddComponent<Button>();
            button.targetGraphic = image;
            button.onClick.AddListener(() =>
            {
                action();
                FireLog("[Unifrom] Canvas button clicked: " + text);
            });

            var label = CreateText("Label", text, 15, FontStyles.Bold, Color.white);
            label.transform.SetParent(obj.transform, false);
            label.alignment = TextAlignmentOptions.Center;
            var rect = label.rectTransform;
            rect.anchorMin = Vector2.zero;
            rect.anchorMax = Vector2.one;
            rect.offsetMin = Vector2.zero;
            rect.offsetMax = Vector2.zero;
        }

        private GameObject CreateRow(string name, float height)
        {
            var row = new GameObject(name);
            row.transform.SetParent(transform, false);
            var layout = row.AddComponent<HorizontalLayoutGroup>();
            layout.spacing = 8;
            layout.childControlHeight = true;
            layout.childControlWidth = true;
            layout.childForceExpandHeight = false;
            layout.childForceExpandWidth = false;
            SetLayout(row, height);
            return row;
        }

        private static TextMeshProUGUI CreateText(string name, string text, float size, FontStyles style, Color color)
        {
            var obj = new GameObject(name);
            var label = obj.AddComponent<TextMeshProUGUI>();
            label.text = text;
            label.fontSize = size;
            label.fontStyle = style;
            label.color = color;
            label.alignment = TextAlignmentOptions.Left;
            label.enableWordWrapping = false;
            return label;
        }

        private static void BuildSliderVisuals(GameObject sliderObj, Slider slider)
        {
            var background = new GameObject("Background");
            background.transform.SetParent(sliderObj.transform, false);
            var bgRect = background.AddComponent<RectTransform>();
            bgRect.anchorMin = new Vector2(0f, 0.5f);
            bgRect.anchorMax = new Vector2(1f, 0.5f);
            bgRect.sizeDelta = new Vector2(0f, 8f);
            var bgImage = background.AddComponent<Image>();
            bgImage.color = new Color(0.16f, 0.18f, 0.23f, 1f);

            var fillArea = new GameObject("Fill Area");
            fillArea.transform.SetParent(sliderObj.transform, false);
            var fillAreaRect = fillArea.AddComponent<RectTransform>();
            fillAreaRect.anchorMin = new Vector2(0f, 0.5f);
            fillAreaRect.anchorMax = new Vector2(1f, 0.5f);
            fillAreaRect.offsetMin = new Vector2(5f, -4f);
            fillAreaRect.offsetMax = new Vector2(-5f, 4f);

            var fill = new GameObject("Fill");
            fill.transform.SetParent(fillArea.transform, false);
            var fillRect = fill.AddComponent<RectTransform>();
            fillRect.anchorMin = Vector2.zero;
            fillRect.anchorMax = Vector2.one;
            fillRect.sizeDelta = Vector2.zero;
            var fillImage = fill.AddComponent<Image>();
            fillImage.color = new Color(0.2f, 0.72f, 0.95f, 1f);

            var handle = new GameObject("Handle");
            handle.transform.SetParent(sliderObj.transform, false);
            var handleRect = handle.AddComponent<RectTransform>();
            handleRect.sizeDelta = new Vector2(16f, 22f);
            var handleImage = handle.AddComponent<Image>();
            handleImage.color = new Color(0.92f, 0.96f, 1f, 1f);

            slider.fillRect = fillRect;
            slider.handleRect = handleRect;
            slider.targetGraphic = handleImage;
        }

        private static void SetLayout(GameObject obj, float height, float preferredWidth = -1f)
        {
            var element = obj.AddComponent<LayoutElement>();
            element.preferredHeight = height;
            if (preferredWidth > 0f)
                element.preferredWidth = preferredWidth;
        }

        private static string OnOff(bool value)
        {
            return value ? "ON" : "OFF";
        }

        private static void EnsureEventSystem()
        {
            if (EventSystem.current != null)
                return;

            var obj = new GameObject("UnifromEventSystem");
            obj.AddComponent<EventSystem>();
            obj.AddComponent<StandaloneInputModule>();
            DontDestroyOnLoad(obj);
            FireLog("[Unifrom] EventSystem created for Canvas UI.");
        }

        private class ToggleBinding
        {
            public readonly Toggle Toggle;
            public readonly Func<bool> Getter;

            public ToggleBinding(Toggle toggle, Func<bool> getter)
            {
                Toggle = toggle;
                Getter = getter;
            }
        }

        private class SliderBinding
        {
            public readonly Slider Slider;
            public readonly TextMeshProUGUI ValueText;
            public readonly Func<float> Getter;
            public readonly Func<float, string> Format;

            public SliderBinding(Slider slider, TextMeshProUGUI valueText, Func<float> getter, Func<float, string> format)
            {
                Slider = slider;
                ValueText = valueText;
                Getter = getter;
                Format = format;
            }
        }
    }
}
