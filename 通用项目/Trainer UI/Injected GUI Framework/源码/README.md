# Injected GUI Framework

DLL 版与 BepInEx 版共用的内部注入式 GUI 框架源码放在此处。

适用范围：

- DLL 注入版游戏内 GUI
- BepInEx 插件版游戏内 GUI
- 两者共享的 IMGUI、热键、菜单、样式、状态同步和本地化接口

若某个加载方式需要差异化代码，优先在本框架内划分轻量 adapter，而不是拆出两套重复 GUI 框架。

目录约定：

- `Common`：跨 Unity / UE / Native 复用的 UI 状态模型、控件定义、主题、硬编码双语文本接口。
- `Unity`：Unity 游戏适配，包括 BepInEx、Unity IMGUI、注入式 Unity 运行时桥接。
- `UE`：Unreal Engine 游戏适配。
- `Native`：非 Unity / UE 的原生或自研引擎适配。

本地化约定：

- BepInEx 等替换式/插件式实现可以加载 `Localization Package`。
- 注入器直接注入的 DLL 版本默认使用硬编码英语和中文两种模式，避免依赖外部资源文件。

构建输出放入同级 `构建产物` 目录。
