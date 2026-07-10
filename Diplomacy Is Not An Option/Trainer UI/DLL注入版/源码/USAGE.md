# DiplomacyTrainer DLL 注入版使用文档

## 适用范围

本文档只适用于 DLL 注入版发布包。发布包目录应包含：

```text
DiplomacyTrainer.dll
DiplomacyTrainer.exe
DiplomacyTrainerManagedBridgeRuntime.dll
manifest/
verification/
```

目标游戏进程名必须是：

```text
Diplomacy is Not an Option.exe
```

## 一键启动

先启动游戏并进入存档。然后在发布目录双击：

```text
DiplomacyTrainer.exe
```

正常启动会自动完成：

1. 查找或使用指定 PID 的 `Diplomacy is Not an Option.exe`
2. 注入同目录 `DiplomacyTrainer.dll`
3. 连接 `\\.\pipe\DiplomacyTrainerDll.<pid>`
4. 执行 `health`、`resolve`、`overlay.show`
5. DLL Runtime 自动启用 `init`、`wood`、`stone`、`iron` 捕获 Hook

按 `F10` 可隐藏或再次呼出 Overlay。

## 快速安全烟测

只想验证注入和卸载路径时，在发布目录执行：

```powershell
.\DiplomacyTrainer.exe --shutdown-after-health
```

该模式只做三件事：

1. 注入 `DiplomacyTrainer.dll`
2. 通过 Named Pipe 执行 `health`
3. 执行 `shutdown restore=true` 并卸载运行时

它不会启用 Hook，也不会写资源。

如果有多个游戏进程，先查看 PID：

```powershell
Get-Process | Where-Object { $_.ProcessName -eq 'Diplomacy is Not an Option' } | Select-Object Id,ProcessName,Path
```

再指定目标 PID：

```powershell
.\DiplomacyTrainer.exe --pid 13028 --shutdown-after-health
```

## 保持 DLL Runtime 运行

需要让外部 GUI 或 IPC 客户端连接 DLL Runtime 时，不要加 `--shutdown-after-health`：

```powershell
.\DiplomacyTrainer.exe --pid 13028
```

成功后 DLL 会在目标进程中启动 Named Pipe：

```text
\\.\pipe\DiplomacyTrainerDll.<pid>
```

例如：

```text
\\.\pipe\DiplomacyTrainerDll.13028
```

避免在同一个游戏进程上重复执行保持运行模式。重复注入会增加 DLL 引用计数，让后续卸载路径更难判断。

## 调试参数

```powershell
.\DiplomacyTrainer.exe --pid 13028 --dll .\DiplomacyTrainer.dll --timeout-ms 8000 --shutdown-after-health
```

保持运行：

```powershell
.\DiplomacyTrainer.exe --pid 13028 --dll .\DiplomacyTrainer.dll --timeout-ms 8000
```

常见错误码：

| 错误码 | 含义 |
|---|---|
| `process_not_found` | 游戏未运行或 PID 不存在 |
| `process_name_mismatch` | 指定 PID 不是目标游戏 |
| `architecture_mismatch` | 目标进程不是 x64 |
| `dll_missing` | DLL 路径不存在 |
| `pipe_timeout` | DLL 已注入但 IPC 管道未及时启动 |
| `one_click_start_failed` | 注入成功，但启动 IPC 命令未全部完成 |

## IPC 命令

DLL Runtime 使用 UTF-8 JSON line，一行请求对应一行响应。Envelope 格式：

```json
{"id":"1","command":"health","payload":{}}
```

成功响应：

```json
{"id":"1","ok":true,"payload":{},"error":null}
```

失败响应：

```json
{"id":"1","ok":false,"payload":null,"error":{"code":"...","message":"..."}}
```

当前命令：

| command | 用途 |
|---|---|
| `health` | 检查 Runtime 是否在线 |
| `definition` | 获取 hooks/resources/manifest 定义 |
| `resolve` | 解析 `lib_burst_generated.dll` 内签名 |
| `status` | 获取模块、resolved、active map、资源状态 |
| `logs.tail` | 获取 Runtime 内存日志 |
| `overlay.status` | 获取 Phase 10 Overlay 状态 |
| `overlay.show` | 显示交互式 Overlay |
| `overlay.hide` | 隐藏交互式 Overlay |
| `overlay.toggle` | 切换交互式 Overlay 显示状态 |
| `hook.set` | 启用或关闭 Hook |
| `resource.read` | 读取资源，响应 payload 包含 `name`、`address`、`source`、`value` |
| `resource.write` | 写资源，响应 payload 包含 `name`、`address`、`source`、`value`、`retained` |
| `debug.resource.probe` | 读取 runtime 资源诊断快照，包含 Unity World、managed bridge 和 Coin/Soul 当前字段 |
| `debug.resource.writeProbe` | 执行一次带诊断 trace 的 Coin/Soul 写入探针 |
| `shutdown` | 恢复 Hook 并停止 Runtime |

## 游戏内 Overlay

Phase 10 起 DLL Runtime 会启动一个交互式 Win32 Overlay 面板。正常一键启动会自动显示；也可用热键隐藏或呼出：

```text
F10
```

Overlay 使用 Native Win32 GDI 绘制，视觉结构参考工作目录中的 `通用项目/Trainer UI/Injected GUI Framework/源码`：深色半透明面板、标题区、状态胶囊、分区、输入框和状态灯。当前顶部状态栏显示 PID、Pipe、模块加载状态、签名解析数量和资源状态；主体提供 Resources 数值输入/Apply、Features 区的 `research_instant` 开关、右侧 Log 框，以及顶部 `LANG` 中英双语切换。旧 Runtime / AutoHook 分区已移除。

Overlay 窗口会获取焦点并接收鼠标输入；窗口样式不再使用点击穿透。游戏窗口最小化时 Overlay 会同步隐藏。绘制路径使用双缓冲和较低刷新频率，避免持续闪烁。

也可以通过 IPC 控制：

```json
{"id":"overlay-show","command":"overlay.show","payload":{}}
```

```json
{"id":"overlay-hide","command":"overlay.hide","payload":{}}
```

如果游戏处于独占全屏模式，Win32 顶层窗口 Overlay 可能不可见；优先使用窗口化或无边框窗口模式测试。

写入类示例：

```json
{"id":"write-wood","command":"resource.write","payload":{"name":"wood","value":4096}}
```

`soul` 和 `coin` 应优先返回 `source:"managed_bridge"`，表示 DLL 已加载 `DiplomacyTrainerManagedBridgeRuntime.dll` 并把 Unity.Entities 资源访问派发到游戏主窗口线程执行。`source:"mono_static"` 表示只命中 SDK 中的 `Systems.GameStateSystems.GameState.ResourceState` 缓存字段；`captured_address`、`captured_region_scan` 或 `fallback_region_scan` 是降级路径，适合诊断，不应作为最终实机写入成功的依据。`resource.write` 的 `retained:false` 表示写入值仍被游戏状态覆盖，需要继续定位资源提交逻辑。

资源诊断示例：

```json
{"id":"probe","command":"debug.resource.probe","payload":{}}
```

写入探针示例，`name` 使用 `coin` 或 `soul`：

```json
{"id":"probe-coin","command":"debug.resource.writeProbe","payload":{"name":"coin","value":900}}
```

如果 `debug.resource.probe` 返回 `nativeStage` 或 `managedStage`，说明诊断入口已工作但 managed bridge 没有完整执行；返回 `payload.ok:true` 且 `worlds[0].hasSandboxCheatsSystem:true` 时，表示资源诊断已进入游戏 ECS 主世界。

瞬间研究示例：

```json
{"id":"research","command":"hook.set","payload":{"name":"research_instant","enabled":true}}
```

关闭 Runtime：

```json
{"id":"shutdown","command":"shutdown","payload":{"restore":true}}
```

## 发布验证材料

发布包按版本号分离，默认路径为：

```text
..\构建产物\release\v0.1.0\
..\构建产物\release\DiplomacyTrainerDll-v0.1.0.zip
```

构建时可用 `.\scripts\build-release.ps1 -ReleaseVersion 0.1.1` 生成新的并行版本目录。

发布包会附带：

```text
verification/release-verification.json
verification/release-verification.md
verification/verification_matrix.md
```

源码侧完整报告位于：

```text
..\构建产物\reports\release-verification.json
..\构建产物\coverage\python-coverage.txt
..\构建产物\logs\
```

## 安全边界

- Phase 5 前禁止对真实游戏进程写 Hook。
- Phase 7 前禁止写资源。
- DLL 注入成功后只自动启用资源捕获 Hook；`resource.write` 和 `research_instant` 仍由用户通过 Overlay、IPC 或验证脚本显式触发。
- 如果同一游戏进程里残留旧路径的 `DiplomacyTrainer.dll`，应重启游戏后再测试新版 DLL；残留 runtime 可能占用 pipe 或继续返回旧的资源定位结果。发布包中的 `DiplomacyTrainerManagedBridge.dll` 必须和 `DiplomacyTrainer.dll` 放在同一目录，否则 `soul`/`coin` 会回落到 `mono_static`/扫描诊断路径。
- 第三方游戏 DLL fixture 不进入仓库，也不进入发布包。
- 单次测试失败后，优先执行 `shutdown restore=true`，再重新进入游戏或重新注入。
