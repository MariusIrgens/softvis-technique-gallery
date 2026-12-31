QT += testlib widgets pdf pdfwidgets
CONFIG += c++17 console testcase
CONFIG -= app_bundle
TARGET = starter-checks

DESTDIR = $$quote($$OUT_PWD/app)
OBJECTS_DIR = $$quote($$OUT_PWD/intermediate/obj)
MOC_DIR = $$quote($$OUT_PWD/intermediate/moc)

INCLUDEPATH += $$quote($$PWD/../src)

RESOURCES += ../assets/gallery.qrc

SOURCES += \
    starterchecks.cpp \
    ../src/model/gallerylibrary.cpp \
    ../src/model/vocabulary.cpp \
    ../src/view/canvasview.cpp \
    ../src/view/carddelegate.cpp \
    ../src/view/galleryview.cpp \
    ../src/view/gallerystyle.cpp \
    ../src/view/mainwindow.cpp \
    ../src/view/techniquedetail.cpp \
    ../src/view/techniqueeditor.cpp

HEADERS += \
    starterchecks.h \
    ../src/model/gallerylibrary.h \
    ../src/model/vocabulary.h \
    ../src/view/canvasview.h \
    ../src/view/carddelegate.h \
    ../src/view/galleryview.h \
    ../src/view/gallerystyle.h \
    ../src/view/mainwindow.h \
    ../src/view/techniquedetail.h \
    ../src/view/techniqueeditor.h
