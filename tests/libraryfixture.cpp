#include "libraryfixture.h"
#include "model/library/gallerylibrary.h"
#include "model/library/paperstore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>

/*!
    \class LibraryFixture
    \brief Seeds disposable libraries with a fictional paper for Qt Test.

    Only the test executable bundles the response and its two illustrations.
*/

bool LibraryFixture::addPaper(GalleryLibrary &library)
{
    const QString id = "fixture-matrix";
    const auto relative = "papers/" + id + "/";
    const QDir root(library.folder());
    if (library.folder().isEmpty() || !root.mkpath(relative + "images"))
        return false;
    auto document = PaperStore::read(":/fixtures/extraction.json");
    document.insert("paperId", id);
    document.insert("status", "Complete");
    QJsonArray figures;
    for (const auto &value : document.value("figures").toArray()) {
        auto figure = value.toObject();
        const auto file = figure.value("id").toString() + ".png";
        const auto path = relative + "images/" + file;
        if (!QFile::copy(":/fixtures/" + file, root.filePath(path)))
            return false;
        figure.insert("imagePath", path);
        figures.append(figure);
    }
    document.insert("figures", figures);
    return PaperStore::write(root.filePath(relative + "paper.json"), document) && library.appendPublished(id);
}

bool LibraryFixture::prepare(const QString &settings)
{
    GalleryLibrary library(settings);
    return library.restore() && addPaper(library);
}
