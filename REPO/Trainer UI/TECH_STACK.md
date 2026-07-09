# REPO Trainer UI 技术栈

| 运行线 | 层级 | 技术选型 | 说明 |
| --- | --- | --- | --- |
| DLL版 | 注入入口 | smi_gui + `Loader.Load()` | 注入参数：命名空间 `UnifromCheat_REPO`，类名 `Loader`，方法名 `Load`。 |
| DLL版 | 游戏内 UI | Unity IMGUI | 使用 `GUILayout.Window` 等 IMGUI API 绘制内部菜单。 |
| DLL版 | 功能实现 | C# / Unity / Harmony | 原项目主体，包含玩家、透视、杂项、主机功能等模块。 |
| BepInEx版 | MOD 入口 | BepInEx 5 `BaseUnityPlugin` | `BepInExEntry.Awake()` 调用原 `Loader.Load()`，尽量复用 DLL 注入版主体逻辑。 |
| BepInEx版 | 宿主生命周期 | Unity `GameObject` + `DontDestroyOnLoad` + sceneLoaded 自愈 | `InjectionBootstrapper` 创建 `UnifromLoader` root 宿主，场景切换后检查并恢复 `Core`。 |
| BepInEx版 | 游戏内 UI | Unity IMGUI | 与 DLL 版共用内部 GUI；注意 BepInEx 早加载导致的 Unity 对象空引用和 IMGUI 布局栈异常。 |
| BepInEx版 | 输入路径 | IMGUI Event / Unity InputSystem / Win32 `GetAsyncKeyState` | 多路径热键轮询，用于兼容 REPO 场景和输入状态。 |
| BepInEx版 | 构建 | Roslyn `csc.dll` + response file | 当前机器缺少 .NET Framework 4.8.1 targeting pack，使用手动 Roslyn 构建。 |
| BepInEx版 | 部署 | `BepInEx/plugins/UniformCheat` | 当前稳定 DLL 直接覆盖到游戏 BepInEx 插件目录。 |
