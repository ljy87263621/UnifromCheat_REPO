# Diplomacy Is Not An Option SDK 拓展功能路线图

本文档记录基于当前 SDK、外部修改器和 DLL 注入版的 10 个拓展功能修改思路。功能清单已同步到共享代码 `SdkExpansionFeature`，并导出到 DLL 注入版 `feature_manifest.json` 的 `expansions` 字段。

## 参考资料

- `SDK/References/DNO开发文档.pdf`：官方 Map Editor User Guide，用于校对游戏概念、资源分类、任务目标和可调整属性名称；它不是 Hook 证据，不能替代 CE/SDK/Burst 签名验证。
- `DLL注入版/源码/INTERNAL_TRAINER_DEVELOPMENT_PLAN.md`：DLL 注入版实施计划、Phase Gate 和 IPC/Overlay 边界。
- `TECH_STACK.md`：各运行线技术栈和资料来源记录。
- Steam 官方新闻 / Workshop：公开支持范围是 Map Editor 与自定义地图分享；未发现正式 Gameplay Mod API。参考：<https://steamcommunity.com/app/1272320/workshop/>、<https://store.steampowered.com/news/app/1272320/view/526481129361901053>
- Steam 开发者讨论：开发者曾说明未考虑 full-fledged modding support，因此路线图不能假设官方稳定 API。参考：<https://steamcommunity.com/app/1272320/discussions/0/4210371957564024897/>
- Nexus / GitHub 社区资料：已有 BepInEx 5 with Unity ECS Support、Resource Fairy、DINOForge 等非官方参考，可作为 ECS/资源功能实现线索，但不能直接视作本项目的发布依赖。参考：<https://www.nexusmods.com/diplomacyisnotanoption/mods/2>、<https://github.com/KooshaPari/Dino/blob/main/CLAUDE.md>

Map Editor 文档给出的开发线索：

| 文档章节 | 游戏概念 | 对修改器功能的影响 |
|---|---|---|
| Part 7.1 Starting Resources | Lord's Forces 上方面板可设置 Population Size、Soul Crystals、Gold；Food/Wood/Stone/Iron 主要统计建筑库存 | Soul Crystal / Gold 不应再按普通建筑库存资源处理；Food/Wood/Stone/Iron 与 storage/capacity 线索绑定 |
| Part 7.1.3 Resources stored in Buildings | Townhall/Storage/Granary 保存 Food/Wood/Stone/Iron，容量可由 Object Modification 调整 | `资源容量上限` 优先查 storage/capacity 组件，而不是只盯当前值 |
| Part 6.2 Object properties | Cost、Construction time modifier、Repair time modifier、Population / Resident capacity、Resource production | `免费建筑/训练`、`瞬间建筑`、`快速修理`、`人口上限`、`资源倍数获取` 都有编辑器层面的概念依据 |
| Part 5 Mission objectives | Protect、Repel attacks、Destroy targets、Construct buildings、Hire troops 等目标类型 | 后续可作为任务状态/胜利条件类功能候选，但不进入当前 1~10 默认实现 |

## BepInEx 路线记录

本节只记录 DNO 项目级技术路线，不属于当前 DLL 注入版 Session 的实施范围。

| 项目 | 结论 |
|---|---|
| 当前状态 | 仅作为后续运行线规划；当前仓库未建立 `BepInEx版/源码` 工程 |
| 技术入口 | BepInEx 5 + Unity ECS Support + Harmony；DNO 社区已有专用 preloader / ECS 支持资料 |
| 适合功能 | 需要 Unity/ECS 语义、实体过滤、组件状态和托管对象上下文的功能，例如友军无敌、单位属性、任务状态、建筑/兵种属性修改 |
| 不适合替代 | 已经由 DLL 注入版稳定完成的进程内 AOB、ResourceState、Native Overlay、Named Pipe IPC 和 release 注入流程 |
| 启动条件 | 单独开 BepInEx Session；先建立 `BepInEx版/源码`、最小插件、加载日志、Harmony patch 验证，再迁移功能 |
| 风险 | 社区路线不是官方 API；需要随游戏 Unity/ECS/Burst 版本验证，不应作为当前 DLL 注入版发布依赖 |

BepInEx 路线的开发资料应保留在项目级文档中；只有正式启动该运行线时，才新增：

```text
Diplomacy Is Not An Option/
  Trainer UI/
    BepInEx版/
      源码/
      构建产物/
```

## 当前落地范围

已落地到代码和 manifest 的内容：

- `Standalone版/源码/src/dino_trainer/common/features.py`：新增 `SDK_EXPANSION_FEATURES`、`SDK_EXPANSION_FEATURE_IDS`、`EXPERIMENTAL_HOOK_NAMES`。
- `Standalone版/源码/src/dino_trainer/standalone/bridge_api.py`：`/definition` 新增 `expansions`。
- `Standalone版/源码/src/dino_trainer/standalone/gui.py`：功能页新增 `SDK 拓展候选` 子模块，先展示 1~6 的状态与实现路线；未确认签名前不提供可点击写入开关。
- `DLL注入版/源码/tools/export_feature_manifest.py`：导出 `expansions`。
- `DLL注入版/源码/ipc/feature_manifest.json`：包含 1~10 拓展功能清单，并为倍率类功能导出参数范围、默认值、单位、状态和验证说明。
- `DLL注入版/源码/ipc/protocol.schema.json`：新增 `feature.param.get`、`feature.param.set`、`feature.verify`、`feature.state`、`feature.set`。
- `DLL注入版/源码/native/DiplomacyTrainerDll`：新增 `FeatureParamState`，参数可通过 IPC/Overlay 查询和设置；当前 `needs-signature` 参数会保存用户值但返回 `applied:false`，不会写入游戏状态。
- `DLL注入版/源码/native/DiplomacyTrainerDll`：新增 `HotkeyState` 和 `hotkey.list/set/clear/trigger` IPC；默认 `F10` 切换 Overlay，可编辑绑定保存到 `%LOCALAPPDATA%\DiplomacyTrainer\settings.json`，第一版不绑定任意资源写入动作。
- `DLL注入版/源码/native/DiplomacyTrainerDll`：`DiplomacyTrainerManagedBridgeRuntimeV5.dll` 嵌入主 DLL，运行时展开到 LocalAppData runtime cache；Release 用户包收口为 `DiplomacyTrainer.exe` + `DiplomacyTrainer.dll`，manifest/schema/docs/验证资料进入 dev/report 构建产物。
- `DLL注入版/源码/native/DiplomacyTrainerDll`：新增 `resource.batchWrite`，在一次 IPC/Overlay 动作中批量调用已验证的 `resource.write` / managed bridge 路径。
- `DLL注入版/源码/managed/DiplomacyTrainerManagedBridge/ResourceBridge.cs`：managed sandbox bridge 只在真实 Sandbox 任务中切换 `instant_build`、`instant_train`、`free_build_train` 对应的游戏自带 `SandboxCheats`；非 Sandbox 任务返回 `mission_type_not_sandbox_blocked`，不再临时修改 `MissionConfiguration.MissionType`，避免影响主线/无尽结算。
- `DLL注入版/源码/native/DiplomacyTrainerDll/src/overlay_controller.cpp`：资源/研究倍率以 slider + input 呈现，不作为 bool 开关；Resource Editor 新增 Apply all，提交当前 ready 资源输入值到 `resource.batchWrite`。

已验证的边界：

```powershell
python -m pytest tests/test_features.py tests/test_bridge_api.py -q
python -m pytest tests/test_manifest_export.py -q
python -m pytest --cov=dino_trainer --cov-report=term-missing -q
```

现有占位签名离线探测结果：

| FeatureSpec | 探测结果 | 处理 |
|---|---|---|
| `instant_build` | 找到旧 pattern 候选，但原始字节不匹配：期望 `F3 0F 11 00`，实际 `48 8B 51 10` | 保持 `experimental`，需要重新确认 anchor 和 patch 点 |
| `instant_train` | 旧 pattern 未命中 | 保持 `experimental`，需要 CE/实机确认 |
| `free_build_train` | 旧 pattern 未命中 | 保持 `experimental`，需要 CE/实机确认 |
| `citizen_move_speed` | 旧 pattern 未命中 | 不进入本轮 1~6，后续单独排期 |

本轮参数化状态：

| 参数 | 范围 | 默认 | 状态 | 当前处理 |
|---|---:|---:|---|---|
| `resource_gain_multiplier` | `1x` ~ `10x` | `1x` | `needs-signature` | IPC/Overlay 可设置并记录日志；因未确认 `ResourceUtility`/worker delivery Hook，暂不应用到游戏 |
| `research_speed_multiplier` | `1x` ~ `10x` | `1x` | `needs-signature` | IPC/Overlay 可设置并记录日志；因未确认 `ResearchSystem`/`ResearchProgressData` Hook，暂不应用到游戏 |
| `resource_capacity_multiplier` | `1x` ~ `10x` | `1x` | `needs-signature` | 只作为后续容量路线参数占位，不进入本轮实机写入 |

本轮真实功能补充：

| 功能 | 状态 | 当前处理 |
|---|---|---|
| `resource.batchWrite` | 已落地 | 批量写入资源，先校验 `payload.resources`，再逐项走 `WriteResourceValue`；成功项仍返回 `source` / `retained`，失败项按资源单独报告 |
| `sandbox_mode` | experimental internal 实现 | 保留 IPC/恢复路径，不再作为 Overlay 独立卡片显示；不再被三个 sandbox cheat 自动调用，因为临时切换 mission type 会影响主线/无尽结算 |
| `instant_build` | experimental managed 实现 | `feature.set` / Overlay 点击只在真实 Sandbox 中切换 `SandboxCheats.immediateConstruction`；非 Sandbox 返回 `mission_type_not_sandbox_blocked`，需另做专用 Hook |
| `instant_train` | experimental managed 实现 | `feature.set` / Overlay 点击只在真实 Sandbox 中切换 `SandboxCheats.immediateTrain`；需要实机确认单位真实生成和训练队列清理，非 Sandbox 需另做专用 Hook |
| `free_build_train` | experimental managed 实现 | `feature.set` / Overlay 点击只在真实 Sandbox 中切换 `SandboxCheats.freeConstructionAndTrain`；SDK 显示 UI enough、价格和训练/建造扣费多处读取同一 flag，但非 Sandbox 需另做专用 Hook |

## 1~10 功能总表

| 序号 | 功能 | 当前状态 | 外部修改器思路 | 内部注入思路 | SDK 线索 |
|---:|---|---|---|---|---|
| 1 | 瞬间建筑 | `experimental` | 重新定位 `BuildConstructionJob` 或 `ConstructionTime` 写进度点，确认后用远程 code cave 将进度写为完成值 | 当前 DLL 用 managed bridge 自动准备 Sandbox 判定后切换 `SandboxCheats.immediateConstruction`；Burst Hook 仍待签名确认 | `ConstructionSystem`、`BuildConstructionJob`、`ConstructionTime`、`SandboxCheats.immediateConstruction` |
| 2 | 资源倍数获取 | `needs-signature` | Hook `ApplyResourceChanges` 或 `ResourceProduceJob`，只放大正向 delta，不改扣费 | DLL 内在资源提交前筛选玩家资源变更，乘以倍率后写回 | `CalculateResourceChanges`、`ApplyResourceChanges`、`ResourceProduceJob`、`WorkerCatchResource` |
| 3 | 免费建筑/训练 | `experimental` | 重新定位资源检查/扣费函数，用 `force_bool` 或跳过扣费分支 | 当前 DLL 用 managed bridge 自动准备 Sandbox 判定后切换 `SandboxCheats.freeConstructionAndTrain`；仍需确认 UI 判定、命令执行和扣费三者同步 | `PrepareEnoughFreeSpaceResourceJob`、`CheckEnoughFreeSpaceResourceJob`、`BuildResourcesCoefficients`、`SandboxCheats.freeConstructionAndTrain` |
| 4 | 研究速度倍率 | `needs-signature` | Hook 研究进度增量，将每 tick 增量乘以倍率 | DLL 内 Hook `UpdateResearchSpeedJob` 或 `ResearchProgressData`，支持倍率参数 | `ResearchSystem`、`UpdateResearchSpeedJob`、`ResearchProgressData` |
| 5 | 资源容量上限 | `needs-signature` | Hook `UpdateResourceStorages` 或 ResourceState cap 写入点，写入倍率后的 cap | DLL 内直接处理仓储组件或 ResourceState capacity 字段 | `ResourceState`、`UpdateResourceStorages`、`IResourceStorage` |
| 6 | 瞬间训练 | `experimental` | 重新定位训练进度 store，确认后 force store 为完成值 | 当前 DLL 用 managed bridge 自动准备 Sandbox 判定后切换 `SandboxCheats.immediateTrain`；仍需实机确认单位生成和队列状态 | `TrainItemState`、`UpdateSelectedTrainersJob`、`SandboxCheats.immediateTrain` |
| 7 | 军队/人口上限 | `needs-signature` | Hook 上限计算 job，将 army/population limit 放大或固定 | DLL 内处理 `UpdateArmyLimitJob` 和 `MaxPopulationCheatCommand` | `UpdateArmyLimitJob`、`MaxPopulationCheatCommand`、`PeoplePopulationSystem` |
| 8 | 食物消耗倍率 | `needs-signature` | Hook 饥饿/食物消耗 job，将消耗 delta 缩小或归零 | DLL 内筛选食物消耗系统，只改玩家经济线 | `ProcessCitizensToHungryJob`、`ProcessHungryCitizensJob`、`BuildingFoodConsumingModifiersCalculateTask` |
| 9 | 快速修理 | `needs-signature` | Hook 修理进度 job，放大修理增量 | DLL 内处理 `AutoRepair_Per_Building_Job` 和 `BuildingRepairCommand` | `AutoRepair_Per_Building_Job`、`BuildingRepairCommand`、`GameStateUpdateGlobalRepair` |
| 10 | 友军无敌 | `internal-first` | 外部版不建议优先实现，除非先稳定确认阵营/实体过滤 | DLL/BepInEx 优先；在伤害/生命更新前过滤友军单位和玩家建筑，再阻止扣血 | `Citizen`、`GameStateUpdateHealth`、`SelectedUnitsState` |

资源命名约束：

- UI 和文档中使用 `Soul Crystal / 灵魂水晶`，内部资源 id 保持 `soul`；不要再把 `crystal` 当作普通 Food/Wood/Stone/Iron 邻近资源。
- `Gold / 金币` 与 Soul Crystal 同属上方面板直接资源；当前 DLL 注入版优先通过 managed bridge 读取/写入 `CurrentMoney` 与 `CurrentSouls`，ResourceState 小段扫描只保留为诊断回落路径。
- Food/Wood/Stone/Iron 与建筑库存、仓储容量和生产链绑定，适合继续作为捕获 Hook 和容量/倍率类功能的基础。

## 外部修改器开发策略

外部修改器只在确认签名后进入可启用状态：

1. 用 SDK 类名确定候选系统和 job。
2. 用 CE Mono/实机运行确定目标函数附近的 Burst 机器码。
3. 抽取 AOB、`original`、`anchor_offset`、`overwrite_len`、候选序号。
4. 写入 `FeatureSpec`，但先放在 `EXPERIMENTAL_HOOK_NAMES` 或 `SDK_EXPANSION_FEATURES`。
5. 离线解析通过后才加入 `CONFIRMED_SIGNATURE_NAMES` 或 `RESOLVABLE_FEATURE_NAMES`。
6. 只有 `CONFIRMED_SIGNATURE_NAMES` 中的功能会导出为 DLL 内部运行时默认解析特征。

第一批 1~6 的外部版建议顺序：

| 顺序 | 功能 | 原因 |
|---:|---|---|
| 1 | 瞬间建筑 | 已有占位 `FeatureSpec`，只差重新确认 patch 点 |
| 2 | 资源倍数获取 | 与现有资源捕获/ResourceState 能力最贴近 |
| 3 | 免费建筑/训练 | 有 `force_bool` stub，可复用 Hook 框架 |
| 4 | 研究速度倍率 | 与已验证瞬间研究相邻，风险较低 |
| 5 | 资源容量上限 | 可利用 ResourceState / storage 线索 |
| 6 | 瞬间训练 | 已有占位 `FeatureSpec`，但需要重新找签名 |

## 内部 DLL 注入开发策略

内部注入版比外部版更适合处理 ECS/托管语义：

- 在 DLL 内通过 `ModuleResolver` / `PatternResolver` 复用 AOB 签名。
- 对需要阵营、实体、组件过滤的功能，优先在内部 Runtime 中实现筛选逻辑。
- IPC 继续通过 `definition` 暴露 `expansions`，GUI 根据 `externalStatus` 决定显示为可用、实验或内部优先。
- 对倍率类功能，IPC 应新增参数命令，例如：

```json
{"id":"set-resource-mult","command":"feature.param.set","payload":{"id":"resource_gain_multiplier","multiplier":3.0}}
```

建议新增的 DLL IPC 命令：

| 命令 | 用途 |
|---|---|
| `feature.param.set` | 设置倍率、固定值、开关参数 |
| `feature.param.get` | 查询当前参数 |
| `feature.verify` | 对 experimental 功能执行只读签名验证 |
| `feature.state` | 查询开关类扩展功能状态 |
| `feature.set` | 替代简单 `hook.set`，支持实验状态检查；当前支持 managed sandbox-cheat 三项，`sandbox_mode` 保留为 IPC/恢复路径 |
| `hotkey.list/set/clear/trigger` | 查询、配置和触发 Overlay/功能/参数预设热键；默认 `F10` 切换 Overlay |

当前 DLL 注入版已实现 `feature.param.set/get`、只读 `feature.verify`、`hotkey.list/set/clear/trigger`，以及 `feature.state/set` 的 managed sandbox 路线。`feature.verify` 只返回 SDK 线索、状态、参数和下一步验证点，不会解析或写 Hook；`instant_build`、`instant_train`、`free_build_train` 只在真实 Sandbox 中写入 `SandboxCheats`，非 Sandbox 返回 `mission_type_not_sandbox_blocked`，避免修改 mission type 影响主线/无尽结算，因此仍保持 `experimental`。`sandbox_mode` 保留为 IPC/恢复路径，不再显示为 Overlay 独立卡片。资源/研究倍率仍保持 `needs-signature`。Release 包已改为两文件用户包，managed bridge V5 由主 DLL 嵌入并按 hash 展开。

## CE / 实机验证步骤

已定位本机路径：

```text
D:\Apps\Steam\steamapps\common\Diplomacy is Not an Option\Diplomacy is Not an Option.exe
D:\Apps\Steam\steamapps\common\Diplomacy is Not an Option\Diplomacy is Not an Option_Data\Plugins\x86_64\lib_burst_generated.dll
D:\Download\Edge\Cheat Engine 7.6\Cheat Engine\cheatengine-x86_64.exe
```

推荐验证流程：

1. 启动游戏并进入实际地图。
2. 用 CE 附加 `Diplomacy is Not an Option.exe`。
3. 运行 `Standalone版/源码/tools/ce_diagnose.lua` 确认 `lib_burst_generated.dll`、Mono collector 和当前旧 pattern 命中情况。
4. 对 1~6 分别从 SDK 类名定位 Mono 方法，再查找 Burst 编译代码附近的稳定字节。
5. 每确认一个功能，先写离线测试，再将其从 `needs-signature` 提升到 `experimental` 或 `confirmed`。

## 发布门槛

功能状态含义：

| 状态 | 含义 |
|---|---|
| `needs-signature` | SDK 已给出功能路径，但还没有可用 AOB |
| `experimental` | 已有 `FeatureSpec` 或明确 Hook 方案，但当前版本未通过 confirmed 解析 |
| `confirmed` | 离线 DLL 解析通过，原始字节匹配，可进入默认 resolver |
| `internal-first` | 需要实体/阵营/组件语义过滤，优先内部 DLL 或 BepInEx |

任何功能进入 GUI 可启用开关前，至少满足：

- 离线解析测试通过。
- 实机只读验证通过。
- 启用/禁用后原始字节可恢复。
