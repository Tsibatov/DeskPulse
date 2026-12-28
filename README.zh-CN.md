[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · [简体中文](README.zh-CN.md)

# DeskPulse

适用于 Windows 11 x64 的桌面小组件，显示 CPU、GPU、内存和显存使用情况。你可以按资源占用对应用排序，查看内存明细，也可以在游戏中开启悬浮窗。鼠标点击会穿透悬浮窗。

**[下载便携版](https://github.com/Tsibatov/DeskPulse/releases/latest)** · [MIT 许可证](LICENSE)

运行 `DeskPulse.exe`，然后按 **Win+D** 显示桌面。右键单击系统托盘图标，即可更改语言、刷新间隔、显示器、不透明度和登录时启动设置。首次运行时会使用 Windows 界面语言，若暂不支持则使用英语。

- **Ctrl+Alt+O** 在桌面小组件和悬浮窗之间切换。
- **Ctrl+Alt+H** 隐藏或恢复悬浮窗。
- 按住 **Ctrl+Alt**，用鼠标左键拖动悬浮窗即可移动。

单击列标题对应用排序。关闭受支持的窗口前，请先保存工作并确认。DeskPulse 只发送正常的关闭请求，不会强制终止进程。

## 本地数据

设置保存在 `HKCU\Software\DeskPulse`。卡顿诊断默认关闭。开启后，每次运行会在 `%LOCALAPPDATA%\DeskPulse\Diagnostics` 中创建一个 CSV 文件，保留最近 15 分钟的数值指标和时间戳。隐藏小组件不会停止记录。旧文件需要手动删除。DeskPulse 不会上传数据。分享截图前，请检查其中的应用名称。

## 编译和测试

安装 Visual Studio 2022，选择“使用 C++ 的桌面开发”和 Windows SDK。在项目根目录打开命令提示符，运行以下命令。

```bat
build.cmd out
build.cmd out test
```

生成的文件为 `out\DeskPulse.exe`。请在交互式 Windows 会话中运行测试。测试会使用实时性能计数器、临时窗口和独立桌面。

便携版不含 NVIDIA FrameView SDK。如需在兼容设备上查看帧率和温度，请另行将该 SDK 安装到默认目录，并在本地编译前执行 `set DESKPULSE_FRAMEVIEW=1`。该 SDK 受其自身许可协议约束。
