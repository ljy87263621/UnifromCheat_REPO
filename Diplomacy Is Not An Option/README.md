# Diplomacy Is Not An Option Trainer Workspace

本目录是 `Diplomacy Is Not An Option`（DNO）Trainer 的独立 Git 仓库，用于管理项目资料、运行线源码、测试、发布和恢复文档。

Git 根目录为本目录；当前集成分支为 `main`。父目录 `D:\Documents\Trainer` 只管理本地项目树和目录归属，不替代本仓库的 DNO 开发、测试或发布职责。

## 入口

| 路径 | 内容 |
|---|---|
| `AGENTS.md` | DNO 仓库边界、安全规则和 Codex 接手顺序 |
| `Trainer UI/README.md` | 当前项目结构入口 |
| `Trainer UI/PROJECT_BOUNDARY_AND_RECOVERY_BASELINE.md` | 已冻结的所有权、回滚、协议与 Framework 门槛基线 |
| `Trainer UI/PROJECT_ROADMAP.md` | 优化后的开发路线总览 |
| `Trainer UI/TECH_STACK.md` | 各运行线技术栈记录 |
| `Trainer UI/FEATURE_EXPANSION_ROADMAP.md` | SDK 拓展功能详细路线 |
| `Trainer UI/CLEANUP_LOG.md` | 项目整理和清理记录 |

## 当前运行线

| 运行线 | 状态 |
|---|---|
| `Standalone版` | Python + Qt 独立版，保留为已验证外部修改器基线 |
| `DLL注入版` | 当前主线，C++20 DLL/Injector + Named Pipe IPC + Native GDI Overlay |
| `SDK` | 游戏级资料、反编译源码、符号索引和运行时探针记录 |

新增文件应继续落在 `Trainer UI/<运行线>/源码` 或 `Trainer UI/<运行线>/构建产物`，不要散放到根目录。

## 恢复后继续维护

1. 先确认本目录是 Git 根、检查当前分支和工作树状态，并保留已有用户改动。
2. 先读 `Trainer UI/PROJECT_BOUNDARY_AND_RECOVERY_BASELINE.md`，再按 `Trainer UI/PROJECT_ROADMAP.md` 选择任务入口。
3. 当前真实功能维护从 `Trainer UI/DLL注入版/源码/INTERNAL_TRAINER_DEVELOPMENT_PLAN.md` 与游戏级 `Trainer UI/SDK/` 接手。
4. `Standalone版` 仅保留兼容、行为参考和验证过的回滚路径；Unified Trainer Framework 在满足既有门槛前不作为 DNO 的可用依赖或默认发行入口。
5. Unified AppUI 仅负责 DNO 包的安装、启动和部署；Unified Keygen 是独立签发端。DNO 不包含私钥、真实激活材料或签发实现。

协议和迁移约束不在本 README 重复定义，以 `Trainer UI/PROJECT_BOUNDARY_AND_RECOVERY_BASELINE.md` 为准。
