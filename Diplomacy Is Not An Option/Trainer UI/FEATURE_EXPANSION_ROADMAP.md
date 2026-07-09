# Diplomacy Is Not An Option SDK 拓展功能路线图

本文档记录基于当前 SDK、外部修改器和 DLL 注入版的 10 个拓展功能修改思路。功能清单已同步到共享代码 `SdkExpansionFeature`，并导出到 DLL 注入版 `feature_manifest.json` 的 `expansions` 字段。

## 当前落地范围

已落地到代码和 manifest 的内容：

- `Standalone版/源码/src/dino_trainer/common/features.py`：新增 `SDK_EXPANSION_FEATURES`、`SDK_EXPANSION_FEATURE_IDS`、`EXPERIMENTAL_HOOK_NAMES`。
- `Standalone版/源码/src/dino_trainer/standalone/bridge_api.py`：`/definition` 新增 `expansions`。
- `Standalone版/源码/src/dino_trainer/standalone/gui.py`：功能页新增 `SDK 拓展候选` 子模块，先展示 1~6 的状态与实现路线；未确认签名前不提供可点击写入开关。
- `DLL注入版/源码/tools/export_feature_manifest.py`：导出 `expansions`。
- `DLL注入版/源码/ipc/feature_manifest.json`：包含 1~10 拓展功能清单。

已验证的边界：

```powershell
D:\Environment\Python\Python313\python.exe -m pytest tests/test_features.py tests/test_bridge_api.py -q
D:\Environment\Python\Python313\python.exe -m pytest tests/test_manifest_export.py -q
D:\Environment\Python\Python313\python.exe -m pytest --cov=dino_trainer --cov-report=term-missing -q
```

现有占位签名离线探测结果：

| FeatureSpec | 探测结果 | 处理 |
|---|---|---|
| `instant_build` | 找到旧 pattern 候选，但原始字节不匹配：期望 `F3 0F 11 00`，实际 `48 8B 51 10` | 保持 `experimental`，需要重新确认 anchor 和 patch 点 |
| `instant_train` | 旧 pattern 未命中 | 保持 `experimental`，需要 CE/实机确认 |
| `free_build_train` | 旧 pattern 未命中 | 保持 `experimental`，需要 CE/实机确认 |
| `citizen_move_speed` | 旧 pattern 未命中 | 不进入本轮 1~6，后续单独排期 |

## 1~10 功能总表

| 序号 | 功能 | 当前状态 | 外部修改器思路 | 内部注入思路 | SDK 线索 |
|---:|---|---|---|---|---|
| 1 | 瞬间建筑 | `experimental` | 重新定位 `BuildConstructionJob` 或 `ConstructionTime` 写进度点，确认后用远程 code cave 将进度写为完成值 | DLL 内 Hook `ConstructionSystem` / `BuildConstructionJob`，可直接读取 ECS 组件并只处理玩家建筑 | `ConstructionSystem`、`BuildConstructionJob`、`ConstructionTime` |
| 2 | 资源倍数获取 | `needs-signature` | Hook `ApplyResourceChanges` 或 `ResourceProduceJob`，只放大正向 delta，不改扣费 | DLL 内在资源提交前筛选玩家资源变更，乘以倍率后写回 | `CalculateResourceChanges`、`ApplyResourceChanges`、`ResourceProduceJob`、`WorkerCatchResource` |
| 3 | 免费建筑/训练 | `experimental` | 重新定位资源检查/扣费函数，用 `force_bool` 或跳过扣费分支 | DLL 内 Hook `CheckEnoughFreeSpaceResourceJob`、建造/训练 cost check，保留 UI 可开关 | `PrepareEnoughFreeSpaceResourceJob`、`CheckEnoughFreeSpaceResourceJob`、`BuildResourcesCoefficients` |
| 4 | 研究速度倍率 | `needs-signature` | Hook 研究进度增量，将每 tick 增量乘以倍率 | DLL 内 Hook `UpdateResearchSpeedJob` 或 `ResearchProgressData`，支持倍率参数 | `ResearchSystem`、`UpdateResearchSpeedJob`、`ResearchProgressData` |
| 5 | 资源容量上限 | `needs-signature` | Hook `UpdateResourceStorages` 或 ResourceState cap 写入点，写入倍率后的 cap | DLL 内直接处理仓储组件或 ResourceState capacity 字段 | `ResourceState`、`UpdateResourceStorages`、`IResourceStorage` |
| 6 | 瞬间训练 | `experimental` | 重新定位训练进度 store，确认后 force store 为完成值 | DLL 内 Hook `TrainItemState` 或 trainer progress job | `TrainItemState`、`UpdateSelectedTrainersJob` |
| 7 | 军队/人口上限 | `needs-signature` | Hook 上限计算 job，将 army/population limit 放大或固定 | DLL 内处理 `UpdateArmyLimitJob` 和 `MaxPopulationCheatCommand` | `UpdateArmyLimitJob`、`MaxPopulationCheatCommand`、`PeoplePopulationSystem` |
| 8 | 食物消耗倍率 | `needs-signature` | Hook 饥饿/食物消耗 job，将消耗 delta 缩小或归零 | DLL 内筛选食物消耗系统，只改玩家经济线 | `ProcessCitizensToHungryJob`、`ProcessHungryCitizensJob`、`BuildingFoodConsumingModifiersCalculateTask` |
| 9 | 快速修理 | `needs-signature` | Hook 修理进度 job，放大修理增量 | DLL 内处理 `AutoRepair_Per_Building_Job` 和 `BuildingRepairCommand` | `AutoRepair_Per_Building_Job`、`BuildingRepairCommand`、`GameStateUpdateGlobalRepair` |
| 10 | 友军无敌 | `internal-first` | 外部版不建议优先实现，除非先稳定确认阵营/实体过滤 | DLL/BepInEx 优先；在伤害/生命更新前过滤友军单位和玩家建筑，再阻止扣血 | `Citizen`、`GameStateUpdateHealth`、`SelectedUnitsState` |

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
| `feature.set` | 替代简单 `hook.set`，支持实验状态检查 |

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
- 写入类功能必须由用户显式动作触发。
