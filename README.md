# Unifrom（R.E.P.O BepInEx MOD）

------------------------------------------

```
推荐安装方式：BepInEx 插件
```

1. 给 R.E.P.O 安装 BepInEx 6（Mono 版）。
2. 启动一次游戏，让 BepInEx 生成 `BepInEx` 目录。
3. 将构建产物 `UnifromCheat_REPO.dll` 放入：

   `R.E.P.O\BepInEx\plugins\`

4. 启动游戏。进入主菜单后，按 `Insert`、`Right Alt` 或 `F11` 打开/关闭 Unifrom 菜单。

本分支的 Release 构建会把 DLL 输出到：

`artifacts\bepinex\plugins\UnifromCheat_REPO.dll`

------------------------------------------

```
默认快捷键
```

- 打开/关闭菜单：`Insert`、`Right Alt` 或 `F11`
- 自由视角：`F6`
- 穿墙模式：`Left Alt`
- 隐藏所有视觉效果并锁定菜单：`F9`

加载成功后，MOD 会自动延迟打开一次菜单。如果没有看到菜单，可先在游戏主菜单或进入房间后按 `Insert`、`Right Alt` 或 `F11` 试一次。

------------------------------------------

```
兼容方式：SharpMonoInjector 直接注入
```

如果你仍想使用注入器，可以选择 `UnifromCheat_REPO.dll`，然后填写：

- `Namespace`: `UnifromCheat_REPO`
- `Class name`: `Loader`
- `Method name`: `Load`

卸载时填写：

- `Namespace`: `UnifromCheat_REPO`
- `Class name`: `Loader`
- `Method name`: `Unload`

如果注入/卸载失败，可查看诊断日志：

`%TEMP%\UnifromInject.log`

------------------------------------------

<b>免责声明</b>

------------------------------------------

本项目仅用于教育目的，帮助学习软件开发原理、游戏机制和 API 调用方式。作者不对本软件的任何未授权使用负责，用户需自行承担使用本软件造成的一切后果。作者不保证使用本程序不会违反游戏规则或开发者制定的许可协议。

本软件按“原样”提供，不附带任何明示或暗示担保。作者不鼓励使用本程序绕过保护机制、违反规则或损害第三方利益。使用前请确认你的行为符合游戏的规则和使用条款。

![加载界面](images/loader_screen.png)
![主菜单](images/main_menu.png)
![截图 1](images/screen1.png)
![截图 2](images/screen2.png)
![截图 3](images/screen3.png)
![截图 4](images/screen4.png)
![截图 5](images/screen5.png)
