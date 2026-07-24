# DNO Standalone 框架采用与迁移决策

**状态：** 未来目标设计已冻结，当前不实施
**适用范围：** `Diplomacy Is Not An Option`（DNO）Standalone 运行线、其随包 Native Runtime 和 DNO Adapter
**不在范围内：** DLL 注入版既有业务功能重写、授权签发端、私钥、激活文件、卡密及卖家侧目录或流程

> 本文档冻结的是 Unified Trainer Framework 可用后的目标边界，不是当前已完成的工程实现，也不是当前默认发行路径。BUG 发生前 DNO 的主维护线是 `DLL注入版`；Standalone 当时才刚开始重构为“注入 Runtime + 外部 GUI”。在 Framework 达到可用程度前，不启动新的 WinUI 生产迁移，不替换既有 DNO 回滚基线。

## 1. 决策摘要

Framework 可用后，DNO 的生产 Standalone 目标采用统一 Standalone GUI Framework，前端技术栈为 **WinUI 3 + Windows App SDK Stable + .NET 10 LTS + C# / XAML / MVVM**。涉及目标进程、内存、注入和 Named Pipe 的本地能力由 **C++20 Native Runtime** 承担，C# 仅经受控 P/Invoke / IPC 边界调用。

Runtime 内置于本 DNO 仓库，拥有自己的 CMake 工程，但不是独立 Git 仓库，也不从其他项目复制或引用 DLL 开发目录。DNO Adapter 是 Framework 与 DNO Runtime 之间的产品声明层：它声明产品 ID、套餐、功能到套餐的映射、DNO 文案和能力要求；它不持有签发逻辑、私钥或完整授权材料。

Standalone 的发行包必须自包含所需的 GUI、Adapter、Injector、Runtime DLL、必要运行时依赖与资源。运行中的 Standalone 只从自身发行目录解析这些组件，**禁止默认或回退到 `DLL注入版/构建产物`、源码树或任何外部开发目录**。

现有 Python + Qt Standalone 和 DLL-IPC 接入保留为历史兼容、行为参考和回滚基线；在 Framework 可用并通过完整验收前，不把它们替换为新的生产入口。本决策不删除该基线。

当前 DNO 协议继续使用既有 `sponsor.status` / `sponsor.activate` 命令。未来 Framework 的 `authorization.*` 仅作为跨游戏统一协议方向，不属于本轮实现或当前兼容契约。

## 2. 已核对的现状

| 事实 | 结论 | 迁移影响 |
|---|---|---|
| DNO 当前主运行线为 C++20 DLL、独立 Injector、每进程 Named Pipe IPC | Runtime 的游戏侧能力已有可验证实现 | 新 Runtime 先适配既有语义，不重新设计游戏功能 |
| 既有协议是 UTF-8 JSON line，管道前缀为 `\\.\pipe\DiplomacyTrainerDll.<pid>` | 存在可复用的传输基础 | 保持 JSONL 请求/响应包络兼容，新增版本协商命令 |
| Python Standalone 已能启动 Injector、连接 IPC，并调用 `definition`、`status`、资源与 Hook 命令 | UI 与运行时分离已开始形成 | 新 UI 改为 Adapter 驱动，避免继续绑定 Python 后端的发布目录假设 |
| 当前协议已有 `sponsor.status` / `sponsor.activate` | DNO 当前授权协议基线 | Framework 后续可提出 `authorization.*` 统一抽象，但本轮不改名、不迁移 |
| DNO DLL 发布包目前由其构建脚本产生独立的 exe/dll | 已可作为最小绿色分发参考 | 新 Standalone 将 Runtime 产物复制进自身 staging，而非引用其开发构建输出 |
| 本仓库 `origin` 为 DNO 的 GitHub 仓库 | 远端归属正确 | 后续只在此仓库的正确 `origin` 上管理，不推送到 `UnifromCheat_REPO` |

## 3. 目标架构与所有权

```text
DNO Standalone 绿色包
  DnoStandalone.exe                         WinUI 3 Framework host
  adapters/
    Dno.Adapter.dll                          产品 ID、套餐、功能与本地化声明
  runtime/
    DnoRuntimeInjector.exe                   同包 Injector
    DnoRuntime.dll                           注入到游戏进程的 Native Runtime
    runtime-manifest.json                    可公开的版本、哈希、协议元数据
  assets/
    zh-CN.json / en-US.json                  Framework 与 Adapter 所需资源
  logs/                                      首次运行时创建；不随包预置用户数据
```

仓库内目标源码结构如下；名称可在建立项目时按现有目录命名规范微调，但所有权不得改变：

```text
Trainer UI/
  Standalone版/
    源码/
      src/
        Dno.Standalone/                      WinUI host、MVVM、Framework 集成
        Dno.Adapter/                          DNO 产品声明，不含签发器或秘密
        native/
          DnoRuntime/                         自己的 CMake 工程和 C++20 Runtime
          DnoRuntimeInjector/                 自己的 CMake 目标
      docs/
  DLL注入版/
    源码/                                    既有运行线；迁移期只作为兼容与行为参考
```

### 3.1 Framework 的职责

Framework 统一提供：

- WinUI 3 shell、导航、主题、日志、错误呈现、连接生命周期和双语 UI 基础设施。
- 赞助 Tab、套餐呈现、未授权状态、授权输入交互和授权刷新动作。
- 功能可见性、禁用状态、理由文案和套餐升级引导的通用控件模型。
- `runtime.hello` 首次连接、协议版本选择、capability 协商和不兼容提示。
- 面向 Adapter 的稳定接口，例如产品描述、功能清单、文案资源和命令绑定。

Framework 不负责：DNO AOB/Hook、游戏内状态、DNO 产品策略的硬编码、授权签发、私钥管理或产品专属验证算法。

### 3.2 DNO Adapter 的职责

DNO Adapter 声明且只声明：

- 稳定产品 ID，例如 `DiplomacyTrainerStandalone`；最终字符串须在实现开始前与发行端产品注册表核对一次。
- 套餐 ID、显示顺序、双语名称/描述，以及每项功能所需的最低套餐。
- 功能 ID 到 Runtime capability / command 的映射、参数元数据和 UI 分组。
- DNO 目标进程识别、兼容的 Runtime 协议范围、发行包内相对路径约定。
- 可公开的激活输入约束和用户可见错误文本。

Adapter 不读取、保存或记录完整授权码；它把用户输入交给 Runtime 的验证命令，并只消费脱敏结果。Adapter 不得从 DLL 注入版源码树或构建产物目录加载二进制。

### 3.3 DNO Native Runtime 的职责

Runtime 在 DNO 仓库的 `Standalone版/源码/native/` 内维护，作为 CMake 工程构建：

- 启动/连接目标进程、执行受控注入、维护游戏进程内 IPC 服务和恢复生命周期。
- 暴露按版本化协议定义的命令、能力、功能状态和可恢复错误。
- 在本地验证授权输入，并只返回 UI 所需的脱敏授权状态。
- 在进程退出、显式 `shutdown`、连接中断或失败时恢复已修改的状态。

Runtime 不暴露私钥、完整卡密、原始激活文件内容、卖家/管理链、验证中间材料或可导出机器标识。它不向 Framework 暴露未获授权功能的可执行命令路径。

## 4. Runtime 与 DLL IPC 契约

### 4.1 传输和通用包络

继续使用本地每进程 Named Pipe 和 UTF-8 JSONL：一条请求对应一条响应，每次连接只处理一个请求。管道名称、启动参数和 IPC 超时由 Runtime 通过 Injector 结果及 `runtime.hello` 返回，客户端不得只靠硬编码猜测。

所有请求与响应保持稳定包络：

```json
{"id":"opaque-request-id","command":"runtime.hello","payload":{}}
```

```json
{"id":"opaque-request-id","ok":true,"payload":{},"error":null}
```

错误对象沿用 `code`、`message` 的公开结构，并新增协议相关的稳定错误码：`protocol_unsupported`、`capability_unavailable`、`feature_not_entitled`、`runtime_not_ready`。现有业务错误码保持兼容，避免 UI 以字符串匹配实现逻辑。

### 4.2 首次连接：`runtime.hello`

连接流程固定为：启动 Injector -> 获取 PID/pipe -> 调用 `runtime.hello` -> 校验协议 -> 读取 capability -> 读取产品定义/授权状态 -> 渲染 UI。`definition`、`status` 或功能命令不得代替 hello。

`runtime.hello` 请求包含：

- `client.protocolMin` / `client.protocolMax`：Framework 支持的协议闭区间。
- `client.frameworkVersion`：仅用于兼容诊断。
- `client.locale`：`zh-CN` 或 `en-US`。
- `client.requestedCapabilities`：可选的能力名数组，用于最小协商。

成功响应至少包含：

- `protocol.selected`、`protocol.min`、`protocol.max`。
- `runtime.id`、`runtime.version`、`runtime.build`、`runtime.packageMode`。
- `process.pid`、`process.name`、`connection.pipe`。
- `capabilities`：能力 ID、状态、可用原因或不可用原因；不得把授权判断仅编码为 UI 文案。
- `authorization`：第 5 节定义的脱敏状态。

客户端只在 `selected` 落入自己声明的区间、必要 capability 已协商且 Runtime 已 ready 时进入可操作状态。否则只显示连接/兼容诊断和安全退出入口，不尝试调用旧命令绕过协商。

### 4.3 命令分层和兼容策略

| 层级 | 示例 | 规则 |
|---|---|---|
| 会话 | `runtime.hello`、`health`、`shutdown` | 所有客户端必需；协议选择先于其他命令 |
| 描述 | `definition`、`status`、`logs.tail` | 只返回公开产品/运行时/功能状态，不返回授权材料 |
| 受控功能 | `resource.read`、`feature.param.set`、`unit.set` | 每项在 Runtime 内再次做 capability、套餐和运行时状态检查 |
| 授权 | `authorization.status`、`authorization.activate` | 新命名；迁移期可兼容映射旧 `sponsor.*`，但新 UI 只用新命令 |

现有 `sponsor.status` / `sponsor.activate` 继续作为 DNO 当前协议基线。未来若 Framework 统一授权协议，必须另行冻结兼容窗口、映射规则和删除版本；本轮不实现 `authorization.*`，也不在 UI 内维护两套业务逻辑。

### 4.4 Capability 与功能门控

Runtime capability 是事实来源，Adapter 是产品意图来源：

1. Adapter 声明某功能的 ID、最小套餐、命令和 UI 位置。
2. `runtime.hello` 返回当前 Runtime 是否支持该功能及其当前可用性。
3. Framework 将两者取交集，生成 UI 状态。
4. Runtime 对每条受控命令再次验证，拒绝未经授权或不可用的调用。

当未授权时，功能在 UI 中保持可见但禁用，显示 Adapter 的双语功能说明和通用升级入口；不得发送试探性写入/Hook 命令。对用户已授权但 Runtime 未支持或游戏状态未就绪的情况，显示不同的状态与原因，避免把兼容性错误误报成授权失败。

## 5. 授权边界与套餐模型

### 5.1 统一模型

授权以套餐为单位，功能只能通过 Adapter 的“功能 -> 最低套餐”映射获得访问权。Key 不承载 UI 需要解释的业务类别，只具有两种生命周期语义：

- `perpetual`：永久有效。
- `time-limited`：有明确、可显示的到期时间。

套餐 ID、生命周期和功能 entitlement 由 Runtime 验证后计算。Framework 和 Adapter 不自行推断、拼接或提升 entitlement。

### 5.2 脱敏授权状态

`authorization.status` 和 `runtime.hello.authorization` 最多返回：

```json
{
  "state":"active",
  "planIds":["dno.advanced"],
  "lifecycle":"perpetual",
  "expiresAtUtc":null,
  "featureEntitlements":{"unit_editor":true,"resource_tools":true},
  "canActivate":true
}
```

允许的 `state` 为 `inactive`、`active`、`expired`、`invalid`、`unavailable`。`expiresAtUtc` 仅在限时授权且用户需要查看时返回；不返回卡密、签名、验签链、指纹、机器码、发行方、卖方、文件路径或原始激活内容。

### 5.3 激活命令

`authorization.activate` 接受一次性用户输入，并在 Runtime 内完成校验与最小化持久化。响应只返回第 5.2 节的状态和面向用户的错误码/双语消息 key。Framework 不写入激活文件，不在日志中记录输入，不将输入放入崩溃报告或 IPC 重试队列。

授权持久化位置、格式和验证细节属于 Runtime 私有实现；它们不写入本设计文档、Adapter manifest、Framework 日志或测试 fixture。测试使用明确标注的模拟授权状态/假实现，绝不使用真实 key 或真实用户文件。

## 6. 绿色发布包与构建边界

### 6.1 发布要求

发布面向原生 Windows 用户：解压后无需 Python、Qt、.NET SDK、CMake、Visual Studio、DLL 开发工作区或其它 Trainer 项目。允许随包携带 Windows App SDK/框架依赖或采用经过验证的自包含方式；最终选择由实际打包验证决定。

安装/首次运行仅可创建用户数据目录（日志、设置、Runtime 私有状态）。不修改游戏安装目录，不要求用户复制文件到 DLL 注入版目录。

### 6.2 构建输入和 staging 规则

- Runtime CMake 构建从 `Standalone版/源码/native/` 的受版本控制源码开始。
- Standalone publish 在临时 staging 目录中收集 Framework host、Adapter 和同一构建产生的 Runtime 产物。
- staging 只允许从本次构建输出和受版本控制资源复制；构建脚本对源路径执行仓库内白名单校验。
- 发布 manifest 记录公开文件名、版本和 SHA-256，用于完整性诊断；不记录用户授权数据。
- CI / 本机构建必须有“clean checkout + 空 staging”验证，以证明包没有依赖开发目录。
- 包内二进制只用相对路径互相定位，优先由 host 解析其所在目录；环境变量覆盖仅可作为开发诊断开关，Release 默认关闭。

### 6.3 删除的错误耦合

当前 Python `dll-ipc` 基线默认定位 `DLL注入版/构建产物/release/...`。目标 WinUI Adapter 不得继承此行为。迁移完成后，该引用仅保留在旧 Python 兼容路径中，并在文档与启动日志中标记为 legacy；新的 `DnoStandalone.exe` 不包含该路径逻辑。

## 7. 分阶段迁移与验收门槛

阶段 0 是当前唯一允许推进的阶段：冻结边界、协议基线、Adapter 责任和回滚规则。阶段 1 及以后必须等待 Unified Trainer Framework 达到可用程度，并重新确认工程入口、技术版本和发布方案后才能启动。

| 阶段 | 交付物 | 验收条件 | 回滚点 |
|---|---|---|---|
| 0. 契约冻结 | 本文档、协议 vNext 草案、Adapter 产品/套餐/功能表 | 现有 JSONL、命令和错误码做基线快照；不改业务代码 | 仅文档，直接停止即可 |
| 1. 工程骨架 | Dno.Standalone、Dno.Adapter、DnoRuntime、Injector 的独立构建入口 | 空工程可从仓库根构建；Runtime 是 DNO 内嵌 CMake 子工程 | 不替换 Python 默认启动方式 |
| 2. 协议演进 | `runtime.hello`、capability、脱敏 authorization 命令和 schema 测试 | 新旧客户端在兼容窗口均能连接；不兼容版本安全失败 | 保留旧 `sponsor.*` 兼容处理 |
| 3. Framework 集成 | 双语 shell、赞助 Tab、套餐门控、Adapter 驱动功能页 | 未授权功能禁用；无完整授权材料进入 UI 日志/状态 | Python Qt UI 仍为默认可用基线 |
| 4. Runtime 迁入 | 从 DNO Standalone native 工程构建 Injector/DLL 并实现现有命令子集 | 不读取 DLL 开发目录；关键现有功能的行为契约测试通过 | 发布继续使用已验证 DLL 线，不替换发行入口 |
| 5. 绿色打包 | 自包含 staging、包清单、干净机器/VM 验证 | 仅释放包可启动、发现游戏、注入、协商、退出恢复 | 保留上一已签发/已验证包与启动器 |
| 6. 默认切换 | WinUI Standalone 成为默认发行入口 | 功能、错误、恢复、授权门控和本地化矩阵通过 | 版本化开关可回到 Python Qt 基线 |
| 7. 旧路径收敛 | 标记 legacy、停止新增功能到 Python Qt | 已验证稳定窗口后再决定归档时间 | 只归档，不在未验证前删除 |

每阶段只在前一阶段的验收记录、可重复构建和回滚工件存在时进入下一阶段。阶段 4 以前不得复制 DLL 文件，阶段 5 才允许从同次 DNO Standalone 构建产物组装发布包。

## 8. 测试策略

### 8.1 自动化测试

- **Adapter 单元测试：** 产品 ID、套餐、功能映射、双语资源完整性、未授权禁用状态和 capability 取交集。
- **协议 schema/契约测试：** JSONL 包络、`runtime.hello` 协商、版本拒绝、未知 capability、错误码稳定性、旧 `sponsor.*` 兼容窗口。
- **Runtime 单元/CTest：** 进程识别、Injector 参数、授权状态脱敏、每项受控命令的 Runtime 二次授权检查、失败恢复。
- **Framework UI 自动化：** 中文/英文、授权 Tab、未授权/限时过期/永久授权、Runtime 未就绪和协议不兼容状态。
- **打包测试：** 在清理后的 staging 和不包含开发目录的测试位置运行，验证相对路径、缺失文件诊断、清单哈希和首次启动。

### 8.2 集成与实机测试

- 使用测试宿主覆盖注入 -> `runtime.hello` -> capability -> `shutdown` 的闭环。
- 在真实 DNO 进程覆盖只读连接、已授权/未授权功能门控、核心资源操作、受控 Hook、游戏最小化/退出和异常断连恢复。
- 回归现有 DLL 运行线已有的只读、资源 Hook、写入与恢复验证记录；新 Standalone 不降低这些路径的恢复语义。
- 授权测试只使用测试替身或无敏感内容的状态 fixture，禁止读取或复制真实授权文件、授权码或签发材料。

## 9. 回滚与运维原则

发行采用版本化并行目录和显式启动入口。切换新 Standalone 前保留最后一个验证通过的 Python Qt / DLL-IPC 基线包及其校验记录；回滚等同于恢复该已验证入口，不依赖重新构建开发目录。

Runtime 失败、协议协商失败、套餐不足、游戏版本不兼容和功能未就绪必须可区分并安全失败。任何失败都不得尝试绕开 capability/套餐检查，也不得留下未恢复的 Hook 或修改状态。`shutdown`、进程退出与连接异常的恢复路径是发布门槛，不是附加功能。

## 10. 实施前待核对项

以下事项在开始代码迁移时核对，但不阻塞本文档所作的架构决定：

1. 在 Framework 达到可用程度后，确认 .NET 10 LTS SDK、Windows App SDK Stable 与 WinUI 模板的可重复安装/构建方案。
2. 与授权发行端核对最终的 DNO Standalone 产品 ID、套餐 ID 和生命周期字段名；仅核对公开契约，不读取签发器、私钥或用户授权文件。
3. 将现有 IPC schema 固化为基线，并为协议 vNext 添加 `runtime.hello` 与 `authorization.*` 的 JSON schema、兼容版本和弃用时间。
4. 确定 Runtime CMake target 的命名、产物签名/版本写入方式以及 WinUI 自包含发布策略。
5. 为阶段 5 准备无开发目录依赖的干净 Windows 验证环境和可归档测试记录。

## 11. 不变量

- DNO Runtime 仅存在于 DNO 仓库，拥有自己的 CMake 工程，但没有独立 Git 仓库。
- DNO Standalone Release 不引用 DLL 开发目录、其它 Trainer 项目或机器特定开发路径。
- Framework 负责赞助 Tab 与双语 UI；DNO Adapter 负责产品、套餐和功能声明；Runtime 负责脱敏状态与验证命令。
- 授权按套餐授予，Key 仅表达永久/限时语义；未授权功能在 UI 和 Runtime 两层均被禁用。
- 首次 IPC 连接必须调用 `runtime.hello` 并完成 capability 协商。
- DNO Git 仅使用其正确的 `origin`，不得推送到 `UnifromCheat_REPO`。
- 不读取、不复制、不提交私钥、`activation.key`、授权码、卖家路径或其它签发端敏感材料。
