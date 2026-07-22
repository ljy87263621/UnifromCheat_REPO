# Diplomacy Is Not An Option Trainer Workspace

本目录用于管理 `Diplomacy Is Not An Option` 修改器项目资料、运行线源码和构建产物。

## 入口

| 路径 | 内容 |
|---|---|
| `Trainer UI/README.md` | 当前项目结构入口 |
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
