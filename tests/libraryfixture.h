#pragma once

#include <QString>

class GalleryLibrary;

class LibraryFixture final
{
public:
    /*! Installs an editable test publication in a temporary library. */
    static bool addPaper(GalleryLibrary &library);

    /*! Prepares one publication and releases the library lock before a window opens. */
    static bool prepare(const QString &settings);
};
