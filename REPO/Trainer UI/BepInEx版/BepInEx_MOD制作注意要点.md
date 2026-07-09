# BepInEx MOD 版制作注意要点

本文记录 REPO 的 Unifrom 修改器从 DLL 注入版迁移到传统 BepInEx 插件版时确认过的做法和坑点。

## 1. 先分清 DLL 注入和 BepInEx 的差异

DLL 注入器 `smi_gui` 使用的参数是：

```text
命名空间 UnifromCheat_REPO
类名 Loader
方法名 Load
```

注入版通常发生在游戏已启动一段时间后，很多 Unity 对象、场景和输入系统已经可用。BepInEx 插件则在 Chainloader 阶段很早加载，同样是“注入进游戏进程”，但加载时机、宿主对象生命周期、场景切换行为都不同。

迁移时不要只把 `Loader.Load()` 直接贴到 `Awake()` 就结束。必须确认：

- `Core` 是否真的挂到了不会被场景切换销毁的 root GameObject。
- `Core.Update()` 是否在后续帧继续被 Unity 调度。
- `Awake/Start/OnDestroy/sceneLoaded` 的日志是否符合预期。
- Unity UI 对象、TMP 对象、Camera、Player 等是否可能尚未创建或已因切场景失效。

## 2. 推荐入口结构

BepInEx 插件入口只负责接入，不直接堆功能逻辑。

```text
BepInExEntry.Awake()
  -> Loader.Load()
    -> InjectionBootstrapper.Load()
      -> EnsureCoreHost("Load")
        -> 创建 UnifromLoader root GameObject
        -> DontDestroyOnLoad
        -> AddComponent<Core>()
```

当前项目关键文件：

- `BepInExEntry.cs`：`[BepInPlugin]` 入口，调用 `Loader.Load()`。
- `Loader.cs`：兼容 DLL 注入器和 BepInEx 的公共入口。
- `InjectionBootstrapper.cs`：负责宿主对象、场景加载自愈和 Core 挂载。
- `Core.cs`：初始化、热键轮询、GUI 显示状态和功能组件挂载。

`BepInExEntry.OnDestroy()` 不应直接调用原注入版卸载逻辑。BepInEx 的入口对象可能被 Chainloader 生命周期处理，若此时销毁 `UnifromLoader/Core`，会出现“Awake 有日志，后续 Update 和 GUI 都没有”的情况。

## 3. 生命周期要点

### 初始化

`Core` 应同时允许从 `Awake` 和 `Start` 进入初始化，但必须用 `isInitialized` 防重入。

可接受日志：

```text
[Unifrom] Initialize entered from Awake.
[Unifrom] Initialize skipped from Start; already initialized.
```

### 异步延迟

不要在 Unity 对象生命周期里随意使用 `async void` + `Task.Delay` 访问 `gameObject`、`enabled`、`Transform` 等 Unity 对象。BepInEx 早期加载和切场景时，延迟回调可能在对象已销毁后继续执行。

当前项目已改为 Unity 协程：

- `ToggleMenuReadyRoutine()`
- `InitTextAnimationRoutine()`

协程会随 `MonoBehaviour` 生命周期停止，比 `Task.Delay` 更适合 Unity 对象状态。

### 场景切换自愈

REPO 会进入 `Reload/Main` 等场景。BepInEx 版需要在 `SceneManager.sceneLoaded` 中检查：

- `Core.Instance` 是否仍存在。
- `LoaderObject` 是否仍存在。
- 需要时重新创建 root 宿主对象并挂回 `Core`。

## 4. GUI 绘制要点

本项目 GUI 使用 Unity IMGUI：`GUILayout.Window`、`GUILayout.BeginVertical/Horizontal`、`GUILayout.Button` 等，不是外部 UI 库。

已确认过的故障：按 `Insert` 能呼出菜单，鼠标指针变为 logo，但 GUI 内容为空。日志为：

```text
NullReferenceException
UnifromCheat_REPO.Core.MenuSettingsTab()
UnifromCheat_REPO.Core.DrawAnimatedMenuTile(int index, Action drawTile)
UnifromCheat_REPO.Core.GUIMenuInit(int id)
GUI Error: You are pushing more GUIClips than you are popping.
```

根因是 `MenuSettingsTab()` 对 `UnifromHints` 里的对象直接解引用。BepInEx 场景切换后列表中可能有 null、已销毁对象，或对象缺少 `TextMeshProUGUI`。修复方式：

- 绘制前清理 `UnifromHints.RemoveAll(hint => hint == null)`。
- `GetComponent<TextMeshProUGUI>()` 后必须判空。
- 显示/隐藏用 `hint.SetActive(...)`，不要对可能为空的 `hint.gameObject` 链式调用。
- 一个 Tab 抛异常会破坏 IMGUI/GUILayout 栈，表现可能是整张窗口空白。

当前修复点：`UnifromGUI.cs` 的 `ApplyMenuHintsVisibility()`。

## 5. 热键和输入排查

不要只依赖一种输入路径。REPO 当前可用路径包括：

- Unity IMGUI 事件：`Event.current.keyCode`。
- Unity InputSystem：`Keyboard.current`。
- Win32：`GetAsyncKeyState`。

调试时按顺序看日志：

```text
[Unifrom] Ready for menu hotkeys.
[Unifrom] Core.Update is polling menu hotkeys.
[Unifrom] IMGUI key probe: Insert
[Unifrom] InputSystem key probe: Insert
[Unifrom] Win32 key probe: Insert (VK=0x2D)
[Unifrom] ToggleMenu from OnGUI/InputSystem/Win32
```

如果只有 `Ready for menu hotkeys`，没有 `Core.Update is polling...`，优先查 `Core` 是否被销毁或未被 Unity 调度。

如果有 Toggle 日志但 GUI 不显示，输入路径已经不是主因，下一步查 IMGUI 绘制异常和窗口状态。

## 6. 雪景、光标和菜单状态

雪景 Canvas 不等于菜单 GUI。雪景能显示只说明 `SnowfallUI` 或 Canvas 初始化成功，不能证明 IMGUI 菜单内容正常绘制。

默认建议：

- 雪景默认关闭，避免误判“有雪景 = GUI 正常”。
- 菜单开启时再处理自定义光标。
- 若只出现 logo 鼠标，没有菜单内容，直接查 `MenuSettingsTab/GUIMenuInit/GUILayout/NullReferenceException`。

## 7. 构建和部署

当前机器上 `dotnet build` 可能因为缺少 .NET Framework 4.8.1 targeting pack 失败。当前可用构建方式是 Roslyn 手动构建：

```powershell
$csc = 'C:\Program Files\dotnet\sdk\8.0.421\Roslyn\bincore\csc.dll'
$rsp = '@D:\Documents\Trainer-bepinex\obj\Release\roslyn-manual.rsp'
dotnet $csc $rsp
```

构建后至少同步四处：

```text
D:\Documents\Trainer-bepinex\artifacts\bepinex\plugins\UnifromCheat_REPO.dll
D:\Documents\Trainer-bepinex\UnifromCheat_REPO.dll
D:\Documents\DLLs\UnifromCheat_REPO.dll
D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll
```

如果游戏正在运行，不要强行覆盖正式 DLL；先写 `.pending` 或等游戏退出后覆盖。

## 8. 部署验证命令

检查游戏进程：

```powershell
Get-Process -Name REPO -ErrorAction SilentlyContinue | Select-Object ProcessName,Id,Path
```

检查产物 hash：

```powershell
$paths=@(
  'D:\Documents\Trainer-bepinex\artifacts\bepinex\plugins\UnifromCheat_REPO.dll',
  'D:\Documents\Trainer-bepinex\UnifromCheat_REPO.dll',
  'D:\Documents\DLLs\UnifromCheat_REPO.dll',
  'D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll'
)
foreach($p in $paths){
  $f=Get-Item -LiteralPath $p
  $h=(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash
  [pscustomobject]@{Path=$p;Length=$f.Length;LastWriteTime=$f.LastWriteTime;SHA256=$h}
}
```

筛选 BepInEx 日志：

```powershell
$log='D:\Apps\Steam\steamapps\common\REPO\BepInEx\LogOutput.log'
Select-String -LiteralPath $log -Pattern 'Unifrom|ToggleMenu|OnGUI|GUI|GUIMenu|MenuSettingsTab|Exception|NullReference|GUILayout' |
  Select-Object -Last 220 |
  ForEach-Object { $_.Line }
```

## 9. 记录规则

每次试错都写入 `调试记录/BEPINEX_DEBUG_NOTES.md`，至少包含：

- 用户观察到的现象。
- Console 或 LogOutput 的关键日志。
- 本轮判断和下一轮判定标准。
- 改动文件和关键函数。
- 构建时间、文件大小、SHA256。
- 覆盖到哪些路径。

不要只写“修复了”。BepInEx 迁移问题经常是加载时机、生命周期、输入、GUI 绘制多层叠加，记录判定标准比记录结论更有价值。

## 10. 当前稳定基线

当前稳定 DLL：

```text
UnifromCheat_REPO.dll
Length 1537536
SHA256 5066CE65989C342F1C0012113DD07D79D516A6A3F01714DDEDB370EEC755D57F
```

已验证现象：

- BepInEx 能加载 `Unifrom 4.5.0`。
- `BepInExEntry.Awake()` 能调用 `Loader.Load()`。
- `Core.InitializeUnifrom()` 能完成。
- `Insert` 能呼出 GUI。
- GUI 内容能正常显示。

归档说明：

- 外部 GUI 方案放在 `调试记录/失败尝试/ExternalGUI实验/`，当前不作为稳定方案。
- 旧 DLL 和外部窗口产物放在 `构建产物/归档/2026-07-09-before-stable-imgui/`。
