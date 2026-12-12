# Architecture

## Desktop interface

Play shares the Slint `DropDown` component in `assets/ui/components/` between the directory and version selectors. Arrow keys move the highlight, Enter confirms, and Escape cancels.

`Nexora::App::run()` creates the Slint window, connects directory callbacks, scans the portable directory, and starts the event loop.

`src/core/Directory` resolves paths and scans direct children of `versions`. Its C++ JSON reader checks the top-level ID against the folder and manifest filename. Inheritance must resolve locally without cycles. The scanner checks the client JAR's ZIP directory for the main class without extracting files. This is a discovery check. It does not verify bytecode, libraries, assets, or launchability.

Revision [cd706d5](https://github.com/Novejuro/Nexora/tree/cd706d5d07464a0dc150ddc0b61e1f7241de0005) used an SDL3 window. Commit [cbeb4b9](https://github.com/Novejuro/Nexora/commit/cbeb4b9bef82e07dbea58f753bf40add865b2b89) added the Slint submodule, and commit `4ba77a8` moved window creation to Slint.

CMake passes the `assets/ui/` project to `slint_target_sources`. Its `slint-project.json` selects `MainWindow.slint` and defines search paths for components and SVGs. The build generates the C++ window interface used by `App.cpp`. The application target has no post-build step that copies the UI files or the Noto font beside the executable.

The window declares a preferred size of 1280 by 720 logical pixels and a minimum of 800 by 500. The toolbar updates the selected page in Slint. The account control emits a callback that the C++ application does not yet handle.

## Build and dependencies

The root CMake project requires CMake 4.0 and C++23 with compiler extensions disabled. The Release preset uses Ninja and configures in `build/obj/`. The [build instructions](../README.md#build) cover Clang selection and migration from an existing GCC build.

Git pins two submodules under `include/`:

| Dependency | Role |
| --- | --- |
| Slint | Compiles the UI and provides the window runtime. Its C++ integration uses Corrosion and requires Rust 1.95 or newer with Cargo. |
| SDL3 | Provides the SDL main header, native message boxes, and the system folder picker. |

The repository carries the Noto Sans CJK SC font under `assets/font/`. See the [license notes](../README.md#license) for redistribution terms.

## Launcher operations

`src/core/Java` checks `JAVA_HOME`, `PATH`, Windows JavaSoft registrations and common platform installation folders. It reads runtime versions from `release` files without executing discovered binaries. The app stores the runtime override and both argument strings in `config.json` under SDL's per-user preference path. Account management and installation remain open design decisions.

`src/core/Launch` prepares the Java argument vector from the selected vanilla manifest, local libraries and saved preferences. SDL3 starts the client in its game directory. A Slint timer polls for exit without blocking the UI.

### Launch preparation

When the user selects **Play Demo**, the app checks that the Java major version matches the game and captures the selected directory, version, runtime and saved arguments. It runs preparation on a background thread. While preparation is active, Play disables directory and version changes and ignores repeated launch requests.

`src/core/Launch/Dependencies.cpp` checks platform libraries, the asset index and individual asset objects against the SHA-1 values in the local version manifest and asset index. Matching files are reused. The client JAR and version manifest must already exist.

`src/core/Download` uses WinHTTP on Windows, Foundation on macOS and libsoup 3 on Linux. Downloads run inside the launcher. The dependency manager writes each download to a temporary file and verifies its checksum before replacing the destination. A failed download or checksum mismatch stops preparation and leaves the existing file in place.

A Slint timer polls the worker every 100 ms. A mutex protects the current activity and progress fraction. Libraries and asset objects each have their own file count. The bar animates when the count is unknown. Hovering shows the activity or file name. A full bar means the Java process started. The launcher does not detect when Minecraft reaches its main menu.

## Validation

The workflow defines compilation jobs for Windows (MSYS2 CLANG64), Ubuntu, and macOS. The Ubuntu job explicitly selects `clang` for C and `clang++` for C++ when configuring the Release preset. Runtime support requires separate verification of window creation, tab navigation, input, display scaling, and shutdown on each platform.
