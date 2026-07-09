# Diplomacy Is Not An Option 技术栈

| 运行线 | 层级 | 技术选型 | 说明 |
|---|---|---|---|
| Standalone版 | GUI | Python + Qt（PyQt6 / PyQt5 / PySide6 兼容） | 当前按设计文档实现的独立工作台 UI，含总览、资源、Hook、研究和日志 |
| Standalone版 | 后端 | Python + Win32 API | 进程附加、模块查找、内存读写、远程代码洞 Hook |
| Standalone版 | 签名解析 | Python PE/AOB 解析 | 基于 `lib_burst_generated.dll`、RVA hint、候选序号定位 |
| Standalone版 | 配置 | JSON manifest + Python feature specs | 已有 manifest，特征表暂保留 Python 定义 |
| Standalone版 | 本地化 | 内置中英文本表 | `zh-CN` / `en-US`，兼容旧 `zh` / `en` key |
| Standalone Tauri Demo | GUI | Vue 3 + TypeScript + Vite | 新客户端 GUI Demo，用于调整布局、控件和交互 |
| Standalone Tauri Demo | 桌面壳 | Tauri 2.x | 已配置 Tauri 壳，第一版先以 mock adapter 验证 UI |
| Standalone Tauri Demo | 图标 | lucide-vue-next | 工具按钮与导航图标 |
| Standalone Tauri Demo | 样式 | CSS Variables | 深浅主题、状态色、工具台式布局 |
| Standalone版（后续生产迁移） | GUI | WinUI 3 + Windows App SDK Stable + .NET 10 LTS | 工作区长期规则指定的生产方向；当前机器仅有 .NET 8 SDK，尚未创建 WinUI 生产工程 |
| Standalone版（后续生产迁移） | Native Core | C++20 + P/Invoke | 底层进程、内存、注入能力后续迁移目标；当前可运行后端仍为 Python Win32 API |
| DLL注入版 | 注入器 | C++20 + Win32 API | 独立 exe，负责显式选择/校验目标进程并注入 DLL |
| DLL注入版 | DLL Runtime | C++20 Native DLL | 游戏进程内完成模块解析、AOB 匹配、Hook 安装恢复、ResourceState 解析 |
| DLL注入版 | IPC | Named Pipe + UTF-8 JSON line | Standalone GUI 通过 `dll-ipc` backend 调用 DLL 命令 |
| DLL注入版 | 共享层 | `common` / `localization` / `manifests` | 复用 Standalone 已沉淀的特征、文案 key、方案结构，并导出中立 manifest / C++ header |
| 通用 | 测试 | pytest | 当前源码测试入口 |
