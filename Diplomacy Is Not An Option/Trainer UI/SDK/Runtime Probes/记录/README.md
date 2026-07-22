# Runtime Probe 记录

本目录保存跨运行线复用的实机观察记录，例如 CE 发现、IPC debug probe、managed bridge 临时输出、热重载现象和 SDK 校对结论。

建议文件命名：

```text
YYYYMMDD-topic-source.md
YYYYMMDD-topic-source.json
```

记录至少包含：

- 游戏版本、地图/模式、进入场景。
- 修改器版本或测试脚本路径。
- 关键命令、返回值和异常堆栈。
- 对应 SDK 符号或源码文件。
- 结论：可复用、仅诊断、已废弃或需要复查。

运行线自己的自动化测试记录仍放在对应项目的 `源码/tests/integration/records`；这里保留的是 SDK/研究层面的共享证据。
