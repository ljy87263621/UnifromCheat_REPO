# Standalone GUI Framework

独立 GUI 版 Trainer 的通用界面框架源码放在此处。

适用范围：

- 独立窗口程序
- 外部控制面板
- 不依赖游戏内注入生命周期的 Trainer UI

构建输出放入同级 `构建产物` 目录。

## 当前空框架

当前提供一个不绑定任何游戏进程、模块、Hook 或内存后端的空 GUI 壳：

```powershell
D:\Environment\Python\Python313\python.exe .\run_blank_trainer_gui.py
```

用途：

- 作为所有 Standalone Trainer 的公共 UI 骨架。
- 提供总览、功能模块、数值模块、日志占位区。
- 具体游戏项目应在各自 `游戏名/Trainer UI/Standalone版/源码` 中绑定后端，不要把游戏特定逻辑写入这里。
