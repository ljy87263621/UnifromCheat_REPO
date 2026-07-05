using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using BepInEx;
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
    [BepInPlugin("ru.morkamo.unifrom", "Unifrom", "4.5.0")]
    public partial class Core : BaseUnityPlugin
    {
        public static Core Instance;
        public Harmony harmony;
        public ItemsWallHack ItemsWallHack;
        public CosmeticBoxesWallHack CosmeticBoxesWallHack;
        public EnemiesWallHack EnemiesWallHack;
        public PlayersWallHack PlayersWallHack;
        public HintsController HintsController;
        public UnifromGuiHost GuiHost;
        public Noclip Noclip;
        public MiscFunctions MiscFunctions;
        public static GameObject unifromCanvasObject;
        private static Camera[] renderDistanceCameras = new Camera[8];
        private static GameObject canvasMenuPanel;
        private static TextMeshProUGUI canvasMenuStatus;
        private bool isInitialized;
        private int lastMenuToggleFrame = -1;
        private bool loggedFirstMenuGui;
        private bool menuHotkeyLoopStarted;
        private bool wasMenuHotkeyDown;

        private const int VK_INSERT = 0x2D;
        private const int VK_RMENU = 0xA5;
        private const int VK_F11 = 0x7A;

        [DllImport("user32.dll")]
        private static extern short GetAsyncKeyState(int virtualKeyCode);

        public static List<GameObject> UnifromHints = new List<GameObject>();

        private void Awake()
        {
            AssemblyLoader.Init();
            FireLog("[Unifrom] Awake completed.");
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
            
            EnsureMenuCanvas();

            ItemsWallHack = TryAddComponent<ItemsWallHack>("ItemsWallHack");
            CosmeticBoxesWallHack = TryAddComponent<CosmeticBoxesWallHack>("CosmeticBoxesWallHack");
            EnemiesWallHack = TryAddComponent<EnemiesWallHack>("EnemiesWallHack");
            PlayersWallHack = TryAddComponent<PlayersWallHack>("PlayersWallHack");
            GuiHost = TryAddComponent<UnifromGuiHost>("UnifromGuiHost");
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

        private static bool EnsureMenuCanvas()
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
                EnsureCanvasMenuPanel();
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

        private static void EnsureCanvasMenuPanel()
        {
            if (canvasMenuPanel != null)
                return;

            if (unifromCanvasObject == null)
                return;

            GameObject panel = new GameObject("UnifromCanvasMenu");
            panel.transform.SetParent(unifromCanvasObject.transform, false);

            RectTransform panelRect = panel.AddComponent<RectTransform>();
            panelRect.anchorMin = new Vector2(0f, 1f);
            panelRect.anchorMax = new Vector2(0f, 1f);
            panelRect.pivot = new Vector2(0f, 1f);
            panelRect.anchoredPosition = new Vector2(24f, -24f);
            panelRect.sizeDelta = new Vector2(520f, 280f);

            Image panelImage = panel.AddComponent<Image>();
            panelImage.color = new Color(0.03f, 0.035f, 0.045f, 0.92f);

            GameObject title = new GameObject("Title");
            title.transform.SetParent(panel.transform, false);
            TextMeshProUGUI titleText = title.AddComponent<TextMeshProUGUI>();
            titleText.text = "<b>Unifrom 4.5.0</b>";
            titleText.fontSize = 28f;
            titleText.color = Color.white;
            titleText.alignment = TextAlignmentOptions.TopLeft;
            RectTransform titleRect = titleText.rectTransform;
            titleRect.anchorMin = new Vector2(0f, 1f);
            titleRect.anchorMax = new Vector2(1f, 1f);
            titleRect.pivot = new Vector2(0f, 1f);
            titleRect.anchoredPosition = new Vector2(18f, -16f);
            titleRect.sizeDelta = new Vector2(-36f, 42f);

            GameObject body = new GameObject("Status");
            body.transform.SetParent(panel.transform, false);
            canvasMenuStatus = body.AddComponent<TextMeshProUGUI>();
            canvasMenuStatus.fontSize = 18f;
            canvasMenuStatus.color = new Color(0.86f, 0.9f, 1f, 1f);
            canvasMenuStatus.alignment = TextAlignmentOptions.TopLeft;
            canvasMenuStatus.enableWordWrapping = true;
            RectTransform bodyRect = canvasMenuStatus.rectTransform;
            bodyRect.anchorMin = new Vector2(0f, 0f);
            bodyRect.anchorMax = new Vector2(1f, 1f);
            bodyRect.pivot = new Vector2(0f, 1f);
            bodyRect.anchoredPosition = new Vector2(18f, -64f);
            bodyRect.sizeDelta = new Vector2(-36f, -82f);

            canvasMenuPanel = panel;
            SetCanvasMenuVisible(false);
            FireLog("[Unifrom] Canvas menu panel created.");
        }

        private static void SetCanvasMenuVisible(bool visible)
        {
            EnsureCanvasMenuPanel();

            if (canvasMenuPanel == null)
                return;

            if (canvasMenuStatus != null)
            {
                canvasMenuStatus.text =
                    "Canvas UI fallback is active.\n" +
                    "IMGUI callbacks are not firing in this BepInEx environment.\n\n" +
                    "Insert / Right Alt / F11: toggle menu\n" +
                    $"Items WH: {(isItemsWallHackEnabled ? "ON" : "OFF")}\n" +
                    $"Enemies WH: {(isEnemyWallHackEnabled ? "ON" : "OFF")}\n" +
                    $"Players WH: {(isPlayerWallHackEnabled ? "ON" : "OFF")}";
            }

            canvasMenuPanel.SetActive(visible);
        }

        private void Update()
        {
            UpdateKeybindCapture();
            UpdateHideMe();
            UpdateFreecamHotkey();
            UpdateMenuAnimation();
            GameController.UpdateGameplay();
            
            if (isHideMeActive)
                return;

            if (WasMenuHotkeyPressed())
                ToggleMenu("Update");
        }

        private static bool WasMenuHotkeyPressed()
        {
            var keyboard = Keyboard.current;
            if (keyboard != null && (keyboard.insertKey.wasPressedThisFrame || keyboard.rightAltKey.wasPressedThisFrame
                || keyboard.f11Key.wasPressedThisFrame))
                return true;

            return Input.GetKeyDown(KeyCode.Insert) || Input.GetKeyDown(KeyCode.RightAlt) || Input.GetKeyDown(KeyCode.F11);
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

            if (!EnsureMenuCanvas())
                return;

            lastMenuToggleFrame = Time.frameCount;
            
            MenuState = !MenuState;
            FireLog($"[Unifrom] ToggleMenu from {source}: MenuState={MenuState}, frame={Time.frameCount}");
            if (!MenuState)
                CloseGameControllerConfirmation();

            bool canvasActive = ps_onlyInMenu ? MenuState : enableProceduralSnowfall;
            if (unifromCanvasObject != null)
                unifromCanvasObject.SetActive(canvasActive);
            SetCanvasMenuVisible(MenuState);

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

        private async void ToggleMenuWithDelay()
        {
            InitTextAnimation();
            await Task.Delay(5000);
            IsUnifromReady = true;
            FireLog("[Unifrom] Ready for menu hotkeys.");
            SetCanvasMenuVisible(false);
            if (unifromCanvasObject != null)
                unifromCanvasObject.SetActive(false);
            StartMenuHotkeyLoop();
        }

        private async void StartMenuHotkeyLoop()
        {
            if (menuHotkeyLoopStarted)
                return;

            menuHotkeyLoopStarted = true;
            FireLog("[Unifrom] Win32 menu hotkey loop started.");

            while (this != null)
            {
                if (IsWin32MenuHotkeyPressed())
                    ToggleMenu("Win32HotkeyLoop");

                await Task.Delay(16);
            }
        }

        private bool IsWin32MenuHotkeyPressed()
        {
            bool isDown = IsKeyDown(VK_INSERT) || IsKeyDown(VK_RMENU) || IsKeyDown(VK_F11);
            bool wasPressed = isDown && !wasMenuHotkeyDown;
            wasMenuHotkeyDown = isDown;
            return wasPressed;
        }

        private static bool IsKeyDown(int virtualKeyCode)
        {
            return (GetAsyncKeyState(virtualKeyCode) & 0x8000) != 0;
        }

        private async void InitTextAnimation()
        {
            GameObject hintGameObject = UnifromHints.Find(o => o.name == "initMenuHint");
            TextMeshProUGUI hint = hintGameObject.GetComponent<TextMeshProUGUI>();
            byte dotsQuantity = 0;

            while (!IsUnifromReady)
            {
                if (dotsQuantity == 3)
                {
                    hint.text = hint.text.Replace("...", "");
                    dotsQuantity = 0;
                }
                
                hint.text += ".";
                dotsQuantity++;
                
                await Task.Delay(250);
            }

            UnifromHints.Remove(hintGameObject);
            Object.Destroy(hintGameObject);
        }
        
        public void OnGUI()
        {
            DrawUnifromGui();
        }

        internal void DrawUnifromGui()
        {
            if (isHideMeActive)
                return;

            if (Event.current != null && Event.current.type == EventType.KeyDown && IsMenuKey(Event.current.keyCode))
            {
                ToggleMenu("OnGUI");
                Event.current.Use();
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
            return keyCode == KeyCode.Insert || keyCode == KeyCode.RightAlt || keyCode == KeyCode.F11;
        }
    }
}
