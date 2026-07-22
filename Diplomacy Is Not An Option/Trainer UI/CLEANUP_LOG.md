# 项目整理记录

日期：2026-07-11

## 本次清理目标

1. 清除可再生成的大体积依赖和构建缓存。
2. 保留源码、SDK、实机验证记录、当前 release 包和开发报告。
3. 补齐项目入口文档和主路线图，降低后续接手成本。

## 已删除的冗余项

| 类型 | 路径 |
|---|---|
| Node 依赖缓存 | `Standalone Tauri Demo/源码/node_modules` |
| Rust/Tauri 构建缓存 | `Standalone Tauri Demo/源码/src-tauri/target` |
| Python 缓存 | 所有 `__pycache__`、`.pytest_cache` |
| Python coverage 临时文件 | `Standalone版/源码/.coverage` |
| 代码图缓存 | `DLL注入版/源码/.codegraph` |
| 本地 CMake 构建缓存 | `DLL注入版/源码/build` |
| 历史 Tauri Demo | `Standalone Tauri Demo` 全部源码与可再生成 desktop/web 输出；生产前端方向已改为 WinUI 3 |
| Standalone 打包临时目录 | `Standalone版/构建产物/packaging/work` |
| 旧 probe release 副本 | `DLL注入版/构建产物/release_*_probe*`、`release_mono_fix`、`release_write_probe` |
| 旧根构建缓存归档 | `DLL注入版/构建产物/归档/root-build-cache-20260711-140558` |

清理前估算待删体积约 `3932.91 MB`。

## 已归档的内容

| 类型 | 新位置 |
|---|---|
| DLL 注入版旧 release 包和旧版本目录 | `DLL注入版/构建产物/归档/release-history-20260711` |

`DLL注入版/构建产物/release` 主目录只保留当前发布版本目录和对应 zip。

## 已保留的内容

| 类型 | 原因 |
|---|---|
| `SDK/References/DNO开发文档.pdf` | 官方资料，作为游戏概念校对来源 |
| `SDK/DNO.Main Decompile` | 反编译源码、索引和 SDK 笔记 |
| `DLL注入版/源码/tests/integration/records` | 实机验证证据 |
| `DLL注入版/构建产物/release` | 当前用户 release 包 |
| `DLL注入版/构建产物/归档/release-history-20260711` | 历史 release 回溯 |
| `DLL注入版/构建产物/coverage/logs/reports/manifest/dev` | 当前 release 的开发验证材料 |
| `Standalone版/构建产物/DiplomacyStandaloneTrainer.exe` 和 `.CT` | 已生成可运行产物和 CE 表 |

## 防冗余规则

1. 大体积依赖目录不长期保留：`node_modules`、`src-tauri/target`、`target`。
2. 源码目录不保留运行缓存：`__pycache__`、`.pytest_cache`、`.codegraph`、`.coverage`。
3. 新 probe 或临时 release 输出应放入对应 `构建产物` 下，验证结束后只保留关键日志、report 和 integration record。
4. 若需要长期保存某个实验产物，应写入 README 或 `CLEANUP_LOG.md`，说明保留原因。
5. Git 可用后优先使用根目录 `.gitignore` 管理这些生成项。
6. DNO 只保留离线授权验证端与公钥；授权签发统一由独立 Unified Keygen 完成。
