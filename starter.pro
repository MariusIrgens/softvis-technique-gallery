QT += widgets pdf pdfwidgets
CONFIG += c++17
TARGET = technique-gallery

# Set these values to give the release its own name and icon.
APP_DISPLAY_NAME = "Technique Gallery"
APP_ICON_PNG =
# macx: ICON = $$quote($$PWD/assets/icons/starter.icns)

# The Build tab supplies the requested action before qmake reads this file.
!isEmpty(VISUAL_FIRST_ACTION): CONFIG -= debug_and_release debug_and_release_target
equals(VISUAL_FIRST_ACTION, package) {
    CONFIG -= debug
    CONFIG += release
}

DESTDIR = $$quote($$OUT_PWD/app)
OBJECTS_DIR = $$quote($$OUT_PWD/intermediate/obj)
MOC_DIR = $$quote($$OUT_PWD/intermediate/moc)

INCLUDEPATH += $$quote($$PWD/src)
include(lib/app-branding.pri)
# Relink after an edit that changes the selected Qt modules.
PRE_TARGETDEPS += $$quote($$_PRO_FILE_)

RESOURCES += assets/gallery.qrc

SOURCES += \
    src/view/main.cpp \
    src/model/gallerylibrary.cpp \
    src/model/vocabulary.cpp \
    src/view/canvasview.cpp \
    src/view/carddelegate.cpp \
    src/view/galleryview.cpp \
    src/view/gallerystyle.cpp \
    src/view/mainwindow.cpp \
    src/view/techniquedetail.cpp \
    src/view/techniqueeditor.cpp

HEADERS += \
    src/model/gallerylibrary.h \
    src/model/vocabulary.h \
    src/view/canvasview.h \
    src/view/carddelegate.h \
    src/view/galleryview.h \
    src/view/gallerystyle.h \
    src/view/mainwindow.h \
    src/view/techniquedetail.h \
    src/view/techniqueeditor.h

# Edit these targets to change what the Build buttons do.
VISUAL_FIRST_RUN_TARGET = run
VISUAL_FIRST_PACKAGE_TARGET = package
RUN_DIRECTORY = $$quote($$PWD)
RUN_ARGUMENTS =
PACKAGE_DIRECTORY = $$quote($$PWD/build/packages)

app_directory = $$OUT_PWD
!isEmpty(DESTDIR): app_directory = $$absolute_path($$DESTDIR, $$OUT_PWD)
APP_EXECUTABLE = $$absolute_path($$TARGET, $$app_directory)
APP_BUNDLE =
APP_ARCHITECTURE = $$QT_ARCH
macx:contains(CONFIG, app_bundle) {
    bundle_name = $$QMAKE_APPLICATION_BUNDLE_NAME
    isEmpty(bundle_name): bundle_name = $$TARGET
    !contains(bundle_name, .*\.app$): bundle_name = $${bundle_name}.app
    APP_BUNDLE = $$absolute_path($$bundle_name, $$app_directory)
    bundle_location = $$QMAKE_BUNDLE_LOCATION
    isEmpty(bundle_location): bundle_location = Contents/MacOS
    APP_EXECUTABLE = $$absolute_path($$TARGET, $$APP_BUNDLE/$$bundle_location)
}
macx:!isEmpty(QMAKE_APPLE_DEVICE_ARCHS): APP_ARCHITECTURE = $$join(QMAKE_APPLE_DEVICE_ARCHS, ",")

isEmpty(VISUAL_FIRST_BUILD_TOOL): VISUAL_FIRST_BUILD_TOOL = $$quote($$(VISUAL_FIRST_BUILD_TOOL))
isEmpty(VISUAL_FIRST_BUILD_TOOL): VISUAL_FIRST_BUILD_TOOL = visual-first
app_args = --executable $$shell_quote($$APP_EXECUTABLE)
!isEmpty(APP_BUNDLE): app_args += --bundle $$shell_quote($$APP_BUNDLE)

run.target = $$VISUAL_FIRST_RUN_TARGET
run.depends = all
run.commands = $$shell_quote($$VISUAL_FIRST_BUILD_TOOL) --launch-built-app $$app_args \
    --working-directory $$shell_quote($$absolute_path($$RUN_DIRECTORY, $$PWD)) --
for(argument, RUN_ARGUMENTS): run.commands += $$shell_quote($$argument)

package.target = $$VISUAL_FIRST_PACKAGE_TARGET
package.depends = all
package.commands = $$shell_quote($$VISUAL_FIRST_BUILD_TOOL) --package-built-app $$app_args \
    --qmake $$shell_quote($$QMAKE_QMAKE) --architecture $$shell_quote($$APP_ARCHITECTURE) \
    --output-directory $$shell_quote($$absolute_path($$PACKAGE_DIRECTORY, $$PWD)) $$APP_PACKAGE_BRANDING

QMAKE_EXTRA_TARGETS += run package
