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

已建立 Phase 0 / Phase 1 工程骨架，接入 Phase 3 只读解析层、Phase 4 测试宿主 Hook 基础设施、Phase 5/6 实机验证路径、Phase 7 写入闭环、Phase 8 GUI backend 接入，并完成 Phase 10 交互式游戏内 Overlay 与一键启动优化：

- `tools/export_feature_manifest.py` 从 `Standalone版/源码/src/dino_trainer/common/features.py` 导出 `ipc/feature_manifest.json` 和 C++ 生成头 `native/DiplomacyTrainerDll/include/diplomacy/generated/features.hpp`。
- `ipc/feature_manifest.json` 同步导出 `expansions`，用于记录 1~10 个 SDK 拓展功能的外部修改器与内部注入实现路线。
- `native/DiplomacyTrainerDll` 提供 C++20 Native DLL Runtime 空壳，`DllMain` 只创建初始化线程，Runtime 在线程内启动日志和 Named Pipe IPC。
- `native/DiplomacyTrainerInjector` 提供独立注入器，支持 `--pid`、按默认进程名查找、同目录默认 DLL、进程名校验、x64 架构校验、`LoadLibraryW` 注入、等待 IPC 管道和正常模式下的一键 `health` / `resolve` / `overlay.show` 启动。
- `DiplomacyTrainerInjectionHost` 集成测试宿主使用 `Diplomacy is Not an Option.exe` 输出名，覆盖 Injector 的真实进程名校验、远程注入、IPC `health` 和 `shutdown` 闭环。
- `ModuleResolver` 在当前进程内枚举模块并定位 PE `.text` section；`PatternResolver` 支持 AOB wildcard、`anchor_offset`、`candidate_index`、`rva_hint` 最近匹配和 `original` 字节校验。
- `StubBuilder` 迁移外部版 `common/x64.py` 的 rel32 jump、capture、instant research、force float、force bool 字节构造；`HookManager` 在测试内存页上验证启用、幂等、原始字节不匹配拒绝和恢复。
- `ResourceState` 对 `soul`/`coin` 优先加载 `DiplomacyTrainerManagedBridge.dll`，通过 Unity.Entities 的 `CurrentSouls` / `CurrentMoney` 单例读写权威值；Mono `Systems.GameStateSystems.GameState.ResourceState` 静态字段、capture slot 和内存扫描只作为降级诊断路径。`resource.read/write` 响应会返回 `source`；`resource.write` 还会返回 `retained`，用于确认写入是否被游戏状态覆盖。
- Standalone GUI 已新增 `dll-ipc` backend，可通过 `--backend dll-ipc` 连接已注入 DLL Runtime；Features 页继续承载资源和科技子模块。
- IPC 第一版使用 `\\.\pipe\DiplomacyTrainerDll.<pid>`，消息为 UTF-8 JSON line。
- Phase 10 内置 F10 交互式 Overlay；Native GDI 绘制参考 `通用项目/Trainer UI/Injected GUI Framework/源码` 的分区、状态灯和深色主题结构，但不引入 Unity/C# 运行依赖。Overlay 移除了点击穿透样式，使用双缓冲绘制，游戏最小化时会同步隐藏。

当前 DLL Runtime 已支持：

- `health`
- `definition`
- `status`
- `logs.tail`
- `resolve`（只读；目标模块未加载时返回 `module_not_loaded`）
- `hook.set`（放行 `init` / `wood` / `stone` / `iron` / `research_instant`；DLL 注入成功后会自动启用 `init` / `wood` / `stone` / `iron` 捕获 Hook）
- `resource.read`
- `resource.write`
- `overlay.status` / `overlay.show` / `overlay.hide` / `overlay.toggle`（Phase 10 交互式 Overlay）
- `shutdown`

当前 Phase Gate 错误码：

- 未解锁 Hook：`phase_gate_locked`
- 资源捕获尚未建立：`resource_state_unresolved`
- `soul`/`coin` 正常应返回 `source:"managed_bridge"`，表示已通过 ECS `CurrentSouls` / `CurrentMoney` 单例读写真值；`source:"mono_static"` 表示仅命中 SDK/Mono 的 `GameState.ResourceState` 缓存诊断路径。如果 `resource.write` 返回 `retained:false`，表示写入仍被权威资源系统覆盖，需要继续检查资源提交链。

Phase 10 起 DLL 内置一个交互式 Overlay 面板，默认隐藏，按 `F10` 显示/隐藏。正常一键注入会自动显示 Overlay；顶部状态栏展示 PID、Pipe、模块、签名、资源状态，主体提供资源数值输入/Apply 和 `research_instant` 开关，不再保留与状态栏重复的 Runtime 分区。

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

该脚本会通过 ASCII junction 构建 DLL 与 Injector，然后查找 `Diplomacy is Not an Option.exe`。如果游戏未运行，预期返回 JSON 错误 `process_not_found`；这代表尚未进入真实游戏只读验证，不是写入失败。脚本只执行 `health`、`definition`、`resolve`、`status`、`logs.tail` 和 `shutdown`，不发送 `hook.set` 或 `resource.write`。通过后会在 `tests/integration/records/` 下写入只读实机记录。

Phase 6 资源捕获 Hook 实机验证入口：

```powershell
.\scripts\verify-resource-hooks.ps1
```

该脚本会启用 `init`、`wood`、`stone`、`iron` 四个 capture hooks，轮询 `food`、`wood`、`stone`、`iron`、`soul`、`coin` 的 `resource.read`，随后发送 `shutdown` 恢复 Hook。Phase 6 不发送 `resource.write`，也不启用 `research_instant`。

Phase 7 写入功能实机验证入口：

```powershell
.\scripts\verify-write-features.ps1
```

该脚本会启用 `wood` capture hook，读取当前 wood 值，将当前 wood 值写回自身以验证即时写入路径且避免资源净变化；随后启用 `research_instant`，并通过 `shutdown` 恢复 Hook。通过后会在 `tests/integration/records/` 下写入 `write-features-live-*.json`。

## Release 打包

DLL 注入版发布包只处理本目录和同级 `构建产物`，不修改 Standalone 运行线：

```powershell
.\scripts\build-release.ps1
```

可用 `-ReleaseVersion 0.1.1` 指定发布版本；默认使用 `0.1.0`。

默认输出：

```text
..\构建产物\
  release\v0.1.0\
    DiplomacyTrainer.dll
    DiplomacyTrainer.exe
    DiplomacyTrainerManagedBridge.dll
    README.md
    README_RELEASE.md
    manifest\
    verification\
  release\DiplomacyTrainerDll-v0.1.0.zip
  manifest\
  logs\
  coverage\
  reports\release-verification.json
```

发布目录可独立复制到空目录使用。游戏运行后，在发布目录双击：

```text
DiplomacyTrainer.exe
```

如果存在多个游戏进程，指定 PID：

```powershell
.\DiplomacyTrainer.exe --pid 1234
```

`build-release.ps1` 会执行 manifest 导出、Release CMake 构建、CTest、Python 覆盖率报告、manifest/schema/README 复制和发布包压缩。第三方游戏 DLL fixture 不进入仓库和发布包，相关说明见 `tests/fixtures/README.md`。

完整使用说明见：

```text
USAGE.md
```
