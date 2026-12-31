#include "librarychecks.h"
#include "libraryfixture.h"
#include "model/library/authorindex.h"
#include "model/library/gallerylibrary.h"
#include "model/library/paperstore.h"
#include "model/library/tagexplorer.h"
#include "model/schema/vocabulary.h"
#include "model/schema/vocabularygrowth.h"
#include "model/sharing/paperreview.h"
#include "model/sharing/reviewendpoint.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest/QTest>

/*!
    \class LibraryChecks
    \brief Checks portable libraries, vocabulary changes and tag queries.

    Temporary libraries exercise persistence and filtering without a window.
*/

void LibraryChecks::validateTags()
{
    QTemporaryDir settings;
    QVERIFY(settings.isValid());
    GalleryLibrary library(settings.path());
    QVERIFY2(library.restore(), qPrintable(library.error()));
    QVERIFY(LibraryFixture::addPaper(library));
    const auto original = library.technique(0);
    const auto tags = original.value("tags").toObject();
    for (const auto &key : Vocabulary::keys()) {
        auto changed = tags;
        changed.remove(key);
        QVERIFY(!library.update(0, {{"tags", changed}}));
        changed.insert(key, QJsonArray{"not-in-the-vocabulary"});
        QVERIFY(!library.update(0, {{"tags", changed}}));
    }
    auto draft = tags;
    draft.insert("manipulate", QJsonArray{"none", "select"});
    QVERIFY(!library.update(0, {{"tags", draft}}));
    draft = tags;
    draft.insert("domain", QJsonArray{"layout-algorithm"});
    QVERIFY(!library.update(0, {{"tags", draft}}));
    QVERIFY(!library.update(0, {{"coverId", "missing"}}));
    QCOMPARE(library.technique(0), original);
}

void LibraryChecks::portableLibrary()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto settings = temp.filePath("preferences");
    const auto first = temp.filePath("First library");
    const auto moved = temp.filePath("Moved library");
    QVERIFY(QDir().mkdir(first));
    {
        GalleryLibrary library(settings);
        QVERIFY(library.open(first, true));
        QCOMPARE(library.count(), 0);
        QVERIFY(LibraryFixture::addPaper(library));
        QVERIFY(library.update(0, {{"why", "A corrected summary"}}));
        QVERIFY(!library.open(temp.path()));
        QCOMPARE(library.folder(), QFileInfo(first).canonicalFilePath());
        GalleryLibrary second(settings);
        QVERIFY(!second.restore());
        QVERIFY(second.folder().isEmpty());
    }
    QVERIFY(QDir().rename(first, moved));
    GalleryLibrary restored(settings);
    QVERIFY(!restored.restore());
    QVERIFY(!QFileInfo::exists(first));
    QVERIFY(restored.open(moved));
    QCOMPARE(restored.technique(0).value("why").toString(), QString("A corrected summary"));
    QVERIFY(QFileInfo::exists(restored.figures(0).first().value("imagePath").toString()));
    QVERIFY(QFileInfo::exists(moved + "/papers/fixture-matrix/paper.json.previous"));
    QFile paper(moved + "/papers/fixture-matrix/paper.json");
    QVERIFY(paper.open(QIODevice::ReadOnly));
    auto record = QJsonDocument::fromJson(paper.readAll()).object();
    paper.close();
    auto figures = record.value("figures").toArray();
    auto firstImage = figures.at(0).toObject();
    firstImage.insert("imagePath", "../outside.png");
    figures.replace(0, firstImage);
    record.insert("figures", figures);
    QVERIFY(paper.open(QIODevice::WriteOnly));
    QVERIFY(paper.write(QJsonDocument(record).toJson()) > 0);
    paper.close();
    QVERIFY(!restored.open(moved));
    QVERIFY(!restored.update(0, {{"coverId", "f2"}}));
}

void LibraryChecks::automaticVocabulary()
{
    QTemporaryDir prefs;
    QVERIFY(prefs.isValid());
    QString root;
    {
        GalleryLibrary library(prefs.path());
        QVERIFY(library.restore());
        QVERIFY(LibraryFixture::addPaper(library));
        root = library.folder();
    }
    const auto path = root + "/papers/fixture-matrix/paper.json";
    const auto vocabularyPath = root + "/vocabulary.json";
    const auto seed = PaperStore::read(vocabularyPath);
    auto old = PaperStore::read(path);
    const auto suggestion = [](const QString &key, const QString &label, int page = 3) {
        return QJsonObject{{"category", key}, {"label", label}, {"techniqueId", "t1"},
                           {"page", page}, {"reason", "The caption describes this task."}};
    };
    old.insert("pagesExamined", QJsonArray{1, 2, 3, 4});
    old.insert("status", "Needs review");
    old.insert("proposals", QJsonArray{suggestion("actionTarget", " identify   conflicts "),
                                      suggestion("actionTarget", "Identify Conflict"),
                                      suggestion("actionTarget", "Identify dependency"),
                                      suggestion("generalization", "Node link diagrams"),
                                      suggestion("generalization", "Voronoi treemap"),
                                      suggestion("generalization", "Kiviat diagram (radar chart)"),
                                      suggestion("generalization", "Spider chart"),
                                      suggestion("marks", "Text glyphs"),
                                      suggestion("generalization", "uml state chart"),
                                      suggestion("facet", "Related diagrams"),
                                      suggestion("domain", "Layout algorithm"),
                                      suggestion("reduce", "Unknown"),
                                      suggestion("domain", "Missing evidence", 9),
                                      suggestion("marks", "<invalid>")});
    QVERIFY(PaperStore::write(path, old));
    auto edited = old;
    auto definitions = seed;
    edited.insert("editHistory", QJsonArray{QJsonObject{{"techniqueId", "t1"},
                  {"changes", QJsonObject{{"tags", QJsonObject{}}}}}});
    VocabularyGrowth::apply(definitions, edited);
    QCOMPARE(definitions, seed);
    QCOMPARE(edited.value("techniques"), old.value("techniques"));
    QCOMPARE(edited.value("vocabularyDecisions").toArray().first().toObject().value("outcome").toString(), "kept-edit");
    QVERIFY(!PaperStore::saveAutomatic(path, edited, old));
    QCOMPARE(PaperStore::read(path), old);
    QVERIFY(!QFileInfo::exists(path + ".before-automatic"));
    QJsonObject saved;
    {
        GalleryLibrary library(prefs.path());
        QVERIFY2(library.restore(), qPrintable(library.error()));
        definitions = PaperStore::read(vocabularyPath);
        QVERIFY(VocabularyGrowth::compatible(seed, definitions));
        QVERIFY(!VocabularyGrowth::compatible(definitions, seed));
        auto changed = definitions;
        auto categories = changed.value("categories").toObject();
        auto marks = categories.value("marks").toObject();
        auto labels = marks.value("terms").toObject();
        labels.insert("areas", "Other");
        marks.insert("terms", labels);
        categories.insert("marks", marks);
        changed.insert("categories", categories);
        QVERIFY(!VocabularyGrowth::compatible(seed, changed));
        QCOMPARE(definitions.value("revision").toInt(), 2);
        QCOMPARE(PaperStore::read(vocabularyPath + ".before-automatic"), seed);
        QCOMPARE(PaperStore::read(path + ".before-automatic"), old);
        saved = library.publishedPaper("fixture-matrix");
        QCOMPARE(saved.value("vocabularyRevision").toInt(), 1);
        QCOMPARE(saved.value("resolvedVocabularyRevision").toInt(), 2);
        QCOMPARE(saved.value("status").toString(), "Complete");
        QVERIFY(saved.value("proposals").toArray().isEmpty());
        const auto decisions = PaperReview(root, saved).summary("v2").value("vocabularyDecisions").toArray();
        QCOMPARE(decisions.size(), old.value("proposals").toArray().size());
        QCOMPARE(decisions.first().toObject().value("page").toInt(), 3);
        QCOMPARE(decisions.at(1).toObject().value("outcome").toString(), "reused");
        QCOMPARE(decisions.at(1).toObject().value("termId").toString(), "identify-conflicts");
        const auto tags = library.technique(0).value("tags").toObject();
        QCOMPARE(tags.value("actionTarget").toArray(), (QJsonArray{"identify-dependencies", "identify-conflicts"}));
        QCOMPARE(tags.value("facet").toArray(), QJsonArray{"none"});
        QCOMPARE(tags.value("domain").toArray(), QJsonArray{"source-code-comprehension-and-analysis"});
        QCOMPARE(tags.value("marks").toArray(), (QJsonArray{"areas", "text"}));
        QCOMPARE(tags.value("reduce").toArray(), QJsonArray{});
        QCOMPARE(tags.value("generalization").toArray(),
                 (QJsonArray{"adjacency-matrix", "node-link-diagram", "treemap", "radar-chart", "uml-state-chart"}));
        const TagExplorer index(library);
        QCOMPARE(index.term("generalization", "radar-chart"), "Radar chart");
        QCOMPARE(index.term("generalization", "uml-state-chart"), "UML state chart");
        QCOMPARE(index.term("actionTarget", "identify-conflicts"), "Identify Conflicts");
    }
    {
        GalleryLibrary reopened(prefs.path());
        QVERIFY(reopened.restore());
        QCOMPARE(PaperStore::read(vocabularyPath), definitions);
        QCOMPARE(PaperStore::read(path), saved);
        QCOMPARE(PaperStore::read(path + ".before-automatic"), old);
    }
    // Simulate a stop between saving definitions and publishing the paper.
    QVERIFY(PaperStore::write(path, old));
    GalleryLibrary recovered(prefs.path());
    QVERIFY(recovered.restore());
    QCOMPARE(PaperStore::read(vocabularyPath), definitions);
    QCOMPARE(recovered.publishedPaper("fixture-matrix").value("techniques"), saved.value("techniques"));
    QCOMPARE(PaperStore::read(path + ".before-automatic"), old);
    auto tags = recovered.technique(0).value("tags").toObject();
    tags.insert("actionTarget", QJsonArray{"identify-dependencies"});
    QVERIFY(recovered.update(0, {{"tags", tags}}));
    QVERIFY(recovered.restore());
    QCOMPARE(recovered.technique(0).value("tags").toObject(), tags);
}

void LibraryChecks::emptyAndLegacyLibraries()
{
    QTemporaryDir temp;
    GalleryLibrary first(temp.path());
    QVERIFY(first.restore());
    QCOMPARE(first.count(), 0);
    QVERIFY(first.authorIndex().ids().isEmpty());
    QVERIFY(PaperStore(first.folder()).records().isEmpty());
    QVERIFY(!QFileInfo::exists(temp.filePath("Sample Library")));
    QVERIFY(!QFileInfo::exists(":/gallery/sample.json"));

    const auto prefs = temp.filePath("old");
    const auto folder = prefs + "/Sample Library";
    QVERIFY(QDir().mkpath(folder + "/papers/sample-matrix"));
    for (const QString file : {"library.json", "vocabulary.json"})
        QVERIFY(QFile::copy(first.folder() + "/" + file, folder + "/" + file));
    const auto path = folder + "/papers/sample-matrix/paper.json";
    const QJsonObject legacy{{"sample", true}, {"paperId", "sample-matrix"}};
    QVERIFY(PaperStore::write(path, legacy));
    GalleryLibrary library(prefs);
    QVERIFY(library.restore());
    QCOMPARE(library.folder(), QFileInfo(folder).canonicalFilePath());
    QCOMPARE(library.count(), 0);
    QVERIFY(PaperStore(folder).records().isEmpty());
    QVERIFY(LibraryFixture::addPaper(library));
    QVERIFY(library.restore());
    QCOMPARE(library.count(), 1);
    QCOMPARE(PaperStore(folder).records(true).size(), 1);
    QCOMPARE(library.authorIndex().ids(), QStringList{"example author"});
    QVERIFY(library.publishedPaper("sample-matrix").isEmpty());
    QVERIFY(!library.appendPublished("sample-matrix"));
    QCOMPARE(TagExplorer(library).rows(), QList<int>{0});
    QCOMPARE(PaperStore::read(path), legacy);
}

void LibraryChecks::authorPublications()
{
    const auto paper = [](const QString &id, int year, const QJsonArray &authors, const QJsonArray &cards) {
        const QJsonObject info{{"title", id}, {"year", year}, {"authors", authors}};
        return QJsonObject{{"paperId", id}, {"paper", info}, {"techniques", cards}};
    };
    const QJsonArray cards{QJsonObject{}, QJsonObject{{"removed", true}}};
    const AuthorIndex index({paper("older", 2003, {" A.  Li ", "Zoë Lee", "a. li"}, cards),
                             paper("newer", 2013, {"Zoe\u0308 Lee", "Amy Li"}, {}),
                             paper("unnamed", 2008, {" ", 5, QJsonValue::Null}, cards)});
    QCOMPARE(index.ids().size(), 4);
    QCOMPARE(index.ids().last(), "@unknown");
    QCOMPARE(index.label("a. li"), "A. Li");
    QCOMPARE(index.papers("a. li").size(), 1);
    QCOMPARE(index.papers("amy li").size(), 1);
    QCOMPARE(index.papers("@unknown").first().value("paperId").toString(), "unnamed");
    const auto papers = index.papers("zoë lee");
    QCOMPARE(papers.size(), 2);
    QCOMPARE(papers.first().value("paperId").toString(), "newer");
    QCOMPARE(papers.first().value("techniques").toInt(), 0);
    QCOMPARE(papers.last().value("techniques").toInt(), 1);
    QCOMPARE(papers.last().value("authors").toArray(), (QJsonArray{"A. Li", "Zoë Lee"}));
}

void LibraryChecks::exploreTags()
{
    QTemporaryDir temp;
    GalleryLibrary library(temp.path());
    QVERIFY(library.restore());
    QVERIFY(LibraryFixture::addPaper(library));
    const auto folder = library.folder() + "/papers/fixture-matrix";
    auto doc = library.publishedPaper("fixture-matrix");
    doc.insert("paper", QJsonObject{{"title", "A published paper"}, {"venue", "Test venue"}, {"year", 2003},
               {"authors", QJsonArray{"Ada Smith", "J. Liu", " ADA  smith ", "", 42}}});
    auto first = library.technique(0);
    first.insert("notes", "LOCAL-NOTE");
    auto second = first;
    second.insert("id", "t2");
    auto tags = second.value("tags").toObject();
    tags.insert("datasetType", QJsonArray{"tree", "table"});
    tags.insert("generalization", QJsonArray{"node-link-diagram"});
    tags.insert("reduce", QJsonArray{"none"});
    second.insert("tags", tags);
    auto removed = first;
    removed.insert("removed", true);
    removed.insert("id", "deleted");
    doc.insert("techniques", QJsonArray{first, second, removed});
    const auto path = folder + "/paper.json";
    QVERIFY(PaperStore::write(path, doc));
    QVERIFY(library.restore());
    const TagExplorer all(library);
    QCOMPARE(all.rows().size(), 2);
    QCOMPARE(all.totals().value("papers").toInt(), 1);
    QCOMPARE(all.term("author", "ada smith"), "Ada Smith");
    const auto byAuthor = all.matrix("author", "year").value("cells").toArray();
    QCOMPARE(byAuthor.size(), 2);
    for (const auto &value : byAuthor) {
        QCOMPARE(value.toObject().value("papers").toInt(), 1);
        QCOMPARE(value.toObject().value("techniques").toInt(), 2);
    }
    QJsonObject byline;
    TagExplorer::narrow(byline, "author", "j. liu");
    QCOMPARE(TagExplorer(library, byline).rows().size(), 2);
    TagExplorer::toggle(byline, "author", "ada smith", true);
    QVERIFY(TagExplorer(library, byline).rows().isEmpty());
    const auto page = all.find(0, 1);
    QCOMPARE(page.value("nextOffset").toInt(), 1);
    QCOMPARE(page.value("results").toArray().first().toObject().value("authors").toArray(),
             (QJsonArray{"Ada Smith", "J. Liu"}));
    QCOMPARE(all.find(1, 1).value("results").toArray().first().toObject().value("techniqueId").toString(), "t2");
    QVERIFY(!ReviewEndpoint::encode(page).contains("LOCAL-NOTE"));
    const auto cells = all.matrix("actionTarget", "source").value("cells").toArray();
    QCOMPARE(cells.size(), 1);
    QCOMPARE(cells.first().toObject().value("techniques").toInt(), 2);
    QCOMPARE(cells.first().toObject().value("papers").toInt(), 1);
    QJsonObject filters;
    TagExplorer::toggle(filters, "datasetType", "network", false);
    TagExplorer::toggle(filters, "generalization", "node-link-diagram", false);
    QVERIFY(TagExplorer(library, filters).rows().isEmpty());
    TagExplorer::toggle(filters, "generalization", "node-link-diagram", true);
    TagExplorer::toggle(filters, "actionTarget", "identify-dependencies", false);
    QCOMPARE(TagExplorer(library, filters).rows(), QList<int>{0});
    TagExplorer::toggle(filters, "generalization", "node-link-diagram", true);
    TagExplorer::toggle(filters, "datasetType", "tree", false);
    QCOMPARE(TagExplorer(library, filters).rows().size(), 2);
    TagExplorer::narrow(filters, "reduce", "@unknown");
    QCOMPARE(TagExplorer(library, filters).rows(), QList<int>{0});
    TagExplorer::narrow(filters, "reduce", "none");
    TagExplorer::narrow(filters, "year", "2003");
    TagExplorer::narrow(filters, "author", "ada smith");
    TagExplorer::narrow(filters, "venue", "Test venue");
    QCOMPARE(TagExplorer(library, filters).rows(), QList<int>{1});
    TagExplorer::narrow(filters, "datasetType", "missing");
    QVERIFY(!TagExplorer(library, filters).error().isEmpty());
    QCOMPARE(PaperStore::read(path), doc);
    QVERIFY(!QFileInfo::exists(path + ".previous"));
    QVERIFY(!QFileInfo::exists(folder + "/paper.pdf"));
    tags.insert("reduce", QJsonArray{"filter"});
    QVERIFY(library.update(1, {{"tags", tags}}));
    const auto updated = TagExplorer(library).overview("reduce").value("categories").toArray().first().toObject();
    for (const auto &item : updated.value("terms").toArray()) {
        if (item.toObject().value("id") == "filter")
            QCOMPARE(item.toObject().value("techniques").toInt(), 1);
    }
}
