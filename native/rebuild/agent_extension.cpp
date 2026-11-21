#include "rebuild/agent_extension.h"
#include "engine/class_data.h"
#include "rebuild/compiler.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <cmath>

namespace lordly {
namespace {
QJsonArray strings(std::initializer_list<const char *> values) {
    QJsonArray result;
    for (auto value : values) result.append(QString::fromUtf8(value));
    return result;
}
QJsonObject unsupported(const QString &code, const QString &reason, QJsonArray missing) {
    return {{"status", "unsupported"}, {"code", code}, {"reason", reason},
            {"missingEvidence", missing}};
}
}

QJsonObject agentExtensionOptions(const Project &project, const QString &tools,
                                  const QJsonObject &request) {
    for (const auto &key : {"module", "query", "residency"})
        if (request.contains(key) && !request[key].isString())
            throw Error(QString("extension.options requires a string ") + key);
    if (request.contains("newStorage") && !request["newStorage"].isBool())
        throw Error("extension.options newStorage must be a boolean");
    if (request.contains("details") && !request["details"].isBool())
        throw Error("extension.options details must be a boolean");
    auto pageNumber = [&](const char *key, int fallback, int minimum, int maximum) {
        if (!request.contains(key)) return fallback;
        const auto value = request[key].toDouble(-1);
        if (!request[key].isDouble() || !std::isfinite(value) || value != std::floor(value) ||
            value < minimum || value > maximum)
            throw Error(QString("extension.options invalid ") + key);
        return int(value);
    };
    const int start = pageNumber("start", 0, 0, 1000000), limit = pageNumber("limit", 20, 1, 100);
    if (request.contains("requiredBytes")) {
        const auto value = request["requiredBytes"].toDouble(-1);
        if (!request["requiredBytes"].isDouble() || !std::isfinite(value) ||
            value < 0 || value > 0x4000000 || value != std::floor(value))
            throw Error("extension.options requiredBytes must be an integer from 0 to 67108864");
    }
    const auto wanted = request["module"].toString();
    const auto query = request["query"].toString();
    const auto residency = request["residency"].toString("any");
    QTemporaryDir directory;
    if (!directory.isValid()) throw Error("Cannot create extension discovery build directory");
    QJsonArray modules, steps;
    const auto build = rebuild(project, tools, directory.path(), {}, &modules, &steps);
    const auto rom = Rom::fromBytes(build.image);
    const auto classes = ClassPlacement::read(rom);
    QJsonArray choices;
    bool namedModuleActive = false;
    // A growing class allocation may be linked more than once. Earlier trial
    // placements are not selectable modules in the final build.
    QMap<QString, QJsonObject> finalModules;
    for (const auto &value : modules) {
        const auto row = value.toObject();
        const auto name = row["name"].toString();
        if (QRegularExpression("^[A-Za-z_][A-Za-z0-9_]*$").match(name).hasMatch() &&
            !name.startsWith("lc_user_"))
            finalModules[name] = row;
    }
    for (const auto &module : finalModules) {
        const auto name = module["name"].toString();
        if (!wanted.isEmpty() && name != wanted) continue;
        namedModuleActive = true;
        if (!query.isEmpty() && !name.contains(query, Qt::CaseInsensitive) &&
            !module["entries"].toObject().keys().join(' ').contains(query, Qt::CaseInsensitive))
            continue;
        const auto address = quint64(module["address"].toDouble());
        const auto size = quint64(module["size"].toDouble());
        // This proves residency from the authenticated descriptor of THIS build.
        // A numerically similar original overlay address is not sufficient.
        bool permanent = classes && size && address >= classes->layout.indexBase &&
            address + size <= classes->layout.end;
        if (permanent) {
            const auto artifact = module.contains("patchId")
                ? "lc_user_" + module["patchId"].toString() : name;
            QFile binary(QDir(directory.path()).filePath(artifact + ".bin"));
            const auto offset = classes->dataRomOffset + address - classes->layout.indexBase;
            permanent = binary.open(QIODevice::ReadOnly) &&
                binary.readAll() == rom.bytes().mid(qsizetype(offset), qsizetype(size));
        }
        if (residency == "permanent" && !permanent) continue;
        if (residency != "any" && residency != "permanent") continue;
        QJsonObject lifetime{{"status", permanent ? "verified" : "not-classified"}};
        if (permanent) {
            lifetime["kind"] = "permanent-class-payload";
            lifetime["loadedBy"] = "lc_boot_classes";
            lifetime["load"] = "DMA before the first main-heap initialization";
            lifetime["retainedBy"] = "lc_heap_reset reserves the payload through its declared end";
            lifetime["romOffset"] = qint64(classes->dataRomOffset + address - classes->layout.indexBase);
            lifetime["ramAddress"] = qint64(address);
            lifetime["payloadRamEnd"] = qint64(classes->layout.end);
            lifetime["evidence"] = strings({"reference/editor/rebuild/class_runtime.cpp",
                "game/classes/class-runtime.c", "reference/editor/engine/class_data.cpp"});
        } else {
            lifetime["reason"] = "This inventory identifies a compiled module, but does not establish its overlay/load lifetime. Read its feature builder and callers before choosing a hook.";
        }
        QJsonObject choice{{"module", name}, {"method", "patch.put"}, {"language", "c"},
            {"status", "available-module-replacement"}, {"address", qint64(address)},
            {"emittedBytes", qint64(size)},
            {"preserveEntries", QJsonArray::fromStringList(module["entries"].toObject().keys())},
            {"expectedSourceSha256", module["originalSourceSha256"]},
            {"lifetime", lifetime},
            {"sizeModel", permanent ? "relocated-with-feature-owner" : "feature-builder-constrained"},
            {"capacityStatus", "requires-candidate-build"}};
        if (request["details"].toBool(false) || !wanted.isEmpty()) {
            choice["source"] = module["source"];
            choice["entries"] = module["entries"];
            choice["bindings"] = module["bindings"];
            choice["headers"] = module["headers"];
        }
        if (module.contains("patchId")) choice["activePatchId"] = module["patchId"];
        choices.append(choice);
    }
    QJsonObject selection{{"status", choices.isEmpty() ? "no-compatible-active-module" : "available"}};
    if (!wanted.isEmpty() && !namedModuleActive)
        selection = unsupported("inactive-module", "The requested module is not built by this project's active features.",
            strings({"An active feature builder that owns, loads and links the module"}));
    else if (residency != "any" && residency != "permanent")
        selection = unsupported("unverified-residency", "This request's load lifetime has no verified generic allocation contract.",
            strings({"A qualified loader and RAM lifetime", "A conflict-checked ROM/RAM allocation"}));
    else if (residency == "permanent" && choices.isEmpty())
        selection = unsupported("no-active-permanent-module", "No matching active module is inside this build's authenticated permanent payload.",
            strings({"An applicable active permanent feature module"}));

    const auto allocation = unsupported("new-allocation-not-supported",
        "This release can replace existing owned code and active managed modules. It cannot reserve arbitrary new executable storage or install a generic hook.",
        strings({"Exclusive ROM allocation and authenticated original bytes", "RAM allocation, loader, cache maintenance and lifetime",
            "Entry/caller and delay-slot semantics, including return and original behavior",
            "Rebuild, disable/remove and ROM-reopen preservation", "Game-path verification of the loader and callers"}));
    QJsonArray items;
    for (int i = start; i < choices.size() && items.size() < limit; ++i) items.append(choices[i]);
    QJsonObject result{{"operation", "extension.options"}, {"selection", selection}, {"modules", items},
        {"total", choices.size()}, {"start", start}, {"limit", limit}, {"hasMore", start + items.size() < choices.size()},
        {"newAllocation", allocation}, {"mutated", false},
        {"requirements", strings({"Preserve every original public entry and its calling convention.",
            "The owning feature must remain active in this project.",
            "The feature builder controls placement, caller links, capacity and export conflicts.",
            "Mutable globals require separately proven runtime storage; no generic state allocation is provided.",
            "Use patch.check on the candidate and compare original/patched behavior before game verification."})},
        {"verification", "A normal rebuild and descriptor validation ran; no game execution ran."},
        {"notes", strings({"An emitted byte length is not a writable capacity or free-space proof.",
            "Permanent payload residency proves storage lifetime, not the lifetime of external symbols it calls.",
            "Inspect module source and its owning builder with read/files; use --build-plan for the complete build recipe.",
            "In-place named owner patches remain available through patch.put and patch.check."})}};
    if (request.contains("hook") || request["newStorage"].toBool(false)) result["requestedExtension"] = allocation;
    if (request.contains("requiredBytes")) {
        result["requiredBytes"] = request["requiredBytes"];
        result["capacityCheck"] = "No allocation was reserved. Only compiling a candidate through its owning feature establishes fit; available heap also needs gameplay verification.";
    }
    return result;
}
}
