# Build and Package

Edit `starter.pro` to configure the app and the two Build tab actions.
Use a Qt 6 development kit, a C++17 compiler, and Make. The examples use
`qmake6`. Substitute `qmake` or the full path to your kit's executable
as needed. [Qt Setup and Modules](libraries.md)

## Build from Visual First

Choose **Build → Build & Run** to compile and launch the app. Choose
**Build → Package Release** to create a distributable package. The
Console reports progress and errors, and `build/logs/` holds the full logs.

## Choose the local build tools

Open **Settings → Build Tools…** on Linux or macOS to select the installed
**Qt 6 kit (qmake)** and **Make**. **Detect** checks `PATH` and common Qt
installation locations, including Homebrew on macOS. **Browse…** selects
an executable from a custom installation. The dialog checks the Qt version
and shows which tools the build will use. On macOS it also checks the SDK
provided by the active Xcode installation.

**Save** applies the choices to the next build or scan. Clear a path to
use automatic selection. Visual First saves the paths on this machine.
For a session override, start Visual First with `VISUAL_FIRST_QMAKE` set
to an installed Qt 6 `qmake` executable.

If the Console reports a missing or invalid tool, check **Settings → Build
Tools…**. Install the development tools if Detect finds no usable kit.
The build log records the Qt version, executable paths, build directory,
and command arguments. [Qt Setup and Modules](libraries.md)

Visual First uses a fresh shadow build under `build/` when the selected Qt
kit differs from the one already used in the usual build directory. A
kit change also refreshes the compiler settings on the next requested scan.

## Diagnose tool setup from the terminal

Run these commands from the project folder. Use **Copy Status Command** in
**Settings → Build Tools…** to get the full path for the app or AppImage.
Use that same executable for the other commands.

```sh
visual-first build-tools status --json
visual-first build-tools detect --json
visual-first build-tools set --qmake "/path/to/Qt/bin/qmake" --json
visual-first build-tools set --make "/path/to/bin/make" --json
visual-first build-tools reset --tool qmake --json
```

`status` reports the effective tools, their versions, and any setup errors.
`detect` lists validated candidates. Use `--tool qmake` or `--tool make` to
check one tool. `set` validates and saves the supplied local choices, and
`reset` returns a tool to automatic selection. A running Visual First window
reads the saved preferences when its next build or scan begins.

Agents can use the returned executable paths to build from the terminal
with the same kit. If a tool is missing, follow the installation guide and
run detection again. [Qt Setup and Modules](libraries.md)

## Compile from a terminal

Run this from the project root. Coding agents can use it to check that
changes compile. Rerun qmake after editing `starter.pro`. Use a separate
build directory when switching Qt kits. Both targets include
[`src/gallery.pri`](../src/gallery.pri). Rerun qmake for each target
after changing the shared class list.

```sh
mkdir -p build
(
    cd build &&
    qmake6 ../starter.pro &&
    make
)
```

The executable is `build/app/technique-gallery` on Linux. The application
bundle is `build/app/Technique Gallery.app` on macOS. In `starter.pro`,
`TARGET` sets the executable name and `APP_DISPLAY_NAME` sets the bundle
name. The project file sets the output directories with `DESTDIR`,
`OBJECTS_DIR`, and `MOC_DIR`. [qmake variables](https://doc.qt.io/qt-6/qmake-variable-reference.html)

## Compiler settings for scans

Visual First collects compiler commands from the native qmake build when
scanning. It uses the app target's settings for application sources and
the test target's settings for tests, including Qt Test. Keep the shared
sources in `src/gallery.pri` and the target-specific sources in `starter.pro`
and `tests/starter-checks.pro` current. The scanner
can prepare missing Makefiles through the selected Qt kit and keeps the
resolved commands in memory for later scans. [Tests](tests.md)

After a scan, use **Debug → Export Compiler Commands** or the
`snapshot compile-commands` query to check the include paths, defines,
and SDK options used by Clang. The exported JSON is a diagnostic report.
[Compiler commands](snapshot-queries.md#inspect-compiler-commands)

`build/compile_flags.txt` can supply a shared list of flags for sources
that lack a compiler command. Projects with other build systems can
provide an existing `compile_commands.json`.

## Change what the Build buttons do

Visual First passes `VISUAL_FIRST_ACTION=run` or
`VISUAL_FIRST_ACTION=package` to qmake and runs the selected Make target.
Both targets are defined at the end of `starter.pro`.
[qmake custom targets](https://doc.qt.io/qt-6/qmake-advanced-usage.html#adding-custom-targets)

| To change | Edit in `starter.pro` |
| --- | --- |
| Qt modules | `QT` near the top of the project file |
| Compiler flags, entry point, or target name | The application settings |
| Shared application classes and resources | `src/gallery.pri` |
| Release display name | `APP_DISPLAY_NAME` |
| Release icon | `APP_ICON_PNG` on Linux and `ICON` on macOS |
| App arguments or working directory | `RUN_ARGUMENTS` or `RUN_DIRECTORY` |
| How the app launches | `run.commands` |
| Where the finished package goes | `PACKAGE_DIRECTORY` |
| How the release is built or packaged | The `package` action's configuration and `package.commands` |
| Which Make target a button runs | `VISUAL_FIRST_RUN_TARGET` or `VISUAL_FIRST_PACKAGE_TARGET` |

## Set the release name and icon

The [editable icon](../assets/icons/technique-gallery.svg) uses the six
teal cells from the gallery header. The rendered files are checked in.
In `starter.pro`, `TARGET` names the executable and release files.
`APP_DISPLAY_NAME` names the Linux launcher and the macOS `.app` bundle.

```qmake
TARGET = technique-gallery
APP_DISPLAY_NAME = "Technique Gallery"
APP_ICON_PNG = $$quote($$PWD/assets/icons/technique-gallery.png)
macx: ICON = $$quote($$PWD/assets/icons/technique-gallery.icns)
```

The Linux launcher and Qt windows use the 512-pixel PNG. On macOS, qmake
embeds the multi-resolution `.icns` for Finder and the Dock. The app leaves
that icon in place when it starts.

After changing the SVG, regenerate the assets on macOS using
`rsvg-convert` and `iconutil` from the project root. These tools are
only needed when changing the artwork. Then rerun qmake and Make.

```sh
set -e
base=assets/icons/technique-gallery
icons=build/icons/technique-gallery.iconset
mkdir -p "$icons"
for size in 16 32 128 256 512; do
    rsvg-convert -w "$size" "$base.svg" -o "$icons/icon_${size}x${size}.png"
    rsvg-convert -w "$((size * 2))" "$base.svg" -o "$icons/icon_${size}x${size}@2x.png"
done
cp "$icons/icon_512x512.png" "$base.png"
iconutil -c icns "$icons" -o "$base.icns"
```

## Run the Build targets from a terminal

The default targets call Visual First’s command-line helpers. They use
`visual-first` on `PATH` or the executable set by `VISUAL_FIRST_BUILD_TOOL`.
Set that variable to the Visual First executable or Linux AppImage when needed.
On macOS, use `Visual First.app/Contents/MacOS/visual-first`.

```sh
export VISUAL_FIRST_BUILD_TOOL="/path/to/visual-first"
```

Use the same variable for terminal builds of earlier templates whose default
command is `viewer`.

To build and launch the app, run this from the project root.

```sh
mkdir -p build
(
    cd build &&
    qmake6 VISUAL_FIRST_ACTION=run ../starter.pro &&
    make run
)
```

The `run` target launches the app in the background. To build and package
a release, run this from the project root.

```sh
mkdir -p build/release
(
    cd build/release &&
    qmake6 VISUAL_FIRST_ACTION=package ../../starter.pro &&
    make package
)
```

Use the configured Make target names if you change them. The default
helpers are `--launch-built-app` and `--package-built-app`. Use
`visual-first --launch-built-app --help` or `visual-first --package-built-app --help`
to see their arguments. The commands in `starter.pro` show the options
passed by the template.

## Release packages

The default package target builds an optimized app under
`build/release/` and puts the finished package in `build/packages/`.
Run it on the target operating system with a Qt kit for the intended CPU
architecture. Test the packaged app on that platform, including features
that use optional Qt modules. [Qt Setup and Modules](libraries.md)

- **Linux** — The default target creates an AppImage. Put `linuxdeploy`
  and its Qt plugin on `PATH` or put the plugin alongside `linuxdeploy`.
  Set `VISUAL_FIRST_LINUXDEPLOY` to select a specific tool. For offline
  packaging, set `LDAI_RUNTIME_FILE` to an AppImage runtime for the
  target CPU. Test the package on the Linux versions you intend to support.
  [linuxdeploy](https://github.com/linuxdeploy/linuxdeploy/releases) ·
  [Qt plugin](https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases) ·
  [AppImage runtime](https://github.com/AppImage/type2-runtime/releases)
- **macOS** — The default target creates a disk image. Use Xcode and a
  Qt kit with `macdeployqt`. Set `VISUAL_FIRST_MAC_SIGNING_IDENTITY`
  and `VISUAL_FIRST_MAC_NOTARY_PROFILE` to sign and notarize the image.
  With both values empty, the target creates a `-local-test.dmg`.
  [Qt macOS deployment](https://doc.qt.io/qt-6/macos-deployment.html) ·
  [Apple notarization](https://developer.apple.com/documentation/security/customizing-the-notarization-workflow/)
