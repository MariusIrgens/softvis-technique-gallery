QT += testlib widgets pdf pdfwidgets network concurrent
CONFIG += c++17 console testcase
CONFIG -= app_bundle
TARGET = starter-checks

DESTDIR = $$quote($$OUT_PWD/app)
OBJECTS_DIR = $$quote($$OUT_PWD/intermediate/obj)
MOC_DIR = $$quote($$OUT_PWD/intermediate/moc)

include(../src/gallery.pri)

SOURCES += main.cpp \
    librarychecks.cpp \
    gallerychecks.cpp \
    importchecks.cpp \
    sharingchecks.cpp

HEADERS += \
    librarychecks.h \
    gallerychecks.h \
    importchecks.h \
    sharingchecks.h
