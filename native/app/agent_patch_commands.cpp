#include "app/agent_operations.h"
#include "app/agent_patch_inspect.h"
#include "app/agent_schema.h"
#include "app/agent_symbol_index.h"
#include "app/agent_targets.h"
#include "engine/archive.h"
#include "engine/project.h"
#include "rebuild/agent_extension.h"
#include "rebuild/compiler.h"
#include "rebuild/tu_patch_compiler.h"
#include "rebuild/user_patches.h"
#include <QFileInfo>
#include <QJsonDocument>
#include <QTemporaryDir>

namespace lordly {
namespace {
QJsonObject normalizePatchIntegers(QJsonObject patch, const Rom *sourceRom) {
    if (isDataPatch(patch) && patch.contains("hex") && !patch.contains("source")) {
        patch["source"] = patch["hex"];
        patch.remove("hex");
    }
    for (const char *key : {"offset", "address", "size", "stride", "count", "padByte"}) {
        if (patch.contains(QLatin1String(key)))
            patch[QLatin1String(key)] =
                agentInt(patch[QLatin1String(key)], QString::fromLatin1(key));
    }
    if (patch.contains("bindings") && patch.value("bindings").isObject()) {
        auto b = patch.value("bindings").toObject();
        for (const auto &k : b.keys())
            b[k] = agentInt(b[k], "bindings." + k);
        patch["bindings"] = b;
    }
    if (isDataPatch(patch) && !isRomTailPatch(patch) && !patch.contains("size") && sourceRom &&
        patch.contains("offset")) {
        const qint64 off = agentInt(patch.value("offset"), "offset");
        const QString container = patch["container"].toString().trimmed().toLower();
        if (container == "lha") {
            const auto m = LhaMember::read(sourceRom->bytes(), qsizetype(off));
            patch["size"] = qint64(m.headerSize + m.storedSize);
        } else if (container == "lzss") {
            if (off >= 0 && off + 8 <= sourceRom->bytes().size())
                patch["size"] = 4 + qint64(u32(sourceRom->bytes(), qsizetype(off)));
        } else {
            const auto materialized = materializeDataPatchBytes(patch, *sourceRom);
            patch["size"] = qint64(materialized.size());
        }
    }
    const bool autoSha = patch.value("autoExpectedSha256").toBool(false);
    if (patch.contains("repoint") && patch.value("repoint").isArray()) {
        auto repArr = patch.value("repoint").toArray();
        for (int i = 0; i < repArr.size(); ++i) {
            if (!repArr[i].isObject())
                continue;
            auto rp = repArr[i].toObject();
            if (rp.contains("offset"))
                rp["offset"] = agentInt(rp["offset"], "repoint.offset");
            if (rp.contains("lowOffset"))
                rp["lowOffset"] = agentInt(rp["lowOffset"], "repoint.lowOffset");
            if (rp.contains("addend"))
                rp["addend"] = agentInt(rp["addend"], "repoint.addend");
            if (autoSha && sourceRom && rp.contains("offset")) {
                const qint64 rOff = rp["offset"].toInteger();
                const QString kind = rp["kind"].toString("rom32");
                const bool adjacentPair =
                    (kind == "luiAddiu" || kind == "luiOri") &&
                    (!rp.contains("lowOffset") || rp["lowOffset"].toInteger() == rOff + 4);
                const qint64 checkLen = adjacentPair ? 8 : 4;
                if (!rp.contains("expectedSha256") && rOff >= 0 &&
                    rOff + checkLen <= sourceRom->bytes().size())
                    rp["expectedSha256"] = QString::fromLatin1(
                        sha256(sourceRom->bytes().mid(qsizetype(rOff), qsizetype(checkLen))));
                if ((kind == "luiAddiu" || kind == "luiOri") && !adjacentPair &&
                    !rp.contains("expectedLowSha256") && rp.contains("lowOffset")) {
                    const qint64 loOff = rp["lowOffset"].toInteger();
                    if (loOff >= 0 && loOff + 4 <= sourceRom->bytes().size())
                        rp["expectedLowSha256"] = QString::fromLatin1(
                            sha256(sourceRom->bytes().mid(qsizetype(loOff), 4)));
                }
            }
            repArr[i] = rp;
        }
        patch["repoint"] = repArr;
    }
    if (autoSha) {
        if (!isExpansionPakPatch(patch) && !isRomTailPatch(patch) && !patch.contains("module")) {
            if (!sourceRom)
                throw Error("autoExpectedSha256 requires a loaded source ROM");
            const qint64 off = agentInt(patch.value("offset"), "offset");
            const qint64 sz = agentInt(patch.value("size"), "size");
            if (off < 0 || sz <= 0 || off + sz > sourceRom->bytes().size())
                throw Error("Patch allocation extends outside the source ROM");
            patch["expectedSha256"] =
                QString::fromLatin1(sha256(sourceRom->bytes().mid(qsizetype(off), qsizetype(sz))));
        }
    }
    patch.remove("autoExpectedSha256");
    return patch;
}

QJsonObject preparePatch(const QDir &root, QJsonObject patch, const Rom *sourceRom = nullptr) {
    if (patch.contains("sourceFile")) {
        if (patch.contains("source"))
            throw Error("Choose patch.source or patch.sourceFile, not both");
        const auto path = QFileInfo(agentReqStr(patch, "sourceFile")).absoluteFilePath();
        auto bytes = agentFileBytes(path);
        if (bytes.startsWith(QByteArray::fromHex("efbbbf")))
            bytes.remove(0, 3);
        const auto source = QString::fromUtf8(bytes);
        if (source.toUtf8() != bytes || bytes.contains('\0'))
            throw Error("patch.sourceFile must be UTF-8 text: " + path);
        patch["source"] = source;
        patch.remove("sourceFile");
    }
    if (patch.contains("target")) {
        if (patch.contains("owner"))
            throw Error("Specify one named patch target using owner or target");
        patch["owner"] = patch.take("target");
    }
    if (isShiftablePatch(patch)) {
        if (!sourceRom || sourceRom->revision() != 0)
            throw Error("Shiftable C patches require a US Rev 0 input");
        const auto target = shiftableTarget(patch);
        if (!target.symbol.isEmpty()) patch["owner"] = target.symbol;
        return patch;
    }
    if (!patch.contains("owner"))
        return normalizePatchIntegers(std::move(patch), sourceRom);
    if (!sourceRom || sourceRom->revision() != 0)
        throw Error("Named matching C owners require a US Rev 0 input");
    const auto requestedName = agentReqStr(patch, "owner");
    const auto index = AgentSymbolIndex::load(root);
    for (const auto &v : index->owners()) {
        const auto owner = v.toObject();
        const auto targets = owner["targets"].toArray();
        const auto canonicalTarget = agent_targets::resolve(owner, requestedName);
        if (canonicalTarget.isEmpty())
            continue;
        if (owner.contains("excludedIndex"))
            throw Error(
                "Excluded IDO target " + canonicalTarget +
                " cannot be rebuilt with KMC. Choose a KMC member or an explicit ASM range.");
        if (patch.contains("module") || patch.contains("dataParts"))
            throw Error("A named patch owns its member allocation. Omit module and dataParts.");
        patch.remove("autoExpectedSha256");
        const bool expansion = isExpansionPakPatch(patch);
        if (patch["language"] == "c" && (targets.size() > 1 || expansion)) {
            const auto member = verifiedTuMember(canonicalTarget);
            if (sha256(sourceRom->bytes().mid(member.start, member.size)) != member.digest)
                throw Error("Source ROM bytes differ from the retail member " + canonicalTarget);
            auto bindings = patch["bindings"].toObject();
            for (auto it = member.bindings.cbegin(); it != member.bindings.cend(); ++it)
                if (it.key() != canonicalTarget && !bindings.contains(it.key()))
                    bindings[it.key()] = qint64(it.value());
            patch["bindings"] = bindings;
            if (!patch.contains("entry"))
                patch["entry"] = canonicalTarget;
            patch["owner"] = canonicalTarget;
            if (!expansion) {
                patch["offset"] = qint64(member.start);
                patch["address"] = qint64(member.address);
                patch["size"] = qint64(member.size);
                patch["expectedSha256"] = QString::fromLatin1(member.digest);
            }
            return normalizePatchIntegers(std::move(patch), sourceRom);
        }
        auto parts = owner["parts"].toArray();
        const bool asmMember =
            patch["language"] == "asm" && (owner.contains("tuId") || targets.size() > 1);
        if (asmMember) {
            const auto ranges = owner["targetRanges"].toObject()[canonicalTarget].toArray();
            QJsonArray selected;
            for (const auto &pv : parts) {
                const auto part = pv.toObject();
                if (part["symbol"] != canonicalTarget || !part["code"].toInt())
                    continue;
                const auto range = ranges.at(selected.size()).toObject();
                if (part["start"] != range["start"] || part["size"] != range["size"] ||
                    part["address"] != range["address"])
                    throw Error("Inconsistent assembly hook target");
                selected.append(part);
            }
            if (selected.size() != ranges.size())
                throw Error("Incomplete assembly hook target");
            parts = selected;
        }
        if ((!asmMember && targets.size() != 1) || !owner["projections"].toArray().isEmpty() ||
            parts.isEmpty())
            throw Error("Unsupported named patch layout. Select an explicit function range.");

        struct SpanAcc {
            QString section;
            qint64 start = 0, address = 0, size = 0;
            QVector<QJsonObject> rawParts;
        };
        QMap<QString, SpanAcc> bySection;
        for (const auto &pv : parts) {
            const auto pt = pv.toObject();
            const QString sec = pt["section"].toString();
            if (sec != ".text" && sec != ".rodata" && sec != ".data")
                throw Error("Unsupported owner section " + sec + " on " + canonicalTarget);
            if (!bySection.contains(sec)) {
                bySection.insert(sec, SpanAcc{sec,
                                              pt["start"].toInteger(),
                                              pt["address"].toInteger(),
                                              pt["size"].toInteger(),
                                              {pt}});
            } else {
                auto &acc = bySection[sec];
                if (pt["start"].toInteger() != acc.start + acc.size ||
                    pt["address"].toInteger() != acc.address + acc.size)
                    throw Error("Owner " + canonicalTarget + " has non-contiguous " + sec +
                                " sub-parts; select an explicit range.");
                acc.size += pt["size"].toInteger();
                acc.rawParts.append(pt);
            }
        }
        if (!bySection.contains(".text"))
            throw Error("Owner " + canonicalTarget + " has no .text code section");
        if (patch["language"] != "c" && bySection.size() > 1)
            throw Error("Assembly owner patches cannot rebuild C .rodata/.data tables; use "
                        "language:\"c\" or an explicit instruction range.");

        auto spanDigest = [&](const SpanAcc &acc) -> QString {
            if (acc.rawParts.size() == 1)
                return acc.rawParts.first()["sha256"].toString().toLower();
            if (!sourceRom || acc.start + acc.size > sourceRom->bytes().size())
                throw Error("Contiguous multi-part owner " + canonicalTarget +
                            " requires the US Rev 0 source ROM");
            for (const auto &rp : acc.rawParts) {
                const qint64 rs = rp["start"].toInteger(), rsz = rp["size"].toInteger();
                if (sha256(sourceRom->bytes().mid(qsizetype(rs), qsizetype(rsz))) !=
                    rp["sha256"].toString().toLower().toLatin1())
                    throw Error("Source ROM bytes differ from catalog for " + canonicalTarget);
            }
            return QString::fromLatin1(
                sha256(sourceRom->bytes().mid(qsizetype(acc.start), qsizetype(acc.size))));
        };

        const auto &textSpan = bySection[".text"];
        patch["offset"] = textSpan.start;
        patch["size"] = textSpan.size;
        patch["address"] = textSpan.address;
        patch["expectedSha256"] = spanDigest(textSpan);

        if (bySection.size() > 1) {
            QJsonArray dataParts;
            for (auto it = bySection.cbegin(); it != bySection.cend(); ++it) {
                if (it.key() == ".text")
                    continue;
                dataParts.append(QJsonObject{{"section", it.key()},
                                             {"offset", it->start},
                                             {"address", it->address},
                                             {"size", it->size},
                                             {"expectedSha256", spanDigest(*it)}});
            }
            patch["dataParts"] = dataParts;
        }

        auto bindings = owner["bindings"].toObject();
        const auto extra = patch["bindings"].toObject();
        for (const auto &key : extra.keys())
            bindings[key] = extra[key];
        patch["bindings"] = bindings;
        if (patch["language"] == "c") {
            if (!patch.contains("entry"))
                patch["entry"] = canonicalTarget;
            auto headers = patch["headers"].toObject();
            const QString ownerSourceDir = QFileInfo(owner["sourcePath"].toString()).path();
            for (const auto &header : owner["headers"].toArray()) {
                const auto h = header.toObject();
                const auto data = agentFileBytes(agentPackageFile(root, h["file"].toString()));
                if (sha256(data) != h["sha256"].toString().toLower().toLatin1())
                    throw Error("Package header digest mismatch");
                const auto path = h["path"].toString();
                const QString text = QString::fromUtf8(data);
                const auto key = path.startsWith("include/") ? path.mid(8) : path;
                if (!headers.contains(key))
                    headers[key] = text;
                if (!ownerSourceDir.isEmpty() && ownerSourceDir != "." &&
                    path.startsWith(ownerSourceDir + "/")) {
                    const QString rel = path.mid(ownerSourceDir.size() + 1);
                    if (!rel.isEmpty() && !headers.contains(rel))
                        headers[rel] = text;
                }
            }
            patch["headers"] = headers;
        }
        patch.remove("owner");
        return normalizePatchIntegers(std::move(patch), sourceRom);
    }
    throw Error("No matched function named " + requestedName);
}

QJsonValue extension(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto request = o;
    if (o.contains("requiredBytes"))
        request["requiredBytes"] =
            agentBoundedInt(o["requiredBytes"], "requiredBytes", 0, 0x4000000);
    return agentExtensionOptions(ctx.project, ctx.tools, request);
}

QJsonValue checkPatch(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    const auto &tools = ctx.tools;
    QJsonObject patch;
    if (o.contains("patch")) {
        if (!o["patch"].isObject() || o.contains("id"))
            throw Error("patch.check requires either a patch object or an existing id");
        patch = preparePatch(root, o["patch"].toObject(), &p.rom());
    } else {
        const auto id = agentReqStr(o, "id");
        for (const auto &value : p.codePatches())
            if (value.toObject()["id"] == id)
                patch = value.toObject();
        if (patch.isEmpty())
            throw Error("No code patch named " + id);
    }
    Compiler compiler(tools);
    if (!isDataPatch(patch))
        compiler.authenticate();
    const bool retain = o.contains("outputDirectory");
    const auto parent =
        retain ? QFileInfo(agentReqStr(o, "outputDirectory")).absoluteFilePath() : QDir::tempPath();
    if (retain && !QDir().mkpath(parent))
        throw Error("Cannot create patch.check output directory: " + parent);
    QTemporaryDir directory(QDir(parent).filePath("lordly-patch-check-XXXXXX"));
    if (!directory.isValid())
        throw Error("Cannot create patch.check work directory");
    const auto symbols = p.runtimeRom().revision() == 0 ? AgentSymbolIndex::load(root) : nullptr;
    auto result =
        inspectAgentPatch(patch, compiler, directory.path(), p.rom(), &p, tools, symbols.get());
    result["artifactsRetained"] = retain;
    if (retain) {
        directory.setAutoRemove(false);
        result["outputDirectory"] = directory.path();
    } else {
        result["artifacts"] = QJsonArray{};
    }
    return result;
}

QJsonValue toolchain(AgentExecutionContext &ctx, const QJsonObject &) {
    Compiler(ctx.tools).authenticate();
    auto out = QJsonDocument::fromJson(agentFileBytes(":/rebuild/toolchain.json")).object();
    out["directory"] = QDir(ctx.tools).absolutePath();
    return out;
}

QJsonValue patches(AgentExecutionContext &ctx, const QJsonObject &) {
    auto patches = ctx.project.codePatches();
    for (int i = 0; i < patches.size(); ++i) {
        auto patch = patches[i].toObject();
        if (!patch.contains("enabled"))
            patch["enabled"] = true;
        patches[i] = patch;
    }
    return patches;
}

QJsonValue editPatch(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    auto patches = p.codePatches();
    auto patch = o["patch"].toObject();
    const auto id = op == "patch.put" ? agentReqStr(patch, "id") : agentReqStr(o, "id");
    if (op == "patch.put") {
        patch = preparePatch(root, patch, &p.rom());
        putUserPatch(patches, patch);
    } else {
        int index = 0;
        while (index < patches.size() && patches[index].toObject()["id"] != id)
            ++index;
        if (index == patches.size())
            throw Error("No code patch named " + id);
        if (op == "patch.remove")
            patches.removeAt(index);
        else {
            patch = patches[index].toObject();
            patch["enabled"] = o["enabled"];
            patches[index] = patch;
        }
    }
    p.setCodePatches(patches);
    edited = true;
    return id;
}

QJsonObject identifier(bool patchId = false) {
    QJsonObject result{{"type", "string"}, {"pattern", "^[A-Za-z_][A-Za-z0-9_]*$"}};
    if (patchId)
        result["maxLength"] = 96;
    return result;
}

using namespace agent_schema;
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
         {"unit", QJsonObject{{"type", "string"}, {"description", "Movable KMC producer path. Supply complete C source and expectedSourceSha256."}}},
         {"shiftable", QJsonObject{{"type", "boolean"}, {"description", "Replace only the authenticated owner body, including braces. Requires the retail TU expectedSourceSha256."}}},
         {"owner",
          QJsonObject{{"type", "string"},
                      {"description", "Named KMC member or legacy alias. With expansionPak, "
                                      "a C replacement also installs the entry jump."}}},
         {"target",
          QJsonObject{{"type", "string"}, {"description", "Alternative spelling of owner."}}},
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
} // namespace

void registerPatchOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const AgentEffects patchInspection{
        .kind = AgentEffects::ReadOnly,
        .additionalOutput = [](const QJsonObject &o) { return o.contains("outputDirectory"); }};

    registry.add("toolchain", toolchain, readOnly, noPage,
                 "authenticated tools directory, executables and build manifest", {}, {}, object(),
                 {});
    registry.add("patches", patches, readOnly, arrayPage,
                 "list project-owned C, assembly, hex/data, container and romTail patches", {}, {},
                 list(patchSchema()), {});
    registry.add("patch.put", editPatch, writesProject, noPage,
                 "install or update a C, assembly, or byte-aligned hex/data/LHA/LZSS/romTail patch",
                 {{"patch", patchSchema()}}, {"patch"}, text(),
                 {{"patch", QJsonObject{{"id", "my_patch"},
                                        {"allocation", "expansionPak"},
                                        {"language", "c"},
                                        {"source", "int my_helper(int x) { return x + 1; }\n"}}}});
    registry.add("patch.enable", editPatch, writesProject, noPage, "id and enabled boolean",
                 {{"id", identifier(true)}, {"enabled", type("boolean")}}, {"id", "enabled"},
                 text(), {{"id", "my_patch"}, {"enabled", false}});
    registry.add("patch.remove", editPatch, writesProject, noPage, "id", {{"id", identifier(true)}},
                 {"id"}, text(), {{"id", "my_patch"}});
    registry.add(
        "patch.check", checkPatch, patchInspection, noPage,
        "patch object or existing id; compile and inspect candidate size, fit, bytes and "
        "annotated disassembly (including active build modules) without changing the project",
        {{"patch", patchSchema()}, {"id", identifier(true)}, {"outputDirectory", text()}}, {},
        shape(
            {{"schemaVersion", number()},
             {"id", text()},
             {"module", text()},
             {"allocation", text()},
             {"requiresExpansionPak", type("boolean")},
             {"language", text()},
             {"compiled", type("boolean")},
             {"fits", type("boolean")},
             {"preflightPassed", type("boolean")},
             {"preflightScope", text()},
             {"unit", text()}, {"owner", text()}, {"scope", text()}, {"linkMode", text()},
             {"relocatedToTail", type("boolean")}, {"overlayDescriptor", either({text(), type("null")})},
             {"patches", list(strictShape({{"id", text()}, {"unit", text()}, {"owner", text()}}, {"id", "unit"}))},
             {"movedSymbolCount", number()}, {"cascadedScopes", list(text())},
             {"conflicts", list(text())}, {"romStart", number()}, {"romEnd", number()},
             {"vramStart", number()},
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
             {"artifacts", list(shape({{"path", text()}, {"bytes", number()}}, {"path", "bytes"}))},
             {"artifactsRetained", type("boolean")},
             {"outputDirectory", text()}},
            {"schemaVersion", "compiled", "fits", "behaviorVerified", "status",
             "artifactsRetained"}),
        {{"id", "my_patch"}},
        "Shiftable unit and body patches run the full project export preflight.",
        {{"oneOf", QJsonArray{QJsonObject{{"required", QJsonArray{"patch"}}},
                              QJsonObject{{"required", QJsonArray{"id"}}}}}});
    registry.add(
        "extension.options", extension, readOnly, noPage,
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
}
} // namespace lordly
