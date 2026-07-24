# DNO DLL 注入版

本目录是 `Diplomacy Is Not An Option` Trainer 的 DLL 注入主开发线。它负责 Injector、Native DLL Runtime、Hook/恢复、IPC、managed bridge、测试和发布包；当前 Git 根为：

```text
D:\Documents\Trainer\Diplomacy Is Not An Option
```

当前工作分支为 `main`。完整边界和安全约束见本目录的 `AGENTS.md`。

## 目录边界

| 路径 | 职责 |
|---|---|
| `源码/native/DiplomacyTrainerInjector` | 注入器 |
| `源码/native/DiplomacyTrainerDll` | 游戏进程内 Native DLL Runtime、Hook 和恢复 |
| `源码/ipc` | IPC 相关实现资料和生成输入 |
| `源码/managed/DiplomacyTrainerManagedBridge` | managed bridge |
| `源码/tests` | 单元测试、测试宿主、集成验证记录和 fixture 说明 |
| `源码/scripts` | 构建、只读验证、Hook 验证和写入验证入口 |
| `构建产物` | build、release、manifest、coverage、logs、reports、dev 和归档输出 |

协议细节不在本 README 重复定义，统一遵循 DNO 根目录的 `Trainer UI/PROJECT_BOUNDARY_AND_RECOVERY_BASELINE.md` 以及源码侧现有协议文档。

## 入口

开发计划：

```text
源码\INTERNAL_TRAINER_DEVELOPMENT_PLAN.md
```

使用和运行说明：

```text
源码\USAGE.md
源码\README.md
```

构建发布：

```powershell
.\源码\scripts\build-release.ps1
```

分阶段验证入口：

```powershell
.\源码\scripts\verify-readonly.ps1
.\源码\scripts\verify-resource-hooks.ps1
.\源码\scripts\verify-write-features.ps1
```

本次初始化只登记入口，不运行测试、构建、实机验证或发布脚本。

## 恢复后接手

1. 在 `D:\Documents\Trainer\Diplomacy Is Not An Option` 检查 Git 根、分支和工作树状态。
2. 阅读 `..\PROJECT_BOUNDARY_AND_RECOVERY_BASELINE.md` 和 `..\PROJECT_ROADMAP.md`。
3. 阅读 `源码\INTERNAL_TRAINER_DEVELOPMENT_PLAN.md`，确认当前 Phase、Gate 和恢复要求。
4. 检查 `源码\tests\integration\records` 与 `构建产物\reports` 中的既有验证记录。
5. 再根据任务进入 Injector、Runtime、Hook/恢复、IPC、managed bridge、测试或发布入口。

Standalone 仅作为兼容、行为参考和回滚材料；AppUI、Keygen、Framework 不属于本运行线。SDK 原始资料继续从 `..\SDK` 读取，不复制到本目录。

## 禁止事项

- 不修改 Standalone、AppUI、Keygen 或 Framework 的业务代码。
- 不新增或重定义 IPC、授权协议。
- 不触碰私钥、真实激活材料、卖家数据或签发器。
- 不绕过版本确认、原始字节校验、Hook 恢复和 shutdown 路径。
- 不将源码、测试、临时构建输出或发布材料写入 DNO 根目录。
