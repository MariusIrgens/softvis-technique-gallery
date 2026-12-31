QT += testlib
QT -= gui
CONFIG += c++17 console testcase
CONFIG -= app_bundle
TARGET = starter-checks

DESTDIR = $$quote($$OUT_PWD/app)
OBJECTS_DIR = $$quote($$OUT_PWD/intermediate/obj)
MOC_DIR = $$quote($$OUT_PWD/intermediate/moc)

INCLUDEPATH += $$quote($$PWD/../src)

SOURCES += \
    starterchecks.cpp \
    ../src/model/sampledata.cpp

HEADERS += \
    starterchecks.h \
    ../src/model/sampledata.h
