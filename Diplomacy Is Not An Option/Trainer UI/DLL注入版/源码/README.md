# DLL 注入版

当前项目只需要 `Standalone版` 与 `DLL注入版` 两条运行线。

本运行线的开发流程设计文档位于：

```text
INTERNAL_TRAINER_DEVELOPMENT_PLAN.md
```

SDK 拓展功能总路线位于：

```text
../../FEATURE_EXPANSION_ROADMAP.md
```

第一版内部修改器采用 C++20 Native DLL + Injector + Named Pipe IPC。现有 Standalone GUI 继续作为外部控制面板，通过 `dll-ipc` backend 连接已注入 DLL；资源和科技功能继续作为 `Features` 页内子模块，不单独恢复资源页和科技页。

当前 Python 占位边界仍位于：

```text
../Standalone版/源码/src/dino_trainer/dll_injection/
```

真实 DLL 注入版本实现时，应继续复用：

- `common/`：特征定义、PE/AOB、x64 stub、Win32 内存相关抽象
- `localization/`：中英文本 key 与硬编码双语表
- `manifests/`：方案结构与运行能力声明

建议源码结构：

```text
native/
  DiplomacyTrainerDll/
  DiplomacyTrainerInjector/
ipc/
tests/
```

构建输出放入同级 `构建产物` 目录。

## 当前实现状态

已建立 Phase 0 / Phase 1 工程骨架，接入 Phase 3 只读解析层，并完成 Phase 4 的测试宿主 Hook 基础设施：

- `tools/export_feature_manifest.py` 从 `Standalone版/源码/src/dino_trainer/common/features.py` 导出 `ipc/feature_manifest.json` 和 C++ 生成头 `native/DiplomacyTrainerDll/include/diplomacy/generated/features.hpp`。
- `ipc/feature_manifest.json` 同步导出 `expansions`，用于记录 1~10 个 SDK 拓展功能的外部修改器与内部注入实现路线。
- `native/DiplomacyTrainerDll` 提供 C++20 Native DLL Runtime 空壳，`DllMain` 只创建初始化线程，Runtime 在线程内启动日志和 Named Pipe IPC。
- `native/DiplomacyTrainerInjector` 提供独立注入器，支持 `--pid`、按默认进程名查找、DLL 路径校验、进程名校验、x64 架构校验、`LoadLibraryW` 注入和等待 IPC 管道。
- `DiplomacyTrainerInjectionHost` 集成测试宿主使用 `Diplomacy is Not an Option.exe` 输出名，覆盖 Injector 的真实进程名校验、远程注入、IPC `health` 和 `shutdown` 闭环。
- `ModuleResolver` 在当前进程内枚举模块并定位 PE `.text` section；`PatternResolver` 支持 AOB wildcard、`anchor_offset`、`candidate_index`、`rva_hint` 最近匹配和 `original` 字节校验。
- `StubBuilder` 迁移外部版 `common/x64.py` 的 rel32 jump、capture、instant research、force float、force bool 字节构造；`HookManager` 在测试内存页上验证启用、幂等、原始字节不匹配拒绝和恢复。
- IPC 第一版使用 `\\.\pipe\DiplomacyTrainerDll.<pid>`，消息为 UTF-8 JSON line。

当前 DLL Runtime 已支持：

- `health`
- `definition`
- `status`
- `logs.tail`
- `resolve`（只读；目标模块未加载时返回 `module_not_loaded`）
- `shutdown`

以下命令保留协议入口，但在后续 Phase Gate 前返回稳定错误码，不会写游戏内存：

- `hook.set` -> `phase_gate_locked`
- `resource.read` -> `resource_state_unresolved`
- `resource.write` -> `write_rejected`

## 构建与验证

生成 manifest 和 C++ header：

```powershell
D:\Environment\Python\Python313\python.exe .\tools\export_feature_manifest.py
```

运行 Python manifest 测试：

```powershell
D:\Environment\Python\Python313\python.exe -m unittest discover -s .\tests -p "test_*.py"
```

配置和构建 C++：

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

注意：当前本机 MinGW Makefiles 在包含空格和中文的完整源码路径下会在 make 依赖解析阶段失败。已验证可通过 ASCII junction 指向本目录后正常构建和测试；Visual Studio/Ninja 生成器后续也可作为替代路线。

Phase 5 只读实机验证入口：

```powershell
.\scripts\verify-readonly.ps1
```

该脚本会通过 ASCII junction 构建 DLL 与 Injector，然后查找 `Diplomacy is Not an Option.exe`。如果游戏未运行，预期返回 JSON 错误 `process_not_found`；这代表尚未进入真实游戏只读验证，不是写入失败。脚本只执行 `health` 和 `shutdown`，不发送 `hook.set` 或 `resource.write`。
