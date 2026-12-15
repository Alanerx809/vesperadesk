 <div align="center">

# VesperaDesk

**A lightweight Windows desktop workspace for everyday productivity and development.**

Built with **C++20**, **Win32**, **DirectX 11** and **Dear ImGui**.

[![GitHub Stars](https://img.shields.io/github/stars/Alanerx809/vesperadesk?style=for-the-badge)](https://github.com/Alanerx809/vesperadesk/stargazers)
[![GitHub Forks](https://img.shields.io/github/forks/Alanerx809/vesperadesk?style=for-the-badge)](https://github.com/Alanerx809/vesperadesk/forks)
[![GitHub Issues](https://img.shields.io/github/issues/Alanerx809/vesperadesk?style=for-the-badge)](https://github.com/Alanerx809/vesperadesk/issues)
[![License](https://img.shields.io/github/license/Alanerx809/vesperadesk?style=for-the-badge)](LICENSE)
[![Last Commit](https://img.shields.io/github/last-commit/Alanerx809/vesperadesk?style=for-the-badge)](https://github.com/Alanerx809/vesperadesk/commits/main)

</div>

---

## Overview

VesperaDesk brings useful desktop tools together in one native Windows application. Its tabbed workspace lets you switch between utilities without keeping several separate windows open.

The application is designed around local workflows: project shortcuts, clipboard access, notes, application management and system monitoring. User data is stored locally on the computer.

## Screenshots

### Apps & Clock

Browse detected desktop applications, search by name or category, and organize apps into collections.

<p align="center">
  <img src="screenshots/apps-and-clock.png" alt="VesperaDesk - Apps & Clock" width="900">
</p>

### Drop-Zone Shelf

Keep files temporarily accessible in a drop-zone workspace, with configurable expiration and cleanup controls.

<p align="center">
  <img src="screenshots/drop-zone-shelf.png" alt="VesperaDesk - Drop-Zone Shelf" width="900">
</p>

### Quick Notes / Scratchpad

A quick place to create and manage notes, with optional Markdown preview.

<p align="center">
  <img src="screenshots/quick-notes.png" alt="VesperaDesk - Quick Notes" width="900">
</p>

### Resource Watchdog

Monitor running processes and system resource usage, including CPU and RAM warning thresholds.

<p align="center">
  <img src="screenshots/watchdog.png" alt="VesperaDesk - Resource Watchdog" width="900">
</p>

### Overlay Mode

Access VesperaDesk through its compact overlay / drop-zone mode without using the full workspace window.

<p align="center">
  <img src="screenshots/overlay-mode.png" alt="VesperaDesk - Overlay Mode" width="900">
</p>

## Features

| Module | Description |
|---|---|
| **Apps & Clock** | Browse scanned desktop applications, search by name or category, add custom apps, and organize collections. |
| **Drop-Zone Shelf** | Keep files temporarily accessible in a drop-zone workspace, with configurable expiration and cleanup controls. |
| **Dev Launcher** | Save development projects with descriptions, tags, status, local paths, repository URLs and icon paths. |
| **Scratchpad** | Create and manage local notes, with optional Markdown preview. |
| **Watchdog** | Monitor running processes and system resource usage, with configurable CPU/RAM warning thresholds. |
| **Deduplicator** | Find duplicate files to help maintain an organized workspace. |

Additional desktop integration includes:

- Tabbed workspace with multiple modules.
- System tray icon and context menu.
- Overlay / drop-zone mode.
- Fullscreen toggle.
- Local project-file import and drive scanning for `.vesperaproj` files.
- Local application data storage.

## Technology Stack

- **Language:** C++20
- **Platform:** Windows (Win32)
- **UI:** Dear ImGui
- **Rendering:** DirectX 11
- **Build system:** CMake 3.20+
- **Dependency management:** CMake FetchContent
- **Dear ImGui version:** 1.91.5

## Requirements

- Windows 10 or Windows 11
- CMake 3.20 or newer
- A C++20-compatible compiler (MSVC or MinGW)
- Windows SDK with DirectX 11 libraries
- Git (used by CMake FetchContent to download Dear ImGui)

## Build

Clone the repository:

```powershell
git clone https://github.com/Alanerx809/vesperadesk.git
cd vesperadesk
```

Configure and build with CMake:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

The executable target is named `VesperaDesk`.

> CMake FetchContent downloads Dear ImGui during configuration. With MinGW, the project configures the `-municode` linker option.

## Usage

1. Build and launch `VesperaDesk`.
2. Select a module from the left sidebar.
3. Open modules in workspace tabs and switch between them as needed.
4. Add applications or project entries manually, or import/scan `.vesperaproj` files where supported.
5. Use the system tray menu for quick access to the main window, overlay mode and exit.

## Data Storage

VesperaDesk stores application data locally in:

```text
%LocalAppData%\VesperaDesk
```

The directory is created automatically when the application starts.

## Project File Format

The repository includes an example `.vesperaproj` file. Project entries can contain values such as:

```text
icon_path: C:\Path\To\Icon.png
project_path: C:\Path\To\Project
github_link: https://github.com/example/repository
```

## Current Limitations

- VesperaDesk currently targets Windows only.
- The repository does not currently include automated tests or packaging scripts.
- Some modules require access to local resources such as files, running processes, clipboard contents and installed applications.

## License

VesperaDesk is licensed under the **MIT License**. See [LICENSE](LICENSE) for details.

---

<div align="center">

**VesperaDesk** · A personal desktop workspace

</div>
