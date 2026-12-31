#include "reviewtools.h"
#include "extractioncontract.h"
#include "reviewendpoint.h"

/*!
    \class ReviewTools
    \brief Defines the read-only research interface shared by both processes.

    Identifiers refer to a single paper selected by the researcher.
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
        const QJsonObject hints{{"readOnlyHint", name != "gallery_connect"}, {"destructiveHint", false},
                                {"openWorldHint", false}};
        tools.append(QJsonObject{{"name", name}, {"description", description}, {"inputSchema", schema},
                                 {"annotations", hints}});
    };
    add("gallery_status", "Check the local gallery connection. Once approved, returns scopeId and paperId.");
    add("gallery_connect", "Request access to the paper offered by the user. Show the matching code to the "
                           "user and wait for approval in the gallery. Then call gallery_status.");
    add("get_context", "Read the currently displayed card, figure, filter and PDF page in the approved paper. "
                       "Call again when the user changes selection.");
    add("get_paper", "List the shared paper's metadata, cards, review issues and vocabulary proposals separately. "
                     "Use scopeId and paperId from gallery_status. Optional recordRevision guards against edits.",
        scope, keys);
    auto technique = scope;
    technique.insert("techniqueId", id);
    add("get_technique", "Inspect a card including What, Why, How, ordered figures, cover, terms and evidence.",
        technique, {"scopeId", "paperId", "techniqueId"});
    auto evidence = scope;
    evidence.insert("figureId", id);
    evidence.insert("page", QJsonObject{{"type", "integer"}, {"minimum", 1}});
    evidence.insert("format", QJsonObject{{"type", "string"}, {"enum", QJsonArray{"text", "image", "both"}}});
    evidence.insert("region", QJsonObject{{"type", "array"}, {"minItems", 4}, {"maxItems", 4},
                    {"items", QJsonObject{{"type", "number"}, {"minimum", 0}, {"maximum", 1}}}});
    add("get_evidence", "Request exactly one figureId (saved crop and caption) or one one-based PDF page "
                        "(page image and text). Optional page region [x,y,width,height] uses top-left fractions. "
                        "Choose text, image, or both (default).", evidence, keys);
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
            if (it.key() == "page") {
                if (it.value().toInt() <= 0)
                    return false;
            } else if (it.key() == "region") {
                if (!args.contains("page") || ExtractionContract::region(it.value()).isEmpty())
                    return false;
            } else if (it.key() == "format") {
                if (!properties.value("format").toObject().value("enum").toArray().contains(it.value()))
                    return false;
            } else if (it.value().toString().isEmpty() || it.value().toString().size() > 256) {
                return false;
            }
        }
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
    return {{"state", state}, {"message", message}, {"version", ReviewEndpoint::version},
            {"capabilities", QJsonArray{"context", "paper", "technique", "evidence"}}};
}

QJsonObject ReviewTools::offline()
{
    return status("no_shared_window", "Open Technique Gallery, select a saved paper in Papers "
                  "and choose Review with Codex. Then call gallery_connect.");
}
