QT += testlib widgets pdf pdfwidgets network concurrent
CONFIG += c++17 console testcase
CONFIG -= app_bundle
TARGET = starter-checks

DESTDIR = $$quote($$OUT_PWD/app)
OBJECTS_DIR = $$quote($$OUT_PWD/intermediate/obj)
MOC_DIR = $$quote($$OUT_PWD/intermediate/moc)

INCLUDEPATH += $$quote($$PWD/../src)

RESOURCES += ../assets/gallery.qrc

SOURCES += \
    ../src/model/tagexplorer.cpp \
    ../src/view/tagsidebar.cpp \
    ../src/view/tagmatrix.cpp \
    starterchecks.cpp \
    ../src/model/reviewclient.cpp \
    ../src/model/gallerycommand.cpp \
    ../src/model/reviewendpoint.cpp \
    ../src/model/reviewtools.cpp \
    ../src/model/mcpserver.cpp \
    ../src/model/paperreview.cpp \
    ../src/model/reviewserver.cpp \
    ../src/view/reviewbar.cpp \
    ../src/model/codexsettings.cpp \
    ../src/model/codexcatalog.cpp \
    ../src/model/codexrequest.cpp \
    ../src/model/extractioncontract.cpp \
    ../src/model/paperstore.cpp \
    ../src/model/paperreviewer.cpp \
    ../src/model/importqueue.cpp \
    ../src/view/codexdialog.cpp \
    ../src/view/papersdialog.cpp \
    ../src/view/pdfviewer.cpp \
    ../src/model/gallerylibrary.cpp \
    ../src/model/vocabulary.cpp \
    ../src/model/vocabularygrowth.cpp \
    ../src/view/canvasview.cpp \
    ../src/view/carddelegate.cpp \
    ../src/view/galleryview.cpp \
    ../src/view/gallerystyle.cpp \
    ../src/view/mainwindow.cpp \
    ../src/view/techniquedetail.cpp \
    ../src/view/techniqueeditor.cpp

HEADERS += \
    ../src/model/tagexplorer.h \
    ../src/view/tagsidebar.h \
    ../src/view/tagmatrix.h \
    starterchecks.h \
    ../src/model/reviewclient.h \
    ../src/model/gallerycommand.h \
    ../src/model/reviewendpoint.h \
    ../src/model/reviewtools.h \
    ../src/model/mcpserver.h \
    ../src/model/paperreview.h \
    ../src/model/reviewserver.h \
    ../src/view/reviewbar.h \
    ../src/model/codexsettings.h \
    ../src/model/codexcatalog.h \
    ../src/model/codexrequest.h \
    ../src/model/extractioncontract.h \
    ../src/model/paperstore.h \
    ../src/model/paperreviewer.h \
    ../src/model/importqueue.h \
    ../src/view/codexdialog.h \
    ../src/view/papersdialog.h \
    ../src/view/pdfviewer.h \
    ../src/model/gallerylibrary.h \
    ../src/model/vocabulary.h \
    ../src/model/vocabularygrowth.h \
    ../src/view/canvasview.h \
    ../src/view/carddelegate.h \
    ../src/view/galleryview.h \
    ../src/view/gallerystyle.h \
    ../src/view/mainwindow.h \
    ../src/view/techniquedetail.h \
    ../src/view/techniqueeditor.h
