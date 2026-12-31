#include "reviewtools.h"
#include "model/library/tagexplorer.h"
#include "model/schema/extractioncontract.h"
#include "reviewendpoint.h"

/*!
    \class ReviewTools
    \brief Defines the research queries and optional display action.

    The window grants either one-paper review or library tag access.
*/

QJsonArray ReviewTools::definitions()
{
    const QJsonObject id{{"type", "string"}, {"minLength", 1}, {"maxLength", 256}};
    const QJsonObject scope{{"scopeId", id}, {"paperId", id}, {"recordRevision", id}};
    const QJsonArray keys{"scopeId", "paperId"};
    QJsonArray tools;
    const auto add = [&tools](QString name, QString description, QJsonObject properties = {}, QJsonArray required = {}) {
        const QJsonObject schema{{"type", "object"}, {"properties", properties}, {"required", required},
                                 {"additionalProperties", false}};
        const QJsonObject hints{{"readOnlyHint", name != "gallery_connect" && name != "show_in_gallery"},
                                {"destructiveHint", false},
                                {"openWorldHint", false}};
        tools.append(QJsonObject{{"name", name}, {"description", description}, {"inputSchema", schema},
                                 {"annotations", hints}});
    };
    add("gallery_status", "Check the local connection. After approval returns scopeId, scope and allowed capabilities.");
    add("gallery_connect", "Request the access offered by the user. Show the matching code to the "
                           "user and wait for approval in the gallery. Then call gallery_status.");
    add("get_context", "Read the current selection. In library_tags mode use filter.include, filter.exclude "
                       "and filter.includeSample for matching tag queries. Private search text is omitted.");
    add("get_paper", "List the shared paper's metadata, cards, extraction notes and automatic vocabulary decisions. "
                     "Use scopeId and paperId from gallery_status. Optional recordRevision guards against edits.",
        scope, keys);
    auto technique = scope;
    technique.insert("techniqueId", id);
    add("get_technique", "Inspect a card including What, Why, How, ordered figures, cover, terms and evidence.",
        technique, {"scopeId", "paperId", "techniqueId"});
    auto show = technique;
    show.insert("figureId", id);
    show.insert("reason", id);
    add("show_in_gallery", "With Allow navigation enabled, preview a recommendation in the gallery. "
        "Use paperId and techniqueId from find_techniques or the shared paper. Optionally explain how the "
        "design fits the user's task in reason (plain text, up to 256 characters). Only paper mode accepts "
        "figureId. No record, cover or filters are changed.", show, {"scopeId", "paperId", "techniqueId"});
    auto evidence = scope;
    evidence.insert("figureId", id);
    evidence.insert("page", QJsonObject{{"type", "integer"}, {"minimum", 1}});
    evidence.insert("format", QJsonObject{{"type", "string"}, {"enum", QJsonArray{"text", "image", "both"}}});
    evidence.insert("region", QJsonObject{{"type", "array"}, {"minItems", 4}, {"maxItems", 4},
                    {"items", QJsonObject{{"type", "number"}, {"minimum", 0}, {"maximum", 1}}}});
    add("get_evidence", "Request exactly one figureId (saved crop and caption) or one one-based PDF page "
                        "(page image and text). Optional page region [x,y,width,height] uses top-left fractions. "
                        "Choose text, image, or both (default).", evidence, keys);
    const QJsonObject termList{{"type", "array"}, {"items", QJsonObject{{"type", "string"}, {"minLength", 1},
                                   {"maxLength", 512}}}, {"minItems", 1}, {"maxItems", 100}};
    QJsonObject keysByName;
    for (const auto &key : TagExplorer::keys())
        keysByName.insert(key, termList);
    const QJsonObject categories{{"type", "object"}, {"properties", keysByName}, {"additionalProperties", false}};
    const QJsonObject dimension{{"type", "string"}, {"enum", QJsonArray::fromStringList(TagExplorer::keys())}};
    const QJsonObject filters{{"scopeId", id}, {"include", categories}, {"exclude", categories},
                              {"includeSample", QJsonObject{{"type", "boolean"}}}};
    auto overview = filters;
    overview.insert("category", dimension);
    add("get_tag_overview", "Library tags only. Get category keys, term IDs, labels and technique and distinct "
        "paper counts. Optionally request one category. available counts omit that category's own filters. "
        "@unknown means unassigned, none means verified absence. Sample omitted by default in mixed libraries.",
        overview, {"scopeId"});
    auto search = filters;
    search.insert("offset", QJsonObject{{"type", "integer"}, {"minimum", 0}});
    search.insert("limit", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 50}});
    add("find_techniques", "Library tags only. List public card names, paper metadata and tag IDs. "
        "Pass include and exclude as category keys mapped to lists of term IDs. Match any value per category, "
        "all categories on one technique, then reject exclusions. Default 20 cards. Continue at nextOffset.",
        search, {"scopeId"});
    auto matrix = filters;
    matrix.insert("rowCategory", dimension);
    matrix.insert("columnCategory", dimension);
    add("get_tag_matrix", "Library tags only. Cross two distinct categories on matching techniques. "
        "Cells include technique and distinct paper counts. Missing cells are zero. Filter with include and exclude.",
        matrix, {"scopeId", "rowCategory", "columnCategory"});
    return tools;
}

bool ReviewTools::accepts(const QString &tool, const QJsonObject &args)
{
    static const QJsonArray tools = definitions();
    for (const auto &value : tools) {
        const auto definition = value.toObject();
        if (definition.value("name") != tool)
            continue;
        const auto schema = definition.value("inputSchema").toObject();
        for (const auto &key : schema.value("required").toArray()) {
            if (!args.contains(key.toString()))
                return false;
        }
        const auto properties = schema.value("properties").toObject();
        for (auto it = args.begin(); it != args.end(); ++it) {
            if (!properties.contains(it.key()))
                return false;
            if (it.key() == "include" || it.key() == "exclude") {
                if (!TagExplorer::validTerms(it.value()))
                    return false;
            } else if (it.key() == "includeSample") {
                if (!it.value().isBool())
                    return false;
            } else if (it.key() == "limit" || it.key() == "offset") {
                const int n = it.value().toInt(-1);
                if (n < 0 || (it.key() == "limit" && (n < 1 || n > 50)))
                    return false;
            } else if (it.key() == "page") {
                if (it.value().toInt() <= 0)
                    return false;
            } else if (it.key() == "region") {
                if (!args.contains("page") || ExtractionContract::region(it.value()).isEmpty())
                    return false;
            } else if (properties.value(it.key()).toObject().contains("enum")) {
                if (!properties.value(it.key()).toObject().value("enum").toArray().contains(it.value()))
                    return false;
            } else if (it.value().toString().isEmpty() || it.value().toString().size() > 256) {
                return false;
            }
        }
        if (tool == "get_tag_matrix")
            return args.value("rowCategory") != args.value("columnCategory");
        return tool != "get_evidence" || args.contains("page") != args.contains("figureId");
    }
    return false;
}

QJsonObject ReviewTools::error(const QString &code, const QString &message)
{
    return {{"error", code}, {"message", message}};
}

QJsonObject ReviewTools::status(const QString &state, const QString &message)
{
    return {{"state", state}, {"message", message}, {"version", ReviewEndpoint::version}};
}

QJsonObject ReviewTools::offline()
{
    return status("no_shared_window", "Open Technique Gallery. Choose Codex > Explore library tags "
                  "or Review with Codex for one saved paper. Then call gallery_connect.");
}
