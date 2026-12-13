#include "app/agent_schema.h"
#include "app/agent_commands.h"
#include "app/agent_routine_check.h"
#include "engine/rom.h"
#include <QJsonArray>

namespace lordly {
namespace {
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
    return {{"type", "object"},
            {"properties", properties},
            {"required", QJsonArray::fromStringList(required)}};
}
QJsonObject strictShape(const QJsonObject &properties, const QStringList &required = {}) {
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
QJsonObject patchSchema() {
    const auto dataPart = strictShape({{"section", options({".rodata", ".data"})},
                                       {"offset", intOrHex()},
                                       {"address", intOrHex()},
                                       {"size", intOrHex()},
                                       {"expectedSha256", text()}},
                                      {"section", "offset", "address", "size", "expectedSha256"});
    const auto repoint =
        strictShape({{"offset", intOrHex()},
                     {"lowOffset", intOrHex()},
                     {"kind", options({"rom32", "resourceKey", "luiAddiu", "luiOri"})},
                     {"addend", intOrHex()},
                     {"expectedSha256", text()},
                     {"expectedLowSha256", text()}},
                    {"offset"});
    const auto field = strictShape(
        {{"offset", intOrHex()}, {"type", text()}, {"value", either({type("number"), text()})}},
        {"offset", "value"});
    const auto row =
        strictShape({{"row", intOrHex()}, {"hex", text()}, {"fields", list(field)}}, {"row"});
    return strictShape(
        {{"id", identifier(true)},
         {"language", options({"c", "asm", "hex", "data"})},
         {"allocation", options({"fixed", "expansionPak", "romTail"})},
         {"source", text()},
         {"hex", text()},
         {"sourceFile", text()},
         {"owner", QJsonObject{{"type", "string"},
                               {"description", "Named KMC member or legacy alias. With expansionPak, "
                                               "a C replacement also installs the entry jump."}}},
         {"target", QJsonObject{{"type", "string"}, {"description", "Alternative spelling of owner."}}},
         {"module", identifier()},
         {"entry", identifier()},
         {"offset", intOrHex()},
         {"address", intOrHex()},
         {"size", intOrHex()},
         {"expectedSha256", text()},
         {"autoExpectedSha256", QJsonObject{{"type", "boolean"}, {"default", false}}},
         {"expectedSourceSha256", text()},
         {"bindings", QJsonObject{{"type", "object"}, {"additionalProperties", intOrHex()}}},
         {"headers", QJsonObject{{"type", "object"}, {"additionalProperties", text()}}},
         {"after", text()},
         {"dataParts", list(dataPart)},
         {"container", options({"lha", "lzss"})},
         {"stride", intOrHex()},
         {"count", intOrHex()},
         {"rows", list(row)},
         {"bytePatches", list(bytePatch(true))},
         {"padByte", intOrHex()},
         {"repoint", list(repoint)},
         {"envelope", type("boolean")},
         {"lhaName", text()},
         {"inlineConstants", QJsonObject{{"type", "boolean"}, {"default", false}}},
         {"padWithNop", QJsonObject{{"type", "boolean"}, {"default", false}}},
         {"enabled", QJsonObject{{"type", "boolean"}, {"default", true}}}},
        {"id", "language"});
}
QJsonObject pageSchema() {
    return strictShape({{"start", QJsonObject{{"type", "integer"}, {"minimum", 0}}},
                        {"limit", QJsonObject{{"type", "integer"}, {"minimum", 1}}}},
                       {"start", "limit"});
}
} // namespace

void AgentRegistry::registerOperations() {
    const auto table = options({"classes", "items", "consumables"});
    const AgentEffects readOnly{AgentEffects::ReadOnly};
    const AgentEffects readsHistory{.kind = AgentEffects::ReadOnly,
                                    .batchAction = AgentEffects::FlushEdits};
    const AgentEffects writesProject{AgentEffects::WritesProject};
    const AgentEffects exportFile{AgentEffects::ReadOnly, "file"};
    const AgentEffects seedSave{AgentEffects::ReadOnly, "outputSave"};
    const AgentEffects editSave{AgentEffects::WritesSave, "outputFile"};
    const AgentEffects playtest{
        .kind = AgentEffects::WritesSave,
        .outputField = "outputSave",
        .additionalOutput = [](const QJsonObject &o) { return !o["project64Exe"].toString().isEmpty(); },
        .batchAction = AgentEffects::InstallBattery};
    const AgentEffects patchInspection{
        .kind = AgentEffects::ReadOnly,
        .additionalOutput = [](const QJsonObject &o) { return o.contains("outputDirectory"); }};

    const AgentPagination noPage{AgentPagination::None};
    const AgentPagination arrayPage{AgentPagination::Slice};
    const AgentPagination itemPage{AgentPagination::Slice, "items"};
    const AgentPagination scenePage{AgentPagination::Slice, "scenes"};
    const AgentPagination rowWindow{AgentPagination::Window, "rows"};
    const AgentPagination spanWindow{AgentPagination::Window, "spans"};
    const AgentPagination mapPage{AgentPagination::RomMap, "items"};

    auto add = [&](const QString &op, AgentHandler *handler, AgentEffects effects,
                   AgentPagination pagination, const QString &description, QJsonObject properties,
                   const QStringList &required, const QJsonObject &response, QJsonObject example,
                   const QString &notes = {}, const QJsonObject &constraints = {}) {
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
            // A union can contain multiple list shapes. Preserve their item schemas.
            QJsonArray variants;
            for (const auto &variant : response["anyOf"].toArray())
                if (variant.toObject()["type"] == "array")
                    variants.append(variant);
            if (!variants.isEmpty())
                items = variants.size() == 1 ? variants.first().toObject() : either(variants);
            reply = either(
                {response, shape({{"start", number()}, {"total", number()}, {"items", items}},
                                 {"start", "total", "items"})});
        }
        reply["$schema"] = request["$schema"];
        example["op"] = op;
        insert({op, description, effects, pagination, handler, request, reply, response, example,
                notes});
    };

    add("capabilities", agent_handlers::capabilities, readOnly, noPage,
        "structured command and workspace discovery, identical to --capabilities", {}, {},
        shape(
            {{"protocol", number()},
             {"onboarding", text()},
             {"operations", object()},
             {"page", text()},
             {"guide", text()},
             {"gameSystems", text()},
             {"sourceWorkspace", text()},
             {"schema", text()},
             {"independentReads", text()},
             {"workspace", text()}},
            {"protocol", "operations", "page", "guide", "schema", "independentReads", "workspace"}),
        {});
    add("schema", agent_handlers::schema, readOnly, noPage,
        "optional name; JSON request/response schemas and examples, without a ROM",
        {{"name", text()}}, {}, object(), {{"name", "records"}});
    add("agent.edits", agent_handlers::edits, readsHistory, arrayPage,
        "project CLI activity, newest first, with status against current project values",
        {}, {}, list(object()), {});
    add("domains", agent_handlers::domainsList, readOnly, arrayPage,
        "list editable project domains",
        {}, {}, list(text()), {});
    add("domain", agent_handlers::projectDomain, readOnly, noPage,
        "name; read the desktop domain model",
        {{"name", text()}}, {"name"}, object(), {{"name", "shops"}},
        "Prefer structured operations (attacks, promotions, shops, world.towns, scenario, "
        "dialogue, rules, etc.) before reading/writing raw desktop domain models.");
    add("domain.set", agent_handlers::projectDomain, writesProject, noPage,
        "name and value object; apply the desktop domain validator",
        {{"name", text()}, {"value", object()}, {"replace", type("boolean")}},
        {"name", "value"}, text(),
        {{"name", "shops"}, {"value", QJsonObject{}}},
        "Example is structural. For campaignMap and categoryIcons, omitted top-level sections "
        "are preserved unless replace:true.");

    // Combat & animation operations
    const auto trackFields =
        QJsonObject{{"files", list(text())}, {"fps", boundedIntOrHex(1, 60)}, {"anchor", list(intOrHex())}};
    auto weaponFields = trackFields;
    weaponFields["items"] = list(intOrHex());
    add("combat.motions", agent_handlers::combat, readOnly, arrayPage,
        "list universal combat motion selectors (0..39) and action IDs",
        {}, {}, list(object()), {},
        "Lists all universal combat motions (0 Idle, 17 Hit / recoil, 18 Recover from hit, "
        "21/22 Guard, 23/24 Dodge, 25/26 Special hit, 29 Death, etc.).");
    add("combat.assignments", agent_handlers::assignments, readOnly, arrayPage,
        "read formation attacks, motions, sequences and artwork sources for a class and side",
        {{"classId", intOrHex()},
         {"side", options({"player", "enemy"})},
         {"alternate", type("boolean")}},
        {"classId", "side"}, list(object()), {{"classId", 8}, {"side", "player"}},
        "Read-only. Each row identifies an attack/mode or motion, sequence, sprite source and "
        "recorded import name.");
    QJsonObject endingFields{{"classId", intOrHex()},
                             {"side", options({"player", "enemy"})},
                             {"sequence", intOrHex()},
                             {"alternate", type("boolean")}};
    add("combat.loop", agent_handlers::loop, readOnly, noPage,
        "inspect the playback ending of a private frame sequence",
        endingFields, {"classId", "side", "sequence"}, object(),
        {{"classId", 8}, {"side", "player"}, {"sequence", 5}},
        "Inspect the ending of a sequence from combat.assignments.");
    endingFields["loop"] = type("boolean");
    add("combat.loop.set", agent_handlers::loop, writesProject, noPage,
        "change the playback ending of a private frame sequence without importing artwork",
        endingFields, {"classId", "side", "sequence", "loop"}, object(),
        {{"classId", 8}, {"side", "player"}, {"sequence", 5}, {"loop", true}},
        "Change how a private frame sequence ends.");
    add("combat.replace", agent_handlers::combat, writesProject, noPage,
        "import body-only PNG or timed ZIP animation frames for one class motion or attack",
        {{"classId", intOrHex()},
         {"side", options({"player", "enemy"})},
         {"alternate", type("boolean")},
         {"motion", intOrHex()},
         {"attack", intOrHex()},
         {"blocked", type("boolean")},
         {"files", list(text())},
         {"fps", intOrHex()},
         {"anchor", list(intOrHex())},
         {"loop", type("boolean")},
         {"dither", type("boolean")}},
        {"classId", "side", "files"}, object(),
        {{"classId", 8},
         {"side", "player"},
         {"motion", 17},
         {"files", QJsonArray{"hit_0.png", "hit_1.png"}}},
        "Body-only PNG/ZIP animation replacement for one motion (e.g. 17 Hit / recoil) or attack.");
    add("combat.copy", agent_handlers::combat, writesProject, noPage,
        "copy a motion or attack animation from one class/side to another",
        {{"classId", intOrHex()},
         {"side", options({"player", "enemy"})},
         {"alternate", type("boolean")},
         {"motion", intOrHex()},
         {"attack", intOrHex()},
         {"blocked", type("boolean")},
         {"sourceClassId", intOrHex()},
         {"sourceSide", options({"player", "enemy"})},
         {"sourceAlternate", type("boolean")},
         {"sourceMotion", intOrHex()},
         {"sourceAttack", intOrHex()},
         {"sourceBlocked", type("boolean")}},
        {"classId", "side", "sourceClassId"}, object(),
        {{"classId", 8}, {"side", "player"}, {"motion", 17}, {"sourceClassId", 6}},
        "Copy a motion or attack animation from sourceClassId to classId.");
    add("combat.weaponLayers", agent_handlers::weaponLayers, writesProject, noPage,
        "import separate body and equipped-weapon tracks for one class animation",
        {{"classId", intOrHex()},
         {"side", options({"player", "enemy"})},
         {"motion", intOrHex()},
         {"attack", intOrHex()},
         {"blocked", type("boolean")},
         {"alternate", type("boolean")},
         {"body", strictShape(trackFields, {"files"})},
         {"weapons", list(strictShape(weaponFields, {"files", "items"}))},
         {"loop", type("boolean")},
         {"behind", type("boolean")}},
        {"classId", "side"}, number(),
        {{"classId", 8},
         {"side", "player"},
         {"motion", 0},
         {"weapons", QJsonArray{QJsonObject{{"items", QJsonArray{75}},
                                            {"files", QJsonArray{"partisan.png"}}}}}},
        "Select one motion selector or attack ID. Supply body and/or weapons tracks.");

    // References & issues
    add("uses", agent_handlers::references, readOnly, arrayPage,
        "kind, id and optional key; find references through the editor and return navigable "
        "locations",
        {{"kind", options(agentReferenceKinds().keys())},
         {"id", intOrHex()},
         {"key", text()}},
        {"kind", "id"}, list(object()), {{"kind", "classes"}, {"id", 1}},
        "For routeStep, pass the scenario ID and node key. For armySprite, pass the sheet ID "
        "and model key. For scene, pass a native resource ID or the authored key.");
    add("issues", agent_handlers::references, readOnly, arrayPage,
        "review current export issues and their editor locations",
        {}, {},
        list(shape({{"message", text()}, {"blocking", type("boolean")}, {"location", object()}},
                   {"message", "blocking", "location"})),
        {});

    // Core record tables & lifecycle
    const auto namesOnly = shape({{"namesOnly", QJsonObject{{"const", true}}}}, {"namesOnly"});
    const auto catalogPage = either({namesOnly, shape({{"name", text()}}, {"name"})});
    add("catalog", agent_handlers::choicesCatalog, readOnly, arrayPage,
        "optional name of a record choice table",
        {{"name", text()}, {"namesOnly", QJsonObject{{"type", "boolean"}, {"default", false}}}}, {},
        either({object(), list(text()), list(object())}), {{"namesOnly", true}},
        "Page namesOnly for catalog keys or a named choice map for key and value rows.",
        {{"dependentSchemas", QJsonObject{{"page", catalogPage}}}});
    const auto field = shape({{"key", text()},
                              {"label", text()},
                              {"group", text()},
                              {"minimum", number()},
                              {"maximum", number()},
                              {"choiceCatalog", text()},
                              {"choiceCount", number()},
                              {"choices", QJsonObject{}}},
                             {"key", "label", "group", "minimum", "maximum", "choiceCatalog",
                              "choiceCount"});
    add("fields", agent_handlers::table, readOnly, arrayPage,
        "table; compact field keys, labels, ranges and choiceCatalog references",
        {{"table", table},
         {"query", text()},
         {"group", text()},
         {"includeChoices", QJsonObject{{"type", "boolean"}, {"default", false}}}},
        {"table"}, list(field), {{"table", "classes"}},
        "Compact field metadata. Items include computed/writable statusOnHit.");
    add("choices", agent_handlers::table, readOnly, noPage,
        "table and field; fetch only that field's choice catalog",
        {{"table", table}, {"field", text()}}, {"table", "field"},
        shape({{"table", table},
               {"field", text()},
               {"choiceCatalog", text()},
               {"choices", QJsonObject{}}},
              {"table", "field", "choiceCatalog", "choices"}),
        {{"table", "items"}, {"field", "statusOnHit"}});
    const auto records = list(shape(
        {{"id", number()},
         {"name", text()},
         {"values", object()},
         {"hex", text()},
         {"payloadHex", text()},
         {"deleted", type("boolean")}},
        {"id", "name", "values"}));
    add("records", agent_handlers::table, readOnly, arrayPage,
        "table (classes, items, consumables), optional ids, query, fields, includeDeleted and "
        "includeHex",
        {{"table", table},
         {"ids", list(intOrHex())},
         {"query", text()},
         {"fields", list(text())},
         {"includeDeleted", QJsonObject{{"type", "boolean"}, {"default", false}}},
         {"includeHex", QJsonObject{{"type", "boolean"}, {"default", false}}}},
        {"table"}, records,
        {{"table", "classes"}, {"ids", QJsonArray{1}}, {"fields", QJsonArray{"strBase"}}},
        "Soft-deleted custom classes/items are omitted from unfiltered scans unless "
        "includeDeleted:true or explicit ids are passed. Set includeHex:true for raw record bytes.");
    add("set", agent_handlers::table, writesProject, arrayPage,
        "table, ids array, and values object and/or raw record hex / bytePatches",
        {{"table", table},
         {"ids", list(intOrHex())},
         {"values", QJsonObject{{"type", "object"}, {"additionalProperties", intOrHex()}}},
         {"hex", text()},
         {"bytePatches", list(bytePatch(false))},
         {"includeHex", type("boolean")},
         {"query", text()}},
        {"table", "ids"}, records,
        {{"table", "classes"}, {"ids", QJsonArray{1}}, {"values", QJsonObject{{"strBase", 20}}}},
        "Batch-edit record fields and/or raw record bytes (hex or bytePatches). Items also accept "
        "statusOnHit (0, 2, 4, 8, 32, 64, 128).");

    const QStringList createKinds{
        "classes",        "items",        "attacks",       "shops",         "encounterPools",
        "movementTypes",  "weaponTypes",  "personalNames", "categoryIcons", "campaignIcons",
        "storyFlags",     "scenes",       "scenarios"};
    const QJsonObject classes{{"const", "classes"}};
    const auto createsClass = either({shape({{"kind", classes}}, {"kind"}),
                                      shape({{"table", classes}}, {"table"})});
    const auto classTemplate = shape({{"template", QJsonObject{{"format", "intOrHex"}, {"minimum", 1}}}});
    add("create", agent_handlers::create, writesProject, noPage,
        "create custom classes, items, attacks, shops, encounterPools, movementTypes, "
        "weaponTypes, personalNames, categoryIcons, campaignIcons, storyFlags, scenes or "
        "scenarios",
        {{"table", options(createKinds)},
         {"kind", options(createKinds)},
         {"name", text()},
         {"template", intOrHex()},
         {"promotable", QJsonObject{{"type", "boolean"}, {"default", false}}},
         {"blank", type("boolean")},
         {"targetKey", intOrHex()},
         {"mode", options({"exact", "mapOnly", "blank", "clone"})}},
        {}, either({number(), text()}),
        {{"table", "classes"}, {"name", "Custom Paladin"}, {"template", 1}},
        "Create custom content. Copying a class defaults promotable:false (pass promotable:true "
        "to place it in the template's promotion family).",
        {{"if", createsClass}, {"then", classTemplate}});
    add("rename", agent_handlers::artwork, writesProject, noPage,
        "rename classes, items, consumables, attacks, movementTypes, weaponTypes, "
        "personalNames, categoryIcons, campaignIcons, campaignNodes, towns, families, scenes, "
        "storyFlags or randomNames",
        {{"kind",
          options({"classes", "items", "consumables", "attacks", "movementTypes", "weaponTypes",
                   "personalNames", "categoryIcons", "campaignIcons", "campaignNodes", "towns",
                   "families", "scenes", "storyFlags", "randomNames"})},
         {"id", either({intOrHex(), text()})},
         {"pool", intOrHex()},
         {"name", text()},
         {"smallFont", type("boolean")},
         {"sharedName", type("boolean")}},
        {"kind", "id", "name"}, either({text(), object()}),
        {{"kind", "classes"}, {"id", 6}, {"name", "Vanguard"}});
    add("delete", agent_handlers::artwork, writesProject, noPage,
        "delete or soft-delete unreferenced custom content",
        {{"kind",
          options({"classes", "items", "attacks", "shops", "encounterPools", "movementTypes",
                   "categoryIcons", "campaignIcons", "scenes", "storyFlags", "sprites"})},
         {"id", either({intOrHex(), text()})}},
        {"kind", "id"}, type("boolean"), {{"kind", "classes"}, {"id", 165}},
        "Deletes or soft-deletes unreferenced custom content; fails with reference list if in use.");
    add("restore", agent_handlers::artwork, writesProject, noPage,
        "restore soft-deleted custom content or reset a record to its retail baseline",
        {{"kind",
          options({"classes", "items", "consumables", "attacks", "shops", "encounterPools", "categoryIcons"})},
         {"id", intOrHex()}},
        {"kind", "id"}, object(), {{"kind", "classes"}, {"id", 6}},
        "Restores class and item records or retail baseline bytes. Cleared attacks, shops, pools and custom icons cannot be recovered.");

    // Structured combat, promotion, consumable & rules operations
    add("attacks", agent_handlers::combat, readOnly, itemPage,
        "read decoded 1-based attack records, elements, formulas, targeting and status",
        {{"ids", list(intOrHex())},
         {"query", text()},
         {"includeDeleted", type("boolean")},
         {"includeChoices", type("boolean")}},
        {}, either({list(object()), object()}), {{"query", "Slash"}},
        "1-based attack IDs with decoded element, effect, calculation, targeting and status.");
    add("attack.set", agent_handlers::combat, writesProject, noPage,
        "update decoded attack fields, targeting, status, strikes, spellLinks or caption",
        {{"id", intOrHex()},
         {"name", text()},
         {"sharedName", type("boolean")},
         {"restoreCaption", type("boolean")},
         {"element", intOrHex()},
         {"effect", intOrHex()},
         {"calculation", intOrHex()},
         {"powerPercent", boundedIntOrHex(0, 1000)},
         {"targetPattern", intOrHex()},
         {"targetSide", intOrHex()},
         {"targetMask", intOrHex()},
         {"strikeCount", intOrHex()},
         {"playback", intOrHex()},
         {"status", intOrHex()},
         {"condition", boundedIntOrHex(0, 2)},
         {"chance", intOrHex()},
         {"afterEffect", boundedIntOrHex(-1, 2)},
         {"afterBasis", boundedIntOrHex(0, 3)},
         {"afterPercent", intOrHex()},
         {"spellLinks", object()}},
        {"id"}, object(), {{"id", 5}, {"powerPercent", 125}});
    add("promotions", agent_handlers::combat, readOnly, noPage,
        "read decoded per-class promotion families, stat/alignment gates and evolution",
        {{"ids", list(intOrHex())},
         {"query", text()},
         {"includeDeleted", type("boolean")},
         {"includeFamilies", type("boolean")},
         {"includeAutomatic", type("boolean")},
         {"includeDayNight", type("boolean")}},
        {}, object(), {{"ids", QJsonArray{6}}});
    const auto gatesSchema = strictShape({{"str", intOrHex()},
                                          {"vit", intOrHex()},
                                          {"int", intOrHex()},
                                          {"men", intOrHex()},
                                          {"agi", intOrHex()},
                                          {"dex", intOrHex()},
                                          {"alignmentMin", intOrHex()},
                                          {"alignmentMax", intOrHex()}});
    const auto createFamilySchema = strictShape(
        {{"name", text()},
         {"rules",
          options({"withinFamily", "withLich", "withLichAndVampire", "noManualChanges"})}},
        {"name"});
    const auto familyLinksSchema =
        strictShape({{"familyId", intOrHex()}, {"links", list(intOrHex())}}, {"familyId", "links"});
    const auto memberSchema = strictShape({{"classId", intOrHex()},
                                           {"cell", intOrHex()},
                                           {"levelOffset", intOrHex()},
                                           {"equipment", list(intOrHex())}},
                                          {"classId", "cell"});

    const auto dayNightRuleSchema = strictShape({{"dayClass", intOrHex()},
                                                 {"nightClass", intOrHex()},
                                                 {"daytimeSleep", type("boolean")},
                                                 {"swapPortrait", type("boolean")},
                                                 {"worldMapNightForm", type("boolean")}},
                                                {"dayClass", "nightClass"});
    QJsonObject promotionDependencies;
    for (const auto key : {"familyId", "promotable", "gates", "compatibilityMask", "equipmentSetListed"})
        promotionDependencies[key] = QJsonArray{"classId"};
    add("promotion.set", agent_handlers::combat, writesProject, noPage,
        "update class promotion family/gates/compatibility, create/link families or edit "
        "evolution",
        {{"classId", intOrHex()},
         {"familyId", intOrHex()},
         {"promotable", type("boolean")},
         {"gates", gatesSchema},
         {"compatibilityMask", intOrHex()},
         {"equipmentSetListed", type("boolean")},
         {"createFamily", createFamilySchema},
         {"familyLinks", familyLinksSchema},
         {"automatic", object()},
         {"dayNight", either({list(dayNightRuleSchema), object()})},
         {"addGenericLycanthrope", type("boolean")},
         {"restoreDayNight", type("boolean")}},
        {}, object(), {{"classId", 6}, {"gates", QJsonObject{{"str", 45}}}},
        "Class edits require classId. promotable:true keeps an assigned family or selects family 1. familyLinks.links takes existing promotion family IDs (1..15 retail, 16+ from createFamily), not class IDs. dayNight accepts up to 16 day/night class pairs (addGenericLycanthrope: true enables retail's unused 3 <-> 42 Lycanthrope/Werewolf pair).",
        {{"dependentRequired", promotionDependencies}});
    add("consumables.effects", agent_handlers::combat, readOnly, itemPage,
        "read consumable item effect models, trees, visuals and catalog",
        {{"ids", list(intOrHex())}, {"includeCatalog", type("boolean")}}, {},
        either({list(object()), object()}), {{"ids", QJsonArray{1}}});
    add("consumable.effect.set", agent_handlers::combat, writesProject, noPage,
        "update a consumable's effect model or tree (auto-upgrading schema and syncing "
        "descriptions)",
        {{"id", intOrHex()},
         {"model", either({strictShape({{"magnitude", number()}}, {"magnitude"}),
                           strictShape({{"minimum", number()}, {"maximum", number()}},
                                       {"minimum", "maximum"})})},
         {"updateHealingDescription", type("boolean")},
         {"tree", list(object())},
         {"restoreTree", type("boolean")},
         {"restoreVisual", type("boolean")}},
        {"id"}, object(),
        {{"id", 1}, {"model", QJsonObject{{"magnitude", 150}}}},
        "Returns model, modelKey and sharedItemIds. Shared models affect every listed item.");
    add("rules", agent_handlers::combat, readOnly, noPage,
        "read experience scale, optional display tools, gameRules definitions/values and "
        "affinity",
        {}, {}, object(), {},
        "Returns experienceScalePercent, UI toggles, gameRules with min/max/retail definitions, "
        "and leaderAffinity.");
    const QJsonObject affinityRows{{"type", "object"},
                                   {"additionalProperties", list(boundedIntOrHex(-100, 100))}};
    const auto affinityGroup = strictShape({{"name", text()}, {"members", list(intOrHex())}},
                                           {"name", "members"});
    add("rules.set", agent_handlers::combat, writesProject, noPage,
        "update experience scale, optional display tools, gameRules or leaderAffinity",
        {{"experienceScalePercent", boundedIntOrHex(0, 300)},
         {"chaosFrameCounter", type("boolean")},
         {"characterCardLuck", type("boolean")},
         {"squadMenuAlignment", type("boolean")},
         {"highAttackStreamSplit", type("boolean")},
         {"gameRules", QJsonObject{{"type", "object"}, {"additionalProperties", intOrHex()}}},
         {"leaderAffinity",
          either({strictShape({{"leader", intOrHex()}, {"group", intOrHex()}, {"strength", boundedIntOrHex(-100, 100)}},
                              {"leader", "group", "strength"}),
                  strictShape({{"rows", affinityRows}}, {"rows"}),
                  strictShape({{"values", affinityRows}}, {"values"}),
                  strictShape({{"version", intOrHex()}, {"groups", list(affinityGroup)},
                               {"rows", affinityRows}}, {"version", "rows"})})}},
        {}, object(), {{"experienceScalePercent", 150}},
        "leaderAffinity accepts single-cell {leader, group, strength}, partial row merge {rows|values: {\"<classId>\": [g0, g1, g2, g3]}}, or full v2 {version: 2, groups, rows} from rules.");

    // Structured world, campaign, scenarios, encounters, training & battlefield operations
    add("shops", agent_handlers::world, readOnly, arrayPage,
        "read decoded shop inventories and town locations",
        {{"ids", list(intOrHex())}, {"query", text()}, {"includeDeleted", type("boolean")}}, {},
        list(object()), {{"ids", QJsonArray{1}}});
    add("shop.set", agent_handlers::world, writesProject, noPage,
        "update shop equipment/consumable IDs and optionally assign a town",
        {{"id", intOrHex()},
         {"equipment", list(intOrHex())},
         {"consumables", list(intOrHex())},
         {"assignTownId", intOrHex()}},
        {"id"}, either({number(), object()}), {{"id", 1}, {"consumables", QJsonArray{1, 2, 3}}},
        "Returns the shop ID, or the updated shop with current locations when assigning a town.");
    const auto numVal = type("number");
    add("world.towns", agent_handlers::world, readOnly, arrayPage,
        "read decoded stronghold/town records (1..316): name, morale, type, shop, facilities",
        {{"ids", list(intOrHex())}, {"query", text()}, {"unusedOnly", type("boolean")}}, {},
        list(object()), {{"ids", QJsonArray{1}}},
        "Decoded 1-based strongholds (1..316). Pass unusedOnly:true to list free town slots.");
    add("world.town.set", agent_handlers::world, writesProject, noPage,
        "update a stronghold/town's name, morale, population, type, shop or facilities",
        {{"id", intOrHex()},
         {"name", text()},
         {"population", intOrHex()},
         {"objective", type("boolean")},
         {"morale", intOrHex()},
         {"takeoverPenalty", type("boolean")},
         {"siteType", options({"town", "fort", "bossFort", "castle"})},
         {"facilities", intOrHex()},
         {"shopId", intOrHex()},
         {"restore", type("boolean")}},
        {"id"}, object(), {{"id", 1}, {"morale", 60}});
    add("world.scenario", agent_handlers::world, readOnly, noPage,
        "read a scenario's active strongholds/allegiances, coordinates and buried treasures",
        {{"key", intOrHex()}, {"id", intOrHex()}}, {}, object(), {{"key", 1}});
    const auto allegianceEnum =
        options({"neutral", "allied", "alliedHq", "alliedTown", "alliedStronghold", "enemy"});
    const auto addSiteSchema = strictShape(
        {{"townId", intOrHex()},
         {"allegiance", allegianceEnum},
         {"deployableHq", type("boolean")},
         {"allegianceRaw", intOrHex()},
         {"x", intOrHex()},
         {"z", intOrHex()},
         {"y", intOrHex()},
         {"worldX", numVal},
         {"worldZ", numVal}},
        {"townId"});
    const auto setSiteSchema = strictShape(
        {{"row", intOrHex()},
         {"townId", intOrHex()},
         {"allegiance", allegianceEnum},
         {"deployableHq", type("boolean")},
         {"allegianceRaw", intOrHex()},
         {"x", intOrHex()},
         {"z", intOrHex()},
         {"y", intOrHex()},
         {"worldX", numVal},
         {"worldZ", numVal}},
        {"row"});
    const auto treasureProps = QJsonObject{{"x", intOrHex()},
                                           {"z", intOrHex()},
                                           {"table", options({"items", "consumables"})},
                                           {"itemId", intOrHex()}};
    auto setTreasureProps = treasureProps;
    setTreasureProps["row"] = intOrHex();
    add("world.scenario.set", agent_handlers::world, writesProject, noPage,
        "update scenario site allegiance, add/edit/remove custom scenario sites/POIs, or "
        "manage treasures",
        {{"key", intOrHex()},
         {"id", intOrHex()},
         {"siteAllegiance",
          strictShape({{"row", intOrHex()},
                       {"allegiance", allegianceEnum},
                       {"deployableHq", type("boolean")},
                       {"allegianceRaw", intOrHex()}},
                      {"row"})},
         {"addSite", addSiteSchema},
         {"addSites", list(addSiteSchema)},
         {"setSite", setSiteSchema},
         {"setSites", list(setSiteSchema)},
         {"removeSiteRow", intOrHex()},
         {"addTreasure", either({type("boolean"), strictShape(treasureProps)})},
         {"setTreasure", strictShape(setTreasureProps, {"row"})},
         {"removeTreasureRow", intOrHex()},
         {"restore", type("boolean")}},
        {}, object(),
        {{"key", 1}, {"siteAllegiance", QJsonObject{{"row", 0}, {"allegiance", "allied"}}}});
    add("campaign.map", agent_handlers::world, readOnly, noPage,
        "read all 40 1-based campaign map nodes, roads, descriptions and location icons",
        {}, {}, object(), {},
        "Reads 1-based campaign map nodes (1..40), roads (1..totalRoads), descriptions and icons.");
    const auto mapNodeSchema = strictShape(
        {{"id", intOrHex()},
         {"name", text()},
         {"x", intOrHex()},
         {"y", intOrHex()},
         {"label", intOrHex()},
         {"icon", intOrHex()},
         {"description", text()},
         {"clear", type("boolean")}},
        {"id"});
    const auto addRoadSchema = strictShape(
        {{"from", intOrHex()},
         {"to", intOrHex()},
         {"waypoints", list(list(numVal))},
         {"dots", list(list(intOrHex()))}},
        {"from", "to"});
    const auto setRoadSchema = strictShape(
        {{"id", intOrHex()},
         {"from", intOrHex()},
         {"to", intOrHex()},
         {"waypoints", list(list(numVal))},
         {"dots", list(list(intOrHex()))}},
        {"id"});
    add("campaign.map.set", agent_handlers::world, writesProject, noPage,
        "update 1-based campaign map nodes, clear/startEmpty, or add/edit/remove roads",
        {{"node", mapNodeSchema},
         {"nodes", list(mapNodeSchema)},
         {"addRoad", addRoadSchema},
         {"addRoads", list(addRoadSchema)},
         {"setRoad", setRoadSchema},
         {"setRoads", list(setRoadSchema)},
         {"removeRoad", intOrHex()},
         {"clear", type("boolean")},
         {"startEmpty", intOrHex()}},
        {}, object(), {{"node", QJsonObject{{"id", 1}, {"name", "Winnea"}}}},
        "clear:true starts an empty map at node 1. startEmpty selects the starting node. node.clear removes one unconnected node.");
    add("campaign.setup", agent_handlers::story, readOnly, noPage,
        "read New Campaign mode settings, starting node/mission/Goth and starting army",
        {{"includeSaveBytes", type("boolean")}}, {}, object(), {},
        "Reads New Campaign mode settings, starting node/Goth/Chaos, and starting army summaries.");
    const auto campaignArmySchema = strictShape(
        {{"id", intOrHex()},
         {"name", text()},
         {"saveFile", text()},
         {"slot", boundedIntOrHex(0, 1)},
         {"save", text()}},
        {"id", "name"});
    add("campaign.setup.set", agent_handlers::story, writesProject, noPage,
        "configure or disable New Campaign mode, starting node/mission/Goth and starting army",
        {{"initialize", type("boolean")},
         {"location", intOrHex()},
         {"startingLocation", intOrHex()},
         {"locations", list(intOrHex())},
         {"keepWorldMap", type("boolean")},
         {"clearWorldMap", type("boolean")},
         {"keepScenarioMaps", type("boolean")},
         {"excludedBattlefields", list(intOrHex())},
         {"goth", intOrHex()},
         {"startingGoth", intOrHex()},
         {"chaos", intOrHex()},
         {"army", intOrHex()},
         {"armies", list(campaignArmySchema)}},
        {}, object(), {{"initialize", true}, {"location", 1}, {"goth", 5000}},
        "First use requires initialize:true. Initialization replaces active squads, deployments, story handlers and bindings. Omit initialize for updates.");
    add("scenarios", agent_handlers::world, readOnly, arrayPage,
        "list scenarios with start time, base level and squad/route counts",
        {{"query", text()}}, {}, list(object()), {});
    add("scenario", agent_handlers::world, readOnly, noPage,
        "read a scenario's full decoded squads, 3x3 formations, equipment, AI orders and "
        "routes",
        {{"key", intOrHex()}, {"id", intOrHex()}}, {}, object(), {{"key", 1}});
    const auto squadCmdSchema = strictShape(
        {{"behavior",
          options({"Guard", "Intercept", "Move", "MoveAndAttack", "HitAndRun", "Evade", "Retreat"})},
         {"x", intOrHex()},
         {"z", intOrHex()},
         {"y", intOrHex()}},
        {"behavior"});
    const auto squadEditSchema = strictShape(
        {{"row", intOrHex()},
         {"members", list(memberSchema)},
         {"command", squadCmdSchema},
         {"x", intOrHex()},
         {"z", intOrHex()},
         {"y", intOrHex()},
         {"allied", type("boolean")},
         {"ally", type("boolean")}},
        {"row"});
    const auto addSquadSchema = strictShape(
        {{"templateRow", intOrHex()},
         {"members", list(memberSchema)},
         {"command", squadCmdSchema},
         {"x", intOrHex()},
         {"z", intOrHex()},
         {"y", intOrHex()},
         {"allied", type("boolean")},
         {"ally", type("boolean")}});
    add("scenario.set", agent_handlers::world, writesProject, noPage,
        "update scenario time/baseLevel or add/edit/remove squads, members and AI commands",
        {{"key", intOrHex()},
         {"id", intOrHex()},
         {"startHour", intOrHex()},
         {"startMinute", intOrHex()},
         {"baseLevel", intOrHex()},
         {"addSquadTemplateRow", intOrHex()},
         {"addSquad", addSquadSchema},
         {"addSquads", list(addSquadSchema)},
         {"squad", squadEditSchema},
         {"squads", list(squadEditSchema)},
         {"removeSquadRow", intOrHex()},
         {"restore", type("boolean")}},
        {}, object(), {{"key", 1}, {"baseLevel", 5}});
    add("encounters", agent_handlers::world, readOnly, noPage,
        "read neutral encounter pools, terrain rates, global rate and custom squads",
        {{"pool", intOrHex()},
         {"includeDeleted", type("boolean")},
         {"includeRewards", type("boolean")},
         {"includePersuasion", type("boolean")}},
        {}, object(), {{"pool", 1}},
        "Omit pool to list all 45 1-based encounter pools (1..45), or pass pool in 1..45.");
    add("encounter.set", agent_handlers::world, writesProject, noPage,
        "update encounter pool pairs, terrain rates, global rate or custom squads",
        {{"poolSlot",
          strictShape({{"pool", intOrHex()},
                       {"slot", intOrHex()},
                       {"firstClassId", intOrHex()},
                       {"secondClassId", intOrHex()}},
                      {"pool", "slot", "firstClassId", "secondClassId"})},
         {"terrain",
          strictShape({{"terrain", intOrHex()}, {"rate", intOrHex()}, {"lookup", intOrHex()}},
                      {"terrain"})},
         {"globalRate", object()},
         {"customSquad", object()},
         {"removeCustomSquad",
          strictShape({{"scenarioKey", intOrHex()}, {"terrainSlot", intOrHex()}},
                      {"scenarioKey", "terrainSlot"})}},
        {}, type("boolean"),
        {{"poolSlot", QJsonObject{{"pool", 1}, {"slot", 0}, {"firstClassId", 5}, {"secondClassId", 5}}}});
    add("training", agent_handlers::world, readOnly, arrayPage,
        "read the 48 training opponents, price factors and 3x3 squad formations",
        {{"node", intOrHex()}, {"query", text()}}, {}, list(object()), {});
    add("training.set", agent_handlers::world, writesProject, noPage,
        "update a training opponent's price factor or 3x3 squad members",
        {{"row", intOrHex()},
         {"node", intOrHex()},
         {"slot", intOrHex()},
         {"price", intOrHex()},
         {"members", list(memberSchema)}},
        {}, object(), {{"row", 0}, {"price", 15}});
    add("battlefield", agent_handlers::world, readOnly, noPage,
        "read scenario battlefield boundaries, site coordinates, peaks and city props",
        {{"key", intOrHex()}, {"id", intOrHex()}, {"includeCityAssets", type("boolean")}}, {},
        object(), {{"key", 1}});
    const auto pointShape = [&](QJsonObject fields, QStringList required = {}) {
        fields["x"] = numVal;
        fields["y"] = numVal;
        fields["z"] = numVal;
        required << "x";
        auto point = strictShape(fields, required);
        point["anyOf"] = QJsonArray{QJsonObject{{"required", QJsonArray{"y"}}},
                                    QJsonObject{{"required", QJsonArray{"z"}}}};
        return point;
    };
    const QJsonObject xy{{"type", "array"}, {"items", numVal}, {"minItems", 2}, {"maxItems", 2}};
    auto points = list(either({xy, pointShape({})}));
    points["minItems"] = 1;
    const auto paintStrokeSchema = strictShape(
        {{"terrain", intOrHex()}, {"radius", numVal}, {"stroke", either({xy, points})}},
        {"terrain", "stroke"});
    const auto placeCitySchema = pointShape({{"asset", text()}, {"rotation", intOrHex()}}, {"asset"});
    add("battlefield.set", agent_handlers::world, writesProject, noPage,
        "paint battlefield terrain, move sites/boundaries, or edit peaks and cities",
        {{"key", intOrHex()},
         {"id", intOrHex()},
         {"paint", paintStrokeSchema},
         {"paints", list(paintStrokeSchema)},
         {"moveSite", pointShape({{"row", intOrHex()}}, {"row"})},
         {"boundary", pointShape({{"width", numVal}, {"height", numVal}}, {"width", "height"})},
         {"addPeak", pointShape({{"height", numVal}})},
         {"restorePeaks", type("boolean")},
         {"placeCity", placeCitySchema},
         {"placeCities", list(placeCitySchema)},
         {"moveCity",
          strictShape({{"row", intOrHex()},
                       {"x", numVal},
                       {"y", numVal},
                       {"z", numVal},
                       {"rotation", intOrHex()}},
                      {"row"})},
         {"removeCityRow", intOrHex()},
         {"restore", type("boolean")}},
        {}, object(),
        {{"key", 1},
         {"paint", QJsonObject{{"terrain", 2},
                               {"radius", 4.0},
                               {"stroke", QJsonArray{QJsonValue(QJsonArray{128, 128})}}}}});

    // Story, cutscenes & dialogues
    add("dialogues", agent_handlers::story, readOnly, arrayPage,
        "list or search spoken dialogue archives across retail and edited messages",
        {{"table", options({"primary", "alternate"})},
         {"query", text()},
         {"modifiedOnly", type("boolean")}},
        {}, list(object()), {{"query", "Magnus"}},
        "Searches or lists active dialogue archives across retail ROM and edited entries (matches "
        "spoken text, 2-option choices, and raw Serifu control tags).");
    add("dialogue", agent_handlers::story, readOnly, noPage,
        "read decoded speaker and spoken text entries in a dialogue archive",
        {{"archive", intOrHex()},
         {"table", options({"primary", "alternate"})},
         {"entry", intOrHex()}},
        {"archive"}, object(), {{"archive", 5}, {"entry", 0}},
        "Returns spoken speaker/text, choice option1/option2, exact Serifu source (with @%0, @k, "
        "{T05}, \\xNN escapes), and rawHex.");
    const auto dialoguePayloadProps = QJsonObject{{"speaker", text()},
                                                  {"text", text()},
                                                  {"option1", text()},
                                                  {"option2", text()},
                                                  {"source", text()},
                                                  {"rawHex", text()}};
    add("dialogue.set", agent_handlers::story, writesProject, noPage,
        "edit, append or restore spoken dialogue messages in an archive",
        {{"archive", intOrHex()},
         {"table", options({"primary", "alternate"})},
         {"entry", intOrHex()},
         {"speaker", text()},
         {"text", text()},
         {"option1", text()},
         {"option2", text()},
         {"source", text()},
         {"rawHex", text()},
         {"append", strictShape(dialoguePayloadProps)},
         {"restoreEntry", intOrHex()}},
        {"archive"}, object(),
        {{"archive", 5}, {"entry", 0}, {"speaker", "Magnus"}, {"text", "Forward, Southern Cross!"}},
        "Edit, append, or restore dialogue entries using plain speaker+text, 2-way choice "
        "option1+option2, exact Serifu source (@%0, @k, @1@w3001..., {T05}, \\xNN), or rawHex.");
    add("scenes", agent_handlers::story, readOnly, scenePage,
        "list retail and authored cutscene scripts, selectors and optional Director grammar",
        {{"query", text()}, {"modifiedOnly", type("boolean")}, {"includeGrammar", type("boolean")}},
        {}, either({list(object()), object()}), {},
        "Lists retail and authored scenes. Supports page even when includeGrammar:true.");
    add("scene", agent_handlers::story, readOnly, noPage,
        "selector or authoredId; inspect project cutscene commands with operand roles and "
        "descriptions",
        {{"selector", intOrHex()}, {"authoredId", text()}, {"includeActions", type("boolean")}}, {},
        shape({{"name", text()},
               {"selector", number()},
               {"resourceKey", number()},
               {"commands", list(object())},
               {"actions", list(object())},
               {"choices", list(object())},
               {"positions", list(object())},
               {"actionKinds", list(object())}},
              {"name", "selector", "resourceKey", "commands"}),
        {{"selector", 0}, {"includeActions", true}},
        "Pass selector (integer) or authoredId (string). Set includeActions:true to inspect "
        "high-level Cutscene Editor steps, choice branch ranges, and valid insertion positions.");
    const auto rawCmdItem =
        strictShape({{"opcode", intOrHex()}, {"operands", list(intOrHex())}}, {"opcode"});
    const auto insertActionSchema = strictShape(
        {{"before", intOrHex()},
         {"kind", either({intOrHex(), text()})},
         {"ticks", intOrHex()},
         {"archive", intOrHex()},
         {"table", options({"primary", "alternate"})},
         {"entry", intOrHex()},
         {"speaker", text()},
         {"text", text()},
         {"option1", text()},
         {"option2", text()},
         {"source", text()},
         {"rawHex", text()},
         {"actorSlot", intOrHex()},
         {"portrait", intOrHex()},
         {"portraitVariant", intOrHex()},
         {"fields", object()},
         {"waitsForCompletion", type("boolean")}},
        {"before", "kind"});
    const auto editActionSchema =
        strictShape({{"command", intOrHex()},
                     {"fields", object()},
                     {"waitsForCompletion", type("boolean")}},
                    {"command"});
    add("scene.set", agent_handlers::story, writesProject, noPage,
        "update cutscene command operands, insert/remove commands or restore a scene",
        {{"selector", intOrHex()},
         {"authoredId", text()},
         {"setOperand",
          strictShape({{"command", intOrHex()}, {"operand", intOrHex()}, {"value", intOrHex()}},
                      {"command", "operand", "value"})},
         {"insertCommand",
          strictShape({{"before", intOrHex()}, {"opcode", intOrHex()}}, {"before", "opcode"})},
         {"insertCommands",
          strictShape({{"before", intOrHex()}, {"commands", list(rawCmdItem)}},
                      {"before", "commands"})},
         {"removeCommand", intOrHex()},
         {"insertAction", insertActionSchema},
         {"editAction", editActionSchema},
         {"moveAction",
          strictShape({{"command", intOrHex()}, {"before", intOrHex()}}, {"command", "before"})},
         {"removeAction", intOrHex()},
         {"restore", type("boolean")}},
        {}, object(),
        {{"selector", 0}, {"setOperand", QJsonObject{{"command", 0}, {"operand", 0}, {"value", 1}}}},
        "Supports both low-level Director command edits (setOperand, insertCommand, insertCommands, "
        "removeCommand) and high-level Cutscene Editor step authoring (insertAction, editAction, "
        "moveAction, removeAction). On cloned retail scenes, actions inside retail branches with "
        "uncertain timer/counter state or separate dialogue control layouts must be cleared via "
        "removeCommand (in reverse index order) while keeping a Wait/yield barrier, then authored "
        "via insertAction after that barrier.");
    add("events", agent_handlers::story, readOnly, noPage,
        "inspect story/scenario event sites, bindings, custom flags and authoring catalogs",
        {{"row", intOrHex()},
         {"allSites", type("boolean")},
         {"query", text()},
         {"includeCatalog", type("boolean")},
         {"liftGroup", intOrHex()},
         {"liftEntry", intOrHex()}},
        {}, object(), {{"row", 1}},
        "When row is provided, sites is filtered to that event row unless allSites is true. "
        "Pass liftGroup and liftEntry with row to attempt lossless lifting of a retail handler to an editable tree.");
    const auto eventTreeSchema = strictShape(
        {{"id", text()},
         {"name", text()},
         {"group", intOrHex()},
         {"target", intOrHex()},
         {"relativeTo", either({text(), intOrHex()})},
         {"after", type("boolean")},
         {"nodes", list(object())},
         {"steps", list(object())}},
        {"id", "name"});
    add("event.set", agent_handlers::story, writesProject, noPage,
        "bind scenes, manage flags/missions/world rules or compile structured event trees",
        {{"bind",
          strictShape({{"site", text()}, {"selector", intOrHex()}}, {"site", "selector"})},
         {"restoreSite", text()},
         {"unlockNodeAfter",
          strictShape({{"row", intOrHex()}, {"node", intOrHex()}, {"enabled", type("boolean")}},
                      {"row", "node"})},
         {"worldRules",
          strictShape({{"node", intOrHex()}, {"rules", list(object())}}, {"node", "rules"})},
         {"createMission",
          strictShape({{"location", boundedIntOrHex(1, 40)},
                       {"scenarioKey", intOrHex()},
                       {"name", text()},
                       {"openingScene", intOrHex()},
                       {"victoryScene", intOrHex()},
                       {"prerequisiteFlag", intOrHex()}},
                      {"location", "scenarioKey", "name", "openingScene", "victoryScene"})},
         {"row", intOrHex()},
         {"trees",
          QJsonObject{
              {"oneOf",
               QJsonArray{list(eventTreeSchema),
                          strictShape({{"row", intOrHex()}, {"trees", list(eventTreeSchema)}},
                                      {"row", "trees"})}},
              {"properties",
               QJsonObject{{"row", intOrHex()}, {"trees", list(eventTreeSchema)}}},
              {"items", eventTreeSchema}}},
         {"trigger",
          strictShape({{"row", intOrHex()}, {"entry", intOrHex()}, {"trigger", object()}},
                      {"row", "entry", "trigger"})},
         {"restoreFlags", intOrHex()}},
        {}, object(), {{"unlockNodeAfter", QJsonObject{{"row", 4}, {"node", 2}, {"enabled", true}}}},
        "Supports all mission, area investigation, custom mission, and 6-group/1-group global rows (1..114 except 67 and 70, plus custom slots). "
        "Trees accept either top-level {row, trees: [...]} or nested {trees: {row, trees: [...]}}. "
        "Each tree item uses {id, name, group (0..5), optional target, nodes: [...]}. "
        "Nodes support if (optional else), choice ({scene, branches:[{answer, nodes}], optional otherwise}), "
        "scene, sceneSubstitution, flag, transientFlag, chaos, chaosDelta, days, goth, giveItem/takeItem (consumable/equipment), "
        "recruit (including custom templates 556+), removeCharacter, squadState, worldRoad, worldLocationState, townOwner, "
        "historyEntry, reportSection, prepareBattlefield, startBattlefield, completeMission, stop, return, continue. "
        "Conditions support all, any, not, flag, transientFlag, chaos, answer, calendar, town, squad, squadState, "
        "itemCount, characterInArmy, characterAlignment, goth, worldRoad, townOwner, random.");
    add("event.check", agent_handlers::story, readOnly, noPage,
        "simulate event handlers/groups/world routes headlessly and run campaign flag/flow "
        "diagnostics",
        {{"row", intOrHex()},
         {"group", intOrHex()},
         {"location", intOrHex()},
         {"entry", intOrHex()},
         {"state", object()},
         {"diagnostics", type("boolean")},
         {"allRowsDiagnostics", type("boolean")}},
        {}, object(),
        {{"row", 4}, {"group", 2}, {"state", QJsonObject{{"targetTown", 1}, {"chaos", 60}}}},
        "Runs the deterministic 256-opcode EventSimulator on a mission group, single handler entry, or World Map location (rows 0/70), "
        "returning execution trace, cutscenes launched, flag/item/recruit/Goth/Chaos/world changes, and static campaign diagnostics.");

    // Artwork & SpriteLibrary PNG import/export
    add("artwork.export", agent_handlers::artwork, exportFile, noPage,
        "export PNG for portrait, icon, army, categoryIcon, campaignBackground, campaignIcon, "
        "campaignMapPreview or battlefieldPreview",
        {{"kind",
          options({"portrait", "icon", "army", "categoryIcon", "campaignBackground", "campaignIcon",
                   "campaignMapPreview", "battlefieldPreview"})},
         {"file", text()},
         {"classId", intOrHex()},
         {"variant", intOrHex()},
         {"table", options({"items", "consumables"})},
         {"id", intOrHex()},
         {"key", intOrHex()},
         {"pixels", intOrHex()},
         {"facing", intOrHex()},
         {"atlas", intOrHex()},
         {"model", intOrHex()},
         {"palette", intOrHex()},
         {"state", intOrHex()},
         {"frame", intOrHex()}},
        {"kind"}, pngBinary(), {{"kind", "portrait"}, {"classId", 1}, {"variant", 0}},
        "Omit file in a read batch to return the PNG as base64.");
    add("artwork.import", agent_handlers::artwork, writesProject, noPage,
        "import/quantize PNG (or restore) for portrait, icon, army, categoryIcon, "
        "campaignBackground or campaignIcon",
        {{"kind",
          options({"portrait", "icon", "army", "categoryIcon", "campaignBackground", "campaignIcon"})},
         {"file", text()},
         {"base64", text()},
         {"restore", type("boolean")},
         {"dither", type("boolean")},
         {"classId", intOrHex()},
         {"variant", intOrHex()},
         {"reduceColors", type("boolean")},
         {"table", options({"items", "consumables"})},
         {"id", intOrHex()},
         {"existingPalette", type("boolean")},
         {"alphaThreshold", intOrHex()},
         {"facing", intOrHex()},
         {"isolateClass", type("boolean")},
         {"atlas", intOrHex()},
         {"model", intOrHex()},
         {"palette", intOrHex()},
         {"assignFamily", intOrHex()},
         {"state", intOrHex()},
         {"frame", intOrHex()}},
        {"kind"}, object(),
        {{"kind", "portrait"}, {"classId", 1}, {"variant", 0}, {"file", "portrait.png"}});
    add("sprites", agent_handlers::artwork, readOnly, arrayPage,
        "list project SpriteLibrary assets",
        {{"query", text()}}, {}, list(object()), {});
    add("sprite.import", agent_handlers::artwork, writesProject, noPage,
        "import a PNG into the project SpriteLibrary",
        {{"name", text()},
         {"file", text()},
         {"base64", text()},
         {"id", text()},
         {"anchor", list(intOrHex())}},
        {"name"}, object(), {{"name", "Hero Sprite"}, {"file", "hero.png"}});
    add("sprite.export", agent_handlers::artwork, exportFile, noPage,
        "export a SpriteLibrary asset frame as PNG",
        {{"id", text()}, {"frame", intOrHex()}, {"file", text()}}, {"id"},
        object(), {{"id", "sprite_1"}}, "Omit file in a read batch to return the PNG as base64.");

    // Text, icons, manifests & tracing
    QJsonArray singleEntry;
    for (const auto key : {"id", "classId", "locationNode", "attackId"})
        singleEntry.append(QJsonObject{{"required", QJsonArray{key}}});
    const QJsonObject textPage{{"not", either(singleEntry)}};
    add("text", agent_handlers::texts, readOnly, arrayPage,
        "bank and optional id (or classDescriptions / classId / locationNode / attackId); omit "
        "bank to list banks",
        {{"bank", text()},
         {"id", intOrHex()},
         {"classId", intOrHex()},
         {"locationNode", intOrHex()},
         {"attackId", intOrHex()},
         {"query", text()}},
        {}, either({text(), list(text()), list(object())}), {},
        "Without arguments lists bank names. Pass bank alone (with optional query/page) to list "
        "entries in that bank, or pass classId / locationNode (1..40) / attackId (1..254).",
        {{"dependentSchemas", QJsonObject{{"page", textPage}}},
         {"dependentRequired", QJsonObject{{"id", QJsonArray{"bank"}}}}});
    add("text.set", agent_handlers::texts, writesProject, noPage,
        "bank and id (or classDescriptions / classId / locationNode / attackId) and text",
        {{"bank", text()},
         {"id", intOrHex()},
         {"classId", intOrHex()},
         {"locationNode", intOrHex()},
         {"attackId", intOrHex()},
         {"text", text()},
         {"rawBankIndex", type("boolean")}},
        {"text"}, text(), {{"classId", 1}, {"text", "Updated class description"}},
        "Pass classId, locationNode (1..40), attackId (1..254), or bank + id.");
    add("icon", agent_handlers::image, readOnly, noPage,
        "table (items or consumables) and id; render current icon as PNG",
        {{"table", options({"items", "consumables"})}, {"id", intOrHex()}},
        {"table", "id"}, pngBinary(), {{"table", "items"}, {"id", 1}});
    add("use.animation", agent_handlers::image, readOnly, arrayPage,
        "id; return all four current menu frames as PNG",
        {{"id", intOrHex()}}, {"id"}, list(pngBinary()), {{"id", 1}});
    add("manifest", agent_handlers::manifest, readsHistory, noPage,
        "current native project document, including authored assets",
        {}, {}, object(), {});
    add("apply", agent_handlers::applyManifest, writesProject, noPage,
        "manifest object containing a complete native project; uses the desktop project loader",
        {{"manifest", object()}}, {"manifest"}, type("boolean"),
        {{"manifest", QJsonObject{}}},
        "Structural example only: manifest must be the full native document returned by manifest.");
    add("changes", agent_handlers::changes, readsHistory, arrayPage,
        "human-readable or structured/pageable project changes",
        {{"structured", type("boolean")}, {"area", text()}, {"query", text()}}, {},
        either({text(), list(object())}), {},
        "Returns summary text by default, or structured/pageable change entries when "
        "structured:true, area, query, or page is supplied.");
    add("lookup", agent_handlers::lookup, readOnly, arrayPage,
        "query words; search shipped reference passages and the per-function intake table",
        {{"query", text()}}, {"query"}, list(object()),
        {{"query", "promotion requirements"}},
        "All query words must occur in the same shipped reference passage. search offers ranked "
        "cross-library discovery.");
    add("search", agent_handlers::search, readOnly, noPage,
        "ranked cross-library discovery by query or address and explicit address space",
        {{"query", text()},
         {"address", intOrHex()},
         {"space", options({"rom", "ram"})},
         {"layer", options({"game", "editor", "reference", "agent"})},
         {"kind", options({"owner", "alias", "region", "reference", "source"})},
         {"start", QJsonObject{{"type", "integer"}, {"minimum", 0}, {"default", 0}}},
         {"limit",
          QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 100}, {"default", 20}}}},
        {},
        shape({{"schemaVersion", number()},
               {"query", text()},
               {"space", text()},
               {"layer", text()},
               {"address", either({number(), type("null")})},
               {"total", number()},
               {"start", number()},
               {"limit", number()},
               {"hasMore", type("boolean")},
               {"items", list(object())},
               {"matchingMode", text()},
               {"expandedVocabulary", list(text())},
               {"coverage", object()},
               {"notes", list(text())},
               {"next", list(object())}},
              {"schemaVersion", "total", "items", "hasMore"}),
        {{"query", "damage"}},
        "Requires query or address (with space). Ranks dedicated mechanics chapters and native "
        "symbols ahead of incidental mentions.",
        {{"oneOf", QJsonArray{QJsonObject{{"required", QJsonArray{"query"}}},
                              QJsonObject{{"required", QJsonArray{"address"}}}}},
         {"dependentRequired", QJsonObject{{"address", QJsonArray{"space"}}}}});
    add("symbol", agent_handlers::symbol, readOnly, noPage,
        "name, address, or offset; matched C function, unmatched assembly region or alias, "
        "exact ranges, linker bindings, direct callers and outgoing callees",
        {{"name", text()}, {"address", intOrHex()}, {"offset", intOrHex()}, {"placement", text()}},
        {},
        shape({{"name", text()},
               {"canonicalName", text()},
               {"queriedAddress", number()},
               {"queriedAddressHex", text()},
               {"queriedOffset", number()},
               {"queriedOffsetHex", text()},
               {"offsetInSymbol", number()},
               {"offsetInRegion", number()},
               {"addressCandidates", list(object())},
               {"owner", object()},
               {"region", object()},
               {"referencedBy", list(object())},
               {"resolved", object()}},
              {"name", "canonicalName", "owner", "referencedBy", "resolved"}),
        {{"name", "battle_roster_reset_member_fatigue"}},
        "Accepts name, address (0x80......), or ROM offset (with optional placement filter). "
        "Resolves accepted C functions, unmatched US Rev 0 assembly/data regions, and module aliases.");
    add("xrefs", agent_handlers::xrefs, readOnly, noPage,
        "name or address (space auto-inferred for 0x80......); incoming JAL/J callers, paired "
        "%hi/%lo global RAM reads/writes, data pointer words, outgoing callees/globals and "
        "coexistence",
        {{"name", text()},
         {"address", intOrHex()},
         {"space", options({"ram", "rom"})},
         {"size", intOrHex()},
         {"direction", options({"incoming", "outgoing", "both"})},
         {"kind", options({"all", "calls", "data", "pointers"})},
         {"limit", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 200}}}},
        {}, object(), {{"name", "g_player_character_records"}},
        "Traces incoming JAL/J calls, paired %hi/%lo global RAM reads/writes, .rodata pointer "
        "words, outgoing callees/globals, and overlay RAM coexistence. space defaults to \"ram\" "
        "for KSEG0/KSEG1 RDRAM addresses (0x80000000..0x807fffff).");
    add("files", agent_handlers::sources, readOnly, arrayPage,
        "optional query substring in packaged game sources, metadata, reference docs and rev0 "
        "asm",
        {{"query", text()}, {"content", text()}}, {}, list(text()),
        {{"query", "reference/"}},
        "Lists packaged game C/JSON files, reference docs, and US Rev 0 virtual asm/original/rev0/* "
        "regions.");
    add("read", agent_handlers::sources, readOnly, noPage,
        "path or symbol; optional line/count or startLine/endLine",
        {{"path", text()},
         {"symbol", text()},
         {"line", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"default", 1}}},
         {"count",
          QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 4096}, {"default", 40}}},
         {"startLine", QJsonObject{{"type", "integer"}, {"minimum", 1}}},
         {"endLine", QJsonObject{{"type", "integer"}, {"minimum", 1}}}},
        {},
        either({text(),
                binary(),
                shape({{"path", text()},
                       {"resolvedPath", text()},
                       {"sourceKind", text()},
                       {"symbol", text()},
                       {"line", number()},
                       {"totalLines", number()},
                       {"text", text()}},
                      {"path", "line", "totalLines", "text"})}),
        {{"symbol", "battle_count_legion_support_soldiers"}},
        "Pass path or symbol (preferring accepted C source in rom-owners.json, else disassembled "
        "asm/original/rev0/*). Bare path reads return a JSON string; symbol or line/startLine/endLine/count reads return an object {path, line, totalLines, text}. endLine clamps to EOF.");
    add("find", agent_handlers::sources, readOnly, arrayPage,
        "literal query across path or scope (all, sources, c, asm, reference)",
        {{"path", text()},
         {"query", text()},
         {"scope", options({"all", "sources", "c", "asm", "reference"})},
         {"limit", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 500}}}},
        {"query"},
        list(shape({{"path", text()}, {"line", number()}, {"text", text()}}, {"line", "text"})),
        {{"query", "0x82e"}, {"scope", "c"}});
    add("owners", agent_handlers::owners, readOnly, arrayPage,
        "optional query for a function name, path or linked symbol",
        {{"query", text()}}, {}, list(object()), {{"query", "func_000424bc"}});
    add("regions", agent_handlers::region, readOnly, arrayPage,
        "optional query, kind or containing offset across US Rev 0",
        {{"query", text()}, {"kind", text()}, {"offset", intOrHex()}}, {}, list(object()),
        {});
    add("region", agent_handlers::region, readOnly, noPage,
        "name, assembly path or containing offset; returns placements and annotated "
        "instructions",
        {{"name", text()}, {"query", text()}, {"kind", text()}, {"offset", intOrHex()}}, {},
        object(), {{"name", "func_00219470"}},
        "Pass name (symbol or asm/original/rev0/* path, case-insensitive) or containing offset.");
    const auto sliceSchemaItem = strictShape(
        {{"name", text()},
         {"offset", intOrHex()},
         {"type",
          options({"u8", "s8", "u16", "s16", "u32", "s32", "f32", "float", "ptr", "hex", "ascii",
                   "shiftjis", "text"})},
         {"size", intOrHex()}},
        {"name", "offset"});
    add("bytes", agent_handlers::romToolbox, readOnly, rowWindow,
        "offset and size in normalized z64 ROM (or staged build); returns hex, base64 and "
        "optional typed struct rows",
        {{"offset", intOrHex()},
         {"size", intOrHex()},
         {"source", options({"rom", "staged"})},
         {"stride", intOrHex()},
         {"count", intOrHex()},
         {"rowOffset", intOrHex()},
         {"schema", list(sliceSchemaItem)}},
        {"offset", "size"}, object(),
        {{"offset", "0x645cc"}, {"size", 36}, {"stride", 12}},
        "Offsets refer to normalized z64 ROM byte order. Returns hex, base64, and optional typed "
        "struct rows. With count, rowOffset or page alone, each row is one byte.");
    add("lzss", agent_handlers::romToolbox, readOnly, rowWindow,
        "offset of an OB64 Resource LZSS container; returns decoded hex, base64, slot headroom "
        "and optional typed struct rows",
        {{"offset", intOrHex()},
         {"size", intOrHex()},
         {"source", options({"rom", "staged"})},
         {"stride", intOrHex()},
         {"count", intOrHex()},
         {"rowOffset", intOrHex()},
         {"schema", list(sliceSchemaItem)}},
        {"offset"}, object(), {{"offset", "0x23cdece"}},
        "Decodes an OB64 Resource LZSS container ([u32 payloadSize, u32 decodedSize, lzss...]).");
    add("assembly", agent_handlers::assembly, readOnly, arrayPage,
        "symbol, or offset (+ optional size/count and optional RAM address); returns annotated "
        "instructions",
        {{"symbol", text()},
         {"placement", text()},
         {"offset", intOrHex()},
         {"size", intOrHex()},
         {"count", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 4096}}},
         {"address", intOrHex()}},
        {},
        list(shape({{"offset", number()},
                    {"address", number()},
                    {"word", number()},
                    {"instruction", text()},
                    {"comment", text()},
                    {"access", text()},
                    {"targetAddress", number()},
                    {"targetSymbol", text()},
                    {"effectiveAddress", number()},
                    {"effectiveSymbol", text()}},
                   {"offset", "address", "word", "instruction"})),
        {{"symbol", "battle_set_result_phase"}, {"count", 16}},
        "Pass symbol for all member code ranges, or offset for a byte window. Use placement "
        "to select an overlay. An explicit size or count starts at the first instruction.");
    add("assets", agent_handlers::assets, readOnly, arrayPage,
        "optional query; lists named LHA game archives from the input ROM",
        {{"query", text()}}, {}, list(object()), {});
    add("asset", agent_handlers::romToolbox, readOnly, rowWindow,
        "offset or name of an LHA archive; returns decoded hex, base64, slot headroom and "
        "optional typed struct rows",
        {{"offset", intOrHex()},
         {"name", text()},
         {"source", options({"rom", "staged"})},
         {"stride", intOrHex()},
         {"count", intOrHex()},
         {"rowOffset", intOrHex()},
         {"schema", list(sliceSchemaItem)}},
        {}, object(), {{"name", "last_battle_test.n64"}},
        "Pass LHA archive header offset (from assets) or archive member name.");
    add("rom.map", agent_handlers::romToolbox, readOnly, mapPage,
        "inspect ROM ownership claims, LHA archive slots, 4 MiB padding runs and "
        "0x2800000..0x4000000 cart-tail capacity",
        {{"offset", intOrHex()},
         {"size", intOrHex()},
         {"filter", options({"all", "free", "lha", "owned"})},
         {"minFreeBytes", intOrHex()}},
        {}, object(), {{"filter", "free"}, {"minFreeBytes", 256}},
        "Inspects ROM ownership spans, LHA slots, 4 MiB padding runs, and 0x2800000..0x4000000 "
        "cart-tail free space. Paging selects the filtered collection or combines all three with collection labels.");
    add("rom.diff", agent_handlers::romToolbox, readOnly, spanWindow,
        "diff input ROM against candidateRom or staged project build, reporting changed z64 "
        "spans, owners and CIC-6102 CRC",
        {{"candidateRom", text()}, {"maxSpans", intOrHex()}}, {}, object(), {},
        "Diffs input ROM against candidateRom or the staged project build.");
    add("missions", agent_handlers::mission, readOnly, arrayPage,
        "list testable mission choices in the input ROM. Export first to test project edits.",
        {}, {}, list(object()), {});
    add("mission.seed", agent_handlers::mission, seedSave, noPage,
        "choice from missions, optional army/saveFile and slot, optional outputSave. Returns a "
        "prepared battery save.",
        {{"choice", intOrHex()},
         {"army", text()},
         {"saveFile", text()},
         {"slot", intOrHex()},
         {"outputSave", text()}},
        {"choice"}, binary(), {{"choice", 0}});
    add("save.inspect", agent_handlers::save, readOnly, noPage,
        "inspect a .sra/.SaveRAM/.ram/savestate file or fresh newArmy: slots, characters, "
        "squads, Legions, reserve Soldiers, inventory and game globals",
        {{"file", text()},
         {"army", text()},
         {"newArmy", type("boolean")},
         {"slot", intOrHex()},
         {"includeCharacters", type("boolean")},
         {"includeInventory", type("boolean")},
         {"includeFields", type("boolean")}},
        {}, object(), {{"newArmy", true}},
        "Inspect a .sra/.SaveRAM/.ram/savestate file, base64 army, or fresh newArmy.");
    auto squadSlot = boundedIntOrHex(1, 4);
    squadSlot["description"] = "Supply a squad slot (1..4) instead of a character ID";
    auto createCharacter = strictShape({{"action", QJsonObject{{"const", "createCharacter"}}},
                                        {"classId", intOrHex()}, {"level", intOrHex()},
                                        {"name", text()}, {"seed", intOrHex()}},
                                       {"action", "classId"});
    createCharacter["description"] =
        "Use fromReserve to move the character into a squad or createSquad to recruit a leader";
    const QJsonObject saveEditActionSchema{
        {"oneOf",
         QJsonArray{
             createCharacter,
             strictShape({{"action", QJsonObject{{"const", "removeCharacter"}}},
                          {"id", intOrHex()}},
                         {"action", "id"}),
             strictShape({{"action", QJsonObject{{"const", "setCharacter"}}},
                          {"id", intOrHex()},
                          {"values", object()}},
                         {"action", "id", "values"}),
             strictShape({{"action", options({"createSquad", "createUnit"})},
                          {"recruitClassId", intOrHex()},
                          {"leader", intOrHex()},
                          {"cell", intOrHex()},
                          {"level", intOrHex()},
                          {"name", text()},
                          {"seed", intOrHex()}},
                         {"action"}),
             strictShape({{"action", QJsonObject{{"const", "disbandSquad"}}},
                          {"squad", intOrHex()}},
                         {"action", "squad"}),
             strictShape({{"action", QJsonObject{{"const", "setReserveSoldiers"}}},
                          {"count", intOrHex()},
                          {"groupMaxHp", intOrHex()}},
                         {"action", "count"}),
             strictShape({{"action", QJsonObject{{"const", "addSoldierGroup"}}},
                          {"squad", intOrHex()},
                          {"cell", intOrHex()},
                          {"autoSupply", type("boolean")}},
                         {"action", "squad", "cell"}),
             strictShape({{"action", QJsonObject{{"const", "fromReserve"}}},
                          {"member", intOrHex()},
                          {"squad", intOrHex()},
                          {"cell", intOrHex()}},
                         {"action", "member", "squad", "cell"}),
             strictShape({{"action", QJsonObject{{"const", "toReserve"}}},
                          {"squad", intOrHex()},
                          {"member", squadSlot}},
                         {"action", "squad", "member"}),
             strictShape({{"action", QJsonObject{{"const", "setSquad"}}},
                          {"squad", intOrHex()},
                          {"leader", squadSlot},
                          {"cells", list(intOrHex())},
                          {"unity", intOrHex()},
                          {"tactic", intOrHex()}},
                         {"action", "squad"}),
             strictShape({{"action", QJsonObject{{"const", "setSquadSupplies"}}},
                          {"squad", intOrHex()},
                          {"supplies", list(intOrHex())},
                          {"items", list(intOrHex())}},
                         {"action", "squad"}),
             strictShape({{"action", QJsonObject{{"const", "createLegion"}}},
                          {"commanderSquad", intOrHex()}},
                         {"action", "commanderSquad"}),
             strictShape({{"action", QJsonObject{{"const", "joinLegion"}}},
                          {"legion", intOrHex()},
                          {"squad", intOrHex()}},
                         {"action", "legion", "squad"}),
             strictShape({{"action", QJsonObject{{"const", "detachLegionSquad"}}},
                          {"legion", intOrHex()},
                          {"squad", intOrHex()}},
                         {"action", "legion", "squad"}),
             strictShape({{"action", QJsonObject{{"const", "disbandLegion"}}},
                          {"legion", intOrHex()}},
                         {"action", "legion"}),
             strictShape({{"action", QJsonObject{{"const", "setTableValue"}}},
                          {"table", options({"characters", "equipment", "consumables"})},
                          {"row", intOrHex()},
                          {"values", object()}},
                         {"action", "table", "row", "values"}),
             strictShape({{"action", QJsonObject{{"const", "setTableValue"}}},
                          {"table", QJsonObject{{"const", "game"}}},
                          {"row", intOrHex()},
                          {"values", object()}},
                         {"action", "table", "values"})}}};
    add("save.edit", agent_handlers::save, editSave, noPage,
        "build or edit an army/save (.sra/.ram): create/edit characters, squads, Soldier "
        "groups, Legions, supplies and game globals",
        {{"file", text()},
         {"army", text()},
         {"newArmy", type("boolean")},
         {"slot", intOrHex()},
         {"edits", list(saveEditActionSchema)},
         {"outputFile", text()}},
        {"edits"}, object(),
        {{"newArmy", true},
         {"edits",
          QJsonArray{QJsonObject{{"action", "createSquad"},
                                 {"recruitClassId", 34},
                                 {"name", "Marcus"},
                                 {"level", 15},
                                 {"cell", 4}}}}},
        "Apply ordered army/save mutations and serialize .sra/.ram. Actions: "
        "createCharacter {classId, level?, name?, seed?}, removeCharacter {id}, "
        "setCharacter {id, values: {...}}, createSquad/createUnit {cell?, recruitClassId, level?, name?} or {cell?, leader}, "
        "disbandSquad {squad}, setReserveSoldiers {count, groupMaxHp?}, addSoldierGroup {squad, cell, autoSupply?}, "
        "fromReserve {member, squad, cell}, toReserve {squad, member}, "
        "setSquad {squad, leader?, cells?[5], unity?, tactic?}, "
        "setSquadSupplies {squad, supplies (or items): [0..10 item IDs, right-padded to 10]}, "
        "createLegion {commanderSquad}, joinLegion {legion, squad}, detachLegionSquad {legion, squad}, "
        "disbandLegion {legion}, setTableValue {table, row, values: {...}}. Only game may omit row. toReserve.member and setSquad.leader are non-leader squad slots 1..4. Character IDs are invalid here.");
    add("playtest.seed", agent_handlers::save, playtest, noPage,
        "stage a mission battery save (.sra) with a custom saveFile/army and write outputSave "
        "or install into Project64",
        {{"choice", intOrHex()},
         {"mission", text()},
         {"saveFile", text()},
         {"army", text()},
         {"slot", intOrHex()},
         {"outputSave", text()},
         {"project64Exe", text()},
         {"mergeSlot2", type("boolean")}},
        {}, object(), {{"mission", "Tenne"}, {"outputSave", "playtest.sra"}},
        "Seed a mission battery save with an optional custom donor saveFile/army and write "
        "outputSave or install into Project64.");
    add("scene.check", agent_handlers::simulate, readOnly, noPage,
        "run headless ScenePlayback verification on a cutscene selector or SceneId without UI",
        {{"selector", intOrHex()},
         {"id", text()},
         {"authoredId", text()},
         {"mode", intOrHex()},
         {"maxUpdates", intOrHex()},
         {"autoConfirmDialogue", type("boolean")},
         {"useLaunchPlan", type("boolean")},
         {"storyFlags", QJsonObject{{"type", "object"}, {"additionalProperties", type("boolean")}}}},
        {}, object(), {{"selector", 12}},
        "Headless ScenePlayback verification on a cutscene selector or SceneId.");
    add("effect.check", agent_handlers::simulate, readOnly, noPage,
        "run headless EffectPlayer verification on a battle attack/effect ID without UI",
        {{"attack", intOrHex()},
         {"effect", intOrHex()},
         {"sourceClass", intOrHex()},
         {"targetClass", intOrHex()},
         {"targetCount", intOrHex()},
         {"allies", type("boolean")},
         {"enemyCaster", type("boolean")},
         {"maxFrames", intOrHex()}},
        {}, object(), {{"attack", 55}},
        "Headless EffectPlayer battle visual verification.");
    add("route.check", agent_handlers::simulate, readOnly, noPage,
        "compute effective squad movement type from classes or verify a scenario squad route",
        {{"classes", list(intOrHex())}, {"scenario", intOrHex()}, {"squad", intOrHex()}}, {},
        object(), {{"classes", QJsonArray{34, 1, 1, 1, 1}}},
        "Compute effective squad movement type from class IDs or check a scenario squad route.");
    add("toolchain", agent_handlers::toolchain, readOnly, noPage,
        "authenticated tools directory, executables and build manifest",
        {}, {}, object(), {});
    add("patches", agent_handlers::patches, readOnly, arrayPage,
        "list project-owned C, assembly, hex/data, container and romTail patches",
        {}, {}, list(patchSchema()), {});
    add("patch.put", agent_handlers::editPatch, writesProject, noPage,
        "install or update a C, assembly, or byte-aligned hex/data/LHA/LZSS/romTail patch",
        {{"patch", patchSchema()}}, {"patch"}, text(),
        {{"patch", QJsonObject{{"id", "my_ext"},
                               {"allocation", "expansionPak"},
                               {"language", "c"},
                               {"source", "int my_helper(int x) { return x + 1; }\n"}}}});
    add("patch.enable", agent_handlers::editPatch, writesProject, noPage,
        "id and enabled boolean",
        {{"id", identifier(true)}, {"enabled", type("boolean")}},
        {"id", "enabled"}, text(), {{"id", "my_patch"}, {"enabled", false}});
    add("patch.remove", agent_handlers::editPatch, writesProject, noPage,
        "id",
        {{"id", identifier(true)}}, {"id"}, text(), {{"id", "my_patch"}});
    add("patch.check", agent_handlers::checkPatch, patchInspection, noPage,
        "patch object or existing id; compile and inspect candidate size, fit, bytes and "
        "annotated disassembly (including active build modules) without changing the project",
        {{"patch", patchSchema()}, {"id", identifier(true)}, {"outputDirectory", text()}}, {},
        shape({{"schemaVersion", number()},
               {"id", text()},
               {"module", text()},
               {"allocation", text()},
               {"requiresExpansionPak", type("boolean")},
               {"language", text()},
               {"compiled", type("boolean")},
               {"fits", type("boolean")},
               {"preflightPassed", type("boolean")},
               {"preflightScope", text()},
               {"behaviorVerified", QJsonObject{{"const", false}}},
               {"tailPolicy", options({"preserve", "managed", "zero-nop-pad"})},
               {"status", text()},
               {"capacityBytes", number()},
               {"emittedBytes", number()},
               {"bssBytes", number()},
               {"totalRamBytes", number()},
               {"remainingExpansionPakBytes", number()},
               {"overageBytes", number()},
               {"headroomBytes", number()},
               {"preservedTailBytes", number()},
               {"installedBytes", number()},
               {"paddingTrimmedBytes", number()},
               {"functionExtentBytes", number()},
               {"dataSectionBytes", object()},
               {"dataSectionBaselineMatches", object()},
               {"exportContextVerified", type("boolean")},
               {"offset", number()},
               {"address", number()},
               {"addressHex", text()},
               {"enabled", type("boolean")},
               {"expectedSha256", text()},
               {"expectedSourceSha256", text()},
               {"sourceSha256", text()},
               {"candidateSha256", text()},
               {"baselineSha256", text()},
               {"baselineBytesMatch", type("boolean")},
               {"requiresExportContext", type("boolean")},
               {"sourceMappingAvailable", type("boolean")},
               {"container", text()},
               {"hexPreview", text()},
               {"estimatedRomOffset", number()},
               {"protectedSpanConflicts", list(object())},
               {"entries", object()},
               {"exportedSymbols", object()},
               {"addressReferences", list(object())},
               {"instructions", list(object())},
               {"instructionWordCount", number()},
               {"disassemblyTruncated", type("boolean")},
               {"diagnostics",
                list(shape({{"severity", text()}, {"stage", text()}, {"message", text()}},
                           {"severity", "stage", "message"}))},
               {"artifacts",
                list(shape({{"path", text()}, {"bytes", number()}}, {"path", "bytes"}))},
               {"artifactsRetained", type("boolean")},
               {"outputDirectory", text()}},
              {"schemaVersion", "compiled", "fits", "behaviorVerified", "status",
               "artifactsRetained"}),
        {{"id", "my_patch"}},
        "Supports both fixed-allocation patches and active managed build-module replacements.",
        {{"oneOf", QJsonArray{QJsonObject{{"required", QJsonArray{"patch"}}},
                              QJsonObject{{"required", QJsonArray{"id"}}}}}});
    add("extension.options", agent_handlers::extension, readOnly, noPage,
        "inspect N64 4 MiB/8 MiB memory map, active managed modules, and User Expansion Pak "
        "(0x80500000..0x807dffff) C/ASM allocation capacity",
        {{"module", text()},
         {"query", text()},
         {"residency", text()},
         {"requiredBytes", boundedIntOrHex(0, 0x4000000)},
         {"hook", QJsonObject{}},
         {"newStorage", type("boolean")},
         {"start", QJsonObject{{"type", "integer"}, {"minimum", 0}, {"maximum", 1000000}}},
         {"limit", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 100}}},
         {"details", type("boolean")}},
        {},
        shape({{"operation", text()},
               {"selection", object()},
               {"modules", list(object())},
               {"newAllocation", object()},
               {"memoryMap", object()},
               {"requestedExtension", object()},
               {"requiredBytes", number()},
               {"fitsExpansionPak", type("boolean")},
               {"capacityCheck", text()},
               {"requirements", list(text())},
               {"notes", list(text())},
               {"mutated", QJsonObject{{"const", false}}},
               {"verification", text()},
               {"total", number()},
               {"start", number()},
               {"limit", number()},
               {"hasMore", type("boolean")}},
              {"selection", "modules", "newAllocation", "mutated", "total", "hasMore"}),
        {{"residency", "permanent"}});

    const auto routine = agentRoutineCheckSchema();
    const auto request = routine["request"].toObject();
    const auto response = routine["response"].toObject();
    insert({"routine.check",
               "compare original and candidate ROM or in-project build routines on bounded named input cases",
               readOnly, noPage, agent_handlers::routine, request, response, response,
               routine["example"].toObject(), routine["notes"]});
}

const QMap<QString, WorkspaceOperation> &workspaceOperations() {
    static const auto registry = [] {
        QMap<QString, WorkspaceOperation> ops;
        auto add = [&](WorkspaceOp op, const QString &name, QJsonObject fields = {},
                       QStringList required = {}) {
            fields["op"] = QJsonObject{{"const", name}};
            required.prepend("op");
            ops.insert(name, {op, strictShape(fields, required)});
        };
        const auto flag = type("boolean");
        const auto titles = either({text(), list(text())});
        const QJsonObject destination{{"path", text()}, {"file", text()}};
        add(WorkspaceOp::Windows, "windows");
        add(WorkspaceOp::UseWindow, "useWindow", {{"id", number()}}, {"id"});
        add(WorkspaceOp::Pages, "pages");
        add(WorkspaceOp::OpenPage, "openPage", {{"path", titles}, {"page", titles}});
        add(WorkspaceOp::Controls, "controls", {{"query", text()}});
        add(WorkspaceOp::Clipboard, "clipboard", {{"text", text()}});
        add(WorkspaceOp::Navigate, "navigate",
            {{"location", strictShape({{"editor", text()}, {"id", number()}, {"child", number()},
                                       {"key", text()}}, {"editor"})}}, {"location"});
        add(WorkspaceOp::Save, "save", destination);
        add(WorkspaceOp::Export, "export", {{"path", text()}, {"file", text()}, {"buildPlan", flag}});

        auto control = [&](WorkspaceOp op, const QString &name, QJsonObject fields = {},
                           QStringList required = {}) {
            fields["id"] = number();
            fields["name"] = text();
            add(op, name, fields, required);
        };
        const auto path = list(number());
        const QJsonObject row{{"index", either({number(), path})}, {"row", number()},
                              {"path", path}, {"column", number()}};
        auto with = [](QJsonObject fields, const QJsonObject &extra) {
            for (auto it = extra.begin(); it != extra.end(); ++it)
                fields[it.key()] = it.value();
            return fields;
        };
        control(WorkspaceOp::Inspect, "inspect");
        control(WorkspaceOp::Image, "image", destination);
        control(WorkspaceOp::MenuItems, "menuItems");
        control(WorkspaceOp::Items, "items", {{"parent", path}, {"start", number()}, {"limit", number()}});
        control(WorkspaceOp::Cell, "cell", with(row, {{"decoration", flag}}));
        control(WorkspaceOp::Select, "select", with(row, {{"text", text()}, {"extend", flag}}));
        control(WorkspaceOp::Expand, "expand", with(row, {{"expanded", flag}}));
        control(WorkspaceOp::Edit, "edit", with(row, {{"value", QJsonObject{}}}), {"value"});
        control(WorkspaceOp::Activate, "activate",
                {{"count", QJsonObject{{"type", "integer"}, {"minimum", 1}, {"maximum", 5000}}}});
        control(WorkspaceOp::Set, "set", {{"value", QJsonObject{}}, {"autoAdvance", flag},
                                          {"commit", flag}, {"readBack", flag}}, {"value"});
        control(WorkspaceOp::Focus, "focus");
        control(WorkspaceOp::Key, "key", {{"key", text()}, {"text", text()}}, {"key"});
        const QJsonObject point{{"x", number()}, {"y", number()}, {"modifiers", list(text())}};
        const auto event = options({"press", "release", "move", "click", "double", "context"});
        control(WorkspaceOp::Pointer, "pointer",
                with(point, {{"event", event}, {"action", event},
                             {"button", options({"left", "middle", "right"})}}));
        control(WorkspaceOp::Wheel, "wheel", with(point, {{"dx", number()}, {"dy", number()}}));
        const auto drop = with(point, {{"action", options({"move", "copy"})}});
        control(WorkspaceOp::Drop, "drop", with(drop, {{"paths", list(text())}, {"text", text()},
                                                       {"mime", text()}, {"base64", text()}}));
        control(WorkspaceOp::Transfer, "transfer",
                with(drop, {{"from", number()}, {"index", path}, {"column", number()}}), {"from", "index"});
        control(WorkspaceOp::File, "file", {{"path", text()}, {"paths", list(text())}});
        control(WorkspaceOp::Reject, "reject");

        auto requireEither = [&](const QString &op, const QString &a, const QString &b) {
            ops[op].schema["anyOf"] = QJsonArray{QJsonObject{{"required", QJsonArray{a}}},
                                                 QJsonObject{{"required", QJsonArray{b}}}};
        };
        requireEither("openPage", "path", "page");
        requireEither("save", "path", "file");
        requireEither("export", "path", "file");
        requireEither("file", "path", "paths");
        requireEither("pointer", "event", "action");
        return ops;
    }();
    return registry;
}

QJsonObject agentSchema(const QString &operation) {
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
        if (operation.startsWith("workspace.") &&
            workspaceOps.contains(operation.mid(10))) {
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
    const auto independentRow = shape(
        {{"index", number()},
         {"op", text()},
         {"ok", type("boolean")},
         {"result", QJsonObject{}},
         {"error", shape({{"code", text()}, {"message", text()}, {"schema", text()}, {"hint", text()}},
                         {"code", "message"})}},
        {"index", "op", "ok"});
    return {{"schemaVersion", 1},
            {"operations", all},
            {"workspaceOperations", workspaceOps},
            {"batchRequest", QJsonObject{{"type", "array"}, {"items", object()}}},
            {"batchResult", list()},
            {"independentReadResult", list(independentRow)},
            {"pagination",
             QJsonObject{{"request", pageSchema()},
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
