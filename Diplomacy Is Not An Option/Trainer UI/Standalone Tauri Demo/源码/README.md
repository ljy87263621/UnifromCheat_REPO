# Standalone Tauri Demo

这是 Diplomacy 修改器的新客户端 GUI Demo。

## 桌面端构建

```powershell
npm run tauri:build:exe
```

构建成功后会生成桌面程序：

```text
..\构建产物\desktop\diplomacy_trainer_demo.exe
```

完整安装包命令仍保留为：

```powershell
npm run tauri:build
```

该命令需要 WiX 下载成功才能生成 MSI。

## 一键启动开发模式

```powershell
.\start_demo.ps1
```

或：

```powershell
npm run dev:full
```

脚本会自动检查并启动：

- 前端：`http://127.0.0.1:5173`
- Python Bridge：`http://127.0.0.1:8765`

## 启动前端

```powershell
npm install
npm run dev -- --port 5173
```

浏览器打开：

```text
http://127.0.0.1:5173
```

## 启动 Python Bridge

在 `Standalone版/源码` 目录运行：

```powershell
D:\Environment\Python\Python313\python.exe .\run_bridge.py --port 8765
```

前端会优先连接：

```text
http://127.0.0.1:8765
```

Bridge 在线时，附加、Hook、资源读写、研究写入会调用现有 Python Standalone 后端。Bridge 不在线时，前端自动回退到 mock adapter，方便只调 GUI。

## 功能测试流程

打开前端后进入 `功能测试` 页面，建议按顺序执行：

1. `Bridge 检查`
2. `附加进程`
3. `启用 Init Hook`
4. 进入游戏存档，让资源数值发生一次刷新
5. 选择测试资源，执行 `读取资源`
6. 输入测试值，执行 `写入资源`
7. `启用研究读取 Hook`
8. 进入游戏触发一次研究进度刷新
9. 设置研究进度滑块，执行 `写入研究进度`

每一步都会显示 `待测试 / 通过 / 失败`，详细错误会写入日志面板。

注意：资源写入和研究写入会调用真实后端，请只在测试存档中操作。

## 当前限制

- `npm run tauri:build:exe` 已验证可生成桌面端 exe。
- `npm run tauri:build` 的 MSI 打包依赖 WiX 下载；网络超时时可先使用 exe 进行功能测试。
- 真实内存操作仍依赖游戏进程已启动，并且需要现有后端能成功附加和解析签名。
