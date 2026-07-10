# DLL 注入版验证矩阵

| 阶段 | 命令/场景 | 写目标进程内存 | 当前状态 | 记录位置 |
|---|---|---:|---|---|
| Runtime smoke | `diplomacy_runtime_smoke` | 否 | 自动测试通过 | CTest 输出 |
| DLL LoadLibrary smoke | `diplomacy_dll_load_smoke` | 否 | 自动测试通过 | CTest 输出 |
| Resolver unit | `diplomacy_resolver_tests` | 否 | 自动测试通过 | CTest 输出 |
| Hook harness | `diplomacy_hook_tests` | 仅测试内存页 | 自动测试通过 | CTest 输出 |
| ResourceState unit | `diplomacy_resource_state_tests` | 仅测试进程内存页 | 自动测试通过 | CTest 输出 |
| Injector test host | `diplomacy_injector_remote_host` | 仅测试宿主进程注入 DLL | 自动测试通过 | CTest 输出 |
| Phase 5 read-only live | `scripts/verify-readonly.ps1` | 否，禁止 `hook.set` / `resource.write` | 已通过：`health` / `definition` / `resolve` / `status` / `logs.tail` / `shutdown` | `tests/integration/records/readonly-live-20260709-143248.json` |
| Phase 6 resource hooks | `scripts/verify-resource-hooks.ps1` | 是，仅 capture hooks；shutdown 恢复 | 已通过旧四项：`init` / `wood` / `stone` / `iron` 启用，`food` / `wood` / `stone` / `iron` 可读；当前脚本已扩展为读取 `soul` / `coin`，待下次游戏运行补新版实机记录 | `tests/integration/records/resource-hooks-live-20260709-152332.json` |
| Phase 7 writes | `scripts/verify-write-features.ps1` | 是，`resource.write` 写回当前 wood 值；`research_instant` 启用后 shutdown 恢复 | 已通过：资源即时写入和 `research_instant` 可验证，shutdown 恢复 | `tests/integration/records/write-features-live-20260709-162304.json` |
| Phase 8 IPC contract | DLL IPC protocol: `definition` / `status` / `hook.set` / `resource.read` / `resource.write` | 否，矩阵只记录 DLL 端协议；GUI 实现不进入 DLL 发布包 | 已通过：Runtime smoke、Phase 5/6/7 实机记录覆盖协议 envelope、active map、资源读写和错误路径 | CTest 输出与 `tests/integration/records/*.json` |
| Phase 9 release package | `scripts/build-release.ps1` | 否，构建和打包本地 DLL/EXE | 发布脚本生成 Release 包、manifest/schema/README、logs、coverage、verification report；包内只有 `DiplomacyTrainer.exe` 一个启动 EXE；不覆盖 Standalone 产物 | `构建产物/reports/release-verification.json` |
| Phase 10 interactive overlay | `overlay.status` / `overlay.toggle` / `overlay.hide` and F10 hotkey loop | 是，仅用户点击 Apply 或切换写入功能时 | 自动测试通过：Runtime smoke 覆盖 overlay IPC、Resources snapshot、交互模式和即时写入说明；Overlay 使用双缓冲、接收鼠标焦点，并在游戏最小化时隐藏 | CTest 输出与本轮 release/manual 记录 |
| Current instance release injection | `DiplomacyTrainer.exe --pid 45036 --timeout-ms 12000` | 是，自动启用 `init` / `wood` / `stone` / `iron` 捕获 Hook；未启用 `research_instant` | 已通过：release 包一键 EXE 注入、Named Pipe 在线、Overlay `interactive` 且 visible、资源值可读；Runtime 保持 active 供手动测试 | `tests/integration/records/phase10-release-oneclick-injection-20260709-192056.json` |

Phase 5 前禁止对真实游戏进程写入 Hook。Phase 7 前禁止写资源数值。Phase 10 起 DLL 注入成功后自动启用 `init` / `wood` / `stone` / `iron` 捕获 Hook；资源写入和 `research_instant` 仍必须由用户通过 Overlay、IPC 或验证脚本显式触发。
