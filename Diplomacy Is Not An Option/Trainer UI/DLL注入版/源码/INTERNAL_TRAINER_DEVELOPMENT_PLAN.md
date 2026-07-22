# Diplomacy Is Not An Option 内部修改器开发流程设计文档

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 基于当前外部修改器已经验证的特征、AOB 签名、资源路径和 GUI 状态模型，开发本游戏的 DLL 注入式内部修改器运行线。

**Architecture:** 内部版拆成注入器、注入 DLL 运行时、IPC 服务和 GUI 适配四层。DLL 在游戏进程内完成模块扫描、Hook 安装、资源状态解析和安全卸载；现有 Standalone GUI 作为外部控制面板，通过 IPC 与 DLL 通信，后续可再追加游戏内 Overlay。

**Tech Stack:** C++20 Native DLL / Injector、Win32 API、Named Pipe IPC、JSON 或固定二进制消息、现有 Python Standalone GUI 适配层；长期生产 GUI 仍按工作区规则迁移到 WinUI 3 + Windows App SDK Stable + .NET 10 LTS。

---

## 1. 当前外部修改器基线

外部修改器源码位于：

```text
D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\Standalone版\源码
```

内部版开发不重新发明功能定义，先复用并固化这些已经存在的能力：

| 外部组件 | 当前职责 | 内部版迁移方向 |
|---|---|---|
| `common/features.py` | `FeatureSpec`、AOB 签名、RVA hint、资源路径、Hook 名称 | 生成中立 manifest，再导出 C++ `FeatureSpec` 表 |
| `standalone/backend.py::OfflineResolver` | 读取 `lib_burst_generated.dll` 的 `.text`，离线解析签名 | DLL 内使用模块基址 + `.text` 范围做进程内解析 |
| `standalone/backend.py::ExternalTrainerBackend` | 附加进程、解析、远程分配 code cave、写 Hook、读写资源 | 拆成 Injector + DLL Runtime；DLL 内直接 `VirtualProtect` / `VirtualAlloc` |
| `common/x64.py` | rel32 jump、capture stub、instant research、force float/bool stub | 迁移为 C++ stub builder，并用字节级单元测试锁定输出 |
| `standalone/bridge_api.py` | HTTP `/definition`、`/status`、`/hook`、`/resource/read`、`/resource/write` | 替换为本地 Named Pipe IPC；保留语义字段 |
| `standalone/gui_model.py` | 进程、Hook、资源、日志的 UI 状态模型 | GUI 状态模型继续复用，只替换 backend adapter |

当前已确认的核心特征：

| 功能 | RVA hint | 说明 |
|---|---:|---|
| food / init | `0x26B149` | 初始化资源状态和食物路径 |
| wood | `0x1BE8C6` | 木材捕获 Hook |
| stone | `0x1BE9A3` | 石材捕获 Hook |
| iron | `0x26B069` | 铁捕获 Hook |
| soul | `CurrentSouls` ECS singleton；诊断偏移 `GameState.ResourceState +0x18` | 灵魂水晶，DLL 内部符号使用 `soul`；正式读写优先通过嵌入式 `DiplomacyTrainerManagedBridgeRuntimeV5.dll` 调用 Unity.Entities 单例，不再使用误命中的 `crystal` Burst 候选点 |
| coin | `CurrentMoney` ECS singleton；诊断偏移 `GameState.ResourceState +0x14` | 金币，正式读写优先通过嵌入式 `DiplomacyTrainerManagedBridgeRuntimeV5.dll` 调用 Unity.Entities 单例；`GameState.ResourceState` 和基础资源扫描只作为降级诊断路径 |
| research_read / research_instant | `0x6D9D1F` | 科技进度读取与瞬间研究 |

当前外部 GUI 只在侧边栏保留 `Overview / Features / Logs`。内部版应延续这个布局：资源和科技作为 `Features` 页内子模块，不在功能页常态显示模块基址；模块基址只进入诊断日志和调试状态。

## 1.1 SDK 拓展功能对接

SDK 拓展功能总路线统一记录在：

```text
D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\FEATURE_EXPANSION_ROADMAP.md
```

`SDK_EXPANSION_FEATURES` 当前包含 1~10 个候选功能，并通过 DLL manifest 的 `expansions` 字段导出。内部版开发时按以下边界接入：

| 范围 | 功能 | 内部注入处理 |
|---|---|---|
| 第一批 1~6 | 瞬间建筑、资源倍数获取、免费建筑/训练、研究速度倍率、资源容量上限、瞬间训练 | 先接入 `definition`/GUI 展示和状态门控；只有 CE/实机确认 AOB、原始字节和 anchor 后才允许进入 `hook.set` 或参数命令 |
| 第二批 7~9 | 军队/人口上限、食物消耗倍率、快速修理 | 作为 Phase 10 之后的增强项，复用倍率/进度类参数命令 |
| 第 10 项 | 友军无敌 | 默认 `internal-first`，外部修改器不优先实现；必须在 DLL 内根据实体、阵营、玩家建筑或单位归属过滤后再阻止扣血 |

内部注入版新增拓展功能时，禁止只改 GUI 开关。每个功能都必须同时补齐：manifest 字段、状态门控、签名验证、启用/禁用恢复测试、实机记录和文档状态更新。

## 2. 范围边界

内部版要交付的是本游戏的单机本地 DLL 注入式修改器，不依赖 Cheat Engine。

必须支持：

- 注入 `Diplomacy is Not an Option.exe` 后在游戏进程内解析 `lib_burst_generated.dll`。
- 启用、禁用并恢复资源捕获 Hook。
- 启用、禁用并恢复瞬间研究 Hook。
- 通过 ResourceState 解析食物、木材、石材、铁、金币、灵魂水晶的当前地址和值。
- 通过 IPC 接受 GUI 的读取、写入、Hook 切换和卸载命令。
- 卸载时恢复原始字节、释放 code cave、停止 IPC 线程、写入最终日志。

第一版不做：

- 在线/多人/反作弊规避。
- 自动静默注入未知进程。
- 对未确认版本强行套用 Hook。

## 3. 目标目录结构

内部版文件应落在本运行线，不散放到工作目录根部：

```text
Diplomacy Is Not An Option/
  Trainer UI/
    DLL注入版/
      源码/
        INTERNAL_TRAINER_DEVELOPMENT_PLAN.md
        README.md
        native/
          DiplomacyTrainerDll/
            CMakeLists.txt
            include/
            src/
            tests/
          DiplomacyTrainerInjector/
            CMakeLists.txt
            include/
            src/
            tests/
        ipc/
          protocol.schema.json
          examples/
        tests/
          fixtures/
          integration/
      构建产物/
        DiplomacyTrainer.dll
        DiplomacyTrainer.exe
        manifest/
        logs/
```

共享输入仍来自：

```text
Diplomacy Is Not An Option/
  Trainer UI/
    Standalone版/
      源码/
        src/dino_trainer/common/
        src/dino_trainer/localization/
        src/dino_trainer/manifests/
```

## 4. 总体架构

### 4.1 注入器

注入器是独立 exe，负责用户显式启动的注入流程：

- 查找或接收目标 PID。
- 校验进程名为本游戏进程。
- 校验目标进程架构为 x64。
- 将 `DiplomacyTrainer.dll` 注入目标进程。
- 等待 DLL 创建 IPC 管道。
- 将 IPC 端点返回给 GUI 或写入本地状态文件。

注入器不负责功能 Hook 逻辑。Hook、资源解析、资源写入都留在 DLL 内部。

### 4.2 注入 DLL Runtime

DLL Runtime 在游戏进程内维护这些模块：

| 模块 | 职责 |
|---|---|
| `RuntimeController` | DLL 生命周期、初始化线程、卸载协调 |
| `ModuleResolver` | 定位 `lib_burst_generated.dll`，读取 `.text` 范围和模块版本信息 |
| `PatternResolver` | 解析 AOB 签名，校验原始字节，选择候选 RVA |
| `HookManager` | 安装/恢复 rel32 jump，管理 code cave 和原始字节 |
| `StubBuilder` | 生成 capture / instant research / force float / force bool stub |
| `ResourceState` | `soul`/`coin` 优先通过托管桥读写 ECS `CurrentSouls` / `CurrentMoney`；Mono `GameState.ResourceState`、捕获寄存器和结构偏移扫描仅作为降级诊断路径 |
| `FeatureRegistry` | 暴露功能定义、状态、风险等级和可用性 |
| `IpcServer` | Named Pipe 服务，接收 GUI 命令并返回 JSON |
| `Logger` | 环形内存日志 + 文件日志，供 GUI 拉取 |

### 4.3 GUI 控制面板

第一版 GUI 继续使用现有 Standalone 控制面板，只新增 backend adapter：

| Adapter | 用途 |
|---|---|
| `external` | 当前 Python Win32 远程内存后端 |
| `dll-ipc` | 连接已注入 DLL 的 Named Pipe |

GUI 页面不需要显示基址。`moduleBase`、目标地址、code cave 地址只作为日志、诊断导出和测试断言字段。

### 4.4 游戏内 Overlay

Overlay 复用 DLL Runtime 的状态快照和 IPC action handler，不引入 Unity/C# 运行依赖。注入成功后正常一键路径会自动 `overlay.show`，用户可用 `F10` 显示或隐藏。

Phase 10 已实现 Native Win32 GDI 交互式 Overlay：顶部状态栏显示 PID、Pipe、模块、签名和资源状态；主体提供资源数值输入/Apply、`research_instant` 开关和自动 Hook 状态。窗口移除了 `WS_EX_TRANSPARENT` / `WS_EX_NOACTIVATE`，避免点击穿透；绘制使用双缓冲和较低刷新频率，游戏最小化时会同步隐藏。

## 5. IPC 协议设计

第一版推荐 Named Pipe：

```text
\\.\pipe\DiplomacyTrainerDll.<pid>
```

消息使用 UTF-8 JSON line，每条请求一行，每条响应一行。这样 GUI、测试脚本和未来 WinUI 客户端都能复用。

### 5.1 请求格式

```json
{
  "id": "request-001",
  "command": "status",
  "payload": {}
}
```

### 5.2 响应格式

```json
{
  "id": "request-001",
  "ok": true,
  "payload": {
    "runtime": "dll",
    "pid": 1234
  },
  "error": null
}
```

### 5.3 命令清单

| 命令 | 输入 | 输出 | 说明 |
|---|---|---|---|
| `health` | `{}` | runtime、pid、version | GUI 连接探测 |
| `definition` | `{}` | process、hooks、resources、localizationKeys | 对齐外部版 `/definition` |
| `status` | `{}` | loaded、module、resolved、active、resourceStateReady | 对齐外部版 `/status`，基址字段仅诊断使用 |
| `resolve` | `{ "features": ["init", "wood"] }` | resolved map | 手动触发解析 |
| `hook.set` | `{ "name": "wood", "enabled": true }` / `{ "name": "research_instant", "enabled": true }` | active map | 开关 Hook；DLL 注入成功后自动启用 `init` / `wood` / `stone` / `iron` 捕获 Hook，`research_instant` 可通过 `hook.set` 启用 |
| `resource.read` | `{ "name": "wood" }` | name、address、source、value | 读取资源；`soul`/`coin` 优先返回 `managed_bridge`，`source` 也用于诊断 `capture`、`mono_static` 或扫描降级来源 |
| `resource.write` | `{ "name": "wood", "value": 9999 }` | name、address、source、value、retained | 写资源；`retained=false` 表示游戏状态在写后短时间内覆盖了该值 |
| `logs.tail` | `{ "after": 0 }` | entries、next | 拉取日志 |
| `overlay.status` | `{}` | running、visible、hotkey、mode、snapshot | 获取 Phase 10 交互式 Overlay 状态 |
| `overlay.show` | `{}` | running、visible、hotkey、mode、snapshot | 显示 Overlay |
| `overlay.hide` | `{}` | running、visible、hotkey、mode、snapshot | 隐藏 Overlay |
| `overlay.toggle` | `{}` | running、visible、hotkey、mode、snapshot | 切换 Overlay 显示状态 |
| `shutdown` | `{ "restore": true }` | restored、active | 恢复 Hook 并停止 Runtime |

错误响应必须包含稳定错误码：

| 错误码 | 场景 |
|---|---|
| `module_not_loaded` | `lib_burst_generated.dll` 未加载 |
| `signature_not_found` | AOB 未匹配 |
| `signature_ambiguous` | 候选过多且没有候选序号 |
| `original_bytes_mismatch` | 目标字节不是预期原始字节 |
| `hook_not_active` | 读取依赖的 Hook 未激活 |
| `resource_state_unresolved` | ResourceState 尚未建立 |
| `phase_gate_locked` | 当前 Phase 未解锁该 Hook |
| `write_rejected` | 写入值越界或写入保护失败 |
| `version_unsupported` | 游戏版本或模块校验不匹配 |

## 6. 外部版到内部版迁移表

| 外部实现 | 内部实现 | 迁移注意点 |
|---|---|---|
| `FeatureSpec` dataclass | `struct FeatureSpec` + manifest 生成 | 字段名保持一致，避免 GUI 和测试重复映射 |
| `OfflineResolver(dll_path)` | `PatternResolver(moduleBase, textRange)` | 从磁盘 PE 扫描改为进程内模块内存扫描 |
| `WinProcess.read/write/protect` | 当前进程直接读写 + `VirtualProtect` | 仍要校验原始字节后再写 |
| `WinProcess.alloc_near(target)` | `VirtualAlloc2` 或近距离内存搜索 | rel32 jump 需要 code cave 在 ±2GB |
| `patch_jump` | C++ `EncodeRel32Jump` / `BuildPatchJump` | 保持 `overwrite_len >= 5` 检查 |
| `build_capture_stub` | C++ `BuildCaptureStub` | 保存寄存器槽位地址供 ResourceState 使用 |
| `build_instant_research_stub` | C++ `BuildInstantResearchStub` | 字节输出必须和 Python 测试一致 |
| `bridge_api.py` HTTP | Named Pipe IPC | 保留命令语义，减少 GUI 改动 |
| `TrainerGuiModel` | 继续复用 | 只替换 backend adapter |
| `read_resource/write_resource` | DLL 内 ResourceService | 内部地址不常态暴露到功能页 |

## 7. 增量开发表

内部版按可验证增量推进。每个 Phase 都必须能独立产出可运行或可测试结果；未通过 Gate 前不进入下一阶段。实机阶段遵循“先只读、后 Hook、最后写入”的顺序。

| Phase | 名称 | 范围 | 主要交付物 | 验收 Gate |
|---|---|---|---|---|
| Phase 0 | 基线冻结 | 固化外部版功能定义、IPC 命令语义、目录结构和测试基线 | `INTERNAL_TRAINER_DEVELOPMENT_PLAN.md`、IPC schema 草案、feature manifest 导出方案 | 文档明确复用外部版 `FeatureSpec`、资源路径、Hook 列表；确认不在功能页显示基址 |
| Phase 1 | 可编译空壳 | 建立 C++20 DLL、Injector、CMake 构建和测试宿主 | 空 DLL、空 Injector、Runtime 生命周期日志、构建脚本雏形 | DLL 可被测试宿主加载/卸载；Injector 能校验 PID 并返回结构化错误 |
| Phase 2 | IPC 闭环 | DLL 内启动 Named Pipe，GUI 或测试客户端能连通 | `health`、`definition`、`status`、`logs.tail` 命令 | 不注入 Hook 的情况下，GUI/test client 可稳定获取状态和日志 |
| Phase 3 | 签名解析等价 | 将外部 `OfflineResolver` 迁移为进程内 `PatternResolver` | ModuleResolver、PatternResolver、feature manifest 到 C++ 表 | 对 fixture 或磁盘 DLL 的解析结果与外部版 RVA 基线一致；原始字节不匹配会拒绝 |
| Phase 4 | Hook 基础设施 | 迁移 x64 stub 和 HookManager，先在测试宿主验证 | StubBuilder、HookManager、code cave 分配、恢复逻辑 | rel32/stub 字节测试通过；测试宿主中启用/禁用 Hook 后原始字节可恢复 |
| Phase 5 | 实机只读注入 | 对真实游戏进程做只读连接和解析，不改游戏代码 | 实机 `resolve`、`status`、日志导出 | 能定位 `lib_burst_generated.dll` 并解析已确认 Hook；不写 target bytes |
| Phase 6 | 资源捕获 Hook | 实机逐个启用 `init`、`wood`、`stone`、`iron` 捕获 Hook | ResourceState、ResourceService、资源读取 | 六类资源可读取；关闭 Hook 后目标字节恢复；`soul`/`coin` 依赖 ResourceState 的错误可解释 |
| Phase 7 | 功能写入闭环 | 接入资源写入和 `research_instant`，保留范围门控与安全限制 | `resource.write`、`hook.set research_instant`、写入审计日志 | 资源值和研究功能可验证；shutdown 后全部恢复 |
| Phase 8 | UI 对接契约 | DLL 注入版冻结 `dll-ipc` Named Pipe 协议，供外部 GUI 或脚本连接 | `definition`、`status`、`hook.set`、`resource.read/write`、错误码 | DLL 发布包不修改 Standalone 源码；外部 GUI 只按协议接入；基址只进入日志/诊断 |
| Phase 9 | 打包发布 | 生成 DLL 注入版发布目录和验证报告 | 用户包：`DiplomacyTrainer.dll`、`DiplomacyTrainer.exe`；dev/report 产物：manifest、schema、coverage、verification matrix | 构建产物只进入 `DLL注入版\构建产物`；managed bridge V5 嵌入主 DLL 并展开到 LocalAppData；发布包按 `release\vX.Y.Z` 分离，可从空目录一键启动注入流程 |
| Phase 10 | 后续增强 | 扩展建造/训练/速度、Overlay、WinUI 生产迁移 | 新 Hook、Native GDI 交互式 Overlay、WinUI backend | 交互式 Overlay 已验证并支持缩放、字体随窗口大小自适应、扩大 Log 区；不影响 Phase 9 稳定包；每个写入型增强功能有签名验证和回滚测试 |

### Phase 依赖关系

```text
Phase 0
  -> Phase 1
  -> Phase 2
  -> Phase 3
  -> Phase 4
  -> Phase 5
  -> Phase 6
  -> Phase 7
  -> Phase 8
  -> Phase 9
  -> Phase 10
```

Phase 5 之前禁止对真实游戏进程写入 Hook。Phase 7 之前禁止对真实游戏资源写入数值。Phase 10 不进入第一版发布必需范围。

### Phase 与 Task 对照

| Phase | 对应 Task | 说明 |
|---|---|---|
| Phase 0 | Task 1 | 冻结功能定义、manifest、IPC schema |
| Phase 1 | Task 2、Task 3、Task 8 的构建骨架部分 | 建立 DLL、Injector 和基础构建 |
| Phase 2 | Task 7 的 DLL IPC 基础命令 | 先只做 IPC，不做 Hook |
| Phase 3 | Task 4 | 进程内模块解析和签名解析 |
| Phase 4 | Task 5 | Hook 与 Stub 迁移，限定测试宿主 |
| Phase 5 | Task 9 的只读实机验证 | 真实游戏只读解析 |
| Phase 6 | Task 6、Task 9 的 Hook 实机验证 | 资源捕获和 ResourceState |
| Phase 7 | Task 6、Task 7、Task 9 的写入验证 | 资源写入和瞬间研究 |
| Phase 8 | Task 7 的 DLL IPC 对接契约 | 冻结 DLL 端协议；GUI 实现不进入 DLL 发布包 |
| Phase 9 | Task 8、Task 9 | 打包、覆盖率、发布验证 |
| Phase 10 | 版本增强项 | 第一版之后再排期 |

### Phase 里程碑命名

| 里程碑 | 完成 Phase | 可交付状态 |
|---|---:|---|
| M0 Design Ready | Phase 0 | 可进入工程实施 |
| M1 Runtime Skeleton | Phase 1 | DLL / Injector 可编译，可做空生命周期测试 |
| M2 IPC Ready | Phase 2 | GUI/test client 可连 Runtime |
| M3 Resolver Parity | Phase 3 | 解析结果与外部版一致 |
| M4 Hook Harness Ready | Phase 4 | Hook 基础设施在测试宿主可回滚 |
| M5 Read-only Live Ready | Phase 5 | 真实游戏只读验证通过 |
| M6 Resource Read Ready | Phase 6 | 资源读取闭环 |
| M7 Write Feature Ready | Phase 7 | 资源写入和科技 Hook 闭环 |
| M8 IPC Contract Ready | Phase 8 | DLL 后端协议可供 GUI 或脚本对接 |
| M9 Release Candidate | Phase 9 | 可打包交付 exe + dll 两文件用户包 |
| M10 Interactive Overlay + Hotkeys | Phase 10 | DLL 内置 F10 Native GDI 交互式 Overlay、滚动/拖拽缩放和可配置快捷键 |

## 8. 开发流程

### Task 1: 冻结外部功能定义

**Files:**

- Modify: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\Standalone版\源码\src\dino_trainer\common\features.py`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\ipc\protocol.schema.json`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\include\FeatureSpec.hpp`

- [x] 导出中立 manifest，包含 `name`、`kind`、`rva_hint`、`original`、`signature`、`anchor_offset`、`overwrite_len`、`candidate_index`、`capture_registers`、`patch_float`、`patch_bool`。
- [x] 为 manifest 添加 Python 测试，验证当前 `CONFIRMED_SIGNATURE_NAMES` 都能序列化。
- [x] 生成 C++ `FeatureSpec` 表或 header，不手工复制签名，减少漂移。
- [x] 验证 `wood`、`stone`、`iron`、`init`、`research_instant` 仍在 GUI 可开关 Hook 列表中。

Acceptance:

- `definition` 输出和当前外部 bridge 的字段语义一致。
- Python feature tests 通过。
- C++ header 生成结果可被格式化和编译。

### Task 2: 建立 C++20 DLL 骨架

**Files:**

- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\CMakeLists.txt`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\src\dllmain.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\src\RuntimeController.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\include\RuntimeController.hpp`

- [x] `DllMain` 只做最小工作：保存 `HMODULE`，创建初始化线程，返回。
- [x] 初始化线程创建 `RuntimeController`，启动日志和 IPC。
- [x] 支持 `shutdown` 命令触发恢复与 `FreeLibraryAndExitThread`。
- [x] 所有 Win32 错误转为稳定错误码和日志。

Acceptance:

- DLL 能被测试宿主加载和卸载。
- 空 Runtime 不崩溃，不安装任何 Hook。
- 日志包含 `runtime_started`、`ipc_started`、`runtime_stopped`。

### Task 3: 建立注入器

**Files:**

- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerInjector\CMakeLists.txt`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerInjector\src\main.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerInjector\src\Injector.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerInjector\include\Injector.hpp`

- [x] 支持 `--pid` 和默认按进程名查找。
- [x] 注入前校验进程名、架构、DLL 路径存在。
- [x] 注入后等待 `\\.\pipe\DiplomacyTrainerDll.<pid>` 可连接。
- [x] 将注入结果打印为一行 JSON，便于 GUI 读取。

Acceptance:

- 对错误 PID 返回非零退出码和 JSON 错误。
- 对测试宿主进程可完成注入并连接 IPC。

### Task 4: 进程内模块解析和签名解析

**Files:**

- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\src\ModuleResolver.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\src\PatternResolver.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\tests\PatternResolverTests.cpp`

- [x] 枚举当前进程模块并定位 `lib_burst_generated.dll`。
- [x] 读取 PE header，定位 `.text` section 的 RVA、VA、size。
- [x] 解析 AOB 字符串，支持 `??` wildcard。
- [x] 实现 `anchor_offset`、`candidate_index`、`rva_hint` 最近匹配选择。
- [x] 对命中的 RVA 校验 `original` 字节。

Acceptance:

- 使用外部版 fixtures 时，food、wood、stone、iron、research 的 RVA 与基线一致；DLL 版 `soul`/`coin` 使用 ResourceState 偏移，不再暴露旧 `crystal`/`coin` 宽签名 Hook。
- 原始字节不匹配时返回 `original_bytes_mismatch`，不安装 Hook。

### Task 5: Hook 与 Stub 迁移

**Files:**

- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\src\StubBuilder.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\src\HookManager.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\tests\StubBuilderTests.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\tests\HookManagerTests.cpp`

- [x] 迁移 `encode_rel32_jmp` 和 `patch_jump`，覆盖 rel32 边界测试。
- [x] 迁移 `capture` stub，记录寄存器槽位地址。
- [x] 迁移 `instant_research` stub。
- [x] 迁移 `force_xmm0_float` 和 `force_bool` stub，作为后续 build/train/speed 扩展保留。
- [x] `HookManager::Enable` 在写入前再次校验原始字节。
- [x] 写 Hook 时暂停其他线程或使用受控 patch 窗口，写完恢复保护属性并刷新指令缓存。
- [x] `HookManager::Disable` 必须恢复原始字节并释放 code cave。

Acceptance:

- Stub 字节级测试与 Python `common/x64.py` 输出一致。
- 重复启用 Hook 幂等，重复禁用 Hook 幂等。
- 模拟目标字节被改动时拒绝写入。

### Task 6: ResourceState 解析和资源服务

**Files:**

- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\src\ResourceState.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\src\ResourceService.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\tests\ResourceStateTests.cpp`

- [ ] 先通过 `init`、`wood`、`stone`、`iron` 捕获寄存器槽位建立已知资源地址。
- [x] 根据 `RESOURCE_STATE_OFFSETS` 推导统一 ResourceState 基址；DLL 将 Mono 静态 `GameState.ResourceState` 保留为缓存诊断路径，扫描候选只作为降级路径。
- [x] 对 `soul` 和 `coin` 使用嵌入式 `DiplomacyTrainerManagedBridgeRuntimeV5.dll` 读写 ECS `CurrentSouls` / `CurrentMoney`；ResourceState 偏移 `soul = +0x18`、`coin = +0x14` 只用于诊断回落。
- [ ] 写入资源前校验地址可写、值范围为非负 32-bit 整数。
- [ ] 写入日志记录资源名和值，不在普通 UI 返回裸地址。

Acceptance:

- 六类资源都能通过 `resource.read` 返回值。
- 未建立 ResourceState 前读取 `soul`/`coin` 返回 `resource_state_unresolved`。
- 资源写入入口为 `resource.write` 命令和 Overlay Apply。

### Task 7: IPC Server 与 GUI Adapter

**Files:**

- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\native\DiplomacyTrainerDll\src\IpcServer.cpp`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\ipc\examples\status.request.json`
- Modify: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\Standalone版\源码\src\dino_trainer\standalone\backend.py`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\Standalone版\源码\src\dino_trainer\standalone\dll_ipc_backend.py`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\Standalone版\源码\tests\test_dll_ipc_backend.py`

- [x] DLL 端实现 `health`、`definition`、`status`、`hook.set`、`resource.read`、`resource.write`、`logs.tail`、`shutdown`。
- [x] DLL IPC envelope 固定为 UTF-8 JSON line，返回 `ok`、`payload`、`error`，便于 GUI 或脚本统一处理。
- [x] `definition` 与 `status` 输出包含 hooks、resources、resolved、active map，外部 UI 可在同一功能页承载资源与科技子模块。
- [x] DLL 发布包不要求修改 Standalone 源码；GUI adapter 属于外部运行线的独立接入工作。
- [x] 基址、目标地址、code cave 地址只进入日志详情和诊断导出，不作为功能页常规字段。

Acceptance:

- 现有 GUI 可在 mock pipe 下显示 definition、status、hook 状态和资源值。
- 现有 GUI model 测试保持通过。
- IPC 错误会显示为日志，不导致 GUI 崩溃。

### Task 8: 打包和构建产物

**Files:**

- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\CMakePresets.json`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\scripts\build-release.ps1`
- Modify: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\README.md`

- [x] Release 构建输出 `DiplomacyTrainer.dll` 和包内一键启动 `DiplomacyTrainer.exe`。
- [x] 复制 manifest、IPC schema、README 到 `构建产物\manifest`。
- [x] 日志默认输出到 `构建产物\logs` 或用户显式选择目录。
- [x] 构建脚本只处理 DLL 注入版目录，不覆盖 Standalone 构建产物。
- [x] Release 包按版本号输出到 `构建产物\release\vX.Y.Z`，zip 使用 `DiplomacyTrainerDll-vX.Y.Z.zip`。

Acceptance:

- 构建产物目录包含单个启动 exe、dll、schema、manifest、README。
- 清理构建不会删除源码和 Standalone 产物。

### Task 9: 分阶段验证

**Files:**

- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\tests\integration\verification_matrix.md`
- Create: `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\源码\tests\fixtures\README.md`

- [x] 离线签名测试：`diplomacy_resolver_tests` 覆盖 AOB、RVA 选择和原始字节拒绝；第三方游戏 fixture DLL 不入仓，策略见 `tests/fixtures/README.md`。
- [x] 测试宿主进程：注入空宿主，验证 Runtime 生命周期、IPC、卸载。
- [x] 只读实机验证：启动游戏后只运行 `health`、`definition`、`resolve`、`status`、`logs.tail`、`shutdown`。记录：`tests/integration/records/readonly-live-20260709-143248.json`。
- [x] Hook 实机验证：逐个启用 `init`、`wood`、`stone`、`iron` capture hooks，确认 `food`、`wood`、`stone`、`iron` 可读取，并在 shutdown 后恢复。记录：`tests/integration/records/resource-hooks-live-20260709-152332.json`。
- [x] 资源写入验证：每次只写一个资源，记录游戏内值变化和恢复路径。记录：`tests/integration/records/write-features-live-20260709-162304.json`。
- [x] 崩溃恢复验证：Hook 开启后执行 shutdown，确认原始字节恢复。覆盖于 Phase 6/7 实机记录和 `diplomacy_runtime_smoke`。

Acceptance:

- 每个阶段都有日志和截图或文本记录。
- 未通过前不进入下一阶段。
- 任何 `original_bytes_mismatch` 或 `version_unsupported` 都阻止写入。

## 9. 测试与覆盖率要求

内部版第一阶段的测试目标不是追求 UI 截图数量，而是锁定高风险边界：

| 层级 | 测试类型 | 覆盖重点 | 最低目标 |
|---|---|---|---|
| Manifest | Python unit tests | feature 字段、IPC definition、资源路径 | 行覆盖率 85% |
| StubBuilder | C++ unit tests | rel32、capture slot、float/bool stub 字节输出 | 分支覆盖主要错误路径 |
| PatternResolver | C++ unit tests | wildcard、candidate、original bytes mismatch | 每个错误码至少 1 例 |
| HookManager | C++ unit tests + host integration | 幂等、恢复、保护属性、异常回滚 | 每个 Hook kind 至少 1 例 |
| IPC | C++ integration + Python adapter tests | 命令、错误码、断线重连 | 所有命令有成功和失败路径 |
| GUI Adapter | pytest | backend 切换、错误显示、Features 子模块 | 保持现有 GUI model 测试通过 |

覆盖率报告应保存到：

```text
D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版\构建产物\coverage
```

## 10. 安全和回滚规则

- 每个 Hook 记录 `target_address`、`original_bytes`、`patch_bytes`、`cave_address`、`enabled_at`。
- 启用 Hook 前必须重新读取目标字节并比较 `original_bytes`。
- 写入 Hook 时暂停其他线程或使用明确的受控 patch 窗口，写完调用 `FlushInstructionCache`。
- 禁用 Hook 时先恢复原始字节，再释放 code cave。
- DLL 卸载时必须遍历全部 active hooks；单个 Hook 恢复失败时继续恢复其他 Hook，并记录错误。
- 未确认版本只允许 `health`、`definition`、`status` 和日志命令，不允许 Hook 和写资源。
- 日志不记录完整用户路径以外的敏感环境信息，不记录无关进程列表。

## 11. 版本和发布判定

第一版内部 DLL 注入版可发布的条件：

- `DiplomacyTrainer.exe` 能一键注入本游戏进程并连接 IPC。
- DLL 能解析 `lib_burst_generated.dll` 并返回已确认 Hook 的 resolved 状态。
- `init`、`wood`、`stone`、`iron`、`research_instant` 可启用和禁用。
- 六类资源可读取，已建立 ResourceState 后可写入。
- GUI 能通过 `dll-ipc` backend 控制同一组功能。
- `shutdown` 后再次读取目标字节，与 `FeatureSpec.original` 一致。
- DLL 注入版构建产物只放入 `DLL注入版\构建产物`。

第二版增强项：

- `instant_build`、`instant_train`、`free_build_train`、`citizen_move_speed` 的实机签名确认与 UI 暴露。
- 游戏内 Overlay 后续视觉/交互细节继续打磨；Native GDI 交互式面板已在 Phase 10 落地。
- WinUI 3 生产 GUI backend 接入。
- 自动生成 release notes 和验证报告。
