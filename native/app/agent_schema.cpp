#include "app/agent_schema.h"
#include "app/agent_commands.h"
#include "engine/rom.h"
#include "app/agent_routine_check.h"
#include <QJsonArray>

namespace lordly {
namespace {
QJsonObject type(const char *name) { return {{"type", name}}; }
QJsonObject text() { return type("string"); }
QJsonObject number() { return type("integer"); }
QJsonObject identifier(bool patchId = false) {
    QJsonObject result{{"type", "string"}, {"pattern", "^[A-Za-z_][A-Za-z0-9_]*$"}};
    if (patchId)
        result["maxLength"] = 96;
    return result;
}
QJsonObject object() { return type("object"); }
QJsonObject list(const QJsonObject &items = {}) { return {{"type", "array"}, {"items", items}}; }
QJsonObject options(const QStringList &values) {
    return {{"type", "string"}, {"enum", QJsonArray::fromStringList(values)}};
}
QJsonObject shape(const QJsonObject &properties, const QStringList &required = {}) {
    return {{"type", "object"}, {"properties", properties},
            {"required", QJsonArray::fromStringList(required)}};
}
QJsonObject either(const QJsonArray &schemas) { return {{"anyOf", schemas}}; }
QJsonObject binary() {
    return shape({{"size", number()}, {"sha256", text()}, {"base64", text()}},
                 {"size", "sha256", "base64"});
}
QJsonObject patchSchema() {
    return shape({{"id", identifier(true)}, {"language", options({"c", "asm"})},
                  {"source", text()}, {"sourceFile", text()}, {"owner", text()},
                  {"module", identifier()}, {"entry", identifier()}, {"offset", number()},
                  {"address", number()}, {"size", number()}, {"expectedSha256", text()},
                  {"expectedSourceSha256", text()}, {"bindings", object()},
                  {"headers", object()}, {"after", text()},
                  {"inlineConstants", QJsonObject{{"type", "boolean"}, {"default", false}}},
                  {"enabled", QJsonObject{{"type", "boolean"}, {"default", true}}}},
                 {"id", "language"});
}
} // namespace
QJsonObject agentSchema(const QString &operation) {
    QJsonObject all;
    const auto table = options({"classes", "items", "consumables"});
    const auto page = shape({{"start", QJsonObject{{"type", "integer"}, {"minimum", 0}}},
                             {"limit", QJsonObject{{"type", "integer"}, {"minimum", 1}}}},
                            {"start", "limit"});
    auto add = [&](const QString &op, QJsonObject properties, const QStringList &required,
                   const QJsonObject &response, QJsonObject example, const QString &notes = {}) {
        properties["op"] = QJsonObject{{"const", op}};
        QJsonObject arrayResponse;
        if (response["type"] == "array")
            arrayResponse = response;
        else
            for (const auto &variant : response["anyOf"].toArray())
                if (variant.toObject()["type"] == "array")
                    arrayResponse = variant.toObject();
        const bool paginatable = !arrayResponse.isEmpty();
        if (paginatable)
            properties["page"] = page;
        auto request = shape(properties, QStringList{"op"} + required);
        if (op == "catalog") {
            auto namesOnly = shape({{"namesOnly", QJsonObject{{"const", true}}}}, {"namesOnly"});
            request["dependentSchemas"] = QJsonObject{{"page", either({namesOnly,
                shape({{"name", text()}}, {"name"})})}};
        } else if (op == "text") {
            const QJsonObject noBank{{"not", QJsonObject{{"required", QJsonArray{"bank"}}}}};
            request["dependentSchemas"] = QJsonObject{{"page", noBank}};
        }
        request["$schema"] = "https://json-schema.org/draft/2020-12/schema";
        request["additionalProperties"] = false;
        auto reply = response;
        if (paginatable)
            reply = either({response, shape({{"start", number()}, {"total", number()},
                {"items", arrayResponse}}, {"start", "total", "items"})});
        reply["$schema"] = request["$schema"];
        example["op"] = op;
        all[op] = QJsonObject{{"readOnly", agentOperationIsReadOnly(op)}, {"request", request},
                              {"response", reply}, {"unpagedResponse", response},
                              {"supportsPage", paginatable}, {"example", example}, {"notes", notes}};
    };
    add("capabilities", {}, {}, shape({{"protocol", number()}, {"onboarding", text()}, {"operations", object()},
        {"page", text()}, {"guide", text()}, {"gameSystems", text()}, {"sourceWorkspace", text()},
        {"schema", text()}, {"independentReads", text()},
        {"workspace", text()}}, {"protocol", "operations", "page", "guide", "schema", "independentReads", "workspace"}), {});
    add("schema", {{"name", text()}}, {}, object(), {{"name", "records"}});
    add("agent.edits", {}, {}, list(object()), {});
    add("domains", {}, {}, list(text()), {});
    add("domain", {{"name", text()}}, {"name"}, object(), {{"name", "shops"}},
        "Domain payloads are desktop models: read the current domain, preserve unknown fields, "
        "and pass the edited object to domain.set. Domain validators enforce the current ROM layout.");
    const auto trackFields =
        QJsonObject{{"files", list(text())}, {"fps", number()}, {"anchor", list(number())}};
    auto weaponFields = trackFields;
    weaponFields["items"] = list(number());
    add("combat.assignments", {{"classId", number()}, {"side", options({"player", "enemy"})},
        {"alternate", type("boolean")}}, {"classId", "side"}, list(object()),
        {{"classId", 8}, {"side", "player"}},
        "Read-only. Each row identifies an attack and mode or a motion, the requested sequence, "
        "the program it reads, sprite source and any recorded import name. Formation lists the "
        "class rows that use this attack. Other catalog attacks are included for inspection.");
    QJsonObject endingFields{{"classId", number()}, {"side", options({"player", "enemy"})},
                             {"sequence", number()}, {"alternate", type("boolean")}};
    add("combat.loop", endingFields, {"classId", "side", "sequence"}, object(),
        {{"classId", 8}, {"side", "player"}, {"sequence", 5}},
        "Inspect the ending of a sequence from combat.assignments. Editable frame tracks report their loop setting.");
    endingFields["loop"] = type("boolean");
    add("combat.loop.set", endingFields, {"classId", "side", "sequence", "loop"}, object(),
        {{"classId", 8}, {"side", "player"}, {"sequence", 5}, {"loop", true}},
        "Change how a private frame sequence ends. All assignments of this sequence on this side share the change.");
    add("combat.weaponLayers",
        {{"classId", number()},
         {"side", options({"player", "enemy"})},
         {"motion", number()},
         {"attack", number()},
         {"blocked", type("boolean")},
         {"alternate", type("boolean")},
         {"body", shape(trackFields, {"files"})},
         {"weapons", list(shape(weaponFields, {"files", "items"}))},
         {"loop", type("boolean")},
         {"behind", type("boolean")}},
        {"classId", "side", "weapons"}, number(),
        {{"classId", 8},
         {"side", "player"},
         {"motion", 0},
         {"weapons", QJsonArray{QJsonObject{{"items", QJsonArray{75}},
                                            {"files", QJsonArray{"partisan.png"}}}}}},
        "Select exactly one motion selector or attack ID. Supply synchronized timed ZIPs or loose "
        "PNGs. "
        "Omit body to keep the current pose. Items with a common appearance slot share one weapon "
        "track.");
    add("domain.set", {{"name", text()}, {"value", object()}}, {"name", "value"}, text(),
        {{"name", "shops"}, {"value", QJsonObject{}}},
        "Example is structural. Use the actual value returned by domain; do not replace a domain "
        "with an empty example. Successful result is the domain name.");
    add("uses", {{"kind", text()}, {"id", number()}, {"key", text()}}, {"kind", "id"},
        list(object()), {{"kind", "class"}, {"id", 0}});
    add("issues", {}, {}, list(shape({{"message", text()}, {"blocking", type("boolean")},
                                       {"location", object()}}, {"message", "blocking", "location"})), {});
    add("catalog", {{"name", text()}, {"namesOnly", QJsonObject{{"type", "boolean"}, {"default", false}}}},
        {}, either({object(), list(text())}), {{"namesOnly", true}},
        "Omit name for all choice maps; namesOnly returns available catalog keys. Generic page "
        "requires namesOnly:true or a named catalog that returns an array (such as RESISTANCE_NAMES); "
        "object-valued catalogs cannot be paginated. Unknown names "
        "are errors. Table names such as classes belong in records/fields, not catalog.");
    const auto field = shape({{"key", text()}, {"label", text()}, {"group", text()},
                              {"minimum", number()}, {"maximum", number()},
                              {"choiceCatalog", text()}, {"choiceCount", number()}, {"choices", QJsonObject{}}},
                             {"key", "label", "group", "minimum", "maximum", "choiceCatalog", "choiceCount"});
    add("fields", {{"table", table}, {"query", text()}, {"group", text()},
                    {"includeChoices", QJsonObject{{"type", "boolean"}, {"default", false}}}},
        {"table"}, list(field), {{"table", "classes"}},
        "Compact default. query matches key or label; group is exact. choices is present only "
        "with includeChoices:true (legacy full-map payload). choiceCatalog may be empty for a "
        "numeric field; choiceCount is then zero. Name/id are record metadata, never field keys.");
    add("choices", {{"table", table}, {"field", text()}}, {"table", "field"},
        shape({{"table", table}, {"field", text()}, {"choiceCatalog", text()}, {"choices", QJsonObject{}}},
              {"table", "field", "choiceCatalog", "choices"}),
        {{"table", "classes"}, {"field", "strBase"}},
        "Use a field key from fields. Numeric fields have no choice map; choices is null.");
    auto recordArgs = QJsonObject{{"table", table}, {"ids", list(number())},
                                  {"query", text()}, {"fields", list(text())}};
    const auto records = list(shape({{"id", number()}, {"name", text()}, {"values", object()}},
                                    {"id", "name", "values"}));
    add("records", recordArgs, {"table"}, records,
        {{"table", "classes"}, {"ids", QJsonArray{0}}, {"fields", QJsonArray{"strBase"}}},
        "Omit ids to read all rows; omit fields to read all editable values. query filters the "
        "top-level name, case-insensitively. id/name are always returned outside values.");
    add("set", {{"table", table}, {"ids", list(number())}, {"values", object()}, {"query", text()}},
        {"table", "ids", "values"}, records,
        {{"table", "classes"}, {"ids", QJsonArray{0}}, {"values", QJsonObject{{"strBase", 20}}}},
        "ids must be nonempty; values is a nonempty map of editable field keys to integers.");
    add("create", {{"table", options({"classes", "items"})}, {"name", text()}, {"template", number()}},
        {"table", "name"}, number(), {{"table", "classes"}, {"name", "Custom class"}, {"template", 0}});
    add("text", {{"bank", text()}, {"id", number()}}, {}, either({text(), list(text())}), {},
        "Without bank lists bank names. With bank requires id and returns a string.");
    add("text.set", {{"bank", text()}, {"id", number()}, {"text", text()}}, {"bank", "id", "text"},
        text(), {{"bank", "<bank from text>"}, {"id", 0}, {"text", "New dialogue"}});
    add("scene", {{"selector", number()}}, {"selector"},
        shape({{"name", text()}, {"selector", number()}, {"commands", list(object())}},
              {"name", "selector", "commands"}), {{"selector", 0}});
    add("icon", {{"table", options({"items", "consumables"})}, {"id", number()}}, {"table", "id"},
        binary(), {{"table", "items"}, {"id", 1}});
    add("use.animation", {{"id", number()}}, {"id"}, list(binary()), {{"id", 1}});
    add("manifest", {}, {}, object(), {});
    add("apply", {{"manifest", object()}}, {"manifest"}, type("boolean"), {{"manifest", QJsonObject{}}},
        "Structural example only: manifest must be the full native document returned by manifest.");
    add("changes", {}, {}, text(), {});
    add("lookup", {{"query", text()}}, {"query"}, list(object()), {{"query", "promotion requirements"}},
        "All query words must occur in the same shipped reference passage. search offers ranked cross-library discovery.");
    add("search", {{"query", text()}, {"address", either({number(), text()})},
                    {"space", options({"rom", "ram"})},
                    {"layer", options({"game", "editor", "reference", "agent"})},
                    {"kind", options({"owner", "alias", "region", "reference", "source"})},
                    {"start", QJsonObject{{"type", "integer"}, {"minimum", 0}, {"default", 0}}},
                    {"limit", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 100}, {"default", 20}}}},
        {}, shape({{"schemaVersion", number()}, {"query", text()}, {"total", number()},
                    {"start", number()}, {"limit", number()}, {"hasMore", type("boolean")},
                    {"items", list(object())}, {"coverage", object()}, {"notes", list(text())}, {"next", list(object())}},
                   {"schemaVersion", "total", "items", "hasMore"}), {{"query", "promotion requirements"}},
        "Requires query or address. address requires space. Uses its own bounded start/limit "
        "pagination, not generic page. layer optionally restricts game code/metadata, PC editor "
        "implementation, game/feature reference docs, or agent protocol/docs; omission searches all. "
        "Result items expose layer and sourceRole. Evidence types distinguish bindings from confirmed calls.");
    add("symbol", {{"name", text()}}, {"name"},
        shape({{"name", text()}, {"owner", object()}, {"referencedBy", list(object())}, {"resolved", object()}},
              {"name", "owner", "referencedBy", "resolved"}), {{"name", "func_000424bc"}});
    add("files", {{"query", text()}, {"content", text()}}, {}, list(text()), {{"query", "reference/"}});
    add("read", {{"path", text()}, {"line", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"default", 1}}},
                  {"count", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 4096}, {"default", 40}}}},
        {"path"}, either({text(), binary(), shape({{"path", text()}, {"line", number()},
                                                   {"totalLines", number()}, {"text", text()}},
                                                  {"path", "line", "totalLines", "text"})}),
        {{"path", "reference/agent-cli.md"}, {"line", 1}, {"count", 40}},
        "Whole text file returns string, binary file returns size/sha256/base64. Supplying line "
        "or count requests a text excerpt object; binary ranges are errors. Paths come from files/regions.");
    add("find", {{"path", text()}, {"query", text()}}, {"path", "query"},
        list(shape({{"line", number()}, {"text", text()}}, {"line", "text"})),
        {{"path", "reference/agent-cli.md"}, {"query", "patch"}});
    add("owners", {{"query", text()}}, {}, list(object()), {{"query", "func_000424bc"}});
    add("regions", {{"query", text()}, {"kind", text()}, {"offset", number()}}, {}, list(object()), {});
    add("region", {{"name", text()}, {"query", text()}, {"kind", text()}, {"offset", number()}},
        {"name"}, object(), {{"name", "<name or assembly path from regions>"}});
    add("bytes", {{"offset", number()}, {"size", number()}}, {"offset", "size"}, binary(),
        {{"offset", 4096}, {"size", 16}}, "Offsets always refer to normalized z64 ROM byte order.");
    add("assembly", {{"offset", number()}, {"size", number()}, {"address", number()}},
        {"offset", "size", "address"}, list(shape({{"offset", number()}, {"address", number()},
                                                   {"word", number()}, {"instruction", text()}},
                                                  {"offset", "address", "word", "instruction"})),
        {{"offset", 4096}, {"size", 16}, {"address", qint64(0x80000400)}},
        "Address is the actual execution placement, not an inferred ROM delta. Use region placements.");
    add("assets", {{"query", text()}}, {}, list(object()), {});
    add("asset", {{"offset", number()}}, {"offset"}, binary(), {{"offset", 0}},
        "Use a real archive-header offset returned by assets; zero is only a structural example.");
    add("missions", {}, {}, list(object()), {});
    add("mission.seed", {{"choice", number()}, {"army", text()}, {"slot", number()}}, {"choice"},
        binary(), {{"choice", 0}}, "choice comes from missions. army is base64 battery save; slot requires army.");
    add("toolchain", {}, {}, object(), {});
    add("patches", {}, {}, list(patchSchema()), {},
        "enabled is always explicit in this result; an omitted stored enabled flag means true.");
    add("patch.put", {{"patch", patchSchema()}}, {"patch"}, text(),
        {{"patch", QJsonObject{{"id", "my_patch"}, {"language", "asm"},
                                {"owner", "func_000424bc"},
                                {"source", ".set noreorder\njr $ra\nnop\n"}}}},
        "Source text or sourceFile is required. owner resolves authenticated range/bindings. "
        "Explicit ranges need offset/address/size/expectedSha256; module replacements need "
        "module/expectedSourceSha256. Default enabled:true. patch.check can preflight before saving.");
    add("patch.enable", {{"id", identifier(true)}, {"enabled", type("boolean")}}, {"id", "enabled"}, text(),
        {{"id", "my_patch"}, {"enabled", false}});
    add("patch.remove", {{"id", identifier(true)}}, {"id"}, text(), {{"id", "my_patch"}});
    add("patch.check", {{"patch", patchSchema()}, {"id", identifier(true)}, {"outputDirectory", text()}}, {},
        shape({{"schemaVersion", number()}, {"id", text()}, {"language", text()},
               {"compiled", type("boolean")}, {"fits", type("boolean")},
               {"preflightPassed", type("boolean")}, {"preflightScope", text()},
               {"behaviorVerified", QJsonObject{{"const", false}}},
               {"tailPolicy", QJsonObject{{"const", "preserve"}}}, {"status", text()},
               {"capacityBytes", number()}, {"emittedBytes", number()},
               {"overageBytes", number()}, {"headroomBytes", number()},
               {"preservedTailBytes", number()}, {"installedBytes", number()},
               {"paddingTrimmedBytes", number()}, {"functionExtentBytes", number()},
               {"offset", number()}, {"address", number()}, {"enabled", type("boolean")},
               {"expectedSha256", text()}, {"sourceSha256", text()}, {"candidateSha256", text()},
               {"baselineSha256", text()}, {"baselineBytesMatch", type("boolean")},
               {"requiresExportContext", type("boolean")}, {"sourceMappingAvailable", type("boolean")},
               {"entries", object()}, {"addressReferences", list(object())},
               {"instructions", list(shape({{"offset", number()}, {"address", number()},
                    {"word", text()}, {"instruction", text()}}, {"offset", "address", "word", "instruction"}))},
               {"instructionWordCount", number()}, {"disassemblyTruncated", type("boolean")},
               {"diagnostics", list(shape({{"severity", text()}, {"stage", text()}, {"message", text()}},
                   {"severity", "stage", "message"}))},
               {"artifacts", list(shape({{"path", text()}, {"bytes", number()}}, {"path", "bytes"}))},
               {"artifactsRetained", type("boolean")}, {"outputDirectory", text()}},
              {"schemaVersion", "compiled", "fits", "behaviorVerified", "status", "artifactsRetained"}),
        {{"id", "my_patch"}},
        "Requires exactly one of patch or existing id. Does not change project/ROM/history. "
        "Candidate instructions remain available on a size overrun. Short patches preserve original "
        "tail bytes. preflightPassed means compile/fit/baseline checks only, not loader, overlap or "
        "gameplay verification. Without outputDirectory temporary artifacts are removed and artifacts "
        "is empty. With it a unique retained subdirectory is created. sourceFile resolves from process cwd.");
    add("extension.options", {{"module", text()}, {"query", text()}, {"residency", text()},
                               {"requiredBytes", number()}, {"hook", QJsonObject{}}, {"newStorage", type("boolean")},
                               {"start", number()}, {"limit", number()}, {"details", type("boolean")}},
        {}, shape({{"selection", object()}, {"modules", list(object())},
                    {"newAllocation", object()}, {"mutated", QJsonObject{{"const", false}}},
                    {"verification", text()}, {"total", number()}, {"start", number()},
                    {"limit", number()}, {"hasMore", type("boolean")}},
                  {"selection", "modules", "newAllocation", "mutated", "total", "hasMore"}),
        {{"residency", "permanent"}},
        "Performs a build in temporary storage. Supports existing active managed modules; emittedBytes "
        "is not spare capacity. Unsupported generic allocation/hooks report missing proofs. "
        "Uses own start/limit pagination (default 0/20, maximum limit 100). details defaults false; "
        "exact module selection or details:true includes binding/header details.");
    all["routine.check"] = agentRoutineCheckSchema();
    auto routine = all["routine.check"].toObject();
    routine["readOnly"] = true;
    routine["supportsPage"] = false;
    routine["unpagedResponse"] = routine["response"];
    auto routineRequest = routine["request"].toObject();
    routineRequest["additionalProperties"] = false;
    routine["request"] = routineRequest;
    all["routine.check"] = routine;
    auto patchCheck = all["patch.check"].toObject();
    auto patchRequest = patchCheck["request"].toObject();
    patchRequest["oneOf"] = QJsonArray{QJsonObject{{"required", QJsonArray{"patch"}}},
                                       QJsonObject{{"required", QJsonArray{"id"}}}};
    patchCheck["request"] = patchRequest;
    all["patch.check"] = patchCheck;
    auto textRead = all["text"].toObject();
    auto textRequest = textRead["request"].toObject();
    textRequest["dependentRequired"] = QJsonObject{{"bank", QJsonArray{"id"}},
                                                   {"id", QJsonArray{"bank"}}};
    textRead["request"] = textRequest;
    all["text"] = textRead;
    auto search = all["search"].toObject();
    auto searchRequest = search["request"].toObject();
    searchRequest["oneOf"] = QJsonArray{QJsonObject{{"required", QJsonArray{"query"}}},
                                        QJsonObject{{"required", QJsonArray{"address"}}}};
    searchRequest["dependentRequired"] = QJsonObject{{"address", QJsonArray{"space"}}};
    search["request"] = searchRequest;
    all["search"] = search;
    if (!operation.isEmpty()) {
        if (!all.contains(operation))
            throw Error("No operation schema named " + operation + ". Use --schema for available names.");
        return QJsonObject{{"schemaVersion", 1}, {"operation", operation}, {"definition", all[operation]}};
    }
    const auto independentRow = shape({{"index", number()}, {"op", text()}, {"ok", type("boolean")},
                                       {"result", QJsonObject{}}, {"error", shape({{"code", text()},
                                                                         {"message", text()}, {"schema", text()},
                                                                         {"hint", text()}},
                                                                        {"code", "message", "schema"})}},
                                      {"index", "op", "ok"});
    return {{"schemaVersion", 1}, {"operations", all},
            {"batchRequest", QJsonObject{{"type", "array"}, {"items", object()}}},
            {"batchResult", list()}, {"independentReadResult", list(independentRow)},
            {"pagination", QJsonObject{{"request", page},
                                        {"response", shape({{"start", number()}, {"total", number()},
                                                             {"items", list()}}, {"start", "total", "items"})}}},
            {"transport", "CLI flags --capabilities, --schema and --schema-op are process-level discovery commands, "
                          "not batch JSON. Equivalent structured ops capabilities and schema provide the same discovery. "
                          "--commands reads a JSON array; CLI JSON envelope.results holds the result array. "
                          "Default batch fails atomically; --read-batch rejects every registered operation "
                          "not explicitly classified read-only before execution and returns one ok/error "
                          "result per command, with one-based index. Unknown operation names return "
                          "unknown_operation errors with a discovery hint while surrounding reads succeed. Generic page "
                          "wraps list results only; search has its own pagination. Response schemas describe "
                          "operation values including optional pagination envelopes, not the full CLI envelope. "
                          "unpagedResponse describes values without page; supportsPage advertises generic pagination."}};
}
} // namespace lordly
