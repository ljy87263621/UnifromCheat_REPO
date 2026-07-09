using System.Collections;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using HarmonyLib;
using TMPro;
using UnifromCheat_REPO.Funs;
using UnifromCheat_REPO.Patches;
using UnifromCheat_REPO.Utils; 
using UnifromCheat_REPO.WallHack;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.UI;
using static UnifromCheat_REPO.GUIMenuSkin;
using static UnifromCheat_REPO.Utils.FireboxConsole;
using Object = UnityEngine.Object;

namespace UnifromCheat_REPO
{
    public partial class Core : MonoBehaviour
    {
        public static Core Instance;
        public Harmony harmony;
        public ItemsWallHack ItemsWallHack;
        public CosmeticBoxesWallHack CosmeticBoxesWallHack;
        public EnemiesWallHack EnemiesWallHack;
        public PlayersWallHack PlayersWallHack;
        public HintsController HintsController;
        public Noclip Noclip;
        public MiscFunctions MiscFunctions;
        public static GameObject unifromCanvasObject;
        private static Camera[] renderDistanceCameras = new Camera[8];
        private bool isInitialized;
        private int lastMenuToggleFrame = -1;
        private Coroutine readyRoutine;
        private Coroutine initTextRoutine;
        private bool loggedFirstMenuGui;
        private bool wasMenuHotkeyDown;
        private bool loggedHotkeyPollingReady;
        private bool loggedUpdateBlockedByHideMe;
        private int loggedUpdateHeartbeatCount;
        private int nextUpdateHeartbeatFrame = -1;
        private int loggedInputProbeCount;
        private int loggedGuiKeyProbeCount;
        private int loggedWin32ProbeCount;
        private readonly bool[] previousWin32KeyStates = new bool[256];

        private const int VK_INSERT = 0x2D;
        private const int VK_MENU = 0x12;
        private const int VK_LMENU = 0xA4;
        private const int VK_RMENU = 0xA5;
        private const int VK_F11 = 0x7A;
        private const int VK_NUMPAD0 = 0x60;

        [DllImport("user32.dll")]
        private static extern short GetAsyncKeyState(int virtualKeyCode);

        internal static short GetAsyncKeyStateForEntry(int virtualKeyCode)
        {
            return GetAsyncKeyState(virtualKeyCode);
        }

        public static List<GameObject> UnifromHints = new List<GameObject>();

        private void Awake()
        {
            InitializeUnifrom("Awake");
        }

        private void Start()
        {
            InitializeUnifrom("Start");
        }

        private void InitializeUnifrom(string source)
        {
            if (isInitialized)
            {
                FireLog($"[Unifrom] Initialize skipped from {source}; already initialized.");
                return;
            }

            isInitialized = true;
            FireLog($"[Unifrom] Initialize entered from {source}.");
            Instance = this;

            HintsController = TryAddComponent<HintsController>("HintsController");

            HintsController.CreateHint($"Unifrom {cheatVersion} - by Morkamo", "UnifromBadge", 338, 242, 8,
                new Color(HC_R, HC_G, HC_B, HC_A));
            
            UnifromHints.Add(GameObject.Find("UnifromBadge"));
            
            HintsController.CreateHint("Noclip - OFF", "NoclipText", -450, 242, 8,
                new Color(HC_R, HC_G, HC_B, HC_A));
            
            HintsController.CreateHint($"Initializing", "initMenuHint", -35, -230, 13,
                new Color(HC_R, HC_G, HC_B, HC_A));
            
            UnifromHints.Add(GameObject.Find("NoclipText"));
            
            FireLog($"\n--------------------------\n     " +
                    $"[UNIFROM LOADED]\n Welcome to Unifrom {cheatVersion}" +
                    $"\n--------------------------\n");
            
            UpdateSnowCanvasState();

            ItemsWallHack = TryAddComponent<ItemsWallHack>("ItemsWallHack");
            CosmeticBoxesWallHack = TryAddComponent<CosmeticBoxesWallHack>("CosmeticBoxesWallHack");
            EnemiesWallHack = TryAddComponent<EnemiesWallHack>("EnemiesWallHack");
            PlayersWallHack = TryAddComponent<PlayersWallHack>("PlayersWallHack");
            Noclip = TryAddComponent<Noclip>("Noclip");
            MiscFunctions = TryAddComponent<MiscFunctions>("MiscFunctions");

            try
            {
                harmony = new Harmony("ru.morkamo.unifromPatches");
                harmony.PatchAll();
                FireLog("[Unifrom] Harmony patches applied.");
            }
            catch (System.Exception ex)
            {
                FireLog("[Unifrom] Harmony patch failed: " + ex);
                Debug.LogException(ex);
            }

            ToggleMenuWithDelay();
            FireLog("[Unifrom] Initialize completed.");
        }

        private T TryAddComponent<T>(string componentName) where T : Component
        {
            try
            {
                T component = gameObject.AddComponent<T>();
                FireLog($"[Unifrom] {componentName} added.");
                return component;
            }
            catch (System.Exception ex)
            {
                FireLog($"[Unifrom] Failed to add {componentName}: {ex}");
                Debug.LogException(ex);
                return null;
            }
        }

        private static bool EnsureSnowCanvas()
        {
            if (unifromCanvasObject != null)
                return true;

            try
            {
                unifromCanvasObject = new GameObject("UnifromMenuCanvas");
                var canvas = unifromCanvasObject.AddComponent<Canvas>();
                canvas.renderMode = RenderMode.ScreenSpaceOverlay;
                canvas.sortingOrder = 9999;
                unifromCanvasObject.AddComponent<CanvasScaler>();
                unifromCanvasObject.AddComponent<GraphicRaycaster>();
                Object.DontDestroyOnLoad(unifromCanvasObject);

                FireLog("[Snow] Canvas created: " + unifromCanvasObject);

                var snowObj = new GameObject("Snowfall");
                snowObj.transform.SetParent(unifromCanvasObject.transform, false);
                var snow = snowObj.AddComponent<SnowfallUI>();
                snow.InitSnowAnimation(unifromCanvasObject.GetComponent<RectTransform>());
                unifromCanvasObject.SetActive(ShouldSnowCanvasBeActive());
                return true;
            }
            catch (System.Exception ex)
            {
                FireLog("[Unifrom] Failed to create menu canvas: " + ex);
                Debug.LogException(ex);
                unifromCanvasObject = null;
                return false;
            }
        }

        private static void UpdateSnowCanvasState()
        {
            if (!enableProceduralSnowfall)
            {
                DestroyMenuCanvas();
                return;
            }

            if (!EnsureSnowCanvas())
                return;

            unifromCanvasObject.SetActive(ShouldSnowCanvasBeActive());
        }

        private static bool ShouldSnowCanvasBeActive()
        {
            return enableProceduralSnowfall && (!ps_onlyInMenu || MenuState);
        }


        private void Update()
        {
            LogUpdateHeartbeat();
            PollMenuHotkeysFromUpdate();

            UpdateKeybindCapture();
            UpdateHideMe();
            UpdateFreecamHotkey();
            UpdateMenuAnimation();
            UpdateSnowCanvasState();
            GameController.UpdateGameplay();
            
            if (isHideMeActive)
                return;
        }

        private void PollMenuHotkeysFromUpdate()
        {
            if (!IsUnifromReady)
                return;

            if (!loggedHotkeyPollingReady)
            {
                loggedHotkeyPollingReady = true;
                FireLog("[Unifrom] Core.Update is polling menu hotkeys. Keyboard.current=" + (Keyboard.current != null) + ", Win32Probe=True, " + DescribeCoreState());
            }

            if (isHideMeActive)
            {
                if (!loggedUpdateBlockedByHideMe)
                {
                    loggedUpdateBlockedByHideMe = true;
                    FireLog("[Unifrom] Core.Update hotkey polling blocked by HideMe. " + DescribeCoreState());
                }
                return;
            }

            if (WasMenuHotkeyPressed(out string hotkeySource))
                ToggleMenu("Update:" + hotkeySource);
        }

        private void LogUpdateHeartbeat()
        {
            if (!IsUnifromReady || loggedUpdateHeartbeatCount >= 2)
                return;

            if (nextUpdateHeartbeatFrame < 0)
                nextUpdateHeartbeatFrame = Time.frameCount;

            if (Time.frameCount < nextUpdateHeartbeatFrame)
                return;

            loggedUpdateHeartbeatCount++;
            FireLog("[Unifrom] Core.Update heartbeat. " + DescribeCoreState());
            nextUpdateHeartbeatFrame = Time.frameCount + 300;
        }

        private string DescribeCoreState()
        {
            try
            {
                GameObject owner = gameObject;
                string activeSelf = owner != null ? owner.activeSelf.ToString() : "<null>";
                string activeInHierarchy = owner != null ? owner.activeInHierarchy.ToString() : "<null>";
                return "frame=" + Time.frameCount + ", enabled=" + enabled + ", activeSelf=" + activeSelf + ", activeInHierarchy=" + activeInHierarchy + ", hideMe=" + isHideMeActive;
            }
            catch (System.Exception ex)
            {
                return "stateError=" + ex.GetType().Name + ": " + ex.Message;
            }
        }

        private bool WasMenuHotkeyPressed(out string source)
        {
            source = null;

            bool newInputDown = false;
            bool newInputPressed = false;
            var keyboard = Keyboard.current;
            if (keyboard != null)
            {
                LogInputSystemKeyProbe(keyboard);

                newInputDown =
                    IsPressed(keyboard.insertKey) ||
                    IsPressed(keyboard.rightAltKey) ||
                    IsPressed(keyboard.f11Key) ||
                    IsPressed(keyboard.numpad0Key);

                newInputPressed =
                    WasPressedThisFrame(keyboard.insertKey) ||
                    WasPressedThisFrame(keyboard.rightAltKey) ||
                    WasPressedThisFrame(keyboard.f11Key) ||
                    WasPressedThisFrame(keyboard.numpad0Key);
            }

            bool legacyDown =
                Input.GetKey(KeyCode.Insert) ||
                Input.GetKey(KeyCode.RightAlt) ||
                Input.GetKey(KeyCode.F11) ||
                Input.GetKey(KeyCode.Keypad0);

            bool legacyPressed =
                Input.GetKeyDown(KeyCode.Insert) ||
                Input.GetKeyDown(KeyCode.RightAlt) ||
                Input.GetKeyDown(KeyCode.F11) ||
                Input.GetKeyDown(KeyCode.Keypad0);

            bool win32Down = PollWin32Keys(out bool win32Pressed, out string win32Source);

            bool anyDown = newInputDown || legacyDown || win32Down;
            bool anyPressed = newInputPressed || legacyPressed || win32Pressed || (anyDown && !wasMenuHotkeyDown);
            wasMenuHotkeyDown = anyDown;

            if (!anyPressed)
                return false;

            if (newInputPressed)
                source = "InputSystem";
            else if (legacyPressed)
                source = "LegacyInput";
            else if (win32Pressed)
                source = "Win32Pressed:" + win32Source;
            else if (win32Down)
                source = "Win32";
            else
                source = "DebouncedDown";

            FireLog("[Unifrom] Menu hotkey detected via " + source + ".");
            return true;
        }

        private void LogInputSystemKeyProbe(Keyboard keyboard)
        {
            if (loggedInputProbeCount >= 16 || keyboard == null)
                return;

            foreach (var keyControl in keyboard.allKeys)
            {
                if (keyControl == null || !keyControl.wasPressedThisFrame)
                    continue;

                loggedInputProbeCount++;
                FireLog("[Unifrom] InputSystem key probe: " + keyControl.keyCode + " display=" + keyControl.displayName);
                return;
            }
        }

        private static bool IsPressed(UnityEngine.InputSystem.Controls.KeyControl key)
        {
            return key != null && key.isPressed;
        }

        private static bool WasPressedThisFrame(UnityEngine.InputSystem.Controls.KeyControl key)
        {
            return key != null && key.wasPressedThisFrame;
        }

        private bool PollWin32Keys(out bool menuPressed, out string pressedSource)
        {
            menuPressed = false;
            pressedSource = null;
            bool menuDown = false;

            for (int virtualKey = 1; virtualKey < previousWin32KeyStates.Length; virtualKey++)
            {
                bool isDown = IsKeyDown(GetKeyState(virtualKey));
                bool wasDown = previousWin32KeyStates[virtualKey];
                bool pressedNow = isDown && !wasDown;
                previousWin32KeyStates[virtualKey] = isDown;

                if (!isDown && !pressedNow)
                    continue;

                bool isMenuKey = IsWin32MenuKey(virtualKey);
                if (isDown && isMenuKey)
                    menuDown = true;

                if (!pressedNow)
                    continue;

                LogWin32KeyProbe(virtualKey);

                if (!isMenuKey)
                    continue;

                menuPressed = true;
                pressedSource = GetWin32KeyName(virtualKey);
            }

            return menuDown;
        }

        private void LogWin32KeyProbe(int virtualKey)
        {
            if (loggedWin32ProbeCount >= 32)
                return;

            loggedWin32ProbeCount++;
            FireLog("[Unifrom] Win32 key probe: " + GetWin32KeyName(virtualKey) + " (VK=0x" + virtualKey.ToString("X2") + ")");
        }

        private static bool IsWin32MenuKey(int virtualKey)
        {
            return virtualKey == VK_INSERT ||
                   virtualKey == VK_MENU ||
                   virtualKey == VK_LMENU ||
                   virtualKey == VK_RMENU ||
                   virtualKey == VK_F11 ||
                   virtualKey == VK_NUMPAD0;
        }

        private static string GetWin32KeyName(int virtualKey)
        {
            switch (virtualKey)
            {
                case VK_INSERT:
                    return "Insert";
                case VK_MENU:
                    return "Alt";
                case VK_LMENU:
                    return "LeftAlt";
                case VK_RMENU:
                    return "RightAlt";
                case VK_F11:
                    return "F11";
                case VK_NUMPAD0:
                    return "Numpad0";
                default:
                    return "VK_" + virtualKey.ToString("X2");
            }
        }

        private void FixedUpdate()
        {
            FixedUpdateDiedCockroach();
        }

        private void LateUpdate()
        {
            ApplyRenderDistance();
        }

        private static void ApplyRenderDistance()
        {
            int cameraCount = Camera.allCamerasCount;
            if (cameraCount <= 0)
            {
                ApplyRenderDistance(Camera.main);
                return;
            }

            if (renderDistanceCameras.Length < cameraCount)
                renderDistanceCameras = new Camera[cameraCount];

            int count = Camera.GetAllCameras(renderDistanceCameras);
            for (int i = 0; i < count; i++)
            {
                Camera camera = renderDistanceCameras[i];
                ApplyRenderDistance(camera);
                renderDistanceCameras[i] = null;
            }
        }

        internal static void ApplyRenderDistance(Camera camera)
        {
            if (camera == null)
                return;

            wallHackCameraFarClipPlane = ValidateRenderDistance(wallHackCameraFarClipPlane);
            float farClip = wallHackCameraFarClipPlane;
            camera.farClipPlane = farClip;
            camera.layerCullSpherical = false;
            camera.useOcclusionCulling = false;
        }

        internal static float ValidateRenderDistance(float value)
        {
            if (float.IsNaN(value) || float.IsInfinity(value))
                return DefaultRenderDistance;

            if (value < MinRenderDistance || value > MaxRenderDistance)
                return DefaultRenderDistance;

            return value;
        }

        private void UpdateMenuAnimation()
        {
            float target = MenuState ? 1f : 0f;
            menuAnimationProgress = Mathf.MoveTowards(
                menuAnimationProgress,
                target,
                Time.unscaledDeltaTime * MenuAnimationSpeed
            );
        }
        
        internal void ToggleMenu(string source = "Unknown")
        {
            if (lastMenuToggleFrame == Time.frameCount)
                return;

            if (!IsUnifromReady || isHideMeActive)
            {
                FireLog($"[Unifrom] ToggleMenu ignored from {source}: ready={IsUnifromReady}, hideMe={isHideMeActive}");
                return;
            }

            lastMenuToggleFrame = Time.frameCount;
            
            MenuState = !MenuState;
            FireLog($"[Unifrom] ToggleMenu from {source}: MenuState={MenuState}, frame={Time.frameCount}");
            if (!MenuState)
                CloseGameControllerConfirmation();

            UpdateSnowCanvasState();
            if (MenuState)
            {
                if (CursorTexture == null)
                {
                    CursorTexture = ResourceLoader.LoadTexture("UnifromCheat_REPO.Assets.unifrom_cursor.png");
                    CursorTexture.filterMode = FilterMode.Point; 
                    CursorTexture.wrapMode = TextureWrapMode.Clamp;
                }

                if (CursorTexture != null)
                {
                    Vector2 hotspot = new Vector2(
                        CursorTexture.width / 2f + Core.cursorImageOffsetX,
                        CursorTexture.height / 2f + Core.cursorImageOffsetY
                    );

                    Cursor.SetCursor(CursorTexture, hotspot, CursorMode.Auto);
                    enableCustomCursor = true;
                }

                Cursor.lockState = CursorLockMode.Confined;
                Cursor.visible = true;
            }
            else
            {
                if (enableCustomCursor)
                {
                    Cursor.SetCursor(null, Vector2.zero, CursorMode.Auto);
                    enableCustomCursor = false;
                }

                Cursor.lockState = CursorLockMode.Locked;
                Cursor.visible = false;
            }
        }

        private void ToggleMenuWithDelay()
        {
            if (readyRoutine != null)
                StopCoroutine(readyRoutine);

            readyRoutine = StartCoroutine(ToggleMenuReadyRoutine());
        }

        private IEnumerator ToggleMenuReadyRoutine()
        {
            if (initTextRoutine != null)
                StopCoroutine(initTextRoutine);

            initTextRoutine = StartCoroutine(InitTextAnimationRoutine());
            yield return new WaitForSecondsRealtime(5f);

            if (this == null)
                yield break;

            IsUnifromReady = true;
            FireLog("[Unifrom] Ready for menu hotkeys. " + DescribeCoreState());
            ShowMessage("Unifrom ready. Press INSERT / R-ALT / F11.", 4f);
            UpdateSnowCanvasState();
            FireLog("[Unifrom] Menu hotkeys will be polled from Core.Update. " + DescribeCoreState());
        }

        private static short GetKeyState(int virtualKeyCode)
        {
            return GetAsyncKeyState(virtualKeyCode);
        }

        private static bool IsKeyDown(short keyState)
        {
            return (keyState & 0x8000) != 0;
        }

        private static bool WasKeyPressedSinceLastPoll(short keyState)
        {
            return (keyState & 0x0001) != 0;
        }

        private IEnumerator InitTextAnimationRoutine()
        {
            GameObject hintGameObject = UnifromHints.Find(o => o != null && o.name == "initMenuHint");
            if (hintGameObject == null)
                yield break;

            TextMeshProUGUI hint = hintGameObject.GetComponent<TextMeshProUGUI>();
            if (hint == null)
                yield break;

            byte dotsQuantity = 0;

            while (!IsUnifromReady && hint != null)
            {
                if (dotsQuantity == 3)
                {
                    hint.text = hint.text.Replace("...", "");
                    dotsQuantity = 0;
                }
                
                hint.text += ".";
                dotsQuantity++;
                
                yield return new WaitForSecondsRealtime(0.25f);
            }

            if (hintGameObject != null)
            {
                UnifromHints.Remove(hintGameObject);
                Object.Destroy(hintGameObject);
            }
        }

public void OnGUI()
        {
            DrawUnifromGui();
        }

        internal void DrawUnifromGui()
        {
            if (isHideMeActive)
                return;

            if (Event.current != null && Event.current.type == EventType.KeyDown)
            {
                LogGuiKeyProbe(Event.current.keyCode);

                if (IsMenuKey(Event.current.keyCode))
                {
                    ToggleMenu("OnGUI");
                    Event.current.Use();
                }
            }

            bool shouldDrawMenu = MenuState || menuAnimationProgress > 0.001f;
            bool shouldDrawMessages = activeMessages.Count > 0;
            if (!shouldDrawMenu && !shouldDrawMessages)
                return;

            if (shouldDrawMenu && !loggedFirstMenuGui)
            {
                loggedFirstMenuGui = true;
                FireLog($"[Unifrom] OnGUI drawing menu: MenuState={MenuState}, progress={menuAnimationProgress}, screen={Screen.width}x{Screen.height}");
            }

            if (shouldDrawMenu && PlayerController.instance != null)
                PlayerController.instance.OverrideLookSpeed(0, 0, 0.1f);

            Matrix4x4 originalMatrix = GUI.matrix;
            GUI.matrix = Matrix4x4.TRS(Vector3.zero, Quaternion.identity, new Vector3(dpiScaling, dpiScaling, 1f));

            if (GUIMenuSkin.menuSkin == null)
                InitSkin();

            GUI.skin = GUIMenuSkin.menuSkin;
            GUI.contentColor = Color.white;
            GUI.backgroundColor = Color.white;
            GUI.color = Color.white;

            if (!shouldDrawMenu)
            {
                DrawMessages();
                GUI.matrix = originalMatrix;
                return;
            }

            if (!isMenuInitialized)
            {
                float defaultWidth = 2560;
                float defaultHeight = 1440;
                RectMenu = new Rect(20, 20, defaultWidth, defaultHeight);
                isMenuInitialized = true;
            }

            GUI.backgroundColor = new Color(HC_R, HC_G, HC_B, HC_A);
            GUI.color = new Color(HC_R, HC_G, HC_B, HC_A);

            DrawMenuBackdrop();
            Color menuColor = GUI.color;
            Matrix4x4 menuMatrix = GUI.matrix;
            float menuEased = Mathf.SmoothStep(0f, 1f, menuAnimationProgress);
            float menuOffsetY = -14f * (1f - menuEased);
            GUI.color = new Color(menuColor.r, menuColor.g, menuColor.b, menuColor.a * menuEased);
            GUI.matrix = menuMatrix * Matrix4x4.TRS(
                new Vector3(0f, menuOffsetY, 0f),
                Quaternion.identity,
                new Vector3(1f, Mathf.Lerp(0.99f, 1f, menuEased), 1f)
            );
            RectMenu = GUILayout.Window(1, RectMenu, GUIMenuInit, string.Empty);
            GUI.matrix = menuMatrix;
            GUI.color = menuColor;

            DrawObjectSpawnerWindow();
            DrawGameControllerWindow();
            DrawUnloadConfirmationWindow(Mathf.SmoothStep(0f, 1f, menuAnimationProgress));
            DrawMessages();

            GUI.matrix = originalMatrix;
        }

        private void DrawMenuBackdrop()
        {
            if (menuAnimationProgress <= 0f)
                return;

            Color previousColor = GUI.color;
            float alpha = Mathf.SmoothStep(0f, 1f, menuAnimationProgress) * 0.18f;
            GUI.color = new Color(0.02f, 0.025f, 0.03f, alpha);
            GUI.DrawTexture(new Rect(0f, 0f, Screen.width / dpiScaling, Screen.height / dpiScaling), Texture2D.whiteTexture);
            GUI.color = previousColor;
        }

        private static bool IsMenuKey(KeyCode keyCode)
        {
            return keyCode == KeyCode.Insert || keyCode == KeyCode.RightAlt || keyCode == KeyCode.F11 ||
                   keyCode == KeyCode.Keypad0;
        }

        private void LogGuiKeyProbe(KeyCode keyCode)
        {
            if (loggedGuiKeyProbeCount >= 16)
                return;

            loggedGuiKeyProbeCount++;
            FireLog("[Unifrom] IMGUI key probe: " + keyCode);
        }
    }
}
