# 源码说明

本目录是 `D:\Documents\Trainer-bepinex` 工作树在 2026-07-09 的 BepInEx 版源码快照，已排除 `.git`、`.codegraph`、`artifacts`、`obj`、外部 GUI 实验和复制日志。

关键入口：

- `BepInExEntry.cs`：传统 BepInEx 插件入口，负责在 `Awake()` 中调用 `Loader.Load()`。
- `Loader.cs`：保留 DLL 注入器使用的 `Load/Unload` 静态入口，BepInEx 版复用 `Load()`。
- `InjectionBootstrapper.cs`：创建 `UnifromLoader` 宿主对象，注册场景加载自愈，保证 `Core` 不因场景切换丢失。
- `Core.cs`：主生命周期、热键轮询、初始化和窗口显示状态。
- `UnifromGUI.cs`：Unity IMGUI 菜单绘制。当前空 GUI 修复点是 `ApplyMenuHintsVisibility()`。
- `Utils/ConfigSystem.cs`：配置保存和恢复。

不建议直接在这个快照目录继续长期开发；继续开发优先使用 `D:\Documents\Trainer-bepinex` worktree，然后把稳定版本同步回本目录。
