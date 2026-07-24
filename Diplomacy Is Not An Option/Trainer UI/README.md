# Trainer UI 项目索引

本目录是 `Diplomacy Is Not An Option` 修改器项目的主工作区。当前保留两条运行线和一个游戏级 SDK 资料区。

## 目录结构

| 路径 | 用途 | 处理规则 |
|---|---|---|
| `Standalone版/源码` | Python + Qt 外部修改器源码 | 作为功能定义、签名、GUI 模型和外部后端基线 |
| `Standalone版/构建产物` | 独立版 exe、CT、QA 和打包产物 | 只放生成结果，临时打包 work 目录可清理 |
| `DLL注入版/源码` | C++20 DLL、Injector、IPC、managed bridge 和测试 | 当前主开发线 |
| `DLL注入版/构建产物` | release、manifest、coverage、logs、reports | 主 release 只保留当前版本；旧 release 和 probe 副本进 `归档` 或清理 |
| `SDK` | 官方资料、反编译源码、符号索引、运行时探针 | 游戏级共享资料，不归入单一运行线 |

## 文档入口

| 文档 | 内容 |
|---|---|
| `PROJECT_ROADMAP.md` | 当前推荐路线、历史阶段和下一步优先级 |
| `PROJECT_BOUNDARY_AND_RECOVERY_BASELINE.md` | DLL/Standalone/Framework 所有权边界与恢复基线 |
| `FEATURE_EXPANSION_ROADMAP.md` | 1 到 10 个扩展功能的 SDK/CE/DLL 实施路线 |
| `DLL注入版/源码/INTERNAL_TRAINER_DEVELOPMENT_PLAN.md` | DLL 注入版分阶段实施细节 |
| `SDK/DNO.Main Decompile/笔记/SDK_BASED_FEATURE_EXPANSION_PLAN.md` | SDK 语义到 Hook/IPC/Overlay 的执行计划 |
| `CLEANUP_LOG.md` | 本次整理、清理范围和后续防冗余规则 |

## 当前工作原则

1. BUG 发生前的主维护线是 `DLL注入版`，新增真实游戏功能继续归该运行线。
2. `Standalone版` 的目标是注入 Runtime + 外部 GUI；当前代码主要作为历史兼容、验证和回滚材料。
3. 已放弃直接延续旧 Python/Qt 生产路线；等 Unified Trainer Framework 达到可用程度后，再启动 WinUI 生产迁移。
4. 已移除的 Tauri Demo 只保留在 Git 历史中；未来生产 GUI 按 Framework 统一边界采用 WinUI 3 + Windows App SDK Stable + .NET 10 LTS。
5. SDK 原始资料保留在 `SDK`，由脚本生成的 manifest/header/fixture 回写到对应运行线。
6. 缓存、依赖目录、临时 build、probe 副本和 Python 字节码不进入长期项目文件。
