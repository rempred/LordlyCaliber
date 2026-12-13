#include "rebuild/rebuild_promotion.h"
#include "rebuild/compiler.h"
#include "rebuild/promotion_runtime.h"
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
            const auto code = compilePromotionOwner(compiler, directory, owner).bytes;
            auto built = code + original.sliced(code.size());
            const auto expected = owner["cSourceSha256"].toString().toLatin1();
            if (built.size() != size || sha256(canonicalArtOwner(built,start)) != expected)
                throw Error("Compiled promotion owner differs from validated source: " +
                            owner["name"].toString());
            if (classPlacement)
                built = classPlacement->placedReferences(built, start);
            image.replace(start, size, retainArtReferences(p.rom(), built, start));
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
                auto reader = compilePromotionOwner(compiler, directory, owner).bytes;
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
