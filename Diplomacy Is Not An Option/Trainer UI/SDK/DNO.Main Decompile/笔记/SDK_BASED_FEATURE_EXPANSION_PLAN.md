# 基于 SDK 的扩展功能实施计划

本文档把 `FEATURE_EXPANSION_ROADMAP.md` 中的 1~10 个候选功能拆成可执行路径。原则是先从 SDK 确认游戏语义，再用 CE/Burst/实机探针确认 Hook 点，最后才进入 DLL IPC 和 Overlay。

## 总体路线

1. `SDK 语义确认`：从符号索引定位 component/system/job，记录候选字段和调用链。
2. `运行时只读验证`：用 CE、IPC debug probe 或临时 managed bridge 读取候选状态，确认它是真实值而非 UI cache。
3. `签名确认`：对 Burst/job 路线抽取 AOB、original bytes、anchor offset、candidate index。
4. `DLL 接入`：新增 manifest/header/feature state，默认标记 `needs-signature` 或 `experimental`。
5. `参数化 IPC`：倍率、固定值、模式类功能走 `feature.param.set/get`，不要再塞进简单 bool 开关。
6. `实机回滚测试`：启用、验证、禁用、shutdown 后确认原始字节恢复。
7. `文档更新`：同步更新 roadmap、SDK 索引、Debug Guide 和 release notes。

## 第一批：资源与进度类

| 顺序 | 功能 | SDK 入口 | 推荐技术路径 | 验证标准 |
|---:|---|---|---|---|
| 1 | 资源倍数获取 | `ResourceUtility.CalculateResourceChanges`、`ApplyResourceChanges`、`WorkerDeliveryProcessJob` | 优先在资源 delta 应用前筛选正向增量，参数为倍率 | 采集资源增加按倍率变化，扣费不被放大 |
| 2 | 资源容量上限 | `CurrentResources`、storage 相关 system、Map Editor storage/capacity 概念 | 先只读容量来源，再决定 patch capacity 计算还是直接改 storage component | UI 上限、实际入库和溢出判断一致 |
| 3 | 研究速度倍率 | `ResearchSystem`、`ResearchProgressData` | Hook 研究 tick 增量或托管桥参数化写进度 | 研究实际完成时间按倍率缩短，科技解锁状态正确 |
| 4 | 瞬间建筑 | `ConstructionSystem.BuildConstructionJob`、`SandboxCheats.immediateConstruction` | 当前 DLL 用 managed bridge 自动准备 Sandbox 判定后切换 sandbox cheat；后续仍可 CE 定位建造进度 store 作为更稳 Hook | 建筑真实完成且可投入使用，不只是 UI 进度满 |
| 5 | 瞬间训练 | `TrainItemState`、`ArmyTrainingSystem`、`SandboxCheats.immediateTrain` | 当前 DLL 用 managed bridge 自动准备 Sandbox 判定后切换 sandbox cheat；后续仍可定位训练进度字段和 trainer update job | 单位真实生成，队列和资源状态不破坏 |
| 6 | 免费建筑/训练 | `ResourcesChangeTracker.Enough/Spent`、`BuildResourcesCoefficients`、`ArmyTrainingSystem`、`SandboxCheats.freeConstructionAndTrain` | 当前 DLL 用 managed bridge 自动准备 Sandbox 判定后切换 sandbox cheat；仍需确认 UI 判定、命令执行和扣费路径同步 | UI 判定、点击执行和实际扣费三者一致 |

第一批优先级理由：它们都围绕资源提交链、进度字段或已存在 stub 类型，能最大化复用当前 DLL Runtime、managed bridge、manifest 和 Overlay 参数控件。

## 本轮 DLL 注入版接入状态

| 功能 | 当前交付 | 状态 |
|---|---|---|
| 通用参数框架 | `feature.param.get/set`、manifest 参数范围/默认值/单位/状态、native `FeatureParamState`、Overlay slider/input、参数日志 | 已落地 |
| 快捷键框架 | `hotkey.list/set/clear/trigger`、manifest `hotkeys` 区段、native `HotkeyState`、Overlay 顶部绑定显示；默认 `F10` 切换 Overlay，配置写入 LocalAppData `settings.json` | 已落地 |
| Release runtime 整合 | managed bridge assembly identity 升级为 `DiplomacyTrainerManagedBridgeRuntimeV5`，由主 DLL 嵌入并按 sha256 展开；用户包只保留 `DiplomacyTrainer.exe` + `DiplomacyTrainer.dll` | 已落地 |
| `resource_gain_multiplier` | 参数可设置为 `1x/2x/5x/10x` 或范围内数值；`feature.verify` 返回 `ResourceUtility.CalculateResourceChanges`、`ApplyResourceChanges`、`WorkerDeliveryProcessJob` 验证点 | `needs-signature`，`applied:false` |
| `research_speed_multiplier` | 参数可设置；`feature.verify` 返回 `ResearchSystem.UpdateResearchProgressJob` / `ResearchProgressData` 验证点 | `needs-signature`，`applied:false` |
| `instant_build` | `feature.verify` 返回 `ConstructionSystem.BuildConstructionJob`、`ConstructionWorkCollector` 真实完成标准 | `experimental` |
| `instant_train` | `feature.verify` 返回 `TrainItemState`、`ArmyTrainingSystem`、队列/实体生成验证标准 | `experimental` |
| `free_build_train` | `feature.verify` 返回 `ResourcesChangeTracker.Enough/SpentCurrent`、`BuildResourcesCoefficients`、`ArmyTrainingSystem` 同步风险 | `experimental`，未同步三者前不发布 |
| 批量资源写入 | `resource.batchWrite` 和 Overlay Apply all 已接入，逐项复用 `resource.write` / managed bridge 写入路径；不是资源倍率 Hook | 已落地 |
| managed sandbox 开关 | `feature.state/set` 和 Overlay toggle 已接入 `instant_build`、`instant_train`、`free_build_train`；0.3.2 确认纯 `sandboxOverride` 无法绕开游戏内 `MissionType.Sandbox` gate，当前启用时临时切入 Sandbox，关闭最后一个 managed sandbox cheat 时恢复原 mission type / sandboxOverride | `experimental`，`sandbox_mode` 保留 IPC/恢复路径但不显示为 Overlay 独立卡片 |

### SDK 证据摘要

- `ResourceUtility.CalculateResourceChanges` 先把 `ResourcesChangeTracker` 与当前 `CurrentWood/Stone/Iron/Food/...` 的差值写入 `ResourceChanges`；`ApplyResourceChanges` 随后写回 ECS 当前资源并触发 `GameStateUpdateTaskType.Resources`。资源倍率应在提交前筛选正向 delta，不能影响负向扣费。
- `ResourceUtility.RunUpdateResource` 串联 `CalculateResourceChanges`、storage/refill 计算和 `ApplyResourceChanges`；这也是 Coin/Soul managed bridge 写入成功路径的核心证据。
- `ResearchSystem.UpdateResearchProgressJob` 使用 `_researchSpeed * deltaTime / researchTime` 增加 `ResearchProgress`，达到 1 后写入 `CompleteResearches`、更新 `Researches` 和 `ResearchesProgress`。研究倍率必须确认实际解锁，不只看 UI 进度。
- `ConstructionSystem.BuildConstructionJob` 使用 `_immediateConstruction` 把 `ConstructionWorkCollector.WorkAmountDone` 置为 required 并把生命值设为完成态；瞬间建筑 Hook 应以建筑真实可用为标准。
- `ArmyTrainingSystem.HandleTrainCommandJob` 先走 `ResourcesChangeTracker.SpentCurrent`，再创建 `UnitTrainingProcess`；`_immediateTrain` 将 `TimeToTrainingEnd` 置 0。瞬间训练必须确认单位实体生成和队列清理。
- 免费建筑/训练同时牵涉 UI enough 检查、`SpentCurrent` 扣费和 `BuildResourcesCoefficients` / `TrainItemState` 价格来源；三者未同步时保持 blocked/experimental。
- `CurrentSettingsSingleton` 是 managed `IComponentData` class，包含 `missionConfiguration` 和 nullable `sandboxOverride`；`SandboxCheats` 提供 `immediateConstruction`、`immediateTrain`、`freeConstructionAndTrain`。Construction、WorkerDelivery、ArmyTraining、GameState UI price jobs 多处以 `missionConfiguration.type == Sandbox && sandboxOverride?.cheats.<flag>` 为条件读取这些 flag。
- 0.3.2 复核结论：`ConstructionSystem`、`ArmyTrainingSystem`、`BuildingsDestroyer` 等路径直接读取 `missionConfiguration.type == Sandbox && sandboxOverride?.cheats.<flag>`，单独创建或修改 `sandboxOverride` 不会让原生作弊生效。当前 DLL 采用有状态 fallback：启用 `instant_build`、`instant_train`、`free_build_train` 任一项时捕获原 mission type / sandboxOverride 并临时切入 Sandbox；关闭最后一个 managed sandbox cheat 或 shutdown 时恢复。此方案仍需实机重点验证关卡开始/结算阶段，若发现结算仍受影响，应改为各系统专用 Hook。
- 0.3.2 资源容量倍率结论：`StorageBase.value` 是每个仓库实体上的 blob 引用；倍率必须从首次捕获的原始 `StorageBaseData` 计算新 blob。不能从当前 `storage.value.Value` 继续乘，否则 feature.tick 每秒叠乘一次，且多个仓库会各自产生放大链。
- 0.3.2 单位编辑结论：战斗、选中状态和生命显示大量使用 `ResearchAffectUtility<TAffect,TBase,TData>.GetData()` 语义，即有 `ResearchAffectedData.affect` 且 affect 实体存在 `ResearchHealthAffectData` / `ResearchUnitAffectData` / `ResearchNavigationAgentAffectData` 时优先读 affect 值。单位编辑器写 `HealthBase`、`UnitBase`、`Navigation.AgentBase` 只会改 base/UI 缓存，不能保证真实行为变化；应优先写 affect 实体的 `Research*AffectData.value`，再刷新 `Units`、`Selection`、`Health`、`UI`。
- 0.3.3 Unit Editor GUI 结论：副窗口应复用主 Overlay 的 `LANG` 状态，窗口标题、字段名、状态摘要和按钮文案全部跟随中英切换；字段列表既然采用独立竖向滚动条，默认窗口宽度、列间距、行高和字体应比 0.3.2 更宽松，并随副窗口尺寸按局部比例缩放。
- `resource.batchWrite` 不改变 SDK 资源倍率语义；它只是把多个已确认资源写入合并为一次批量动作。资源倍数获取仍需在 `CalculateResourceChanges` / `ApplyResourceChanges` 或 worker delivery 正向 delta 上确认 Hook 后才能应用。
- 本轮 Hotkey 系统只绑定 Overlay、分区折叠、已确认/实验开关和参数预设；不提供任意资源写入快捷键，避免误触把资源写成旧输入值。
- 本轮 Release 用户包最小化为两个文件；manifest/schema/docs/验证材料进入 dev/report 构建产物，V5 bridge 从主 DLL 展开到 LocalAppData runtime cache。

## 第二批：限制与消耗类

| 顺序 | 功能 | SDK 入口 | 推荐技术路径 | 风险 |
|---:|---|---|---|---|
| 7 | 军队/人口上限 | `UpdateArmyLimitJob`、People/Population system | 优先 Hook 上限计算结果，参数为倍率或固定值 | 上限和实际招募/入住判定可能分离 |
| 8 | 食物消耗倍率 | `FoodConsumingSystem.ProcessHungryCitizensJob` | 只缩小消耗 delta，不直接跳过饥饿系统 | 可能影响饥饿、死亡、任务统计 |
| 9 | 快速修理 | `AutoRepairTrackSystem.AutoRepair_Per_Building_Job` | 放大修理进度或降低 repair time | 需要保留修理资源消耗和命令状态 |

第二批需要更多实际场景验证，避免出现 UI 正常但系统事件不同步。

## 第三批：实体过滤类

| 功能 | SDK 入口 | 推荐技术路径 | 暂缓原因 |
|---|---|---|---|
| 友军无敌 | `Citizen`、Health/GameState update、SelectedUnits state | DLL/BepInEx 内部优先，必须按阵营、玩家建筑、单位归属过滤伤害 | 外部 AOB 难以安全表达实体过滤，误伤敌人或任务目标风险高 |

友军无敌不建议作为纯签名 patch 开关发布。它更适合 managed bridge 或 BepInEx/Harmony 线，因为需要稳定拿到实体上下文。

## 每个功能的交付清单

| 项目 | 要求 |
|---|---|
| SDK 记录 | 在 `DNO_MAIN_SYMBOL_INDEX.md` 或单独笔记中记录入口符号、候选字段、风险 |
| Manifest | `feature_manifest.json` 暴露功能 id、状态、参数范围和风险等级 |
| IPC | bool 功能走 `feature.state/set`，倍率/数值功能走 `feature.param.set/get`；已确认资源写入聚合动作可走 `resource.batchWrite` |
| Hotkey | 常用 UI/功能/参数预设可绑定快捷键；资源写入不作为第一版热键动作 |
| Overlay | 倍率用 slider/input，开关只用于真正的 on/off 功能；managed sandbox 开关必须显示失败原因 |
| 测试 | 离线签名测试、Hook 恢复测试、IPC 参数测试、实机记录 |
| 发布状态 | 未完成实机回滚前保持 `needs-signature` 或 `experimental`，不进入默认启用 |

## 最近建议执行顺序

1. 先补 `feature.param.set/get` 协议和 Overlay 参数控件，因为后续资源倍率、研究倍率、容量上限都会复用。
2. 做 `资源倍数获取` 的只读/写入探针，优先围绕 `ResourceUtility.ApplyResourceChanges`。
3. 对 `instant_build`、`instant_train`、`free_build_train` 做 Sandbox fallback 实机场景验证；Campaign/Endless 需确认启用期间的临时 mission type 不破坏开始/结算，关闭最后一个开关后必须恢复。
4. 做 `研究速度倍率`，复用已验证的 research hook 周边经验。
5. 再评估是否仍需要非 Sandbox 专用 `瞬间建筑` 和 `瞬间训练` Burst Hook；每个都先确认“真实完成”而不是“显示完成”。
6. `免费建筑/训练` 放在第一批最后做主线任务实测，因为它最容易出现 UI 判定、资源扣费、命令执行三者不同步。
