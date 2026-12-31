#include "vocabularygrowth.h"
#include "vocabulary.h"

#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

/*!
    \class VocabularyGrowth
    \brief Converts extracted vocabulary suggestions into reusable library terms.

    IDs and labels that already exist stay intact. Only the technique cited
    by the evidence gains a tag. Completed decisions are never replayed.
*/

bool VocabularyGrowth::compatible(const QJsonObject &before, const QJsonObject &after)
{
    Vocabulary vocabulary;
    if (!vocabulary.load(before) || !vocabulary.load(after))
        return false;
    if (before == after)
        return true;
    if (after.value("revision").toInt() <= before.value("revision").toInt())
        return false;
    auto original = before;
    auto categories = original.value("categories").toObject();
    for (const auto &name : Vocabulary::keys()) {
        auto category = categories.value(name).toObject();
        const auto old = category.value("terms").toObject();
        const auto next = vocabulary.terms(name);
        for (auto it = old.begin(); it != old.end(); ++it) {
            if (next.value(it.key()) != it.value())
                return false;
        }
        category.insert("terms", next);
        categories.insert(name, category);
    }
    original.insert("categories", categories);
    original.insert("revision", after.value("revision"));
    return original == after;
}

QString VocabularyGrowth::key(const QString &label)
{
    static const QRegularExpression gap("[^\\p{L}\\p{N}]+");
    auto result = label.normalized(QString::NormalizationForm_KC).toCaseFolded();
    result.replace("&", " and ").replace("+", " plus ").replace("#", " sharp ");
    result.replace(gap, "-");
    if (result.startsWith('-'))
        result.remove(0, 1);
    if (result.endsWith('-'))
        result.chop(1);
    return result;
}

QString VocabularyGrowth::preferred(const QString &category, const QString &id)
{
    static const QHash<QString, QHash<QString, QString>> variants{
        {"generalization", {
            {"tree-map", "Treemap"}, {"node-link-graph", "Node-link diagram"},
            {"kiviat-diagram-radar-chart", "Radar chart"}, {"kiviat-diagram", "Radar chart"},
            {"spider-chart", "Radar chart"}, {"radar-plot", "Radar chart"},
            {"heatmap", "Heat map"}, {"scatter-plot", "Scatterplot"},
            {"3d-scatter-plot", "3D scatterplot"}
        }},
        {"attributes", {{"runtime-state", "Execution state"}}},
        {"marks", {{"text-glyphs", "Text"}, {"text-labels", "Text"}}},
        {"manipulate", {{"time-scrubbing", "Scrub time"}, {"temporal-stepping", "Step through time"}}}
    };
    return variants.value(category).value(id);
}

QString VocabularyGrowth::display(const QString &category, const QString &candidate)
{
    static const QRegularExpression labelPattern(
        "\\A[\\p{L}\\p{N}][\\p{L}\\p{N} &+()#./'\\-]*\\z");
    static const QSet<QString> acronyms{"uml", "api", "cpu", "gpu", "ide", "ui", "gui", "3d", "2d", "xml", "sql"};
    static const QSet<QString> lower{"a", "and", "or", "of", "in", "to", "by", "for", "with", "the"};
    auto label = candidate.normalized(QString::NormalizationForm_KC).simplified();
    label.replace(QChar(0x2010), '-').replace(QChar(0x2011), '-').replace(QChar(0x2013), '-');
    if (label.isEmpty() || label.size() > 80 || !labelPattern.match(label).hasMatch()
            || label.contains("//") || label.contains(".."))
        return {};
    const auto id = key(label);
    if (id == "none" || id == "unknown" || id == "not-applicable" || id == "other" || id == "n-a")
        return {};
    const auto canonical = preferred(category, id);
    if (!canonical.isEmpty())
        return canonical;
    // Generalize from a specific design only in this direction. Never infer a subtype.
    if (category == "generalization") {
        static const QHash<QString, QString> families{
            {"voronoi-treemap", "Treemap"}, {"squarified-treemap", "Treemap"},
            {"cushion-treemap", "Treemap"}, {"thread-state-timeline", "Timeline"},
            {"animated-number-line", "Number line"}
        };
        if (families.contains(id))
            return families.value(id);
    }
    if (category == "attributes" && id == "algorithm-execution-state")
        return "Execution state";
    const bool pair = category == "actionTarget";
    if (pair && !label.contains(' '))
        label.replace('-', ' ');
    auto words = label.split(' ');
    if (words.size() > 9 || (pair && words.size() < 2))
        return {};
    const bool allCaps = label == label.toUpper();
    for (int i = 0; i < words.size(); ++i) {
        auto parts = words.at(i).split('-');
        for (int j = 0; j < parts.size(); ++j) {
            auto &part = parts[j];
            if (part.isEmpty())
                return {};
            const auto folded = part.toLower();
            if (acronyms.contains(folded)) {
                part = part.toUpper();
            } else if (allCaps || part.size() < 2 || part.size() > 5 || part != part.toUpper()) {
                part = folded;
                if ((!i && !j) || (pair && !lower.contains(folded)))
                    part[0] = part.at(0).toUpper();
            }
        }
        words[i] = parts.join('-');
    }
    return words.join(' ');
}

QString VocabularyGrowth::resolve(const QString &name, QJsonObject &category, const QString &label, bool &created)
{
    if (label.isEmpty())
        return {};
    const auto id = key(label);
    const auto legacy = category.value("legacyOnly").toArray();
    auto terms = category.value("terms").toObject();
    const auto equivalent = [](QString text) {
        text.remove('-');
        if (text.endsWith("ies"))
            return text.chopped(3) + "y";
        if (text.endsWith("xes") || text.endsWith("ches") || text.endsWith("shes"))
            return text.chopped(2);
        if (text.endsWith('s') && !text.endsWith("ss") && !text.endsWith("is") && !text.endsWith("us"))
            text.chop(1);
        return text;
    };
    const auto normalized = equivalent(id);
    QString match;
    for (auto it = terms.begin(); it != terms.end(); ++it) {
        const auto current = key(it.value().toString());
        if (current == id) {
            match = it.key();
            break;
        }
        if (equivalent(current) == normalized || key(preferred(name, current)) == id)
            match = it.key();
    }
    if (!match.isEmpty())
        return legacy.contains(match) || match == "none" ? QString() : match;
    if (id.isEmpty() || legacy.contains(id))
        return {};
    auto available = id;
    for (int suffix = 2; terms.contains(available) || legacy.contains(available); ++suffix)
        available = id + "-" + QString::number(suffix);
    terms.insert(available, label);
    category.insert("terms", terms);
    created = true;
    return available;
}

void VocabularyGrowth::apply(QJsonObject &definitions, QJsonObject &paper)
{
    const auto proposals = paper.value("proposals").toArray();
    if (proposals.isEmpty())
        return;
    auto categories = definitions.value("categories").toObject();
    auto cards = paper.value("techniques").toArray();
    auto decisions = paper.value("vocabularyDecisions").toArray();
    const auto pages = paper.value("pagesExamined").toArray();
    QSet<QString> edited;
    for (const auto &value : paper.value("editHistory").toArray()) {
        const auto edit = value.toObject();
        if (edit.value("changes").toObject().contains("tags"))
            edited.insert(edit.value("techniqueId").toString());
    }

    bool changed = false;
    for (const auto &value : proposals) {
        auto decision = value.toObject();
        decision.remove("termId");
        const auto cardId = decision.value("techniqueId").toString();
        const auto name = decision.value("category").toString();
        const auto page = decision.value("page").toInt();
        const auto label = display(name, decision.value("label").toString());
        decision.insert("outcome", "skipped");
        if (edited.contains(cardId)) {
            decision.insert("outcome", "kept-edit");
        } else if (Vocabulary::keys().contains(name) && page > 0 && pages.contains(page)
                   && !decision.value("reason").toString().trimmed().isEmpty()) {
            for (int i = 0; i < cards.size(); ++i) {
                auto card = cards.at(i).toObject();
                if (card.value("id") != cardId || card.value("removed").toBool())
                    continue;
                auto tags = card.value("tags").toObject();
                auto ids = tags.value(name).toArray();
                if (ids.contains("none")) {
                    decision.insert("outcome", "kept-none");
                    break;
                }
                auto category = categories.value(name).toObject();
                bool created = false;
                const auto id = resolve(name, category, label, created);
                if (id.isEmpty())
                    break;
                if (created) {
                    categories.insert(name, category);
                    changed = true;
                }
                if (!ids.contains(id))
                    ids.append(id);
                tags.insert(name, ids);
                card.insert("tags", tags);
                cards.replace(i, card);
                decision.insert("termId", id);
                decision.insert("outcome", created ? "added" : "reused");
                break;
            }
        }
        decisions.append(decision);
    }
    if (changed) {
        definitions.insert("categories", categories);
        definitions.insert("revision", definitions.value("revision").toInt() + 1);
    }
    paper.insert("techniques", cards);
    paper.insert("vocabularyDecisions", decisions);
    paper.insert("resolvedVocabularyRevision", definitions.value("revision"));
    paper.insert("proposals", QJsonArray());
    paper.insert("status", "Complete");
}
