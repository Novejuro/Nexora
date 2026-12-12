# Nexora Launcher

Nexora is an independent, early-stage Minecraft launcher project. Account sign-in and installation are still planned.

[![Made with Slint](https://raw.githubusercontent.com/slint-ui/slint/02bb0be28ad031bb84240ae752561f508e1e18e4/logo/MadeWithSlint-logo-whitebg.png)](https://slint.dev/)

## Project status

Windows builds and individual download and configuration checks have passed locally. A complete Minecraft demo launch remains unverified. The CI workflow builds for Windows, Ubuntu and macOS. Runtime behavior on Ubuntu and macOS still needs testing.

Play lets you select a Java Edition game directory and an installed version below the landscape. Installations currently shows only its page heading. See the [architecture notes](docs/architecture.md) for implementation details.

Each startup selects Nexora's own `.minecraft` beside the executable and creates its `versions` directory if missing. The Official option reads `%APPDATA%\.minecraft` on Windows, `~/.minecraft` on Ubuntu, or `~/Library/Application Support/minecraft` on macOS.

Open **Game directory** and choose **+ Add directory** to select an existing game root with the system folder picker. Select the folder containing `versions`. Canceling keeps the current directory and version. Custom paths and selections last for the current session. Selecting a directory rescans it. The version list shows **None** when no clients are detected.

**Play Demo** requires a trusted modern vanilla client JAR and matching version JSON. Nexora verifies libraries and assets and downloads missing or damaged dependencies from Mojang over HTTPS. Hover over the progress bar to see the current file or activity. Progress counts files within each preparation stage. A full bar indicates that the Java process has started. Legacy native extraction and inherited profiles are unsupported.

## Settings

Nexora loads `config.json` from the user preferences folder on every startup (`%APPDATA%\Nexora` on Windows). When the file is missing, Nexora creates it with defaults and imports the Java path and nonempty arguments from `launch.conf` if present. Empty strings saved in JSON stay empty. If loading fails, Nexora leaves the file untouched and runs with temporary settings.

**Java runtimes** scans installed runtimes at startup and on request. Automatic mode matches the selected game's Java major version, including inherited requirements. Older manifests without a requirement default to Java 8. With no game selected, the newest detected major is shown. A manual selection persists across restarts. Settings warns when the selected Java major version differs from the game's requirement. Play Demo blocks launch if the runtime is missing or its major version differs. Choose **Automatic** or select a matching runtime in Settings.

**Launch arguments** starts with editable JVM arguments (`-Xmx4G -XX:+UseG1GC`) and game arguments (`--width 1280 --height 720`). **Reset** restores both defaults without changing the Java runtime. **Clear** empties both fields. Use **Save arguments** to persist edits, including empty values, in the user's Nexora preferences folder. Arguments are stored as plain text and applied on launch. Avoid entering credentials.

## Build

Install Git, CMake 4.0 or newer, Ninja, a C++23-capable Clang toolchain, and Rust 1.95 or newer with Cargo. On Windows, the MSYS2 CLANG64 package `mingw-w64-clang-x86_64-rust` provides a compatible Rust compiler and Cargo. On macOS, use Apple Clang and the OpenGL framework from the macOS SDK. On Ubuntu, install `xorg-dev`, `libgl1-mesa-dev`, `libfontconfig1-dev`, and `libsoup-3.0-dev`.

If you previously built with GCC in this checkout, move or delete the old `build/` directory before configuring with Clang.

From the repository root, initialize the pinned dependencies and configure a fresh build tree. The shared Release preset selects Ninja. Pass both compiler names explicitly to select Clang.

```sh
git submodule update --init --recursive
cmake --preset Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build --preset Release --parallel
```

Expect network access on the first build for submodules, Cargo dependencies, and Corrosion if a suitable installation is unavailable. The Release build preset targets `Nexora`. The executable is written to `build/Nexora` or `build/Nexora.exe`.

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) for development and review expectations. Community participation is covered by the [Code of Conduct](CODE_OF_CONDUCT.md).

## License

Nexora's own code is licensed under the [Apache License 2.0](LICENSE). Third-party components and assets retain their respective terms.

| Component | Terms used by Nexora |
| --- | --- |
| Slint framework | [Slint Royalty-free Desktop, Mobile, and Web Applications License 2.0](https://github.com/slint-ui/slint/blob/02bb0be28ad031bb84240ae752561f508e1e18e4/LICENSES/LicenseRef-Slint-Royalty-free-2.0.md) for integration in the desktop application. The [upstream license overview](https://github.com/slint-ui/slint/blob/02bb0be28ad031bb84240ae752561f508e1e18e4/LICENSE.md) explains the GPLv3 and commercial alternatives. |
| SDL3 | [zlib license](https://github.com/libsdl-org/SDL/blob/c8da179691f909734cd1b124c930e49311428996/LICENSE.txt). |
| libsoup 3 (Linux) | [GNU Lesser General Public License 2.1 or later](https://gitlab.gnome.org/GNOME/libsoup/-/blob/main/COPYING). Linux builds link to the system library. If bundling it, preserve its notices, include the license, and meet the applicable source and relinking requirements. |
| Noto Sans CJK SC font | [SIL Open Font License 1.1](assets/font/OFL.txt). Retain the font's copyright notice and license when redistributing it. |

For Slint attribution, Nexora uses the upstream badge on its public project page. When publishing binaries, keep the badge easily visible on a public page, preferably the download page. The selected license covers Slint integrated in the desktop application and restricts standalone redistribution and applications that expose Slint APIs. Preserve upstream notices and include the licenses and acknowledgments required by the components actually shipped.

## Issues

Use [GitHub Issues](https://github.com/Novejuro/Nexora/issues) for bugs and feature proposals. Report vulnerabilities privately using [SECURITY.md](SECURITY.md).

## Disclaimer

Minecraft and all related names, trademarks, and intellectual property are owned by Mojang Studios and Microsoft. Nexora Launcher is an independent project and is not affiliated with, endorsed by, or sponsored by Mojang Studios or Microsoft.
