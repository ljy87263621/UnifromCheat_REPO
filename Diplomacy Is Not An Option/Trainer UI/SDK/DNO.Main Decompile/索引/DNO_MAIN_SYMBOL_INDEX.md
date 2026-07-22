# DNO.Main SDK 符号索引

本文档是 `DNO.Main Decompile/源码` 的人工入口索引，用于扩展功能时快速定位候选 ECS component、system 和 job。行号来自 2026-07-10 的反编译快照，后续 SDK 刷新后需要重新校对。

## 资源与经济

| 符号 | 文件 | 用途 | 修改器含义 |
|---|---|---|---|
| `CurrentMoney` | `Components/RawComponents/CurrentMoney.cs:8` | 金币 ECS singleton | `coin` 权威读取/写入入口 |
| `CurrentSouls` | `Components/RawComponents/CurrentSouls.cs:8` | 灵魂水晶 ECS singleton | `soul` 权威读取/写入入口 |
| `CurrentResources` | `Components/RawComponents/CurrentResources.cs:6` | 当前资源容器 | 判断 `value`、`dailyIncrease`、`dailyDecrease` 等字段语义 |
| `ResourceType` | `Utility/EnumsStorage/ResourceType.cs:3` | 资源枚举 | 确认 Money、Souls 与 Food/Wood/Stone/Iron 的内部命名 |
| `ResourcesChangeTracker` | `Utility/ResourcesChangeTracker.cs:9` | 资源检查、增减、当前资源快照 | 资源写入和扣费/返还逻辑的核心语义 |
| `ResourceUtility` | `Utility/ResourceUtility.cs:16` | 资源更新工具 | `RunUpdateResource`、`CalculateResourceChanges`、`ApplyResourceChanges` 的入口 |
| `CalculateResourceChanges` | `Utility/ResourceUtility.cs:135` | 计算资源 delta | `资源倍数获取` 的候选入口 |
| `ApplyResourceChanges` | `Utility/ResourceUtility.cs:697` | 应用资源 delta 到 ECS | `coin` / `soul` 持久写入、资源倍数、扣费修改的重点入口 |
| `RunUpdateResource` | `Utility/ResourceUtility.cs:1045` | 同步执行资源更新 | 当前 managed bridge 写入优先路径 |
| `GameStateUpdateHandler` | `Systems/GameStateSystems/GameStateUpdateHandler.cs:44` | UI/GameState 缓存刷新 | 判断显示值与权威值不同步问题 |
| `GameWorldLoaderSystem` | `Systems/GameWorldLoaderSystem.cs:59` | 初始化游戏世界资源 singleton | 排查读不到 `CurrentMoney` / `CurrentSouls` 的入口 |
| `SaveLoadSystem` | `Systems/SaveLoadSystem.cs:49` | 存档读写 | 判断资源写入是否应进入保存状态 |
| `WorkerDeliveryProcessJob` | `Systems/WorkersDeliverySystems/WorkerDeliveryProcessJob.cs:29` | 工人搬运与资源交付 | `资源倍数获取`、灵魂水晶掉落/拾取候选 |
| `PickableResourceSystem` | `Systems/PickableResourceSystem.cs:29` | 可拾取资源系统 | 掉落物、灵魂水晶拾取候选 |

## 建筑、训练、研究与限制

| 功能候选 | 符号 | 文件 | 下一步验证 |
|---|---|---|---|
| 瞬间建筑 | `ConstructionSystem.BuildConstructionJob` | `Systems/ConstructionSystems/ConstructionSystem.cs:1790` | CE 定位 Burst job 写进度点，确认完成值和原始字节 |
| 免费建筑/训练 | `BuildResourcesCoefficients` | `ScriptableObjectDefinitions/Structs/BuildResourcesCoefficients.cs:8` | 查 cost 系数来源，再定位检查/扣费分支 |
| 建筑/升级扣费 | `BuildingConstructionCommandsTrackSystem` | `Systems/ConstructionSystems/BuildingConstructionCommandsTrackSystem.cs` | 跟踪 `ResourcesChangeTracker` 与 upgrade/build command |
| 瞬间训练 | `TrainItemState` | `Systems/GameStateSystems/TrainItemState.cs:7` | 确认训练进度字段和 trainer 更新 job |
| 训练扣费 | `ArmyTrainingSystem` | `Systems/ArmyTrainingSystem.cs` | 跟踪 `ResourcesChangeTracker`、`TrainItemState` 和 cancel/refund |
| 研究速度倍率 | `ResearchSystem` | `Systems/ResearchSystem.cs:39` | 定位 `ResearchProgressData` 的 tick 增量 |
| 研究进度 | `ResearchProgressData` | `Components/RawComponents/ResearchComponents/ResearchProgressData.cs:7` | 区分显示进度、完成状态和实际科技解锁 |
| 军队/人口上限 | `UpdateArmyLimitJob` | `Systems/GameStateSystems/UpdateArmyLimitJob.cs:10` | 确认 army limit 与 population limit 是否同源 |
| 食物消耗倍率 | `FoodConsumingSystem.ProcessHungryCitizensJob` | `Systems/FoodConsumingSystem.cs:274` | 只改消耗 delta，避免破坏饥饿/死亡事件 |
| 快速修理 | `AutoRepairTrackSystem.AutoRepair_Per_Building_Job` | `Systems/AutoRepairTrackSystem.cs:29` | 定位修理进度增量和 repair command |

## 资源写入经验

- `coin` 和 `soul` 不能再按普通 `crystal` 或 Food/Wood/Stone/Iron 邻近结构处理。
- `GameState.ResourceState` 是 UI/GameState 缓存线索，能帮助诊断，但不是最终权威写入点。
- 成功路径是：DLL IPC 调用 native runtime，native runtime 经主窗口线程 dispatcher 调用 managed bridge，managed bridge 在游戏主线程访问 `CurrentMoney` / `CurrentSouls` 和 `ResourceUtility.RunUpdateResource`。
- 若写入后 UI 亮了但实际建造/升级不能执行，优先怀疑写到了显示缓存或未走资源提交链。
