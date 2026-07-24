# DNO 项目边界与恢复基线

**冻结日期：** 2026-07-24
**文档状态：** 当前边界与恢复基线已冻结
**适用范围：** `Diplomacy Is Not An Option` 下的 DLL 注入版、Standalone 版、游戏级 SDK 和未来 Unified Trainer Framework 适配

## 1. 当前维护事实

BUG 发生前，DNO 项目的主要维护线是 `DLL注入版`。该运行线负责本游戏的内部修改器，包括：

- C++20 Injector、Native DLL Runtime 和 Named Pipe IPC。
- 模块解析、AOB/原始字节校验、Hook 安装与恢复。
- DNO 游戏状态、资源、研究、建筑、训练、单位编辑和 Overlay 相关功能。
- SDK 语义到 Runtime/IPC/GUI 状态的适配。

BUG 发生前，`Standalone版` 刚开始重构为“注入 Runtime + 外部 GUI”模式。该重构没有完成，也没有替换 DLL 注入版的主维护地位。

当前应保留：

- DLL 注入版作为既有功能和行为参考。
- Standalone 的 `dll-ipc` 连接能力作为重构过程中的验证材料。
- Python/Qt 外部后端作为历史兼容和回滚材料。

当前不应继续：

- 直接维护旧的 Python/Qt 生产路线。
- 在 DNO 内部先行搭建一套独立于 Framework 的 WinUI 产品。
- 把未完成的 Framework 设计当作已经可运行的公共依赖。

## 2. 三层所有权边界

### 2.1 DNO DLL 注入版

DNO DLL 注入版拥有游戏侧高风险能力和事实运行时：

- Injector、Native DLL、IPC 服务和 Hook 生命周期。
- DNO SDK、反编译资料、运行时探针和功能签名。
- 游戏功能、能力状态、运行时错误和恢复语义。

DLL 注入版不拥有：

- 跨游戏统一 GUI Shell。
- Unified AppUI 的包安装、启动和部署。
- Unified Keygen 的签发实现、私钥或真实授权材料。

### 2.2 DNO Standalone 版

DNO Standalone 版的目标是外部 GUI 控制面：

- 通过同包或受控路径启动 Injector。
- 通过 IPC 连接 DNO Runtime。
- 展示连接、能力、功能、日志和本地化状态。
- 在未来接入可用的 Unified Trainer Framework。

Standalone 不应继续承担旧外部后端的直接内存修改职责，也不应从 DLL 开发目录或其它项目目录加载发布运行时。

在 Framework 可用前，Standalone 不切换默认发行入口；既有 Python/Qt 和 DLL-IPC 代码只作为历史回滚与行为参考。

### 2.3 Unified Trainer Framework

Framework 是未来面向商业化管理的跨游戏 GUI 统一层，统一各游戏修改器的：

- 窗口布局、导航、主题和双语资源。
- 日志、错误呈现、连接生命周期和功能状态。
- 产品、套餐、功能可见性和授权状态的展示模型。
- 面向游戏 Adapter 的稳定声明接口。

Framework 不负责：

- 游戏 Hook、内存修改、Injector 或 Native Runtime。
- DNO 专属游戏逻辑。
- 包安装、包部署和修改器启动。
- 授权签发、私钥、完整激活材料或卖家侧流程。

各游戏继续拥有自己的 Adapter、Runtime、Injector、SDK 适配和功能实现。

## 3. Unified AppUI 与 Unified Keygen

### Unified AppUI

Unified AppUI 是修改器启动器、包管理器和部署器：

- `Packages` 用于安装和启动其它修改器项目。
- 负责包清单、版本、部署文件和目标进程启动。
- 不实现游戏 Hook、注入、内存修改或授权签发。

### Unified Keygen

Unified Keygen 是独立的签发端与产品注册表权威：

- DNO 只保留消费者侧验证能力。
- DNO、AppUI 和其它 Trainer 不复制签发实现。
- 私钥、真实激活材料和卖家侧数据不进入 DNO 或根管理仓库。

## 4. 协议冻结

DNO 当前协议冻结为既有 Named Pipe + UTF-8 JSONL 包络及当前命令语义，其中授权命令继续使用：

- `sponsor.status`
- `sponsor.activate`

本轮不改名、不迁移、不实现新的授权协议。

未来 Framework 可以提出跨游戏统一的 `authorization.*` 抽象，但它只是待后续评估的协议方向，不属于当前 DNO 实现，也不应被写成当前兼容契约。

## 5. Framework 迁移门槛

在 Unified Trainer Framework 达到可用程度前，DNO 不开始新的生产 GUI 迁移。至少需要先具备：

- 可构建、可启动的统一 GUI Shell。
- 稳定的游戏 Adapter 契约。
- 已验证的布局、本地化、日志和功能状态模型。
- 不依赖 DNO 开发目录的运行时集成方式。
- 可回滚到既有 DNO DLL/Standalone 基线的发行方式。

Framework 可用后，才重新评估：

1. DNO Adapter 的产品和功能声明。
2. DNO Standalone 的 WinUI 集成。
3. Runtime 与统一 GUI 的协议协商。
4. 绿色发布包和干净环境验证。

## 6. SDK 资料边界

`Trainer UI/SDK/` 是 DNO 游戏级共享资料区，供 DLL 注入版、Standalone 和未来其它运行线使用：

- SDK 资料证明游戏语义，不直接证明 Hook 签名稳定。
- 符号索引和反编译笔记用于定位候选 system、component 和 job。
- CE、IPC 和实机探针记录用于验证运行时行为。
- 生成的 manifest、header、fixture 和测试记录回写到对应运行线。

SDK 原始资料不移动到根管理仓库，也不复制到 Framework 仓库。

## 7. CodeX 多仓库工作区恢复规则

本次 CodeX BUG 是项目管理工作流和 UI/Session 恢复事故，不应与 DNO Runtime BUG 或测试失败混为一谈。

恢复后的仓库管理规则如下：

- `D:\Documents\Trainer` 根仓库只管理本地项目树、归属、忽略规则、归档和恢复检查点。
- DNO 嵌套仓库自行管理 DNO 文档、源码、测试和发行记录。
- Unified Keygen 继续作为独立仓库管理。
- Unified AppUI 作为根仓库纳管的项目目录管理，但其业务代码由 AppUI 项目边界维护。
- 根仓库不得替代嵌套仓库提交具体功能实现。
- 任何跨仓库同步必须记录来源仓库、来源提交和消费者验证结果。
- 删除 Session 或切换 CodeX 版本后，先恢复仓库状态和项目归属，再继续功能任务。

## 8. 当前未完成事项

- Framework 尚未达到可用程度。
- DNO Standalone 的“注入 Runtime + 外部 GUI”重构尚未完成。
- DNO 当前协议尚未抽象为跨游戏统一授权协议。
- DNO 现有测试债务仍需由后续 DNO 功能任务单独处理。
- 本文档冻结的是边界与恢复顺序，不代表未来 Framework 代码已经实现。
