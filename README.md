# Spacee

Spacee is a cross-platform C++ disk space utility.

## Current layout

- `spacee_disk`: disk interaction library with a common `IDiskService` interface and platform-specific implementations for Windows, Linux, and macOS.
- `spacee_ui`: UI interaction library with a shared UI host interface, Qt Widgets backend, headless fallback, and the Spacee light theme.
- `spacee`: bootstrap executable that links both libraries and shows disk spaces through the selected UI host.

## Build

Install one C++ toolchain first. On Windows the easiest option is Visual Studio
or Visual Studio Build Tools with the "Desktop development with C++" workload.

Qt UI is enabled automatically when CMake can find Qt Widgets. If Qt is not in a
standard CMake search path, pass the Qt kit path:

```sh
cmake --preset vs2026 -D CMAKE_PREFIX_PATH=C:\Qt\6.8.0\msvc2022_64
cmake --build --preset vs2026-debug
```

Or set `QTDIR` to the Qt kit directory and use the Qt preset:

```sh
cmake --preset vs2026-qt
cmake --build --preset vs2026-qt-debug
```

Local Qt kits from the Qt 5.9.9 mirror use this layout:

```text
qt/
  archives/
    msvc_64/
    clang_64/
    gcc_64/
  5.9.9/
    msvc_64/
    clang_64/
    gcc_64/
```

Put the three archives (`qtbase`, `qtsvg`, `qttools`) into the matching
`qt/5.9.9/<kit>` folder or directly into `qt/archives/<kit>`, then run the
setup script for that platform.

Windows local Qt:

```sh
powershell -ExecutionPolicy Bypass -File ./scripts/setup-qt-windows.ps1
cmake --preset vs2026-local-qt
cmake --build --preset vs2026-local-qt-debug
```

The local Qt preset also deploys Qt runtime files next to `spacee.exe` after
build when `windeployqt` is available from the downloaded `qttools` package.

macOS local Qt:

```sh
bash scripts/setup-qt.sh clang_64
cmake --preset macos-local-qt
cmake --build --preset macos-local-qt-debug
```

Linux local Qt:

```sh
bash scripts/setup-qt.sh gcc_64
cmake --preset linux-local-qt
cmake --build --preset linux-local-qt-debug
```

The Unix setup script should be run on the target Unix platform so symlinks in
macOS frameworks and Linux shared libraries are preserved correctly. The
downloaded Qt files live under `qt/`, which is ignored by Git.

Visual Studio 2022:

```sh
cmake --preset vs2022
cmake --build --preset vs2022-debug
```

Visual Studio 2026:

```sh
cmake --preset vs2026
cmake --build --preset vs2026-debug
```

Ninja or MinGW can also be used if the corresponding compiler and build tool
are available in `PATH`:

```sh
cmake --preset ninja
cmake --build --preset ninja-debug
```

```sh
cmake --preset mingw
cmake --build --preset mingw-debug
```
