#include "gallerylibrary.h"
#include "model/schema/vocabularygrowth.h"
#include "paperstore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>

/*!
    \class GalleryLibrary
    \brief Owns the open folder, its vocabulary and a row for each visible technique.

    Paper files keep the original evidence and ordered figure references.
    A switch takes effect only after validation and a successful preference write.
*/

GalleryLibrary::GalleryLibrary(const QString &settingsFolder)
    : m_settings(settingsFolder.isEmpty()
                 ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/softvis-browser"
                 : settingsFolder)
{
}

bool GalleryLibrary::fail(const QString &message)
{
    m_error = message;
    return false;
}

QJsonObject GalleryLibrary::read(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        fail(QStringLiteral("Could not open %1\n%2").arg(path, file.errorString()));
        return {};
    }
    const auto data = QJsonDocument::fromJson(file.readAll());
    if (!data.isObject() || data.object().isEmpty())
        fail(QStringLiteral("Invalid or empty record in %1").arg(path));
    return data.object();
}

bool GalleryLibrary::write(const QString &path, const QJsonObject &document)
{
    QSaveFile file(path);
    const auto data = QJsonDocument(document).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        return fail(QStringLiteral("Could not save %1\n%2").arg(path, file.errorString()));
    return true;
}

QString GalleryLibrary::sampleFolder() const
{
    return m_settings + "/Sample Library";
}

bool GalleryLibrary::restore()
{
    const auto path = m_settings + "/library-location.json";
    if (QFileInfo::exists(path)) {
        const QString saved = read(path).value("folder").toString();
        if (!QDir::isAbsolutePath(saved))
            return fail(QStringLiteral("Choose a library to repair the saved folder location."));
        return open(saved);
    }
    const auto sample = sampleFolder();
    if (QFileInfo::exists(sample + "/library.json"))
        return open(sample);
    if (!QDir().mkpath(sample))
        return fail(QStringLiteral("Could not create %1").arg(sample));
    return open(sample, true) && addSample();
}

bool GalleryLibrary::open(const QString &folder, bool create)
{
    m_error.clear();
    const auto root = QFileInfo(folder).canonicalFilePath();
    if (folder.isEmpty() || root.isEmpty() || !QFileInfo(root).isDir())
        return fail(QStringLiteral("Library folder unavailable.\n%1").arg(folder));
    const QDir dir(root);
    if (create) {
        auto files = dir.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
        files.removeAll(".DS_Store");
        if (!files.isEmpty())
            return fail(QStringLiteral("Choose a new or empty folder to create a library."));
    }
    if (!create && !QFileInfo::exists(root + "/library.json"))
        return fail(QStringLiteral("No library.json found in %1").arg(root));

    std::unique_ptr<QLockFile> lock;
    if (root != m_root) {
        lock = std::make_unique<QLockFile>(root + "/.gallery.lock");
        lock->setStaleLockTime(0);
        if (!lock->tryLock())
            return fail(QStringLiteral("The library is in use or cannot be locked.\n%1").arg(root));
    }

    if (create) {
        const auto seed = read(":/gallery/vocabulary.json");
        if (seed.isEmpty())
            return false;
        if (!dir.mkdir("papers"))
            return fail(QStringLiteral("Could not create the papers directory."));
        if (!write(root + "/vocabulary.json", seed)
                || !write(root + "/library.json", {{"schemaVersion", 1}}))
            return false;
    }

    const auto manifest = read(root + "/library.json");
    if (manifest.isEmpty())
        return false;
    if (manifest.value("schemaVersion").toInt() != 1)
        return fail(QStringLiteral("Unsupported library format in %1").arg(root));

    const auto definitions = read(root + "/vocabulary.json");
    if (definitions.isEmpty())
        return false;
    Vocabulary vocabulary;
    if (!vocabulary.load(definitions))
        return fail(QStringLiteral("Invalid library vocabulary in %1").arg(root));
    const QDir papers(root + "/papers");
    if (!papers.isReadable() || QFileInfo(papers.path()).isSymLink())
        return fail(QStringLiteral("The papers directory is unavailable in %1").arg(root));

    QList<QJsonObject> documents;
    QList<QPair<int, int>> rows;
    const auto ids = papers.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const auto &id : ids) {
        if (QFileInfo(papers.filePath(id)).isSymLink())
            return fail(QStringLiteral("Paper folders must be inside the library."));
        const auto doc = read(papers.filePath(id + "/paper.json"));
        if (doc.isEmpty() || !validatePaper(root, id, doc, vocabulary))
            return false;
        const auto techniques = doc.value("techniques").toArray();
        for (int i = 0; i < techniques.size(); ++i) {
            if (!techniques.at(i).toObject().value("removed").toBool())
                rows.append({int(documents.size()), i});
        }
        documents.append(doc);
    }
    if (!QDir().mkpath(m_settings))
        return fail(QStringLiteral("Cannot save preferences in %1").arg(m_settings));

    // Finish validation before touching any existing record. Save definitions first
    // so an interrupted upgrade can resume without leaving dangling tag IDs.
    const auto originals = documents;
    auto expanded = definitions;
    for (auto &doc : documents)
        VocabularyGrowth::apply(expanded, doc);
    if (expanded != definitions && (!VocabularyGrowth::compatible(definitions, expanded)
            || !vocabulary.load(expanded)
            || !PaperStore::saveAutomatic(root + "/vocabulary.json", definitions, expanded)))
        return fail(QStringLiteral("Cannot save the expanded vocabulary in %1").arg(root));
    for (int i = 0; i < documents.size(); ++i) {
        if (originals.at(i) != documents.at(i)
                && !PaperStore::saveAutomatic(papers.filePath(ids.at(i) + "/paper.json"),
                                              originals.at(i), documents.at(i)))
            return fail(QStringLiteral("Cannot save automatic tags for %1. Reopen the library to retry.").arg(ids.at(i)));
    }
    if (!write(m_settings + "/library-location.json", {{"folder", root}}))
        return false;
    if (lock)
        m_lock = std::move(lock);
    m_root = root;
    m_definitions = expanded;
    m_vocabulary = vocabulary;
    m_documents = documents;
    m_rows = rows;
    return true;
}

bool GalleryLibrary::validatePaper(const QString &root, const QString &id, const QJsonObject &doc,
                                   const Vocabulary &vocabulary)
{
    const QString invalid = QStringLiteral("Invalid paper or figure references in %1").arg(id);
    if (doc.value("schemaVersion").toInt() != 1 || doc.value("paperId").toString() != id
            || !doc.value("paper").isObject() || !doc.value("figures").isArray()
            || !doc.value("techniques").isArray())
        return fail(invalid);
    QSet<QString> figures;
    for (const auto &field : doc.value("figures").toArray()) {
        const auto figure = field.toObject();
        const auto key = figure.value("id").toString();
        const auto relative = figure.value("imagePath").toString();
        const auto file = QFileInfo(root + "/" + relative).canonicalFilePath();
        if (key.isEmpty() || figures.contains(key) || figure.value("page").toInt() <= 0
                || !file.startsWith(root + "/papers/" + id + "/images/")
                || !QImageReader(file).canRead())
            return fail(invalid);
        figures.insert(key);
    }
    QSet<QString> techniques;
    for (const auto &field : doc.value("techniques").toArray()) {
        const auto entry = field.toObject();
        const auto key = entry.value("id").toString();
        const auto tags = entry.value("tags").toObject();
        const auto images = entry.value("figureIds").toArray();
        if (key.isEmpty() || techniques.contains(key) || !vocabulary.accepts(tags, tags)
                || entry.value("name").toString().trimmed().isEmpty()
                || !images.contains(entry.value("coverId")))
            return fail(invalid);
        techniques.insert(key);
        QSet<QString> used;
        for (const auto &image : images) {
            if (!figures.contains(image.toString()) || used.contains(image.toString()))
                return fail(invalid);
            used.insert(image.toString());
        }
    }
    return true;
}

bool GalleryLibrary::addSample()
{
    if (!m_lock || count() || QFileInfo::exists(m_root + "/papers/sample-matrix"))
        return fail(QStringLiteral("The sample is available for an empty gallery only."));
    auto document = read(":/gallery/sample.json");
    if (document.isEmpty())
        return false;
    const QString id = "sample-matrix";
    document.insert("paperId", id);
    document.insert("sample", true);
    const QString target = m_root + "/papers/" + id;
    QTemporaryDir staging(m_root + "/papers/.sample-XXXXXX");
    if (!staging.isValid() || !QDir(staging.path()).mkdir("images"))
        return fail(QStringLiteral("Could not create the sample image folder."));
    auto images = document.value("figures").toArray();
    for (int i = 0; i < images.size(); ++i) {
        auto image = images.at(i).toObject();
        const auto file = image.value("id").toString() + ".png";
        if (!QFile::copy(":/gallery/sample/" + file, staging.filePath("images/" + file)))
            return fail(QStringLiteral("Could not copy the sample figures."));
        image.insert("imagePath", "papers/" + id + "/images/" + file);
        images.replace(i, image);
    }
    document.insert("figures", images);
    const auto tags = document.value("techniques").toArray().first().toObject().value("tags").toObject();
    if (!m_vocabulary.accepts(tags, {}))
        return fail(QStringLiteral("The sample requires the original vocabulary terms."));
    if (!write(staging.filePath("paper.json"), document))
        return false;
    if (!QDir().rename(staging.path(), target))
        return fail(QStringLiteral("Cannot add the sample to %1").arg(m_root));
    staging.setAutoRemove(false);
    m_rows.append({int(m_documents.size()), 0});
    m_documents.append(document);
    return true;
}

bool GalleryLibrary::appendPublished(const QString &id)
{
    if (!m_lock || id.isEmpty() || id.contains('/') || id == "." || id == "..")
        return fail(QStringLiteral("Invalid paper location."));
    for (const auto &existing : std::as_const(m_documents)) {
        if (existing.value("paperId") == id)
            return true;
    }
    const auto definitions = read(m_root + "/vocabulary.json");
    Vocabulary vocabulary;
    if (!VocabularyGrowth::compatible(m_definitions, definitions) || !vocabulary.load(definitions))
        return fail(QStringLiteral("The library vocabulary changed unexpectedly. Reopen the library."));
    const auto doc = read(m_root + "/papers/" + id + "/paper.json");
    if (doc.isEmpty() || !validatePaper(m_root, id, doc, vocabulary))
        return false;
    m_definitions = definitions;
    m_vocabulary = vocabulary;
    const auto entries = doc.value("techniques").toArray();
    for (int i = 0; i < entries.size(); ++i) {
        if (!entries.at(i).toObject().value("removed").toBool())
            m_rows.append({int(m_documents.size()), i});
    }
    m_documents.append(doc);
    return true;
}

QString GalleryLibrary::paperId(int row) const
{
    if (row < 0 || row >= m_rows.size())
        return {};
    return m_documents.at(m_rows.at(row).first).value("paperId").toString();
}

bool GalleryLibrary::isSample(int row) const
{
    return m_documents.at(m_rows.at(row).first).value("sample").toBool();
}

QJsonObject GalleryLibrary::publishedPaper(const QString &id) const
{
    for (const auto &doc : m_documents) {
        if (doc.value("paperId") == id)
            return doc;
    }
    return {};
}

QString GalleryLibrary::sourcePdf(int row) const
{
    const auto doc = m_documents.at(m_rows.at(row).first);
    if (doc.value("sample").toBool())
        return {};
    const auto path = m_root + "/papers/" + doc.value("paperId").toString() + "/paper.pdf";
    return QFileInfo(path).isSymLink() ? QString{} : path;
}

QString GalleryLibrary::settingsFolder() const
{
    return m_settings;
}

QString GalleryLibrary::folder() const
{
    return m_root;
}

QString GalleryLibrary::error() const
{
    return m_error;
}

const Vocabulary &GalleryLibrary::vocabulary() const
{
    return m_vocabulary;
}

int GalleryLibrary::count() const
{
    return m_rows.size();
}

QJsonObject GalleryLibrary::technique(int row) const
{
    const auto [doc, index] = m_rows.at(row);
    return m_documents.at(doc).value("techniques").toArray().at(index).toObject();
}

QJsonObject GalleryLibrary::paper(int row) const
{
    return m_documents.at(m_rows.at(row).first).value("paper").toObject();
}

QList<QJsonObject> GalleryLibrary::figures(int row) const
{
    QList<QJsonObject> result;
    const auto source = m_documents.at(m_rows.at(row).first).value("figures").toArray();
    for (const auto &id : technique(row).value("figureIds").toArray()) {
        for (const auto &value : source) {
            auto figure = value.toObject();
            if (figure.value("id") == id) {
                figure.insert("imagePath", m_root + "/" + figure.value("imagePath").toString());
                result.append(figure);
                break;
            }
        }
    }
    return result;
}

int GalleryLibrary::coverIndex(int row) const
{
    const auto entry = technique(row);
    return entry.value("figureIds").toVariant().toStringList().indexOf(entry.value("coverId").toString());
}

bool GalleryLibrary::matches(int row, const QString &query) const
{
    if (query.trimmed().isEmpty())
        return true;
    const auto entry = technique(row);
    const auto source = paper(row);
    auto fields = m_vocabulary.labels(entry.value("tags").toObject());
    for (const auto &key : {"name", "what", "why", "how", "notes"})
        fields << entry.value(key).toString();
    fields << source.value("title").toString() << source.value("venue").toString()
           << source.value("year").toVariant().toString() << source.value("authors").toVariant().toStringList();
    return fields.join(' ').contains(query.trimmed(), Qt::CaseInsensitive);
}

bool GalleryLibrary::update(int row, const QJsonObject &changes)
{
    if (!m_lock || row < 0 || row >= count())
        return fail(QStringLiteral("No technique is selected."));
    auto entry = technique(row);
    const auto previousTags = entry.value("tags").toObject();
    QJsonObject delta;
    for (auto it = changes.begin(); it != changes.end(); ++it) {
        if (it.key() != "name" && it.key() != "what" && it.key() != "why" && it.key() != "how"
                && it.key() != "notes" && it.key() != "tags" && it.key() != "coverId")
            return fail(QStringLiteral("This field cannot be edited."));
        if (it.value() != entry.value(it.key())) {
            entry.insert(it.key(), it.value());
            delta.insert(it.key(), it.value());
        }
    }
    if (!m_vocabulary.accepts(entry.value("tags").toObject(), previousTags)
            || !entry.value("figureIds").toArray().contains(entry.value("coverId")))
        return fail(QStringLiteral("Choose a valid cover and vocabulary terms."));
    for (const auto &key : {"name", "what", "why", "how"}) {
        if (entry.value(key).toString().trimmed().isEmpty())
            return fail(QStringLiteral("The name and all three summaries are required."));
    }

    const auto [docIndex, entryIndex] = m_rows.at(row);
    const auto original = m_documents.at(docIndex);
    const auto path = m_root + "/papers/" + original.value("paperId").toString() + "/paper.json";
    if (read(path) != original)
        return fail(QStringLiteral("The paper changed on disk. Reopen the library before editing."));
    auto next = original;
    auto entries = next.value("techniques").toArray();
    if (delta.isEmpty())
        return true;
    entries.replace(entryIndex, entry);
    next.insert("techniques", entries);
    auto history = next.value("editHistory").toArray();
    history.append(QJsonObject{{"editedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
                               {"techniqueId", entry.value("id")}, {"changes", delta}});
    next.insert("editHistory", history);
    if (!write(path + ".previous", original) || !write(path, next))
        return false;
    m_documents[docIndex] = next;
    return true;
}
