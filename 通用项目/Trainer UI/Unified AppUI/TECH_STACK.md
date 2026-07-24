# Unified AppUI 技术栈

| 运行线 | 层级 | 技术选型 | 说明 |
|---|---|---|---|
| Unified AppUI | GUI | WinUI 3 + Windows App SDK Stable | 游戏库、详情、设置、导入和部署交互 |
| Unified AppUI | Runtime | .NET 10 LTS / C# / XAML | `win-x64` self-contained 便携发布 |
| Unified AppUI | 状态管理 | .NET `INotifyPropertyChanged` | 轻量 MVVM 可观察状态，V0.1.0 不引入额外 UI 工具包依赖 |
| Unified AppUI | 数据 | System.Text.Json | Manifest、便携设置和库状态 |
| Unified AppUI | 包管理 | ZIP + SHA-256 | 本地导入、路径隔离和完整性校验 |
| Unified AppUI | 启动 | .NET Process API + UAC | 分别启动游戏和包自带修改器/注入器 |
| Unified AppUI | 部署 | 受限文件复制 | BepInEx Runtime 或插件文件部署，不执行脚本 |
| Unified AppUI | 测试 | xUnit | 领域、应用和基础设施测试 |
| Unified AppUI | Native Core | V0.1.0 不启用 | App 不直接注入或修改游戏进程 |
