[English](README.md) · [Русский](README.ru.md) · [Español](README.es.md) · [简体中文](README.zh-CN.md)

# DeskPulse

A small Windows 11 x64 desktop widget for CPU, GPU, RAM and VRAM usage. See which apps use the most resources, inspect memory usage or switch to a click-through overlay while playing.

**[Download the portable app](https://github.com/Tsibatov/DeskPulse/releases/latest)** · [MIT license](LICENSE)

Run `DeskPulse.exe` and press **Win+D**. Right-click the tray icon to change the language, refresh interval, display, opacity or startup behavior. Windows selects the initial language, with English as the fallback.

| Shortcut | Action |
| --- | --- |
| Ctrl+Alt+O | Toggle between the desktop widget and overlay |
| Ctrl+Alt+H | Hide or restore the overlay |
| Ctrl+Alt + left drag | Move the overlay |

Select a column to sort apps. Closing a supported window requires confirmation. Save your work first. DeskPulse requests a normal close and never forcibly ends processes.

## Local data

Settings live in `HKCU\Software\DeskPulse`. Freeze diagnostics are off by default. When enabled, each session keeps the last 15 minutes of numeric counters and timestamps in a local CSV under `%LOCALAPPDATA%\DeskPulse\Diagnostics`. Hiding the widget does not stop logging. Older files remain until you remove them. DeskPulse does not upload data. Check screenshots for app names before sharing.

## Build and test

Install Visual Studio 2022 with Desktop development with C++ and the Windows SDK. Run in Command Prompt from the repository root.

```bat
build.cmd out
build.cmd out test
```

The output is `out\DeskPulse.exe`. The tests use live counters, a disposable test window and an isolated desktop. Run them in an interactive Windows session.

The portable build excludes the NVIDIA FrameView SDK. To enable supported FPS and temperature sensors in a local build, install the SDK separately in its default location and run `set DESKPULSE_FRAMEVIEW=1` before building. The SDK has its own license.
