# Unified Trainer Hub

`Unified AppUI` 是基于 WinUI 3 的可携带 Trainer 游戏库、启动器与部署器。
它管理独立 EXE、DLL 注入器和 BepInEx 三类本地 Trainer 包，但不实现任何
具体游戏的修改逻辑。

## V0.1.0 内容基线（当前发布包 V0.1.5）

- 扫描 `Trainer/packages` 中的本地包。
- 搜索、收藏、最近使用和多版本选择。
- 分别启动游戏与修改器。
- 导入带 `manifest.json` 的本地 ZIP 包。
- 部署并校验 BepInEx 文件。
- 配置与状态跟随程序目录。
- 中文与英文界面。
- 内置 DNO 独立版、DNO DLL 注入器和 Hero Academy 存档修改器三个入口。

在线下载与自动更新只预留接口，不属于 V0.1.0 验收范围。

## 目录

```text
源码/       # 解决方案、文档、测试和脚本
构建产物/   # build/test/publish/package 输出
```

详细设计见 [V0.1.0 架构](源码/docs/V0.1.0-architecture.md)。
发布与使用说明见 [V0.1.5 交付说明](源码/docs/V0.1.5-release.md)。

## 构建

```powershell
& 'D:\Develope\DotNet\dotnet.exe' test '.\源码\UnifiedAppUI.sln' -c Release
& '.\源码\scripts\publish-portable.ps1'
```
