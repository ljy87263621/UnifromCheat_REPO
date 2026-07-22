# DLL 注入版成功路径与 Debug Guide

本文档记录当前 DLL 注入版已经验证过的成功路径、调试入口和失败特征。它面向本运行线，不覆盖 Standalone 或未来 BepInEx 实现。

## 当前成功路径

1. 启动游戏并进入真实地图。
2. 运行 release 包中的 `DiplomacyTrainer.exe`，注入器校验游戏进程、架构和 DLL 路径。
3. 注入成功后，`DiplomacyTrainer.dll` 在游戏进程内启动 `RuntimeController`、Named Pipe IPC、日志和 Overlay。
4. DLL 自动解析 `lib_burst_generated.dll`，自动启用基础资源捕获 Hook；`research_instant` 可通过开关控制。
5. Food/Wood/Stone/Iron 走 capture hook / ResourceState 路径读取。
6. Coin/Soul 走 managed bridge：`DiplomacyTrainerManagedBridgeRuntimeV5.dll` 嵌入在 native DLL 中，运行时展开到 `%LOCALAPPDATA%\DiplomacyTrainer\runtime\<sha>\`；native DLL 把调用派发到游戏主窗口线程，托管桥访问 `CurrentMoney` / `CurrentSouls` ECS singleton。
7. Coin/Soul 写入优先通过 `ResourcesChangeTracker` + `ResourceUtility.RunUpdateResource`，并触发资源、建筑、研究、UI 的 GameState refresh。
8. Overlay 或 IPC 的资源写入口包括 `resource.write` 和 `resource.batchWrite`，两者最终使用同一资源写入路径。
9. 倍率类扩展功能走 `feature.param.get/set`；资源获取倍率、研究速度倍率和容量倍率通过 managed semantic ECS bridge 应用。
10. `instant_build`、`instant_train`、`free_build_train` 走 managed native SandboxCheats proxy：启用任一项时临时捕获并切入 `MissionType.Sandbox`，写入原生 `SandboxCheats` flags，再由 proxy 分别修改 ConstructionWorkCollector、UnitTrainingProcess/Progress 和 PriceBase blob。
11. `sandbox_mode` 保留为 IPC/恢复路径，不再作为 Overlay 独立卡片显示；关闭最后一个 managed sandbox cheat 或 shutdown 时恢复原 mission type / sandboxOverride。
12. Unit Editor 通过 `unit.current` / `unit.set` 读取和写入当前选中单位字段，Overlay 底部 Unit Editor / 兵种编辑按钮负责打开可调整大小、可滚动的独立编辑窗口；0.3.3 起窗口标题、字段名和状态摘要跟随主 GUI 语言切换，字体和行距随副窗口尺寸自适应。
13. 退出修改器时走 `shutdown`，恢复 Hook 原始字节、managed sandbox mode、价格/容量/research speed 备份状态、停止 IPC、恢复 WndProc，再卸载 DLL。

当前验证包：

```text
D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\构建产物\release\v0.3.3
```

## 关键不变量

| 项目 | 正常表现 | 异常信号 |
|---|---|---|
| Managed bridge | `resource.read coin/soul` 返回 `source:"managed_bridge"` | `mono_static`、`captured_region_scan`、`fallback_region_scan` 只能作为诊断 |
| 主线程调度 | Unity ECS 查询在游戏主窗口线程执行 | `managed_exception`，堆栈含 `UnsafeScratchAllocator` 或 `EntityQueryManager.CreateQuery` |
| Soul 命名 | UI 显示 Soul Crystal / 灵魂水晶，内部 id 是 `soul` | 不要使用旧的 `crystal` 路径 |
| 写入确认 | `resource.write` 返回 `retained:true`，后续刷新不回滚 | `retained:false` 表示写入仍被权威状态覆盖 |
| 批量写入 | `resource.batchWrite` 逐项返回 `result.source` 和 `result.retained` | `failed>0` 或 `partial:true` 表示部分资源未就绪，需要按项排查 |
| Hook 安全 | 启用前校验原始字节，卸载时恢复 | `original_bytes_mismatch` 时禁止写入 Hook |
| 参数功能 | `feature.param.set` 返回当前值、范围、`runtimeApplied` 和 `runtimeReason` | `entity_manager_unavailable` 表示托管桥未进入 ECS 主世界 |
| Managed native SandboxCheats proxy | `feature.set` 返回 `source:"managed_bridge_native_sandbox_cheat_proxy"`、`nativeCheatProxy:true`、`affected`，并能在关闭/shutdown 后恢复原 mission type / sandboxOverride | `affected:0` 可能表示当前没有可处理的建设、训练队列或价格实体；shutdown 后仍停留 Sandbox 说明恢复路径回归 |
| Unit Editor | `unit.current` 返回 `available:true` 和字段数组；`unit.set` 返回更新后的字段状态 | `available:false` 表示未选中单位或当前选择不是可编辑单位 |
| Overlay | F10 可显示/隐藏，游戏最小化时同步隐藏 | 闪烁、点击穿透、最小化后残留说明窗口样式或刷新策略回归 |
| Hotkeys | `hotkey.list` 返回 settings 路径，默认 `overlay.toggle = F10` | `hotkey_conflict` 表示绑定冲突，`hotkey_unsupported` 表示解析或动作不支持 |

## IPC Debug 命令

所有命令都是 UTF-8 JSON line，经 `\\.\pipe\DiplomacyTrainerDll.<pid>` 发送。

```json
{"id":"health-1","command":"health","payload":{}}
{"id":"status-1","command":"status","payload":{}}
{"id":"logs-1","command":"logs.tail","payload":{"after":0}}
{"id":"coin-read","command":"resource.read","payload":{"name":"coin"}}
{"id":"soul-read","command":"resource.read","payload":{"name":"soul"}}
{"id":"coin-write","command":"resource.write","payload":{"name":"coin","value":900}}
{"id":"soul-write","command":"resource.write","payload":{"name":"soul","value":120}}
{"id":"batch-write","command":"resource.batchWrite","payload":{"resources":{"wood":1000,"stone":1000,"coin":900,"soul":120}}}
{"id":"probe-soul","command":"debug.resource.probe","payload":{"name":"soul"}}
{"id":"probe-coin-write","command":"debug.resource.writeProbe","payload":{"name":"coin","value":900}}
{"id":"param-all","command":"feature.param.get","payload":{}}
{"id":"param-resource","command":"feature.param.set","payload":{"id":"resource_gain_multiplier","multiplier":5}}
{"id":"param-research","command":"feature.param.set","payload":{"id":"research_speed_multiplier","value":2}}
{"id":"feature-tick","command":"feature.tick","payload":{}}
{"id":"feature-state-build","command":"feature.state","payload":{"id":"instant_build"}}
{"id":"feature-set-build","command":"feature.set","payload":{"id":"instant_build","enabled":true}}
{"id":"unit-current","command":"unit.current","payload":{}}
{"id":"unit-health","command":"unit.set","payload":{"fieldId":1,"value":250}}
{"id":"verify-research","command":"feature.verify","payload":{"id":"research_speed_multiplier"}}
{"id":"verify-build","command":"feature.verify","payload":{"id":"instant_build"}}
{"id":"hotkeys","command":"hotkey.list","payload":{}}
{"id":"hotkey-trigger","command":"hotkey.trigger","payload":{"id":"overlay.toggle"}}
{"id":"overlay","command":"overlay.status","payload":{}}
{"id":"shutdown","command":"shutdown","payload":{"restore":true}}
```

`debug.resource.probe` 用于确认 worlds、`SandboxCheatsSystem`、`CurrentMoney`、`CurrentSouls` 和 GameState 缓存。`debug.resource.writeProbe` 会输出 `resourceUtilityOk`、`resourceUtilityActual`、direct fallback 结果和 trace，适合判断写入到底卡在资源提交链还是显示刷新链。

`resource.batchWrite` 是真实资源写入功能，不是 Overlay 占位。它会先校验 `payload.resources`，再逐项调用已验证的 `WriteResourceValue` / managed bridge 路径。批量响应里的每个成功项仍要看 `result.source` 与 `result.retained`，尤其是 Coin/Soul 应优先为 `managed_bridge`。

`feature.param.set` 用于设置倍率类参数。当前 `resource_gain_multiplier`、`research_speed_multiplier`、`resource_capacity_multiplier` 的 manifest 状态均为 `runtime-ready`。资源获取倍率通过 `feature.tick` 对正向资源增量做补偿；研究速度倍率写 `ResearchContainerSingleton.Container.ResearchSpeed`；容量倍率替换 `StorageBase` blob，并在重置或 shutdown 时恢复备份。

`feature.state` / `feature.set` 当前覆盖 managed native SandboxCheats proxy 实验功能：`instant_build`、`instant_train`、`free_build_train`，`sandbox_mode` 仅保留为 IPC/恢复路径。三项功能会临时切入 `missionConfiguration.type == Sandbox`，读写原生 `SandboxCheats` flags，并在最后一个相关开关关闭或 shutdown 时恢复；响应 `applied:true` 表示原生 flag 已写入，`affected` 表示本次 proxy 实际触碰的 ECS 实体/字段数量。`sandbox_mode` 响应中的 `trainerOverride` 仍用于诊断原始 Sandbox 状态和修改器覆盖状态。

`unit.current` / `unit.set` 用于当前选中单位编辑。`unit.current` 会返回 selection count、unit count、object id 和字段数组；`unit.set` 需要 `fieldId` 与数值。生命、最大生命、伤害、攻速、射程、索敌、移动速度、转向和加速度字段可写；只读字段仍会在窗口中显示但拒绝写入。

`feature.verify` 是只读探针，返回 SDK 线索、manifest 状态、参数定义和下一步 CE/Burst 验证点。它不会安装 Hook，也不会修改资源或研究进度。

## 常见失败路径

| 现象 | 优先检查 | 处理方向 |
|---|---|---|
| Coin/Soul 读取掉状态 | `source` 是否退回非 `managed_bridge`；`definition` / `status` 的 bridge assembly、sha256、cachePath 是否存在 | 检查嵌入 bridge 是否已展开到 LocalAppData runtime cache；同一进程重注入前先 `shutdown`，必要时重启游戏以避开旧 Mono assembly 缓存 |
| Coin/Soul 写入后刷新回滚 | `resource.write.retained`、`debug.resource.writeProbe.write.trace` | 优先看 `RunUpdateResource` 是否成功，必要时继续定位 `ApplyResourceChanges` |
| 批量写入部分失败 | `resource.batchWrite.results[]` 中失败项 | 只对失败资源检查 capture slot 或 managed bridge；成功项不要重复写 |
| UI 判定可用但点击建造/升级失败 | 是否只改了显示缓存或 `GameState.ResourceState` | 必须改 ECS 权威资源或资源提交链 |
| 托管桥抛 `NullReferenceException` | 堆栈是否含 `Unity.Entities.EntityQueryManager.CreateQuery` | 说明从 IPC worker thread 直接碰了 ECS，必须走主窗口线程 dispatcher |
| Hook 开启失败 | `resolve` / `status` 中的 `error.code` | `signature_not_found` 或 `original_bytes_mismatch` 时重新做 CE/Burst 签名 |
| 参数设置后游戏无变化 | `feature.param.set.payload.runtimeApplied`、`runtimeReason`、`feature.tick` | 若 `entity_manager_unavailable`，说明托管桥未进入 ECS 主世界；若资源倍率无变化，确认是否有正向资源增量发生 |
| 瞬间建筑/训练开关无效果 | `feature.set.payload.reason`、`nativeCheatProxy`、`affected`、当前 mission type、当前是否有建设/训练队列 | `affected:0` 表示原生 flag 已写入但当前没有可完成对象或组件查询未命中；继续用 `debug.resource.probe` 和实机队列状态排查 |
| Unit Editor 无可编辑对象 | `unit.current.payload.reason`、当前游戏选择 | 先在游戏内选中单位；建筑、空选择或纯 UI 选择不会提供单位字段 |
| 资源倍率放大了扣费 | `feature.verify resource_gain_multiplier` 的验证说明、`ResourceUtility.ApplyResourceChanges` trace | Hook 点选择错误；必须只放大正向 delta，扣费/训练/研究成本不能放大 |
| 研究速度只改 UI | 研究完成后 `completeResearches`、解锁对象是否更新 | 必须 Hook `UpdateResearchProgressJob`/`ResearchProgressData` 的真实进度链，不能只改显示缓存 |
| Overlay 闪烁或不可交互 | 窗口扩展样式、刷新频率、双缓冲 | 确认没有 `WS_EX_TRANSPARENT` / `WS_EX_NOACTIVATE`，并降低无效刷新 |
| 热键不生效 | `hotkey.list` 当前 binding、日志中的 `hotkey_registration_failed` | 先确认没有其他程序占用同一全局热键；换绑后检查 `%LOCALAPPDATA%\DiplomacyTrainer\settings.json` |
| 搜索 SDK 很慢 | 是否全目录无目标搜索 | 先看 SDK 符号索引，再按 system/job 名称用 `rg` 精确查找 |

## Release 前检查

1. 用户 release 目录只包含 `DiplomacyTrainer.exe` 和 `DiplomacyTrainer.dll`；manifest、schema、README、验证矩阵、coverage 和 release notes 位于 dev/report 构建产物。
2. `resource.read` 对 `coin` 和 `soul` 返回 `managed_bridge`。
3. `debug.resource.writeProbe` 的 `resourceUtilityOk` 为 true，trace 至少包含 `run_update_resource_completed` 和 `ecb_playback_completed`。
4. Overlay 可缩放、可拖动、Log 可读、点击不穿透，Unit Editor 可调整大小、中文文案完整、字体随窗口大小自适应并可滚动查看全部字段，游戏最小化后隐藏。
5. 若测试过 managed native SandboxCheats proxy，`shutdown` 响应包含 `managedRestore`，再次查询 `feature.state` 不应保留旧开启状态；mission type、`sandboxOverride`、价格/容量/research speed 备份应已恢复。
6. `shutdown` 后再次注入不出现旧 Hook 或旧 WndProc 状态。
7. `hotkey.trigger overlay.toggle` 可切换 Overlay；默认 F10 可配置并持久化到 `%LOCALAPPDATA%\DiplomacyTrainer\settings.json`。
8. Python/C++ 测试和 release 构建均通过，并把实机记录写入 `tests/integration/records` 或 `SDK/Runtime Probes/记录`。
