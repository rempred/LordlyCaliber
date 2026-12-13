#include "app/agent_schema.h"
#include "app/agent_workspace.h"
#include "engine/rom.h"
#include <QJsonArray>

namespace lordly {
namespace agent_schema {
QJsonObject type(const char *name) { return {{"type", name}}; }
QJsonObject text() { return type("string"); }
QJsonObject number() { return type("integer"); }
QJsonObject either(const QJsonArray &schemas) { return {{"anyOf", schemas}}; }
QJsonObject intOrHex() {
    auto schema = either(
        {number(), QJsonObject{{"type", "string"}, {"pattern", "^-?(0[xX][0-9a-fA-F]+|[0-9]+)$"}}});
    schema["format"] = "intOrHex";
    return schema;
}
QJsonObject boundedIntOrHex(int minimum, int maximum) {
    auto schema = intOrHex();
    schema["minimum"] = minimum;
    schema["maximum"] = maximum;
    return schema;
}

QJsonObject object() { return type("object"); }
QJsonObject list(const QJsonObject &items) { return {{"type", "array"}, {"items", items}}; }
QJsonObject options(const QStringList &values) {
    return {{"type", "string"}, {"enum", QJsonArray::fromStringList(values)}};
}
QJsonObject shape(const QJsonObject &properties, const QStringList &required) {
    return {{"type", "object"},
            {"properties", properties},
            {"required", QJsonArray::fromStringList(required)}};
}
QJsonObject strictShape(const QJsonObject &properties, const QStringList &required) {
    auto s = shape(properties, required);
    s["additionalProperties"] = false;
    return s;
}
QJsonObject binary() {
    return shape({{"size", number()}, {"sha256", text()}, {"base64", text()}},
                 {"size", "sha256", "base64"});
}
QJsonObject pngBinary() {
    return shape({{"size", number()},
                  {"sha256", text()},
                  {"base64", text()},
                  {"mime", QJsonObject{{"const", "image/png"}}},
                  {"width", number()},
                  {"height", number()},
                  {"file", text()}},
                 {"size", "sha256", "base64", "mime", "width", "height"});
}
QJsonObject bytePatch(bool typed) {
    QJsonObject fields{
        {"offset", intOrHex()},
        {"hex", text()},
        {"value", typed ? either({type("number"), text()}) : boundedIntOrHex(0, 255)}};
    if (typed)
        fields["type"] = text();
    auto schema = strictShape(fields, {"offset"});
    schema["anyOf"] = QJsonArray{QJsonObject{{"required", QJsonArray{"hex"}}},
                                 QJsonObject{{"required", QJsonArray{"value"}}}};
    return schema;
}

QJsonObject pageSchema() {
    return strictShape({{"start", QJsonObject{{"type", "integer"}, {"minimum", 0}}},
                        {"limit", QJsonObject{{"type", "integer"}, {"minimum", 1}}}},
                       {"start", "limit"});
}

const AgentEffects readOnly{AgentEffects::ReadOnly};
const AgentEffects writesProject{AgentEffects::WritesProject};
const AgentPagination noPage{AgentPagination::None};
const AgentPagination arrayPage{AgentPagination::Slice};
const AgentPagination itemPage{AgentPagination::Slice, "items"};
} // namespace agent_schema

void AgentRegistry::add(const QString &op, AgentHandler *handler, AgentEffects effects,
                        AgentPagination pagination, const QString &description,
                        QJsonObject properties, const QStringList &required,
                        const QJsonObject &response, QJsonObject example, const QString &notes,
                        const QJsonObject &constraints) {
    using namespace agent_schema;
    properties["op"] = QJsonObject{{"const", op}};
    if (pagination.supportsPage())
        properties["page"] = pageSchema();
    auto request = strictShape(properties, QStringList{"op"} + required);
    for (auto it = constraints.begin(); it != constraints.end(); ++it)
        request[it.key()] = it.value();
    request["$schema"] = "https://json-schema.org/draft/2020-12/schema";
    auto reply = response;
    if (pagination.supportsPage()) {
        auto items = response["type"] == "array" ? response : list();
        const auto collection = response["properties"].toObject()[pagination.collection].toObject();
        if (collection["type"] == "array")
            items = collection;
        // A union can contain multiple list shapes. Preserve their item schemas.
        QJsonArray variants;
        for (const auto &variant : response["anyOf"].toArray())
            if (variant.toObject()["type"] == "array")
                variants.append(variant);
        if (!variants.isEmpty())
            items = variants.size() == 1 ? variants.first().toObject() : either(variants);
        reply =
            either({response, shape({{"start", number()}, {"total", number()}, {"items", items}},
                                    {"start", "total", "items"})});
    }
    reply["$schema"] = request["$schema"];
    example["op"] = op;
    insert(
        {op, description, effects, pagination, handler, request, reply, response, example, notes});
}

QJsonObject agentSchema(const QString &operation) {
    using namespace agent_schema;
    const auto &registry = AgentRegistry::instance();
    if (const auto *spec = registry.find(operation))
        return {{"schemaVersion", 1}, {"operation", operation}, {"definition", spec->definition()}};

    QJsonObject workspaceOps;
    const auto &workspace = workspaceOperations();
    for (auto it = workspace.begin(); it != workspace.end(); ++it)
        workspaceOps[it.key()] = it->schema;

    if (!operation.isEmpty()) {
        if (operation == "workspace")
            return QJsonObject{{"schemaVersion", 1},
                               {"operation", "workspace"},
                               {"workspaceOperations", workspaceOps}};
        if (operation.startsWith("workspace.") && workspaceOps.contains(operation.mid(10))) {
            return QJsonObject{{"schemaVersion", 1},
                               {"operation", operation},
                               {"definition", workspaceOps[operation.mid(10)]}};
        }
        throw Error("No operation schema named " + operation +
                    ". Use --schema for available names (or --schema-op workspace).");
    }
    QJsonObject all;
    for (const auto &spec : registry.operations())
        all[spec.name] = spec.definition();
    const auto independentRow =
        shape({{"index", number()},
               {"op", text()},
               {"ok", type("boolean")},
               {"result", QJsonObject{}},
               {"error",
                shape({{"code", text()}, {"message", text()}, {"schema", text()}, {"hint", text()}},
                      {"code", "message"})}},
              {"index", "op", "ok"});
    return {{"schemaVersion", 1},
            {"operations", all},
            {"workspaceOperations", workspaceOps},
            {"batchRequest", QJsonObject{{"type", "array"}, {"items", object()}}},
            {"batchResult", list()},
            {"independentReadResult", list(independentRow)},
            {"pagination",
             QJsonObject{
                 {"request", pageSchema()},
                 {"response", shape({{"start", number()}, {"total", number()}, {"items", list()}},
                                    {"start", "total", "items"})}}},
            {"transport",
             "CLI flags --capabilities, --schema and --schema-op are process-level discovery "
             "commands, not batch JSON. Equivalent structured ops capabilities and schema provide "
             "the same discovery. --commands reads a JSON array; CLI JSON envelope.results holds "
             "the result array. Default batch fails atomically; --read-batch rejects every "
             "registered operation not explicitly classified read-only before execution and "
             "returns one ok/error result per command, with one-based index."}};
}
} // namespace lordly
