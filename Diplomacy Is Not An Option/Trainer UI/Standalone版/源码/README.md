# Diplomacy Trainer

当前仓库按设计文档拆为两条运行线：

- `Standalone`：独立 Qt 控制界面；默认连接已验证的 DLL 注入运行时，不依赖 Cheat Engine。
- `DLL 注入`：原生注入、特征解析、Hook、资源读写和还原运行时；通过每进程命名管道向 Standalone 提供控制接口。

默认 DLL-IPC 后端复用发布包中的 `DiplomacyTrainer.exe`、`DiplomacyTrainer.dll` 和每进程命名管道。旧 Python + Win32 外部后端仍保留为兼容路线，可用 `--backend external` 显式选择。

## 目录

```text
src/dino_trainer/
  common/          # Standalone 与 DLL 注入共享的特征、PE、签名、x64、Win32 内存工具
  standalone/      # 纯 Python Standalone 后端与 Qt GUI
  dll_injection/   # DLL 注入版运行边界
  localization/    # 中英本地化文本表
  manifests/       # 方案 manifest
```

## 运行

```powershell
python .\run_trainer.py
```

若已知游戏 PID，可避免按进程名搜索：

```powershell
python .\run_trainer.py --backend dll-ipc --pid <PID>
```

GUI 是根据设计文档实现的 Standalone 工作台界面：

- 左侧导航：总览、功能、日志。
- 顶部状态条：附加状态、PID、目标模块、模块基址。
- 功能页：包含资源捕获、资源读写、科技/研究三个子模块。
- 资源子模块：食物、木材、石材、铁、水晶、金币统一提供读取、写入、地址和状态。
- 科技/研究子模块：保留“读取进度 / 瞬间研究”两种模式。DLL-IPC 模式中，原始外部浮点写入会禁用，由 DLL 运行时拥有对应的内存操作和还原生命周期。
- 日志区：记录附加、解析、Hook、读写错误和成功信息。
- 视觉调整：整体为深色控制台主题，滚动区、viewport、表格、输入框和日志都显式使用深色背景，避免 Qt 默认白底漏出。

只读解析检查：

```powershell
python .\run_trainer.py --status --backend dll-ipc --pid <PID>
```

## 当前阶段

- DLL-IPC 后端（默认）：已实现启动既有原生注入器、连接每进程 IPC、状态/Hook/资源读写/安全还原；连接后会隐藏 DLL 的内置 Overlay，避免双控制界面。
- 外部后端（兼容）：保留进程附加、模块查找、PE/AOB 解析、远程代码洞 Hook、资源读取/写入路径。
- SDK 拓展：`SDK_EXPANSION_FEATURES` 已记录 1~10 个候选功能，`/definition` 会导出 `expansions`；具体路线见 `../FEATURE_EXPANSION_ROADMAP.md`。
- GUI：已按设计文档整理为可直接操作的 Standalone 控制台；只保留聚合后的资源初始化入口，研究功能为单入口，下拉选择“读取进度 / 瞬间研究”，资源行统一为 `Read` 和 `Write`。
- 双语：界面支持中文 / English 切换。
- 跨版本：公开功能先用 AOB 解析；Burst 克隆函数允许多命中，优先按候选序号选择，候选不足时回退到 RVA hint 最近项。
- 生产线说明：当前设计文档和已验证后端仍是 Python + Qt 路线；工作区长期规则记录的 WinUI 3 + Windows App SDK + .NET / C++ native core 可作为后续迁移目标，当前机器未安装 .NET 10 SDK / WinUI 模板。

## 测试与覆盖率

```powershell
D:\Environment\Python\Python313\python.exe -m pytest -q
D:\Environment\Python\Python313\python.exe -m pytest --cov=dino_trainer --cov-report=term-missing -q
```

测试套件覆盖 GUI 状态模型、CLI、Bridge API 与 DLL-IPC 适配器。真实 Win32 内存和游戏运行时路径仍须在本机游戏进程中验证。

低覆盖主要集中在真实 Win32 进程内存读写和预留 DLL 注入边界；这些路径需要真实游戏进程或后续 native core 集成测试，不用无进程假测试硬覆盖。

## 注意

如果 CE 里仍有同一地址的脚本处于启用状态，本后端会拒绝叠加 Hook，并在日志中显示当前目标字节不是原始字节。关闭 CE 脚本后再启用独立版 Hook。
