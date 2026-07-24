# DiplomacyTrainer DLL 注入版使用文档

## 适用范围

本文档只适用于 DLL 注入版发布包。发布包目录应包含：

```text
DiplomacyTrainer.dll
DiplomacyTrainer.exe
```

`DiplomacyTrainerManagedBridgeRuntimeV5.dll` 已嵌入 `DiplomacyTrainer.dll`，运行时会展开到 `%LOCALAPPDATA%\DiplomacyTrainer\runtime\<sha>\` 供 Mono 加载。Manifest、schema、验证记录和 release notes 不再放入用户运行目录，保存在构建产物的 `dev/<version>`、`manifest`、`reports`、`coverage` 和 `logs` 目录。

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
| `hotkey.list` | 查询当前热键定义、绑定和 settings 路径 |
| `hotkey.set` | 修改可编辑热键绑定，例如 `Ctrl+Alt+F9` |
| `hotkey.clear` | 清空某个热键绑定 |
| `hotkey.trigger` | 按 action id 触发热键动作，用于 IPC/测试 |
| `hook.set` | 启用或关闭 Hook |
| `feature.param.get` | 查询倍率/数值类功能参数，包含范围、单位、状态、`applied` 和 `reason` |
| `feature.param.set` | 设置倍率/数值类功能参数；资源获取、研究速度和容量倍率通过 managed semantic ECS bridge 应用 |
| `feature.verify` | 只读查询扩展功能的 SDK 线索、状态、参数和下一步 CE/Burst 验证点 |
| `feature.state` | 查询 managed native SandboxCheats proxy 实验功能状态；当前支持 `instant_build`、`instant_train`、`free_build_train`，`sandbox_mode` 仅保留 IPC/恢复路径 |
| `feature.set` | 切换 managed native SandboxCheats proxy 实验功能；启用期间临时切入 Sandbox mission type 并在关闭/退出时恢复 |
| `feature.tick` | 周期性应用 managed semantic ECS 功能和倍率补偿 |
| `sponsor.status` | 查询本机 `HA-` 机器码、赞助状态与到期信息 |
| `sponsor.activate` | 使用 `payload.activationKey` 离线验签并保存有效赞助码 |
| `unit.current` | 查询当前选中单位可编辑字段，供已赞助解锁的 Overlay Unit Editor 使用 |
| `unit.set` | 写入当前选中单位的指定字段；未赞助时返回 `sponsor_required` |
| `resource.read` | 读取资源，响应 payload 包含 `name`、`address`、`source`、`value` |
| `resource.write` | 写资源；必须提供 `payload.name` 和 numeric `payload.value`，响应 payload 包含 `name`、`address`、`source`、`value`、`retained` |
| `resource.batchWrite` | 批量写资源；必须提供 `payload.resources` 对象，先校验所有资源名和值，再逐项返回结果 |
| `debug.resource.probe` | 读取 runtime 资源诊断快照，包含 Unity World、managed bridge 和 Coin/Soul 当前字段 |
| `debug.resource.writeProbe` | 执行一次带诊断 trace 的 Coin/Soul 写入探针 |
| `shutdown` | 恢复 Hook 并停止 Runtime |

## 游戏内 Overlay

Phase 10 起 DLL Runtime 会启动一个交互式 Win32 Overlay 面板。正常一键启动会自动显示；也可用热键隐藏或呼出：

```text
F10
```

默认热键是 `overlay.toggle = F10`。可编辑热键会保存到 `%LOCALAPPDATA%\DiplomacyTrainer\settings.json`，Overlay 顶部会显示当前绑定；绑定冲突返回 `hotkey_conflict`，不支持的键返回 `hotkey_unsupported`。第一版不把任意资源写入绑定为快捷键，资源写入仍通过 Overlay 按钮或 IPC 命令执行。

Overlay 使用 Native Win32 GDI 绘制，视觉结构参考工作目录中的 `通用项目/Trainer UI/Injected GUI Framework/源码`：深色半透明面板、标题区、状态胶囊、分区、输入框和状态灯。当前顶部状态栏显示 PID、模块加载状态、签名解析数量和资源状态；主体是可滚动瀑布流，依次包含 Resource Editor、Multipliers、Experimental Hooks 和 Log 分区。Resource Editor 承载资源数值输入、单项 Apply 和 Apply all：单项 Apply 或输入框回车发送 `resource.write`；Apply all 会把当前 ready 资源的输入值作为一次 `resource.batchWrite` 提交。Multipliers 使用参数卡显示 `resource_gain_multiplier`、`research_speed_multiplier`、`resource_capacity_multiplier`，参数通过 managed semantic ECS bridge 应用。Experimental Hooks 保留 `research_instant` 开关；`instant_build`、`instant_train`、`free_build_train` 是 managed native SandboxCheats proxy 实验 toggle，会在启用期间临时切入 Sandbox mission type，并在最后一个相关开关关闭或 shutdown 时恢复原 mission type / sandboxOverride。`sandbox_mode` 不再显示为独立 Overlay toggle，只保留 IPC 诊断/恢复路径。各分区标题右侧的 Show/Hide 可折叠细节；滚轮只滚动内容，缩放改为拖动右下角把手，标题区可拖动主窗口。Log 会压缩重复的参数拒绝日志，避免遮挡主要操作区；顶部 `LANG` 支持中英双语切换。底部 Unit Editor / 兵种编辑按钮是赞助高级功能：未解锁时会打开离线赞助解锁窗口，可复制 `HA-` 机器码并输入 Hero Academy Trainer 兼容赞助码；验签成功后人物编辑器自动打开。授权文件保存于 `%LOCALAPPDATA%\HeroAcademyTrainer\activation.key`，DLL 不包含私钥，也不依赖网络。旧 Runtime / AutoHook 分区已移除。

Overlay 窗口会获取焦点并接收鼠标输入；窗口样式不再使用点击穿透。游戏窗口最小化时 Overlay 会同步隐藏。绘制路径使用双缓冲和较低刷新频率，避免持续闪烁。键盘 `PageUp` / `PageDown` / `Home` / `End` 可辅助滚动主面板和 Unit Editor 内容。

也可以通过 IPC 控制：

```json
{"id":"overlay-show","command":"overlay.show","payload":{}}
```

```json
{"id":"overlay-hide","command":"overlay.hide","payload":{}}
```

热键 IPC 示例：

```json
{"id":"hotkeys","command":"hotkey.list","payload":{}}
```

```json
{"id":"hotkey-set","command":"hotkey.set","payload":{"id":"overlay.show","binding":"Ctrl+Alt+F9"}}
```

```json
{"id":"hotkey-trigger","command":"hotkey.trigger","payload":{"id":"overlay.toggle"}}
```

如果游戏处于独占全屏模式，Win32 顶层窗口 Overlay 可能不可见；优先使用窗口化或无边框窗口模式测试。

参数示例：

```json
{"id":"param-all","command":"feature.param.get","payload":{}}
```

```json
{"id":"resource-mult","command":"feature.param.set","payload":{"id":"resource_gain_multiplier","multiplier":5}}
```

```json
{"id":"research-mult","command":"feature.param.set","payload":{"id":"research_speed_multiplier","value":2}}
```

当前 `resource_gain_multiplier`、`research_speed_multiplier`、`resource_capacity_multiplier` 均为 `runtime-ready`。设置成功会更新 DLL Runtime 状态并调用托管桥：资源倍率在 `feature.tick` 中补偿正向资源增量，研究倍率写入 `ResearchSpeed`，容量倍率替换并可恢复 `StorageBase` blob。

managed native SandboxCheats proxy 实验功能示例：

```json
{"id":"feature-state","command":"feature.state","payload":{"id":"instant_build"}}
```

```json
{"id":"instant-build-on","command":"feature.set","payload":{"id":"instant_build","enabled":true}}
```

`instant_build` 写入原生 `SandboxCheats.immediateConstruction` flag，并通过 proxy 完成 `ConstructionWorkCollector`；`instant_train` 写 `SandboxCheats.immediateTrain`，并通过 proxy 清零 `UnitTrainingProcess.TimeToTrainingEnd`、补 `Progress`；`free_build_train` 写 `SandboxCheats.freeConstructionAndTrain`，并通过 proxy 备份 `PriceBase` blob 后替换为零成本 blob。三者启用时会捕获原 `missionConfiguration.type` / `sandboxOverride` 并临时切入 Sandbox；关闭最后一个相关开关或 shutdown 时恢复。`sandbox_mode` 仍可通过 IPC 调用用于诊断或恢复旧状态，但不再显示为独立 Overlay toggle。

Unit Editor 示例：

先查询或激活赞助状态：

```json
{"id":"sponsor-status","command":"sponsor.status","payload":{}}
```

```json
{"id":"sponsor-activate","command":"sponsor.activate","payload":{"activationKey":"<sponsor-key>"}}
```

人物编辑器是当前唯一赞助高级功能；未解锁调用 `unit.current` 或 `unit.set` 会返回 `sponsor_required`。赞助验证支持两类离线 ECDSA P-256 卡：通用卡使用 `HeroAcademyTrainer` 产品码，本游戏卡使用 `DiplomacyTrainerDll` 产品码；两者均可使用 Unified Keygen v0.2.4 的 UKL2 Root -> Management -> Seller -> Customer 七段公开链，且继续兼容原有两段卡格式。UKL2 会校验固定 Root、证书权限子集、`HeroAcademyTrainer/mac/v1` 命名空间、当前 `HA-` 机器码和有限有效期；链路失败不会回退成旧卡。`HeroAcademyTrainerGame` 等其他专用产品始终拒绝。两份卡可同时保存，通用卡优先；响应中的 `issuer` 为 `master` 或 `game`。

DNO 只负责上述双公钥验证与本地状态保存，不提供签发命令。所有授权签发统一在独立 Unified Keygen 中完成，DNO 源码和 Release 均不得包含签发器、私钥或实际授权码。

```json
{"id":"unit-current","command":"unit.current","payload":{}}
```

```json
{"id":"unit-health","command":"unit.set","payload":{"fieldId":1,"value":250}}
```

Overlay 的 Unit Editor 窗口基于当前游戏选择读取单位字段；没有选中可编辑单位时返回 `available:false` 和原因。可编辑字段包括当前生命、最大生命、伤害、攻击间隔/攻速、最小/最大射程、索敌范围、移动速度、转向速度和加速度。窗口可由系统边框调整大小，中文字段名和状态摘要跟随主 GUI 语言切换，字体、行距和列宽会按副窗口大小自适应，滚轮或 `PageUp` / `PageDown` / `Home` / `End` 可查看全部字段。

扩展功能只读验证示例：

```json
{"id":"verify-resource","command":"feature.verify","payload":{"id":"resource_gain_multiplier"}}
```

```json
{"id":"verify-build","command":"feature.verify","payload":{"id":"instant_build"}}
```

写入类示例：

```json
{"id":"write-wood","command":"resource.write","payload":{"name":"wood","value":4096}}
```

`resource.write` 缺少 `payload.name`、缺少 numeric `payload.value` 或数值超出 `int32` 范围时会拒绝执行，不会默认写入 0。

批量写入示例：

```json
{"id":"batch-resources","command":"resource.batchWrite","payload":{"resources":{"food":1000,"wood":1000,"stone":1000,"iron":1000,"soul":120,"coin":9000}}}
```

`resource.batchWrite` 接收 `payload.resources` 对象后，会先校验所有资源名、重复项和 `int32` 整数范围。请求格式合法后，每个资源仍走 `resource.write` 的同一底层路径；响应 payload 包含 `requested`、`applied`、`failed`、`complete`、`partial` 和逐项 `results`。如果某项资源尚未捕获或 managed bridge 不可用，该项会返回 `ok:false` / `resource_state_unresolved`，已成功项会保留自己的 `source` 与 `retained`。

`soul` 和 `coin` 应优先返回 `source:"managed_bridge"`，表示 DLL 已从自身嵌入载荷展开并加载 `DiplomacyTrainerManagedBridgeRuntimeV5.dll`，再把 Unity.Entities 资源访问派发到游戏主窗口线程执行。若同一游戏进程曾加载旧程序集，先 `shutdown` 再重新注入 V5 包；必要时重启游戏，避免 Mono 继续命中旧 assembly 缓存。`source:"mono_static"` 表示只命中 SDK 中的 `Systems.GameStateSystems.GameState.ResourceState` 缓存字段；`captured_address`、`captured_region_scan` 或 `fallback_region_scan` 是降级路径，适合诊断，不应作为最终实机写入成功的依据。`resource.write` 的 `retained:false` 表示写入仍被权威状态覆盖，需要继续定位资源提交逻辑。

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
..\构建产物\release\v0.3.4\
..\构建产物\release\DiplomacyTrainerDll-v0.3.4.zip
```

构建时可用 `.\scripts\build-release.ps1 -ReleaseVersion 0.3.4` 生成新的版本目录。脚本默认串行构建 native 目标；如需提高并行度：

```powershell
.\scripts\build-release.ps1 -ReleaseVersion 0.3.4 -BuildParallelism 2
```

用户发布包只包含：

```text
DiplomacyTrainer.exe
DiplomacyTrainer.dll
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
- DLL 注入成功后自动启用资源捕获 Hook；`resource.write` 和 `research_instant` 可通过 Overlay、IPC 或验证脚本触发。
- 如果同一游戏进程里残留旧路径的 `DiplomacyTrainer.dll`，应先执行 `shutdown restore=true`；仍异常时重启游戏后再测试新版 DLL。V5 managed bridge 嵌入在主 DLL 中，不需要把外置 `DiplomacyTrainerManagedBridge*.dll` 放到用户包目录；`definition` / `status` 的 bridge 字段会显示 assembly、sha256、缓存路径和 package mode。
- 第三方游戏 DLL fixture 不进入仓库，也不进入发布包。
- 单次测试失败后，优先执行 `shutdown restore=true`，再重新进入游戏或重新注入。
