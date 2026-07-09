# REPO Unifrom BepInEx 版

这是从 DLL 注入版迁移出的传统 BepInEx 插件版。当前稳定入口是 `BepInExEntry.Awake()` 调用原注入链路 `Loader.Load()`，由 `InjectionBootstrapper` 创建并维护 `Core` 宿主对象。

## 目录

```text
BepInEx版/
  源码/                 # 当前可编译源码快照
  构建产物/
    bepinex/plugins/    # 当前可部署插件包
    构建记录/           # 手动 Roslyn 构建响应文件等记录
    归档/               # 旧产物和已废弃实验产物
  调试记录/             # BepInEx 迁移排查记录、失败尝试和日志
```

## 当前可用产物

将以下文件放入游戏目录：

```text
D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\
```

需要部署的文件：

- `构建产物/bepinex/plugins/UnifromCheat_REPO.dll`
- `构建产物/bepinex/plugins/UnifromCheat_REPO.dll.config`

当前工作正常 DLL：

```text
SHA256 5066CE65989C342F1C0012113DD07D79D516A6A3F01714DDEDB370EEC755D57F
```

完整校验见 `构建产物/SHA256SUMS.txt`。

## 构建

在当前机器上，`dotnet build` 会因为缺少 .NET Framework 4.8.1 targeting pack 失败；本项目当前采用 Roslyn 手动构建。

```powershell
$csc = 'C:\Program Files\dotnet\sdk\8.0.421\Roslyn\bincore\csc.dll'
$rsp = '@D:\Documents\Trainer-bepinex\obj\Release\roslyn-manual.rsp'
dotnet $csc $rsp
```

构建产物位置：

```text
D:\Documents\Trainer-bepinex\artifacts\bepinex\plugins\UnifromCheat_REPO.dll
```

构建成功后同步到：

- `D:\Documents\Trainer-bepinex\UnifromCheat_REPO.dll`
- `D:\Documents\DLLs\UnifromCheat_REPO.dll`
- `D:\Apps\Steam\steamapps\common\REPO\BepInEx\plugins\UniformCheat\UnifromCheat_REPO.dll`
- 本目录 `构建产物/bepinex/plugins/UnifromCheat_REPO.dll`

## 运行验证

启动游戏后，BepInEx Console 应出现：

```text
[Unifrom:BepInExEntry] Invoking Loader.Load().
[Unifrom:Loader] InjectionBootstrapper.Load() entered.
[Unifrom] Initialize completed.
[Unifrom] Ready for menu hotkeys.
```

按 `Insert` 呼出 GUI。当前已验证：菜单能显示内容，鼠标指针变为 Unifrom logo，功能页可以进入。

若 GUI 空白，优先查：

```text
NullReferenceException
UnifromCheat_REPO.Core.MenuSettingsTab()
GUI Error: You are pushing more GUIClips than you are popping.
```

该问题已通过 `ApplyMenuHintsVisibility()` 对 `UnifromHints` 和 `TextMeshProUGUI` 做空值保护修复。

## 相关记录

- `BepInEx_MOD制作注意要点.md`：迁移和制作注意事项。
- `调试记录/BEPINEX_DEBUG_NOTES.md`：本次迁移的完整排查过程。
- `调试记录/失败尝试/ExternalGUI实验/`：外部 GUI 方案归档，不作为当前稳定方案使用。
- `构建产物/归档/2026-07-09-before-stable-imgui/`：旧产物归档。
