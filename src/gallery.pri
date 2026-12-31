# Application classes shared by the gallery and its Qt Test executable.
INCLUDEPATH += $$quote($$PWD)
RESOURCES += $$quote($$PWD/../assets/gallery.qrc)
PRE_TARGETDEPS += $$quote($$PWD/gallery.pri)

SOURCES += \
    $$PWD/model/schema/extractioncontract.cpp \
    $$PWD/model/schema/vocabulary.cpp \
    $$PWD/model/schema/vocabularygrowth.cpp \
    $$PWD/model/library/authorindex.cpp \
    $$PWD/model/library/gallerylibrary.cpp \
    $$PWD/model/library/paperstore.cpp \
    $$PWD/model/library/tagexplorer.cpp \
    $$PWD/model/imports/codexcatalog.cpp \
    $$PWD/model/imports/codexrequest.cpp \
    $$PWD/model/imports/codexsettings.cpp \
    $$PWD/model/imports/importqueue.cpp \
    $$PWD/model/imports/paperreviewer.cpp \
    $$PWD/model/sharing/gallerycommand.cpp \
    $$PWD/model/sharing/mcpserver.cpp \
    $$PWD/model/sharing/paperreview.cpp \
    $$PWD/model/sharing/reviewclient.cpp \
    $$PWD/model/sharing/reviewendpoint.cpp \
    $$PWD/model/sharing/reviewserver.cpp \
    $$PWD/model/sharing/reviewtools.cpp \
    $$PWD/view/gallerystyle.cpp \
    $$PWD/view/mainwindow.cpp \
    $$PWD/view/reviewbar.cpp \
    $$PWD/view/gallery/authordialog.cpp \
    $$PWD/view/gallery/carddelegate.cpp \
    $$PWD/view/gallery/galleryview.cpp \
    $$PWD/view/gallery/tagmatrix.cpp \
    $$PWD/view/gallery/tagsidebar.cpp \
    $$PWD/view/papers/codexdialog.cpp \
    $$PWD/view/papers/papersdialog.cpp \
    $$PWD/view/papers/pdfviewer.cpp \
    $$PWD/view/technique/canvasview.cpp \
    $$PWD/view/technique/techniquedetail.cpp \
    $$PWD/view/technique/techniqueeditor.cpp

HEADERS += \
    $$PWD/model/schema/extractioncontract.h \
    $$PWD/model/schema/vocabulary.h \
    $$PWD/model/schema/vocabularygrowth.h \
    $$PWD/model/library/authorindex.h \
    $$PWD/model/library/gallerylibrary.h \
    $$PWD/model/library/paperstore.h \
    $$PWD/model/library/tagexplorer.h \
    $$PWD/model/imports/codexcatalog.h \
    $$PWD/model/imports/codexrequest.h \
    $$PWD/model/imports/codexsettings.h \
    $$PWD/model/imports/importqueue.h \
    $$PWD/model/imports/paperreviewer.h \
    $$PWD/model/sharing/gallerycommand.h \
    $$PWD/model/sharing/mcpserver.h \
    $$PWD/model/sharing/paperreview.h \
    $$PWD/model/sharing/reviewclient.h \
    $$PWD/model/sharing/reviewendpoint.h \
    $$PWD/model/sharing/reviewserver.h \
    $$PWD/model/sharing/reviewtools.h \
    $$PWD/view/gallerystyle.h \
    $$PWD/view/mainwindow.h \
    $$PWD/view/reviewbar.h \
    $$PWD/view/gallery/authordialog.h \
    $$PWD/view/gallery/carddelegate.h \
    $$PWD/view/gallery/galleryview.h \
    $$PWD/view/gallery/tagmatrix.h \
    $$PWD/view/gallery/tagsidebar.h \
    $$PWD/view/papers/codexdialog.h \
    $$PWD/view/papers/papersdialog.h \
    $$PWD/view/papers/pdfviewer.h \
    $$PWD/view/technique/canvasview.h \
    $$PWD/view/technique/techniquedetail.h \
    $$PWD/view/technique/techniqueeditor.h
