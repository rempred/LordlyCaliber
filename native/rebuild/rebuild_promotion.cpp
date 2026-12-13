#include "rebuild/rebuild_promotion.h"
#include "rebuild/compiler.h"
#include "rebuild/elf_linker.h"
#include "engine/art_resource_links.h"
#include "engine/class_data.h"
#include "engine/project.h"
#include "engine/promotion.h"
#include "engine/rom.h"
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QtTypes>
#include <algorithm>

namespace lordly {
void rebuildPromotion(const Project &p, const Compiler &compiler, const QString &directory,
                      QByteArray &image, QStringList &report) {
    if (!p.promotion() || !p.promotion()->modified())
        return;
    const auto &promotion = *p.promotion();
    if (promotion.classCount() != 81)
        throw Error("Expanded promotion data must use the coordinated class runtime builder");
    bool family = promotion.expanded || promotion.directGates ||
                  promotion.families != promotion.originalFamilies ||
                  encodeLzss(promotion.gates).size() > promotion.retailResource.capacity;
    if (family) {
        const auto &bytes = p.rom().bytes();
        if (!promotion.expanded) {
            auto free = bytes.mid(0x27d0000, 65536);
            if (free.size() != 65536 ||
                std::any_of(free.begin(), free.end(), [](char c) { return quint8(c) != 255; }))
                throw Error("Promotion rebuild allocation is occupied");
        }
        const auto legacy = bytes.mid(0x27b0800, 1024);
        if (!promotion.directGates &&
            std::any_of(legacy.begin(), legacy.end(), [](char c) { return quint8(c) != 255; }))
            throw Error("Legacy promotion allocation needs migration before this export");
        if (promotion.directGates)
            image.replace(0x27b0800, 1024, QByteArray(1024, char(-1)));
        auto compiled =
            compiler.compileData(promotion.decodedFamilies(), directory, "class_families");
        image.replace(0x27d0000, 65536, promotion.familyContainer(compiled));
        const auto owners = promotionOwners()["owners"].toArray();
        const auto classPlacement = ClassPlacement::read(p.rom());
        const QMap<int, QByteArray> replacements = {{0xc38c0, "bne $v1, $v0, .+32"},
                                                    {0xc3a88, "bne $v1, $v0, .+32"},
                                                    {0xcce00, "move $v0, $v1"}};
        for (auto v : owners) {
            auto owner = v.toObject();
            auto start = owner["start"].toInt(), size = owner["size"].toInt();
            auto original = bytes.mid(start, size);
            if (classPlacement)
                original = classPlacement->canonicalReferences(original, start);
            auto hash = QString::fromLatin1(sha256(canonicalArtOwner(original,start)));
            if (hash != owner["retailSha256"].toString() &&
                hash != owner["familySha256"].toString() &&
                !(owner.contains("cSourceSha256") && hash == owner["cSourceSha256"].toString()) &&
                !(promotion.directGates && owner.contains("directGateSha256") &&
                  hash == owner["directGateSha256"].toString()))
                throw Error("Promotion source owner was modified: " + owner["name"].toString());
            QByteArray source, built;
            auto expected = owner["familySha256"].toString().toLatin1();
            if (owner.contains("cFragment")) {
                const auto blockStart = owner["fragmentStart"].toInt();
                const auto blockEnd = owner["fragmentEnd"].toInt();
                if (blockStart < start || blockEnd > start + size || blockEnd <= blockStart + 16)
                    throw Error("Invalid promotion source fragment allocation");
                const quint32 entryAddress = quint32(blockStart + 16) + 0x801135a0u;
                QMap<QString, quint32> symbols;
                const auto bindings = owner["symbols"].toObject();
                for (auto it = bindings.begin(); it != bindings.end(); ++it)
                    symbols.insert(it.key(), quint32(it.value().toDouble()));
                auto fragment = compiler.compile(
                    readBuildFile(":/game/promotion/" + owner["cFragment"].toString()), directory,
                    owner["name"].toString() + "_rows", entryAddress, ".text",
                    {{"class_menu_config.h", readBuildFile(":/game/promotion/class_menu_config.h")}},
                    symbols);
                if (fragment.size() > blockEnd - blockStart - 16)
                    throw Error("Compiled class renderer exceeds its existing allocation");
                auto entry = compiler.assembleOwner(
                    readBuildFile(":/game/promotion/" + owner["fragmentEntry"].toString()), directory,
                    owner["name"].toString() + "_entry", quint32(blockStart) + 0x801135a0u,
                    {{"CLASS_RENDER_ROWS", entryAddress},
                     {"CLASS_RENDER_CONTINUE", quint32(blockEnd) + 0x801135a0u}});
                if (entry.size() != 16)
                    throw Error("Unexpected class renderer entry size");
                entry += fragment;
                entry.append(QByteArray(blockEnd - blockStart - entry.size(), 0));
                built = original;
                built.replace(blockStart - start, entry.size(), entry);
                const auto styleStart = owner["styleStart"].toInt();
                const auto styleSize = owner["styleSize"].toInt();
                if (styleStart < start || styleSize <= 0 || styleStart + styleSize > start + size)
                    throw Error("Invalid class drawing source allocation");
                const auto style = compiler.assembleOwner(
                    "WIDE_CLASSES = 0\n" +
                        readBuildFile(":/game/promotion/" + owner["styleSource"].toString()),
                    directory, owner["name"].toString() + "_style",
                    quint32(styleStart) + 0x801135a0u,
                    {{"CLASS_DRAW_STYLE", 0x8019b5c4u}, {"DRAW_CLASS_SPRITE", 0x801ba900u}});
                if (style.size() != styleSize)
                    throw Error("Unexpected class drawing source size");
                built.replace(styleStart - start, styleSize, style);
                expected = owner["cSourceSha256"].toString().toLatin1();
            } else if (owner.contains("cSource")) {
                QMap<QString, quint32> symbols;
                const auto bindings = owner["symbols"].toObject();
                for (auto it = bindings.begin(); it != bindings.end(); ++it)
                    symbols.insert(it.key(), quint32(it.value().toDouble()));
                const auto module = compiler.compileModule(
                    readBuildFile(":/game/promotion/" + owner["cSource"].toString()), directory,
                    owner["name"].toString(), quint32(start) + 0x801135a0u,
                    {{"class_menu_config.h", readBuildFile(":/game/promotion/class_menu_config.h")}},
                    symbols);
                // Some accepted owners include the next routine's split entry.
                // Keep that authenticated suffix outside the C allocation.
                const auto extent = owner.value("cExtent").toInt(size);
                if (extent <= 0 || extent > size || (extent & 3))
                    throw Error("Invalid C function allocation within its runtime owner");
                built = module.fitOwner(extent) + original.sliced(extent);
                expected = owner["cSourceSha256"].toString().toLatin1();
            } else if (owner["acceptedC"].toBool()) {
                built = compiler.compileAcceptedOwner(start, directory, owner["name"].toString() + "_accepted");
                for (auto it = replacements.begin(); it != replacements.end(); ++it) {
                    if (it.key() < start || it.key() >= start + size) continue;
                    const auto patch = compiler.assembleOwner(it.value(), directory, "family_compare",
                                                              quint32(it.key()) + 0x801135a0u);
                    if (patch.size() != 4) throw Error("Family comparison exceeds one instruction");
                    built.replace(it.key() - start, 4, patch);
                }
                if (owner.contains("keySite")) {
                    const quint32 keySite = quint32(owner["keySite"].toInt());
                    if (keySite < quint32(start) || keySite + 8 > quint32(start + size))
                        throw Error("Invalid promotion keySite offset");
                    const auto keyPatch = compiler.assembleOwner(
                        "lui $a0, 0x0223\nori $a0, $a0, 0xbd80\n", directory,
                        owner["name"].toString() + "_key_site", keySite + 0x801135a0u);
                    if (keyPatch.size() != 8)
                        throw Error("Promotion key patch exceeds two instructions");
                    built.replace(int(keySite) - start, 8, keyPatch);
                }
            } else
                for (int offset = 0; offset < size; offset += 4) {
                    auto site = start + offset;
                    if (replacements.contains(site))
                        source += replacements[site];
                    else if (owner.contains("keySite") && site == owner["keySite"].toInt())
                        source += "lui $a0, 0x0223";
                    else if (owner.contains("keySite") && site == owner["keySite"].toInt() + 4)
                        source += "ori $a0, $a0, 0xbd80";
                    else
                        source += ".word 0x" + QByteArray::number(u32(original, offset), 16);
                    source += '\n';
                }
            if (built.isEmpty())
                built = compiler.assembleOwner(source, directory, owner["name"].toString(),
                                               quint32(start) + 0x801135a0u);
            qsizetype fragmentEnd = 0;
            for (const auto &value : owner["assemblyFragments"].toArray()) {
                const auto fragment = value.toObject();
                const auto offset = fragment["offset"].toInt(-1);
                const auto length = fragment["size"].toInt();
                if (offset < fragmentEnd || length <= 0 || offset + length > built.size() ||
                    ((offset | length) & 3))
                    throw Error("Invalid or overlapping maintained assembly fragment");
                const auto code = compiler.assembleOwner(
                    readBuildFile(":/game/promotion/" + fragment["source"].toString()), directory,
                    owner["name"].toString() + "_fragment_" + QString::number(offset),
                    quint32(start + offset) + 0x801135a0u);
                if (code.size() != length)
                    throw Error("Assembly fragment exceeds its instruction allocation");
                built.replace(offset, length, code);
                fragmentEnd = offset + length;
            }
            if (built.size() != size || sha256(canonicalArtOwner(built,start)) != expected)
                throw Error("Compiled promotion owner differs from validated source: " +
                            owner["name"].toString());
            if (classPlacement)
                built = classPlacement->placedReferences(built, start);
            image.replace(start, size, built);
        }
        report << QString("Compiled promotion data, menu, selection, discovery and "
                                 "class-row C; rebuilt %1 "
                                 "complete runtime owners within their original extents")
                             .arg(owners.size());
    } else if (promotion.gates != promotion.originalGates) {
        auto compiled = compiler.compileData(promotion.gates, directory, "promotion_gates");
        auto container = promotion.retailResource.container(compiled);
        image.replace(promotion.retailResource.romOffset, container.size(), container);
        report << "Compiled promotion requirements into the retail resource";
    }
    if (promotion.masks != promotion.originalMasks || promotion.flags != promotion.originalFlags) {
        auto data = p.rom().bytes().mid(0xdbd2c, 162);
        for (int i = 0; i < 81; ++i) {
            data[i * 2 + 1] = promotion.masks[i];
            data[i * 2] = char((quint8(data[i * 2]) & 15) | quint8(promotion.flags[i]));
        }
        auto compiled = compiler.compileData(data, directory, "promotion_compatibility");
        image.replace(0xdbd2c, compiled.size(), compiled);
        if (!family) {
            const auto classPlacement = ClassPlacement::read(p.rom());
            for (const auto &value : promotionOwners()["owners"].toArray()) {
                const auto owner = value.toObject();
                const auto start = owner["start"].toInt(), size = owner["size"].toInt();
                if (!(owner["onMaskEdit"].toBool() && promotion.masks != promotion.originalMasks) &&
                    !(owner["onFlagsEdit"].toBool() && promotion.flags != promotion.originalFlags))
                    continue;
                auto prior = p.rom().bytes().mid(start, size);
                if (classPlacement)
                    prior = classPlacement->canonicalReferences(prior, start);
                const auto priorHash = QString::fromLatin1(sha256(prior));
                if (priorHash != owner["retailSha256"].toString() &&
                    priorHash != owner["cSourceSha256"].toString())
                    throw Error("Class-line reader was modified: " + owner["name"].toString());
                QMap<QString, quint32> symbols;
                const auto bindings = owner["symbols"].toObject();
                for (auto it = bindings.begin(); it != bindings.end(); ++it)
                    symbols.insert(it.key(), quint32(it.value().toDouble()));
                const auto module = compiler.compileModule(
                    readBuildFile(":/game/promotion/" + owner["cSource"].toString()), directory,
                    owner["name"].toString(), quint32(start) + 0x801135a0u,
                    {{"class_menu_config.h", readBuildFile(":/game/promotion/class_menu_config.h")}},
                    symbols);
                auto reader = module.fitOwner(size);
                if (sha256(reader) != owner["cSourceSha256"].toString().toLatin1())
                    throw Error("Compiled class-line reader differs from validated source");
                if (classPlacement)
                    reader = classPlacement->placedReferences(reader, start);
                image.replace(start, size, reader);
            }
            report << "Compiled class-line data and its affected C readers";
        }
    }
}
} // namespace lordly
