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
- manifest 同步导出 `parameters`：`resource_gain_multiplier`、`research_speed_multiplier`、`resource_capacity_multiplier` 均包含范围、默认值、单位、UI 控件类型和状态。
- `native/DiplomacyTrainerDll` 提供 C++20 Native DLL Runtime 空壳，`DllMain` 只创建初始化线程，Runtime 在线程内启动日志和 Named Pipe IPC。
- `native/DiplomacyTrainerInjector` 提供独立注入器，支持 `--pid`、按默认进程名查找、同目录默认 DLL、进程名校验、x64 架构校验、`LoadLibraryW` 注入、等待 IPC 管道和正常模式下的一键 `health` / `resolve` / `overlay.show` 启动。
- `DiplomacyTrainerInjectionHost` 集成测试宿主使用 `Diplomacy is Not an Option.exe` 输出名，覆盖 Injector 的真实进程名校验、远程注入、IPC `health` 和 `shutdown` 闭环。
- `ModuleResolver` 在当前进程内枚举模块并定位 PE `.text` section；`PatternResolver` 支持 AOB wildcard、`anchor_offset`、`candidate_index`、`rva_hint` 最近匹配和 `original` 字节校验。
- `StubBuilder` 迁移外部版 `common/x64.py` 的 rel32 jump、capture、instant research、force float、force bool 字节构造；`HookManager` 在测试内存页上验证启用、幂等、原始字节不匹配拒绝和恢复。
- `ResourceState` 对 `soul`/`coin` 优先使用嵌入在 `DiplomacyTrainer.dll` 内的 `DiplomacyTrainerManagedBridgeRuntimeV5.dll`，运行时按 sha256 展开到 `%LOCALAPPDATA%\DiplomacyTrainer\runtime\<sha>\`，再通过 Unity.Entities 的 `CurrentSouls` / `CurrentMoney` 单例读写权威值。V5 assembly identity 用于同一游戏进程内热重注入时避开 Mono 已缓存旧 bridge 的问题；Release 用户包不再复制 V4/V3/V2/legacy bridge 别名。Mono `Systems.GameStateSystems.GameState.ResourceState` 静态字段、capture slot 和内存扫描只作为降级诊断路径。`resource.read/write` 响应会返回 `source`；`resource.write` 还会返回 `retained`，用于确认写入是否被游戏状态覆盖。`resource.batchWrite` 在一次 IPC/Overlay 动作中批量调用同一写入路径，并逐项返回成功、失败和 retained 状态。
- Standalone GUI 已新增 `dll-ipc` backend，可通过 `--backend dll-ipc` 连接已注入 DLL Runtime；Features 页继续承载资源和科技子模块。
- IPC 第一版使用 `\\.\pipe\DiplomacyTrainerDll.<pid>`，消息为 UTF-8 JSON line。
- Phase 10 内置 F10 交互式 Overlay；Native GDI 绘制参考 `通用项目/Trainer UI/Injected GUI Framework/源码` 的分区、状态灯和深色主题结构，但不引入 Unity/C# 运行依赖。Overlay 移除了点击穿透样式，使用双缓冲绘制，游戏最小化时会同步隐藏；0.3.2 起主面板标题区可拖动，最大缩放提升到 300%；0.3.4 起 Unit Editor 使用更宽松的可调整大小窗口，支持中文字段/状态文案，字体和行距随副窗口尺寸自适应，并支持滚轮/PageUp/PageDown/Home/End 查看全部字段。人物编辑器现为赞助高级功能：未解锁时入口显示锁定状态并打开赞助解锁窗口，复制 `HA-` 机器码后可输入通用赞助卡或本游戏赞助卡。通用卡继续复用 Hero Academy Trainer 的离线 ECDSA 兼容格式，保存到 `%LOCALAPPDATA%\HeroAcademyTrainer\activation.key`；本游戏卡使用独立公钥和 `DiplomacyTrainerDll` 产品码，保存到 `%LOCALAPPDATA%\DiplomacyTrainer\sponsor-game.key`。两者均不包含私钥、不联网，`sponsor.status` 会以 `issuer` 返回 `master` 或 `game`。倍率类扩展以 slider/input 卡片显示并走 managed semantic ECS bridge 应用。`instant_build`、`instant_train`、`free_build_train` 走 managed native SandboxCheats proxy：启用任一项时临时捕获并切入 `MissionType.Sandbox`，写入原生 `SandboxCheats` flags，再由 proxy 层应用建设、训练和价格相关 ECS 效果；关闭最后一个相关开关或 shutdown 时恢复原 mission type / sandboxOverride。`sandbox_mode` 仅保留为 IPC 诊断/恢复路径，不再作为 Overlay 独立卡片显示。主体分离为 Resource Editor、Multipliers、Experimental Hooks 和 Log 四段，底部提供带赞助门控的 Unit Editor / 兵种编辑入口；鼠标滚轮只滚动内容，右下角拖拽把手用于缩放窗口。
- DNO 仓库仅保留双公钥离线验证端，不包含授权签发器或私钥；通用卡和游戏卡统一由独立 Unified Keygen 签发。
- 消费者产品路由对齐 Unified Keygen v0.2.4 权威提交 `a3a3428e7d0cc5a81ba9a9606e8c5a118658bcc8`：`HeroAcademyTrainer` 保持 `MasterShared` / `AllTrainers` 的通用身份，`DiplomacyTrainerDll` 使用 `GameSpecific` / `SingleTrainer`；其他游戏专用产品（包括 `HeroAcademyTrainerGame`）不在 DNO 受信注册表中。UKL2 卡严格验证公开 Root -> Management -> Seller -> Customer 七段链、`UKMC1`/`UKSC1`/`UKL2` 域签名、P-256 SPKI 指纹、产品/命名空间权限和生命周期；UKL2 失败不会降级为旧格式。非 UKL2 的旧两段卡仍走固定产品公钥路径，`HA-` 机器码及 `expiresAtUtc` 永久/限时语义保持兼容。

当前 DLL Runtime 已支持：

- `health`
- `definition`
- `status`
- `logs.tail`
- `resolve`（只读；目标模块未加载时返回 `module_not_loaded`）
- `hook.set`（放行 `init` / `wood` / `stone` / `iron` / `research_instant`；DLL 注入成功后会自动启用 `init` / `wood` / `stone` / `iron` 捕获 Hook）
- `feature.param.get` / `feature.param.set`（参数化倍率框架；资源获取、研究速度和容量倍率通过 managed semantic ECS bridge 应用）
- `feature.verify`（只读返回 SDK 线索、状态、参数和 CE/Burst 下一步验证点）
- `feature.state` / `feature.set`（当前支持 `instant_build`、`instant_train`、`free_build_train` 的 managed native SandboxCheats proxy 实验开关；`sandbox_mode` 保留为内部/IPC 诊断恢复路径，不在 Overlay 展示）
- `feature.tick`（周期性应用 managed semantic ECS 功能和倍率补偿）
- `sponsor.status` / `sponsor.activate`（支持 Hero Academy Trainer 通用卡和本游戏独立卡；状态中的 `issuer` 为 `master` 或 `game`）
- `unit.current` / `unit.set`（人物编辑器高级功能；读取并编辑当前选中单位字段，要求已赞助解锁）
- `hotkey.list` / `hotkey.set` / `hotkey.clear` / `hotkey.trigger`（默认 `F10` 切换 Overlay；配置保存到 `%LOCALAPPDATA%\DiplomacyTrainer\settings.json`）
- `resource.read`
- `resource.write`
- `resource.batchWrite`（批量资源写入；先校验 `payload.resources` 中所有资源名和 `int32` 值，再逐项调用已验证的资源写入路径）
- `overlay.status` / `overlay.show` / `overlay.hide` / `overlay.toggle`（Phase 10 交互式 Overlay）
- `shutdown`

当前 Phase Gate 错误码：

- 未解锁 Hook：`phase_gate_locked`
- 参数值越界：`write_rejected`
- 资源捕获尚未建立：`resource_state_unresolved`
- `resource.write` 缺少 `payload.name` 或 numeric `payload.value`：`invalid_request`
- `resource.batchWrite` 缺少 `payload.resources`、资源名未知、重复资源名或非整数值：`invalid_request`；任一值超出 `int32`：`write_rejected`
- managed 功能桥不可用：`managed_feature_unavailable`；托管桥失败时 payload 会给出 `applied:false`、`available:false` 或具体 `reason`
- `soul`/`coin` 正常应返回 `source:"managed_bridge"`，表示已通过 ECS `CurrentSouls` / `CurrentMoney` 单例读写真值；`source:"mono_static"` 表示仅命中 SDK/Mono 的 `GameState.ResourceState` 缓存诊断路径。如果 `resource.write` 返回 `retained:false`，表示写入仍被权威资源系统覆盖，需要继续检查资源提交链。

Phase 10 起 DLL 内置一个交互式 Overlay 面板，默认隐藏，按 `F10` 显示/隐藏。正常一键注入会自动显示 Overlay；顶部状态栏展示 PID、模块、签名、资源状态。主体是可滚动瀑布流：Resource Editor 分区提供资源数值输入、单项 Apply 和 Apply all；单项 Apply 或输入框回车发送 `resource.write`，Apply all 只提交当前 ready 资源的输入值作为一次 `resource.batchWrite` 发送。Multipliers 分区提供 `resource_gain_multiplier`、`research_speed_multiplier`、`resource_capacity_multiplier` 的 slider/input 参数卡，参数写入后通过托管 ECS 桥应用。Experimental Hooks 分区保留 `research_instant` 开关，并将 `instant_build`、`instant_train`、`free_build_train` 作为 managed native SandboxCheats proxy toggle 显示；这些开关会在启用期间临时切入 Sandbox mission type 并在关闭/退出时恢复。`sandbox_mode` 只保留为 IPC/恢复路径，不再显示为独立卡片。各分区标题右侧的 Show/Hide 可折叠细节；滚轮只滚动内容，缩放改为拖动右下角把手，标题区可拖动主窗口。底部 Unit Editor / 兵种编辑按钮是赞助高级功能：未解锁时可复制 `HA-` 机器码、输入离线赞助码，验签成功后才会打开可调整大小的当前选中单位编辑窗口；中文字段名和状态文案跟随主 GUI 语言切换，字体和行距随副窗口尺寸自适应。

## 构建与验证

生成 manifest 和 C++ header：

```powershell
python .\tools\export_feature_manifest.py
```

运行 Python manifest 测试：

```powershell
python -m unittest discover -s .\tests -p "test_*.py"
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

可用 `-ReleaseVersion 0.3.4` 指定发布版本；默认使用当前增量版本。脚本默认串行构建 native 目标，避免 MinGW Makefiles 在本机并行启动 CMake helper 时出现 `Access denied`；如需调整可传 `-BuildParallelism 2` 或更高值。

默认输出：

```text
..\构建产物\
  release\v0.3.4\
    DiplomacyTrainer.dll
    DiplomacyTrainer.exe
  release\DiplomacyTrainerDll-v0.3.4.zip
  dev\v0.3.4\
    manifest\
    verification\
    README_RELEASE.md
  manifest\
  logs\
  coverage\
  reports\release-verification.json
```

用户 Release 目录只包含 `DiplomacyTrainer.exe` 和 `DiplomacyTrainer.dll`，可独立复制到空目录使用；manifest、schema、README、验证矩阵、覆盖率和 release notes 放在 `dev\<version>`、`manifest`、`reports`、`coverage`、`logs` 等开发产物目录中。游戏运行后，在发布目录双击：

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
