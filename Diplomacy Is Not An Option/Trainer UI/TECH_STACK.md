# Diplomacy Is Not An Option 技术栈

| 运行线 | 层级 | 技术选型 | 说明 |
|---|---|---|---|
| Standalone版 | GUI | Python + Qt（PyQt6 / PyQt5 / PySide6 兼容） | 历史兼容、验证和回滚 GUI；不再作为新的生产技术路线 |
| Standalone版 | 后端 | Python + Win32 API | 进程附加、模块查找、内存读写、远程代码洞 Hook |
| Standalone版 | 签名解析 | Python PE/AOB 解析 | 基于 `lib_burst_generated.dll`、RVA hint、候选序号定位 |
| Standalone版 | 配置 | JSON manifest + Python feature specs | 已有 manifest，特征表暂保留 Python 定义 |
| Standalone版 | 本地化 | 内置中英文本表 | `zh-CN` / `en-US`，兼容旧 `zh` / `en` key |
| Standalone版（Framework 可用后迁移） | GUI | Unified Trainer Framework / WinUI 3 + Windows App SDK Stable + .NET 10 LTS | Framework 达到可用程度后再启动；当前不创建 DNO 专属 WinUI 生产工程 |
| Standalone版（Framework 可用后迁移） | Native Core | C++20 + P/Invoke / IPC | 复用 DNO Native Runtime；当前不替换 DLL 注入版主维护线 |
| DLL注入版 | 注入器 | C++20 + Win32 API | 独立 exe，负责显式选择/校验目标进程并注入 DLL |
| DLL注入版 | DLL Runtime | C++20 Native DLL | 游戏进程内完成模块解析、AOB 匹配、Hook 安装恢复、ResourceState 解析 |
| DLL注入版 | IPC | Named Pipe + UTF-8 JSON line | Standalone GUI 通过 `dll-ipc` backend 调用 DLL 命令 |
| DLL注入版 | 参数功能框架 | Manifest 参数元数据 + Native `FeatureParamState` | `feature.param.get/set` 支持倍率范围、默认值、单位、状态和 inactive reason；未确认 Hook 时保存参数但不应用到游戏 |
| DLL注入版 | 快捷键系统 | Manifest hotkeys + Native `HotkeyState` + Win32 `RegisterHotKey` | `hotkey.list/set/clear/trigger` 支持默认 F10、可编辑绑定、冲突检测和 LocalAppData `settings.json` 持久化 |
| DLL注入版 | 共享层 | `common` / `localization` / `manifests` | 复用 Standalone 已沉淀的特征、文案 key、方案结构，并导出中立 manifest / C++ header |
| DLL注入版 | 托管资源桥 | C# + Unity.Entities + 主线程调度 + Native 嵌入式载荷 | `coin` / `soul` 通过 `CurrentMoney` / `CurrentSouls` 权威 ECS singleton 读写；`DiplomacyTrainerManagedBridgeRuntimeV5.dll` 嵌入主 DLL 并展开到 LocalAppData runtime cache |
| DLL注入版 | 发布包 | PowerShell build-release + CMake/CTest + Python coverage | 用户 Release 包只包含 `DiplomacyTrainer.exe` 与 `DiplomacyTrainer.dll`；manifest/schema/docs/验证材料进入 dev/report 构建产物，size gate 为 50MB |
| SDK | 官方资料 | `SDK/References/DNO开发文档.pdf` | Map Editor User Guide；用于校对资源、任务目标、对象属性和初始条件等游戏概念，不作为 Hook 签名依据 |
| SDK | 反编译参考 | `SDK/DNO.Main Decompile/源码` | DNO.Main 托管源码反编译快照；用于定位 ECS component、system、job 和功能语义 |
| BepInEx版（规划） | 社区参考 | BepInEx 5 + Unity ECS Support + Harmony | 未发现官方 Gameplay Mod API；社区 Mod 主要走 BepInEx/ECS/Harmony 路线，可参考但不能作为稳定官方接口 |
| BepInEx版（规划） | 当前状态 | 未建工程 | 本 Session 不负责该运行线；正式启动时再创建 `BepInEx版/源码` 与 `BepInEx版/构建产物` |
| 通用 | 测试 | pytest | 当前源码测试入口 |
