#include "rebuild/promotion_runtime.h"
#include "engine/art_resource_links.h"
#include "engine/icon_artwork.h"
#include "engine/class_data.h"
#include "engine/class_runtime_inventory.h"
#include "engine/promotion.h"
#include "engine/rom.h"
#include "rebuild/elf_linker.h"
#include "rebuild/tu_patch_compiler.h"
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QVector>
#include <optional>

namespace lordly {
QByteArray classPatchSource(quint32 start) {
    static const auto sources = QJsonDocument::fromJson(
        readBuildFile(":/generated/class-patches.json")).object();
    const auto text = sources[QString::number(start)].toString().toUtf8();
    if (text.isEmpty())
        throw Error("Missing class C member at " + QString::number(start, 16));
    return text;
}

CompiledModule compilePromotionOwner(const Compiler &compiler, const QString &directory,
                                     const QJsonObject &owner, const ClassMenuLayout *layout) {
    const quint32 start = owner["start"].toInt();
    const auto source = owner.contains("cSource")
        ? readBuildFile(":/game/promotion/" + owner["cSource"].toString())
        : classPatchSource(start);
    TuPatch patch{start};
    patch.headers["class_menu_config.h"] = layout ? layout->cHeader
        : readBuildFile(":/game/promotion/class_menu_config.h");
    patch.verifyTables = owner["verifyTables"].toBool();
    patch.inlineTables = owner["inlineTables"].toBool();
    const auto symbols = owner["symbols"].toObject();
    for (auto it = symbols.begin(); it != symbols.end(); ++it)
        patch.data.insert(it.key(), quint32(it->toInteger()));
    if (layout) {
        patch.data.insert(layout->dataSymbols);
        patch.data.insert("D_801EF3B8", layout->dataSymbols.value("lc_named_class_map"));
    }
    const auto name = owner["name"].toString() + (layout ? "_expanded" : "");
    auto compiled = compiler.compileTuPatch(source, directory, name, patch);
    if (!compiled.entries.contains(owner["tuPatch"].toString()) ||
        compiled.bytes.size() != owner.value("cExtent").toInt(owner["size"].toInt()))
        throw Error("Unexpected promotion member extent or symbol: " + name);
    return compiled;
}

PromotionRuntimeBuild buildPromotionRuntime(const Rom &source, const ClassDataLayout &classes,
                                            const Promotion &promotion, const Compiler &compiler,
                                            const QString &directory, bool familyTabs) {
    source.requireSupported();
    validateArtResourceLinks(source);
    if (source.revision() != 0)
        throw Error("Expanded class menus require US Rev 0");
    PromotionRuntimeBuild result;
    const auto data = promotion.buildExpandedData();
    result.layout = ClassMenuLayout::build(classes, data, familyTabs);
    result.inventory.classCount = classes.count;
    const auto placement = ClassPlacement::read(source);
    const auto previous = placement && !placement->runtimeInventory.isEmpty()
                              ? std::optional<ClassRuntimeInventory>(
                                    ClassRuntimeInventory::decode(placement->runtimeInventory))
                              : std::nullopt;
    const auto nextBases = ClassRuntimeInventory::dataBases(classes);
    for (const auto &entry : expandedPromotionOwners()) {
        const auto owner = entry.toObject();
        const quint32 start = owner["start"].toInt(), size = owner["size"].toInt();
        auto original = source.bytes().mid(start, size);
        if (placement)
            original = placement->canonicalReferences(original, start);
        const auto hash = sha256(canonicalArtOwner(original,start));
        bool known = false;
        for (const auto key : {"retailSha256", "familySha256", "cSourceSha256", "directGateSha256"})
            known |= owner.contains(key) && hash == owner[key].toString().toLatin1();
        if (previous)
            for (const auto &record : previous->owners)
                if (record.start == start)
                    known |= hash == record.canonicalSha256 || sha256(original)==record.canonicalSha256;
        if (!known || original.size() != size)
            throw Error("Unrecognized expanded menu source owner: " + owner["name"].toString());

        const auto module = compilePromotionOwner(compiler, directory, owner, &result.layout);
        QVector<RuntimeDataReference> references;
        for (const auto &ref : module.addressReferences) {
            QString group;
            qint32 addend = ref.addend;
            if (ref.symbol == "g_class_records") {
                group = "classes";
                addend += 72;
            } else if (ref.symbol == "lc_named_class_map" || ref.symbol == "D_801EF3B8") {
                group = "aliases";
            } else if (ref.symbol == "lc_discovery_flags") {
                group = "discovery";
            } else {
                continue;
            }
            references.append({group, ref.highOffset, ref.lowOffset, addend});
        }
        // Some legacy catalog ranges include padding or a following entry.
        const auto built = module.bytes + original.sliced(module.bytes.size());
        if (built.size() != size)
            throw Error("Expanded class code exceeds its owner");
        result.inventory.owners.append(
            ClassRuntimeInventory::capture(start, built, references, nextBases));
        auto finalOwner = retainArtReferences(source, built, start);
        if (start == 0xaeb8cU &&
            source.bytes().mid(IconArtwork::descriptorOffset, 8) == "LC05ICON" &&
            u32(source.bytes(), IconArtwork::descriptorOffset + 8) == 2U) {
            const auto icons = IconArtwork::load(source);
            const auto &specs = IconArtwork::specs();
            for (int pIdx = 0; pIdx < 2; ++pIdx) {
                const quint32 key = icons.packKey(pIdx);
                for (const auto &[hi, lo] : specs[pIdx].sites) {
                    if (hi >= qsizetype(start) && lo + 4 <= qsizetype(start) + finalOwner.size()) {
                        put32(finalOwner, hi - qsizetype(start),
                              (u32(finalOwner, hi - qsizetype(start)) & 0xffff0000U) | (key >> 16));
                        put32(finalOwner, lo - qsizetype(start),
                              (u32(finalOwner, lo - qsizetype(start)) & 0xffff0000U) | (key & 65535U));
                    }
                }
            }
        }
        result.owners.insert(start, std::move(finalOwner));
    }
    const auto tables = compiler.compileData(data.bytes, directory, "expanded_promotion_tables");
    result.container = ExpandedPromotionResource::encode(promotion, tables, result.inventory);
    return result;
}
} // namespace lordly
