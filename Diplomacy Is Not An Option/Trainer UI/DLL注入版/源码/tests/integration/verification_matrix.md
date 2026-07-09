# DLL 注入版验证矩阵

| 阶段 | 命令/场景 | 写目标进程内存 | 当前状态 | 记录位置 |
|---|---|---:|---|---|
| Runtime smoke | `diplomacy_runtime_smoke` | 否 | 自动测试通过 | CTest 输出 |
| DLL LoadLibrary smoke | `diplomacy_dll_load_smoke` | 否 | 自动测试通过 | CTest 输出 |
| Resolver unit | `diplomacy_resolver_tests` | 否 | 自动测试通过 | CTest 输出 |
| Hook harness | `diplomacy_hook_tests` | 仅测试内存页 | 自动测试通过 | CTest 输出 |
| Injector test host | `diplomacy_injector_remote_host` | 仅测试宿主进程注入 DLL | 自动测试通过 | CTest 输出 |
| Phase 5 read-only live | `scripts/verify-readonly.ps1` | 否，禁止 `hook.set` / `resource.write` | 待真实游戏运行后执行 | `tests/integration/records/` |
| Phase 6 resource hooks | 逐个启用 `init/wood/stone/iron` | 是 | 未开始 | 待补 |
| Phase 7 writes | `resource.write` + `userConfirmed: true` | 是 | 未开始 | 待补 |

Phase 5 前禁止对真实游戏进程写入 Hook。Phase 7 前禁止写资源数值。
