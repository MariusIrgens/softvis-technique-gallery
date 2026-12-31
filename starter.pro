QT += widgets pdf pdfwidgets network concurrent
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
    # macdeployqt also copies the image format plugin from Homebrew's separate Qt SVG keg.
    macx:qtHaveModule(svg): QT += svg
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
    src/model/tagexplorer.cpp \
    src/view/tagsidebar.cpp \
    src/view/tagmatrix.cpp \
    src/view/main.cpp \
    src/model/reviewclient.cpp \
    src/model/gallerycommand.cpp \
    src/model/reviewendpoint.cpp \
    src/model/reviewtools.cpp \
    src/model/mcpserver.cpp \
    src/model/paperreview.cpp \
    src/model/reviewserver.cpp \
    src/view/reviewbar.cpp \
    src/model/codexsettings.cpp \
    src/model/codexcatalog.cpp \
    src/model/codexrequest.cpp \
    src/model/extractioncontract.cpp \
    src/model/paperstore.cpp \
    src/model/paperreviewer.cpp \
    src/model/importqueue.cpp \
    src/view/codexdialog.cpp \
    src/view/papersdialog.cpp \
    src/view/pdfviewer.cpp \
    src/model/gallerylibrary.cpp \
    src/model/vocabulary.cpp \
    src/model/vocabularygrowth.cpp \
    src/view/canvasview.cpp \
    src/view/carddelegate.cpp \
    src/view/galleryview.cpp \
    src/view/gallerystyle.cpp \
    src/view/mainwindow.cpp \
    src/view/techniquedetail.cpp \
    src/view/techniqueeditor.cpp

HEADERS += \
    src/model/tagexplorer.h \
    src/view/tagsidebar.h \
    src/view/tagmatrix.h \
    src/model/reviewclient.h \
    src/model/gallerycommand.h \
    src/model/reviewendpoint.h \
    src/model/reviewtools.h \
    src/model/mcpserver.h \
    src/model/paperreview.h \
    src/model/reviewserver.h \
    src/view/reviewbar.h \
    src/model/codexsettings.h \
    src/model/codexcatalog.h \
    src/model/codexrequest.h \
    src/model/extractioncontract.h \
    src/model/paperstore.h \
    src/model/paperreviewer.h \
    src/model/importqueue.h \
    src/view/codexdialog.h \
    src/view/papersdialog.h \
    src/view/pdfviewer.h \
    src/model/gallerylibrary.h \
    src/model/vocabulary.h \
    src/model/vocabularygrowth.h \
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
