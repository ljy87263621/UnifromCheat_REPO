# Diplomacy Trainer 开发路线总览

本文档把历史开发路线收敛成当前可执行路线。细节仍保留在 `FEATURE_EXPANSION_ROADMAP.md`、`DLL注入版/源码/INTERNAL_TRAINER_DEVELOPMENT_PLAN.md` 和 `SDK/DNO.Main Decompile/笔记/SDK_BASED_FEATURE_EXPANSION_PLAN.md`。

## 当前结论

| 项目 | 结论 |
|---|---|
| 主开发线 | `DLL注入版` |
| 可运行基线 | `Standalone版` Python + Qt 外部修改器 |
| 当前发布形态 | `DiplomacyTrainer.exe` + `DiplomacyTrainer.dll` 两文件用户包 |
| GUI 生产方向 | 后续迁移到 WinUI 3 + Windows App SDK Stable + .NET 10 LTS |
| Tauri 状态 | 已从当前工作树移除，只能从 Git 历史回溯，不作为生产方向 |
| SDK 状态 | 作为游戏语义、符号索引、反编译源码和探针记录来源 |

## 已完成路线

| 阶段 | 已完成内容 | 当前价值 |
|---|---|---|
| Standalone 基线 | Python 后端、Qt GUI、AOB/PE 解析、远程 code cave Hook、资源读写、研究 Hook | 提供签名、功能定义、GUI 状态模型和外部验证基线 |
| SDK 归档 | 官方 PDF、`DNO.Main` 反编译源码、符号索引、运行探针记录归入 `SDK` | 统一游戏语义来源，避免资料散放 |
| DLL Phase 0 到 4 | C++20 DLL/Injector、CMake、manifest/header 导出、IPC、PatternResolver、StubBuilder、HookManager | 建立内部注入版工程和测试基础 |
| DLL Phase 5 到 7 | 真实游戏只读验证、资源捕获 Hook、资源读写、`research_instant` | 建立可验证的实机闭环 |
| DLL Phase 8 到 9 | Named Pipe IPC 契约、release 打包、coverage/report/dev 产物拆分 | 形成两文件用户包和开发产物分离 |
| DLL Phase 10 | Native GDI Overlay、F10 热键、资源编辑、Apply all、参数控件、managed bridge V5 | 形成游戏内交互面板和基础扩展框架 |

## 当前能力边界

| 能力 | 状态 | 说明 |
|---|---|---|
| `health` / `definition` / `status` / `logs.tail` | 可用 | DLL IPC 基础命令 |
| `resolve` | 可用 | 只读解析，模块未加载时返回 `module_not_loaded` |
| `hook.set` | 可用 | 放行 `init`、`wood`、`stone`、`iron`、`research_instant` |
| `resource.read/write` | 可用 | `soul` / `coin` 优先走 managed bridge ECS singleton |
| `resource.batchWrite` | 可用 | Overlay Apply all 复用单项写入路径 |
| `feature.param.get/set` | 已落地但部分参数未应用 | 倍率类参数当前多为 `needs-signature` |
| `feature.state/set` | 实验 | `instant_build`、`instant_train`、`free_build_train` 只在真实 Sandbox 中启用 |
| `hotkey.list/set/clear/trigger` | 可用 | 默认 F10 切换 Overlay |
| `overlay.show/hide/toggle/status` | 可用 | Native GDI 交互式 Overlay |

## 优化后的后续路线

### P0 稳定化和收口

目标：减少回归风险，保持两文件 release 可复制运行。

1. 保留当前 `DLL注入版` 为唯一主开发线。
2. 每次 release 主目录只保留当前用户包；旧版本移入 `构建产物/归档/release-history-*`。
3. 旧 probe 构建副本、临时 CMake build、Python cache、`node_modules`、Rust `target` 一律视为可再生成文件。
4. 发布前执行 manifest 导出、C++ 构建、CTest、Python 测试和 release verification。

### P1 资源链扩展

目标：优先做能复用当前 ResourceState、managed bridge 和 Overlay 参数控件的功能。

| 优先级 | 功能 | 状态 | 下一步 |
|---:|---|---|---|
| 1 | 资源倍数获取 | `needs-signature` | 围绕 `ResourceUtility.CalculateResourceChanges` / `ApplyResourceChanges` 做只读探针，只放大正向 delta |
| 2 | 资源容量上限 | `needs-signature` | 先只读 storage/capacity 来源，再决定改 capacity 计算还是 storage component |
| 3 | 研究速度倍率 | `needs-signature` | 复用研究 Hook 周边经验，确认实际解锁而非只改 UI 进度 |

### P2 Sandbox 实验功能验证

目标：把现有 managed sandbox 开关的限制说清楚，能发布则发布，不能发布则保留实验状态。

| 功能 | 当前状态 | 发布条件 |
|---|---|---|
| `instant_build` | `experimental` | 真实 Sandbox 中建筑完成、生命值和可用状态一致 |
| `instant_train` | `experimental` | 单位实体真实生成，训练队列清理正确 |
| `free_build_train` | `experimental` | UI enough、命令执行和资源扣费三者同步 |

Campaign/Endless 中继续返回 `mission_type_not_sandbox_blocked`，不得临时改 mission type。若要脱离 Sandbox，必须重新确认专用 Burst Hook。

### P3 限制与消耗类

目标：在资源链稳定后再做对游戏系统影响更大的功能。

| 功能 | 推荐路线 | 风险 |
|---|---|---|
| 军队/人口上限 | Hook 上限计算结果，参数为倍率或固定值 | UI 上限和实际招募/入住判定可能分离 |
| 食物消耗倍率 | 只缩小消耗 delta，不跳过饥饿系统 | 会影响饥饿、死亡、任务统计 |
| 快速修理 | 放大修理进度或降低 repair time | 需要保留修理资源消耗和命令状态 |

### P4 实体过滤类

目标：只在能稳定识别阵营、实体和任务目标后实现。

| 功能 | 推荐路线 | 当前处理 |
|---|---|---|
| 友军无敌 | DLL managed bridge 或 BepInEx/Harmony 优先 | 保持 `internal-first`，不做纯 AOB 开关 |

## 每个新功能的硬性清单

| 项目 | 要求 |
|---|---|
| SDK 记录 | 入口符号、字段、调用链和风险写入 SDK 笔记或索引 |
| 只读验证 | 先证明候选状态是真实游戏值，不是 UI cache |
| 签名确认 | Burst/job 路线必须有 AOB、original bytes、anchor offset、candidate index |
| Manifest | 更新 feature manifest、C++ generated header 和状态字段 |
| IPC | 开关走 `feature.state/set`，倍率/数值走 `feature.param.get/set` |
| Overlay | 只显示状态明确的功能；失败原因必须进入 Log |
| 测试 | 离线签名、Hook 恢复、IPC 参数、实机记录至少各覆盖关键路径 |
| 文档 | 同步 README、roadmap、verification matrix 和 release notes |

## 不再优先投入的方向

| 方向 | 处理 |
|---|---|
| Tauri 生产前端 | 当前工作树已移除；需要回溯时使用 Git 历史 |
| WebView / Electron / Tauri 容器 | 后续除非明确要求，否则不作为 Standalone 生产前端 |
| 直接把 SDK 原始资料放入运行线源码 | 禁止；原始资料留在 `SDK` |
| 未确认签名的可点击写入开关 | 禁止；保持 `needs-signature` 或 `experimental` |
| 非 Sandbox 强行启用 sandbox cheat | 禁止；避免影响 Campaign/Endless 结算 |
