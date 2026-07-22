# Diplomacy Is Not An Option SDK 目录说明

本目录保存游戏级 SDK 和参考资料，供 `DLL注入版`、`BepInEx版`、`CT表`、后续 GUI 或自动化脚本共同使用。这里的内容是定位游戏语义和生成候选方案的依据，不是某一条运行线的可编辑业务源码。

## 当前结构

| 路径 | 内容 | 用法 |
|---|---|---|
| `References/` | 官方文档、社区资料、网页导出资料 | 校对游戏概念、资源名称、地图编辑器对象属性；不能直接当作 Hook 签名证据 |
| `DNO.Main Decompile/源码/` | `DNO.Main` 托管程序集反编译快照 | 查找 ECS component、system、job、resource flow、UI state |
| `DNO.Main Decompile/索引/` | 人工整理的符号索引 | 从功能需求快速跳到候选源码文件 |
| `DNO.Main Decompile/笔记/` | 基于 SDK 的功能分析与计划 | 记录可扩展功能的实现路线、风险和验证顺序 |
| `Runtime Probes/记录/` | CE、IPC、实机探针、热重载观察记录 | 保存跨运行线复用的运行时观察，不替代各运行线自己的集成测试记录 |

## 已归档资料

| 资料 | 新位置 | 说明 |
|---|---|---|
| DNO Map Editor User Guide PDF | `References/DNO开发文档.pdf` | 原位于 `DLL注入版/源码/docs/`，现改为游戏级参考资料 |
| `DNO.Main` 反编译源码 | `DNO.Main Decompile/源码/` | 原位于工作目录根部 `_decompile_dno_main_resource_probe`，现归入 SDK |

`Standalone版/源码/sdk/` 下的 `DiplomacySDK.*` 文件目前是已跟踪的历史 SDK 输出，仍可能被 Standalone 工具链或测试引用。本轮不强行移动；后续若要统一，应先补迁移脚本和引用替换测试。

## 使用约定

1. 从 `FEATURE_EXPANSION_ROADMAP.md` 或需求描述确定功能语义。
2. 先查 `DNO.Main Decompile/索引/DNO_MAIN_SYMBOL_INDEX.md`，再用 `rg` 或 CodeGraph 跳到候选源码。
3. SDK 只能证明“游戏里有这个概念/系统/组件”，不能证明机器码 Hook 点稳定。
4. 对 Burst/job 类功能，必须经过 CE/实机或离线 `lib_burst_generated.dll` AOB 验证。
5. 对 ECS singleton 或托管对象功能，优先验证是否需要游戏主线程调度。
6. 任何可启用功能都要回写到对应运行线的 manifest、IPC 状态、测试记录和用户文档。
