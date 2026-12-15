# VesperaDesk

A lightweight Windows desktop workspace built with C++20, DirectX 11, and Dear ImGui. VesperaDesk combines everyday desktop utilities into a single tabbed application, including clipboard capture, application launching, project shortcuts, notes, file deduplication, and system resource monitoring.

## Overview

VesperaDesk is a native Win32 application designed for local, personal productivity workflows. It runs as a desktop app with tray integration, supports an overlay mode, and stores user data locally on the machine.

## Key Features

- **Tabbed workspace**: Open multiple module tabs and switch between workflows in one window.
- **Shelf and Clipboard**: Monitor clipboard activity and keep recent clipboard items accessible.
- **App Hub**: Browse scanned desktop applications, add custom applications, organize entries by category, and manage collections/favorites.
- **Dev Launcher**: Store development project entries with name, description, tags, status, local path, repository URL, and icon path. Open project folders or repositories directly.
- **Project file support**: Import project data from `.vesperaproj` files and scan drives for Vespera project files.
- **Scratchpad**: Create and manage local notes with optional Markdown preview.
- **File Deduplicator**: Identify duplicate files as part of local workspace maintenance.
- **Resource Watchdog**: Monitor running processes and system usage with configurable CPU/RAM warning thresholds.
- **Desktop integration**: System tray icon, tray context menu, overlay/drop-zone mode, and fullscreen toggle.
- **Local persistence**: Application data is stored locally under `%LocalAppData%\VesperaDesk`.

## Technology Stack

- **Language**: C++20
- **Platform**: Windows (Win32)
- **UI**: Dear ImGui
- **Rendering**: DirectX 11
- **Build system**: CMake (minimum 3.20)
- **Dependency management**: CMake FetchContent (Dear ImGui v1.91.5)

## Project Structure

```text
VesperaDesk/
|-- CMakeLists.txt
|-- przyklad.vesperaproj
|-- src/
|   |-- main.cpp
|   |-- MainWindow.*
|   |-- AppCatalog.*
|   |-- AppTheme.*
|   |-- ClipboardMonitor.*
|   |-- DataStorage.*
|   |-- OutboundDragDrop.*
|   |-- ResourceWatchdog.*
|   |-- VectorIcons.*
|   `-- ...
`-- build/                  # Local build output (if generated)
```

## Build Requirements

- Windows 10/11
- CMake 3.20 or newer
- A C++20-compatible compiler (MSVC or MinGW)
- Windows SDK with DirectX 11 libraries
- Git (required by FetchContent to download Dear ImGui during configuration)

## Build Instructions

### Using CMake (Visual Studio generator example)

```powershell
cmake -S . -B build
cmake --build build --config Release
```

The executable target is named `VesperaDesk`.

### Notes

- The project uses `FetchContent` to download Dear ImGui automatically during CMake configuration.
- On MinGW, the project sets the `-municode` linker option.

## Usage

1. Launch `VesperaDesk`.
2. Use the sidebar and tab bar to open the module you need.
3. Add applications or project entries manually, or import/scan `.vesperaproj` files where applicable.
4. Use the tray menu for quick access to open the window, toggle overlay mode, or exit the application.

## Data Storage

VesperaDesk stores local data in:

```text
%LocalAppData%\VesperaDesk
```

This directory is created automatically when the application starts.

## Vespera Project File

The repository includes an example `.vesperaproj` file. A project file can contain fields such as:

```text
icon_path: C:\Path\To\Icon.png
project_path: C:\Path\To\Project
github_link: https://github.com/example/repository
```

## Limitations

- Windows-only application.
- The current repository does not include automated tests or packaging scripts.
- Some features depend on local system access (filesystem, processes, clipboard, installed applications).

## License

No license file is currently included in this repository. Add a license before distributing the project publicly.

---

# VesperaDesk (Polski)

Lekka aplikacja desktopowa dla systemu Windows, zbudowana w C++20, DirectX 11 i Dear ImGui. VesperaDesk łączy codzienne narzędzia biurkowe w jednej aplikacji z zakładkami, w tym przechwytywanie schowka, uruchamianie aplikacji, skróty do projektów, notatki, wyszukiwanie duplikatów plików oraz monitorowanie zasobów systemu.

## Opis

VesperaDesk to natywna aplikacja Win32 zaprojektowana do lokalnej, osobistej organizacji pracy. Działa jako aplikacja desktopowa z integracją z zasobnikiem systemowym, obsługuje tryb nakładki i zapisuje dane użytkownika lokalnie na komputerze.

## Główne funkcje

- **Obszar roboczy z zakładkami**: Otwieranie wielu modułów w zakładkach i przełączanie się między nimi w jednym oknie.
- **Półka i schowek**: Monitorowanie schowka i szybki dostęp do ostatnio skopiowanych elementów.
- **App Hub**: Przeglądanie wykrytych aplikacji desktopowych, dodawanie własnych aplikacji, organizacja według kategorii oraz zarządzanie kolekcjami i ulubionymi.
- **Dev Launcher**: Przechowywanie wpisów projektów deweloperskich z nazwą, opisem, tagami, statusem, ścieżką lokalną, adresem repozytorium i ścieżką do ikony. Szybkie otwieranie folderów projektów lub repozytoriów.
- **Obsługa plików projektu**: Import danych projektu z plików `.vesperaproj` oraz skanowanie dysków w poszukiwaniu plików projektu Vespera.
- **Notatnik (Scratchpad)**: Tworzenie i zarządzanie lokalnymi notatkami z opcjonalnym podglądem Markdown.
- **Wyszukiwanie duplikatów plików**: Pomoc w porządkowaniu plików przez wykrywanie duplikatów.
- **Monitor zasobów (Resource Watchdog)**: Monitorowanie procesów i użycia systemu z konfigurowalnymi progami ostrzeżeń CPU/RAM.
- **Integracja z pulpitem**: Ikona w zasobniku, menu kontekstowe, tryb nakładki/drop-zone oraz przełączanie trybu pełnoekranowego.
- **Lokalny zapis danych**: Dane aplikacji są przechowywane lokalnie w `%LocalAppData%\VesperaDesk`.

## Stos technologiczny

- **Język**: C++20
- **Platforma**: Windows (Win32)
- **Interfejs**: Dear ImGui
- **Renderowanie**: DirectX 11
- **System budowania**: CMake (minimum 3.20)
- **Zależności**: CMake FetchContent (Dear ImGui v1.91.5)

## Struktura projektu

```text
VesperaDesk/
|-- CMakeLists.txt
|-- przyklad.vesperaproj
|-- src/
|   |-- main.cpp
|   |-- MainWindow.*
|   |-- AppCatalog.*
|   |-- AppTheme.*
|   |-- ClipboardMonitor.*
|   |-- DataStorage.*
|   |-- OutboundDragDrop.*
|   |-- ResourceWatchdog.*
|   |-- VectorIcons.*
|   `-- ...
`-- build/                  # Lokalny katalog build (jeśli został wygenerowany)
```

## Wymagania do budowania

- Windows 10/11
- CMake 3.20 lub nowszy
- Kompilator zgodny z C++20 (MSVC lub MinGW)
- Windows SDK z bibliotekami DirectX 11
- Git (wymagany przez FetchContent do pobrania Dear ImGui podczas konfiguracji)

## Instrukcja budowania

### CMake (przykład z generatorem Visual Studio)

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Nazwa docelowego pliku wykonywalnego to `VesperaDesk`.

### Uwagi

- Projekt używa `FetchContent`, aby automatycznie pobrać Dear ImGui podczas konfiguracji CMake.
- W przypadku MinGW projekt ustawia opcję linkera `-municode`.

## Użycie

1. Uruchom `VesperaDesk`.
2. Użyj paska bocznego i paska zakładek, aby otworzyć potrzebny moduł.
3. Dodaj aplikacje lub wpisy projektów ręcznie albo zaimportuj/przeskanuj pliki `.vesperaproj`, jeśli dotyczy.
4. Użyj menu w zasobniku systemowym, aby szybko otworzyć okno, przełączyć tryb nakładki lub zamknąć aplikację.

## Przechowywanie danych

VesperaDesk zapisuje dane lokalnie w:

```text
%LocalAppData%\VesperaDesk
```

Katalog jest tworzony automatycznie przy uruchomieniu aplikacji.

## Plik projektu Vespera

Repozytorium zawiera przykładowy plik `.vesperaproj`. Plik projektu może zawierać pola takie jak:

```text
icon_path: C:\Sciezka\Do\Ikony.png
project_path: C:\Sciezka\Do\Projektu
github_link: https://github.com/example/repository
```

## Ograniczenia

- Aplikacja działa wyłącznie na Windows.
- Repozytorium nie zawiera obecnie testów automatycznych ani skryptów pakujących.
- Część funkcji zależy od dostępu do lokalnego systemu (system plików, procesy, schowek, zainstalowane aplikacje).

## Licencja

To repozytorium nie zawiera obecnie pliku licencji. Przed publiczną dystrybucją projektu należy dodać licencję.
