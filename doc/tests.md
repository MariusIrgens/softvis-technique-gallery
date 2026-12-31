# Tests

Use `tests/` for focused checks of application behavior. Developers and
coding agents can add a check when a new feature needs verification or
when a bug can be reproduced in a test. Start with a small input and an
expected result, such as the model values a layout receives.

Visual First runs its own architecture constraint checks on audited source
scans. [Constraints](constraints.md)

## Run the checks

The starter includes a Qt Test executable defined in
`tests/starter-checks.pro`. Use the same Qt 6 kit as the application and
run this from the project root. [Build and Package](build.md)

```sh
mkdir -p build/checks
(
    cd build/checks &&
    qmake6 ../../tests/starter-checks.pro &&
    make &&
    ./app/starter-checks
)
```

To run just one check, pass its method name to the executable. The
starter includes `sampleValues` as a small model test.

```sh
./build/checks/app/starter-checks sampleValues
```

## Add a check

1. Add a method under `private slots:` in `tests/starterchecks.h` and
   implement it in `tests/starterchecks.cpp`. Use assertions such as
   `QCOMPARE` to compare a result with its expected value.
2. If you add test files or need another application class, list its
   source and header in `tests/starter-checks.pro`. Application source
   paths are relative to `tests/`, such as `../src/model/itemcollection.cpp`.
   Rerun qmake after editing the test project file.
3. Run the relevant check while developing and run the test executable
   again after the change. Report the commands run and their results when
   handing off the work.

The supplied test uses `QTEST_GUILESS_MAIN` for model checks. For widget
tests, add the `widgets` module to the test project, remove `QT -= gui`,
and use `QTEST_MAIN` in the test source. When running widget checks without
a desktop session, use `QT_QPA_PLATFORM=offscreen` if your Qt kit
provides that platform plugin. [Qt Test](https://doc.qt.io/qt-6/qttest-index.html)

Keep the test sources and project file in `tests/` and let qmake and Make
write their output to `build/checks/`. [Folder Structure](folder-structure.md)
