# Qt Setup and Modules

Technique Gallery uses Qt Widgets for its interface and figure viewer.
Qt Core and Qt GUI provide the data and drawing APIs. Building the app
requires a Qt 6 development installation, a C++17 compiler, and Make.

## Choose a Qt 6 kit

A kit combines a Qt installation and a compatible compiler for the target
operating system and CPU. To check which Qt installation your build uses,
query its qmake executable. Use `qmake` or an absolute path when that is
how your kit provides it. [qmake command-line options](https://doc.qt.io/qt-6/qmake-running.html)

```sh
qmake6 -query QT_VERSION
qmake6 -query QT_INSTALL_PREFIX
```

- **Qt Online Installer.** Select a Qt 6 desktop kit for your OS and CPU
  and the matching [Qt PDF extension](https://wiki.qt.io/QtPDF_Build_Instructions).
  Use Qt Maintenance Tool to add modules to that version later.
  [Install Qt](https://doc.qt.io/qt-6/get-and-install-qt.html)
- **Arch Linux and Omarchy.** Install the development packages for the
  project with `sudo pacman -S --needed base-devel qt6-base qt6-webengine`.
  Use `qmake6` from `PATH`. [Arch Qt PDF files](https://archlinux.org/packages/extra/x86_64/qt6-webengine/files/)
- **Apple Silicon macOS.** Set up Xcode and use a native arm64 terminal.
  For Homebrew Qt, use `brew install qtbase qtwebengine` and use qmake at
  `$(brew --prefix qtbase)/bin/qmake`.
  [Qt macOS requirements](https://doc.qt.io/qt-6/macos.html#supported-configurations) · [Homebrew Qt WebEngine](https://formulae.brew.sh/formula/qtwebengine)

Choose the installed kit in **Settings → Build Tools…**. Use **Detect**
to find an installation or **Browse…** to choose its `qmake` executable.
Visual First accepts Qt 6 development kits and records the selected kit
in the build log. Use that same qmake for terminal builds and tests.
[Build and Package](build.md#choose-the-local-build-tools) · [Tests](tests.md)

## Choose a Qt module

| Module | Common uses | Entry in `QT` |
| --- | --- | --- |
| Qt Core | `QJsonDocument`, `QFile`, `QSettings`, and signals and slots | `core` |
| Qt GUI | 2D drawing with `QPainter` and image handling with `QImage` | `gui` |
| Qt Widgets | Windows, controls, and interactive scenes with `QGraphicsView` | `widgets` |
| Qt PDF | Extract text and render pages with `QPdfDocument` | `pdf` |
| Qt PDF Widgets | Display a document and navigate to a figure in `QPdfView` | `pdfwidgets` |
| Qt Network | Local review connection with `QLocalServer` and `QLocalSocket` | `network` |
| Qt Concurrent | Background rendering of requested review evidence | `concurrent` |
| Qt Multimedia | Sound effects, music, and video playback | `multimedia` |
| Qt Test | Automated checks in the separate `tests/starter-checks.pro` target | `testlib` |

qmake includes `core` and `gui` by default. The application and the
[tests](tests.md) add `widgets`, `pdf`, `pdfwidgets`, `network` and `concurrent`.
When Qt SVG is installed in a separate Homebrew package, the macOS
packaging target links it explicitly so `macdeployqt` includes the framework
for the SVG image plugin. Stage 2 uses the Qt 6.12 PDF rendering overload
that sets an opaque white background for vector figures.
Add modules to the target that uses them. [Qt module reference](https://doc.qt.io/qt-6/qtmodules.html) · [qmake module settings](https://doc.qt.io/qt-6/qmake-variable-reference.html#qt)

## Add a module to the selected kit

1. Find the Qt module that supports the feature on your target platforms.
   If qmake reports an unknown module, check the module name and the kit
   recorded in the build log.
2. Coding agents should name the module, explain why it is needed, and ask
   the user for approval before downloading or installing it. Present the
   package or installer component for the Qt kit in use.
3. After approval, install the module through the same package manager or
   Qt Maintenance Tool. Add its qmake entry to `starter.pro`, then rerun
   qmake and Make or use **Build & Run**.

Discuss alternatives with the user when the Qt module cannot meet the
requirement or the user declines the install.

### Example with game audio

For Qt Multimedia, add the module to the active Qt kit. In Qt Maintenance
Tool, select **Qt Multimedia** for that kit's version. For Homebrew Qt,
the command is `brew install qtmultimedia`. On Arch and Omarchy, use
`sudo pacman -S --needed qt6-multimedia`.
[Homebrew Qt Multimedia](https://formulae.brew.sh/formula/qtmultimedia) · [Arch Qt Multimedia](https://archlinux.org/packages/extra/x86_64/qt6-multimedia/)

Enable the module near the top of `starter.pro` and rebuild.

```qmake
QT += multimedia
```

Use `QSoundEffect` for short sounds such as a click or a game event. Use
`QMediaPlayer` with `QAudioOutput` for music. Run the packaged app on each
target OS and test playback so the release's media backend and libraries
are checked along with the application code.
[QSoundEffect](https://doc.qt.io/qt-6/qsoundeffect.html) · [Qt Multimedia](https://doc.qt.io/qt-6/qtmultimedia-index.html)
