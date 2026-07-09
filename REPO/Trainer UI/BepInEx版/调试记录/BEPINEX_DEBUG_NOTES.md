# Unifrom BepInEx 版调试记录

本文用于记录 `UnifromCheat_REPO` 从 DLL 注入版迁移到 BepInEx 插件版时已经尝试过的方法、观察到的现象和下一步判断依据，避免后续上下文丢失后重复排查。

## 工作目录和产物路径

- DLL 注入版 / main 工作目录：`D:\Documents\Trainer`
- BepInEx 版工作树：`D:\Documents\Trainer-bepinex`
- BepInEx 分支：`codex/bepinex-plugin-build`
- 游戏插件目标目录：`D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat`
- 额外 DLL 输出目录：`D:\Documents\DLLs`

## DLL 注入版已知可用入口

使用 `smi_gui` 注入时可正常工作，参数为：

```text
命名空间：UnifromCheat_REPO
类名：Loader
方法名：Load
```

这说明原项目的注入式入口 `Loader.Load()` 本身是可工作的。

## BepInEx 版当前目标

将 BepInEx 版做成传统插件，让 BepInEx 自动加载 DLL 后，内部仍复用原 DLL 注入入口和核心逻辑。

目前 BepInEx 入口大致流程为：

```text
BepInExEntry.Awake()
  -> 反射调用 Loader.Load()
  -> InjectionBootstrapper.Load()
  -> 创建 UnifromLoader
  -> 添加 Core 组件
```

## 已尝试方法和结果

### 1. BepInEx 插件入口桥接

做法：

- 添加 `BepInExEntry`，让 BepInEx 识别并加载插件。
- 在 `BepInExEntry.Awake()` 内通过反射调用 `Loader.Load()`。
- 添加详细日志，确认入口执行顺序。

结果：

- BepInEx 控制台已能显示 `Loading [Unifrom 4.5.0]`。
- 日志已确认 `BepInExEntry.Awake()` 能进入。
- 日志已确认 `Loader.Load()` 能被调用。

典型日志：

```text
[Unifrom:BepInExEntry] Invoking Loader.Load().
[Unifrom:Loader] Loader.Load() entered.
[Unifrom:Loader] Calling InjectionBootstrapper.Load().
```

### 2. 修复 Core 未初始化

现象：

- 早期日志显示 `Loader.Load() returned. Core.Instance=False`。
- BepInEx 插件加载了，但核心功能没有真正启动。

做法：

- 让 `Core` 在 `Awake()` 中也执行初始化。
- 保留 `Start()`，但用 `isInitialized` 防止重复初始化。
- 在 `InjectionBootstrapper` 中创建 `UnifromLoader` 后添加 `Core` 组件。

结果：

- 已能进入 `Core.InitializeUnifrom()`。
- 已能创建提示文本和各功能组件。
- 已能应用 Harmony patch。

典型日志：

```text
[Unifrom] Initialize entered from Awake.
[UNIFROM LOADED]
[Unifrom] ItemsWallHack added.
[Unifrom] CosmeticBoxesWallHack added.
[Unifrom] EnemiesWallHack added.
[Unifrom] PlayersWallHack added.
[Unifrom] Noclip added.
[Unifrom] MiscFunctions added.
[Unifrom] Harmony patches applied.
[Unifrom] Initialize completed.
```

### 3. 修复 BepInExEntry.OnDestroy 生命周期误伤

现象：

- 插件初始化后紧接着出现 `OnDestroy entered`。
- 怀疑 BepInEx 入口对象销毁时连带销毁了真正的 `UnifromLoader`。

做法：

- 修改 `BepInExEntry.OnDestroy()`，只记录日志。
- 不再主动卸载或销毁 `UnifromLoader`。

结果：

- 日志显示入口对象销毁时会留下 `UnifromLoader`。
- Core 后续仍能继续工作，说明核心对象不再被误销毁。

典型日志：

```text
[Unifrom] OnDestroy entered.
[Unifrom] BepInEx entry destroyed; leaving UnifromLoader alive.
```

### 4. 移除外部 GUI 路线

现象：

- 外部 GUI 路线加载不稳定。
- 雪景 Canvas 可出现，但外部 GUI 不显示或不能控制。
- 用户确认 DLL 注入版 GUI 正常，要求回到 DLL 版内部 GUI 路线。

做法：

- 从 BepInEx 构建中移除外部 GUI 相关项目/文件引用。
- 不再走 `ExternalControlBridge` / `UnifromGuiHost` / `UnifromControlWindow` 路线。
- 回到原项目的内部 IMGUI 绘制。

结果：

- BepInEx 版不再依赖外部 GUI 窗口。
- 左上角面板曾经能显示，说明内部 GUI 绘制路径至少部分可用。

### 5. 雪景默认关闭

现象：

- 早期 BepInEx 版启动后只看到雪景，看不到 GUI。
- 雪景干扰判断 GUI 是否真正加载。

做法：

- 将雪景默认关闭。
- 只有配置启用时才创建或显示 `UnifromMenuCanvas`。

结果：

- 降低了误判：后续如果看不到菜单，不能再归因于雪景遮挡。

### 6. Save / Load / Reset Config 诊断

现象：

- 用户测试发现 `Save Config` / `Load Config` 看起来无效。

做法：

- 给配置保存、加载、重置添加游戏内消息和日志。
- 记录配置路径和异常。

结果：

- 尚未完成最终功能验证。
- 当前主线问题仍是 BepInEx 版热键无法控制 GUI。

### 7. 热键检测扩展到多个入口

现象：

- BepInEx 版能显示左上角面板，但 `Insert` 无法控制显示/隐藏。
- 用户进入游戏后鼠标没有自动隐藏并移动视角，说明 GUI 层可能加载了，但热键控制失效。

做法：

- 在 `Core.Update()` 中轮询热键。
- 支持 `Insert`、`RightAlt`、`F11`、小键盘 `0`。
- 同时尝试：
  - Unity Input System：`Keyboard.current`
  - Legacy Input：`Input.GetKeyDown`
  - Win32：`GetAsyncKeyState`
  - IMGUI：`Event.current` 的 `KeyDown`

结果：

- 当前用户反馈只有以下日志出现：

```text
[Unifrom] Core.Update is polling menu hotkeys.
```

- 按 `Insert` 后没有后续日志。
- 这说明 `Core.Update()` 已经在跑，但目前没有捕获到目标热键。

### 8. 确认 DLL 覆盖问题

现象：

- 新构建产物生成后，游戏目录 DLL 曾经没有被覆盖。
- 原因是 `REPO.exe` 正在运行，DLL 被锁住。

做法：

- 将新 DLL 写成 `.pending`。
- 用户退出游戏后，再覆盖正式 DLL。

结果：

- 已确认三处 DLL 哈希一致：
  - `D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll`
  - `D:\Documents\Trainer-bepinex\artifacts\bepinex\plugins\UnifromCheat_REPO.dll`
  - `D:\Documents\DLLs\UnifromCheat_REPO.dll`
- `.pending` 已删除。

### 9. 当前正在尝试的热键诊断增强

用户反馈：

```text
[Unifrom] Core.Update is polling menu hotkeys.
```

有这条，但后面没有任何按键日志。

判断：

- `Core.Update()` 已经执行。
- `IsUnifromReady` 已经为 true。
- 问题不像是 Core 完全没活。
- 可能是：
  - BepInEx 注入/加载太早，导致 Unity 输入后端没有给该对象提供键盘事件。
  - Unity Input System / IMGUI 在当前游戏焦点状态下收不到按键。
  - `GetAsyncKeyState` 只检测目标键不够，目标键可能不是预期 VK。
  - 当前窗口焦点或输入锁定路径和 DLL 注入版不同。

已开始修改：

- 将 Win32 检测从只看目标键改成扫描 `1..255` 的虚拟键。
- 记录任意按键的 Win32 探针日志：

```text
[Unifrom] Win32 key probe: ... (VK=0x..)
```

- 菜单键仍包括：
  - `Insert`
  - `Alt`
  - `LeftAlt`
  - `RightAlt`
  - `F11`
  - `Numpad0`

下一次构建后需要观察：

```text
[Unifrom] Core.Update is polling menu hotkeys. Keyboard.current=..., Win32Probe=True
[Unifrom] Win32 key probe: ...
[Unifrom] Menu hotkey detected via Win32Pressed:...
```

如果按任意键都没有 `Win32 key probe`，说明当前插件对象所在路径连 Win32 按键轮询也没有拿到有效状态，需要考虑换成更靠外层的键盘 hook 或 BepInEx 宿主 Update 组件。

如果有 `Win32 key probe`，但没有菜单触发，则根据实际 VK 码补充菜单键映射。

如果有 `Menu hotkey detected` 但 GUI 不显示，则下一步排查 GUI 绘制、窗口位置、菜单状态和鼠标锁定。

## 当前假设

BepInEx 版并不是简单等同于 `smi_gui` 注入版。

二者差异：

- `smi_gui` 是游戏运行后直接调用原项目入口 `Loader.Load()`。
- BepInEx 是启动早期加载插件，再由插件入口间接调用 `Loader.Load()`。
- BepInEx 还引入了 `BaseUnityPlugin` 生命周期、插件排序、其他插件共存、Unity 初始化时机差异。

所以 BepInEx 当前更像是“用 BepInEx 包了一层原注入逻辑”，需要额外处理：

- 初始化时机
- 持久宿主对象
- 输入检测路径
- OnDestroy 生命周期
- 插件目录 DLL 锁定和部署一致性

## 构建注意事项

- `dotnet build` 当前会因为缺少 .NET Framework 4.8.1 targeting pack 失败。
- 系统 MSBuild 使用旧 `csc` 时可能不支持 `/langversion:latest`。
- 当前使用 Roslyn 手动构建方式更可靠。
- 构建后需要复制到：
  - `D:\Documents\Trainer-bepinex\UnifromCheat_REPO.dll`
  - `D:\Documents\Trainer-bepinex\artifacts\bepinex\plugins\UnifromCheat_REPO.dll`
  - `D:\Documents\DLLs\UnifromCheat_REPO.dll`
  - `D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll`

如果游戏正在运行，最后一个目标可能被锁定，应先写入：

```text
D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll.pending
```

等游戏退出后再覆盖正式 DLL。

## 下一步建议

1. 完成当前 `Core.cs` 的 Win32 全键位探针修改。
2. 重新构建 BepInEx 版 DLL。
3. 覆盖到游戏插件目录。
4. 启动游戏后按任意普通键、`Insert`、`F11`、`RightAlt`、小键盘 `0`。
5. 根据日志分流：
   - 没有任何 `Win32 key probe`：输入轮询层仍不可用，考虑更底层键盘 hook。
   - 有普通键 probe：按实际 VK 补充热键映射。
   - 有热键 detected：继续查 GUI 显示和菜单状态。


## 2026-07-09 11:21 Win32 Raw Key Probe 构建

本次已完成并部署 Win32 原始键位探针构建。

代码状态：

- `Core.cs` 已加入 `previousWin32KeyStates[256]`，每帧轮询 `GetAsyncKeyState(1..255)`。
- 已加入低噪声日志，最多记录 32 次按键上升沿：

```text
[Unifrom] Win32 key probe: <name> (VK=0x..)
```

- 菜单键包括：`Insert`、`Alt`、`LeftAlt`、`RightAlt`、`F11`、`Numpad0`。
- 菜单键触发时应出现：

```text
[Unifrom] Menu hotkey detected via Win32Pressed:<name>.
[Unifrom] ToggleMenu from Update:Win32Pressed:<name>: MenuState=...
```

构建方式：

```powershell
$ csc = 'C:\Program Files\dotnet\sdk\8.0.421\Roslyn\bincore\csc.dll'
$ rsp = '@D:\Documents\Trainer-bepinex\obj\Release\roslyn-manual.rsp'
dotnet $csc $rsp
```

构建结果：

- 文件大小：`1534976`
- 构建时间：`2026/7/9 11:21:57`
- SHA256 前缀：`7726E...`
- 编译提示：Roslyn 仅提示 `/noconfig` 在 response file 中被忽略，无编译错误。

已覆盖路径：

- `D:\Documents\Trainer-bepinex\artifacts\bepinex\plugins\UnifromCheat_REPO.dll`
- `D:\Documents\Trainer-bepinex\UnifromCheat_REPO.dll`
- `D:\Documents\DLLs\UnifromCheat_REPO.dll`
- `D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll`

测试方式：

1. 启动 REPO。
2. 等待日志出现：

```text
[Unifrom] Ready for menu hotkeys.
[Unifrom] Core.Update is polling menu hotkeys. Keyboard.current=..., Win32Probe=True
```

3. 依次按普通键、`Insert`、`F11`、`RightAlt`、小键盘 `0`。
4. 观察是否出现 `Win32 key probe`。

判定：

- 若普通键也没有 `Win32 key probe`，说明 `Core.Update` 路径内的 `GetAsyncKeyState` 轮询没有获得按键状态，下一步应改用独立 Win32 热键线程或低级键盘 hook。
- 若普通键有 `Win32 key probe`，但菜单键没有触发，则根据实际 VK 码补充菜单键映射。
- 若出现 `Menu hotkey detected` 和 `ToggleMenu`，但 GUI 仍不可见，则输入问题已排除，下一步排查 IMGUI 绘制、窗口位置、`MenuState`、`menuAnimationProgress` 和鼠标锁定。

工具备注：

- 本次尝试用 `apply_patch` 追加该记录时，当前 Codex Windows apply_patch wrapper 返回 `Access is denied.`。
- 为满足“写入已尝试过的路径”的要求，最终使用 PowerShell `Add-Content` 追加本节记录。

## 2026-07-09 11:36 Core.Update Heartbeat 构建

本次根据现象 `[Unifrom] Menu hotkeys will be polled from Core.Update.` 后没有任何 `Core.Update is polling...` 日志，继续缩小问题范围。

已观察到的新事实：

- `Ready for menu hotkeys` 和 `Menu hotkeys will be polled` 来自 `ToggleMenuWithDelay()` 的 async 延迟回调。
- 这两行不能证明 `Core.Update()` 仍在被 Unity 调度。
- 上一版没有出现 `Core.Update is polling...`，说明热键代码没有跑到原位置。

本次代码改动：

- 将热键轮询提到 `Core.Update()` 最前面，在 `UpdateKeybindCapture()`、`UpdateHideMe()`、`GameController.UpdateGameplay()` 之前执行。
- 增加 `Core.Update heartbeat`，在 `IsUnifromReady` 后最多打印 2 次，用于证明 `Update()` 是否真的运行。
- 增加 `DescribeCoreState()`，日志包含：`frame`、`enabled`、`activeSelf`、`activeInHierarchy`、`hideMe`。
- 如果 HideMe 阻止轮询，会打印：

```text
[Unifrom] Core.Update hotkey polling blocked by HideMe. ...
```

预期新日志：

```text
[Unifrom] Ready for menu hotkeys. frame=..., enabled=..., activeSelf=..., activeInHierarchy=..., hideMe=...
[Unifrom] Menu hotkeys will be polled from Core.Update. frame=..., enabled=..., activeSelf=..., activeInHierarchy=..., hideMe=...
[Unifrom] Core.Update heartbeat. frame=..., enabled=..., activeSelf=..., activeInHierarchy=..., hideMe=...
[Unifrom] Core.Update is polling menu hotkeys. Keyboard.current=..., Win32Probe=True, frame=..., enabled=..., activeSelf=..., activeInHierarchy=..., hideMe=...
```

构建结果：

- 文件大小：`1536000`
- 构建时间：`2026/7/9 11:36:38`
- SHA256 前缀：`58208...`
- 编译提示：Roslyn 仅提示 `/noconfig` 在 response file 中被忽略，无编译错误。

已覆盖路径：

- `D:\Documents\Trainer-bepinex\artifacts\bepinex\plugins\UnifromCheat_REPO.dll`
- `D:\Documents\Trainer-bepinex\UnifromCheat_REPO.dll`
- `D:\Documents\DLLs\UnifromCheat_REPO.dll`
- `D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll`

判定：

- 如果仍然只有 `Menu hotkeys will be polled from Core.Update`，但没有 `Core.Update heartbeat`，说明 `Core` 初始化后 `Update()` 未被 Unity 调度，下一步应换独立宿主组件、协程轮询，或 Win32 热键线程。
- 如果出现 `Core.Update heartbeat`，但没有 `Core.Update is polling...`，说明 `IsUnifromReady` 或状态判断异常，需要看同一行的状态字段。
- 如果出现 `Core.Update is polling...`，但没有 `Win32 key probe`，再回到输入层排查。
- 如果出现 `Win32 key probe` 和 `Menu hotkey detected`，但 GUI 不显示，输入路径已排除，下一步查 IMGUI 绘制。

## 2026-07-09 11:56 Core Lifetime Self-Heal 构建

本次根据用户日志继续定位：

```text
[Unifrom] Ready for menu hotkeys. stateError=NullReferenceException:
[Unifrom] Menu hotkeys will be polled from Core.Update. stateError=NullReferenceException:
```

结论：

- `ToggleMenuWithDelay()` 的延迟回调还在执行，但访问 `gameObject/enabled` 时 `Core` 的 Unity 对象已经失效。
- 这说明当前问题不是单纯热键抓不到，而是 `Core` 宿主生命周期异常；对象可能在启动早期或场景切换时被销毁。

本次代码改动：

- `Core.cs`
  - 移除 `Task.Delay` 驱动的 `async void ToggleMenuWithDelay()` 和 `async void InitTextAnimation()`。
  - 改为 Unity 协程：`ToggleMenuReadyRoutine()`、`InitTextAnimationRoutine()`。
  - 协程随 `MonoBehaviour` 生命周期停止，避免对象销毁后 async continuation 继续访问 Unity 对象。
  - 增加 `readyRoutine`、`initTextRoutine` 字段。
- `DiedCockroach.cs`
  - 合并 `Core.OnDestroy` 诊断日志到已有 `OnDestroy()`。
  - 若销毁对象是当前 `Core.Instance`，会置空 `Instance`。
- `InjectionBootstrapper.cs`
  - 注册 `SceneManager.sceneLoaded` 自愈钩子。
  - 新增 `EnsureCoreHost(source)`，在 `Load` 和每次场景加载后检查 `Core.Instance/LoaderObject`。
  - 若宿主对象丢失，则重建 `UnifromLoader`，设置 `DontDestroyOnLoad`，并补挂 `Core`。
  - 日志会出现：

```text
[Unifrom:Loader] Scene loaded self-heal hook registered.
[Unifrom:Loader] Scene loaded: <scene> mode=<mode>. Core.Instance=..., LoaderObject=...
[Unifrom:Loader] Core component ensured from SceneLoaded:<scene>: True
[Unifrom] Core.OnDestroy entered. ...
```

构建结果：

- 文件大小：`1537536`
- 构建时间：`2026/7/9 11:56:26`
- SHA256 前缀：`C2FF2...`
- 编译提示：Roslyn 仅提示 `/noconfig` 在 response file 中被忽略，无编译错误。

已覆盖路径：

- `D:\Documents\Trainer-bepinex\artifacts\bepinex\plugins\UnifromCheat_REPO.dll`
- `D:\Documents\Trainer-bepinex\UnifromCheat_REPO.dll`
- `D:\Documents\DLLs\UnifromCheat_REPO.dll`
- `D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll`

下一轮测试重点：

1. 启动游戏，查看是否还有 `stateError=NullReferenceException`。
2. 查看是否出现 `Core.OnDestroy entered`，确认对象是否仍被销毁。
3. 查看场景加载后是否出现 `Scene loaded self-heal` 以及 `Core component ensured`。
4. 如果 `Ready for menu hotkeys` 不再报 `stateError`，继续测试 `Core.Update heartbeat`、`Win32 key probe`、`Menu hotkey detected`。
5. 如果 Core 仍反复销毁/重建，则下一步应停止使用早期注入式 LoaderObject，改为真正 BepInEx 宿主对象或独立 Win32 热键线程。

## 2026-07-09 12:05 GUI MenuSettingsTab Null Guard 构建

本次根据用户反馈继续定位：

```text
现在按下Insert能呼出GUI，但是GUI里面没东西，只有鼠标指针变了logo
```

已观察到的新事实：

```text
NullReferenceException
UnifromCheat_REPO.Core.MenuSettingsTab()
UnifromCheat_REPO.Core.DrawAnimatedMenuTile(int index, Action drawTile)
UnifromCheat_REPO.Core.GUIMenuInit(int id)
UnityEngine.GUILayout+LayoutedWindow.DoWindow(...)
GUI Error: You are pushing more GUIClips than you are popping.
```

结论：

- Insert 热键已经生效，菜单窗口也已经进入绘制流程。
- GUI 为空不是热键问题，也不是 BepInEx 插件没有加载。
- 第一个菜单页 `MenuSettingsTab()` 在绘制提示文本设置时抛 `NullReferenceException`，导致 IMGUI/GUILayout 栈中断，所以只剩自定义鼠标指针，看不到菜单内容。
- 高概率原因是 BepInEx 启动/场景切换后 `UnifromHints` 中存在 null、已销毁对象，或对象缺少 `TextMeshProUGUI` 组件；原逻辑直接执行 `hint.GetComponent<TextMeshProUGUI>().color`，没有空值保护。

本次代码改动：

- `UnifromGUI.cs`
  - 将 `MenuSettingsTab()` 中对 `UnifromHints` 的直接遍历替换为 `ApplyMenuHintsVisibility()`。
  - `ApplyMenuHintsVisibility()` 会先 `RemoveAll(hint => hint == null)` 清理失效对象。
  - 设置颜色前检查 `TextMeshProUGUI` 组件是否存在。
  - 显示/隐藏提示时使用 `hint.SetActive(!HideAllHints)`，避免 `hint.gameObject` 直接解引用。

源码级回归检查：

```text
PASS: MenuSettingsTab hint visibility path is guarded.
PASS: guarded hint rendering source check
```

构建结果：

- 文件大小：`1537536`
- 构建时间：`2026/7/9 12:05:24`
- SHA256：`5066CE65989C342F1C0012113DD07D79D516A6A3F01714DDEDB370EEC755D57F`
- 编译提示：Roslyn 仅提示 `/noconfig` 在 response file 中被忽略，无编译错误。

已覆盖路径：

- `D:\Documents\Trainer-bepinex\artifacts\bepinex\plugins\UnifromCheat_REPO.dll`
- `D:\Documents\Trainer-bepinex\UnifromCheat_REPO.dll`
- `D:\Documents\DLLs\UnifromCheat_REPO.dll`
- `D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll`

下一轮测试重点：

1. 重启游戏，按 Insert 打开 GUI。
2. 若菜单内容正常出现，说明这次空 GUI 的直接原因已修复。
3. 若仍然只有鼠标 logo，继续抓 `LogOutput.log` 中 `MenuSettingsTab`、`GUIMenuInit`、`NullReferenceException`、`GUI Error` 附近的新日志，下一步应定位是否有第二个 Tab 绘制异常。
