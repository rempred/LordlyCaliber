#include "rebuild/campaign.h"
#include "engine/campaign_map.h"
#include "engine/campaign_runtime.h"
#include "engine/new_campaign.h"
#include <QFile>
#include <QJsonDocument>
namespace lordly {
namespace {
QByteArray resource(const QString &name) {
    QFile f(":/game/campaign/" + name);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Missing campaign source");
    return f.readAll();
}
} // namespace

CampaignDataBuild buildCampaignDataPack(const Project &p, QByteArray &image,
                                        const std::optional<CampaignPlacement> &prior) {
    const bool newCampaign = p.sceneEvents() && !NewCampaign::settings(*p.sceneEvents()).isEmpty();
    if (!p.campaignMap() && !prior && !newCampaign)
        return {};
    const auto loaded = p.campaignMap() ? std::optional<CampaignMap>{} : std::optional<CampaignMap>{p.rom()};
    const auto &map = p.campaignMap() ? *p.campaignMap() : *loaded;
    if (!newCampaign && !map.changedNodes() && !prior)
        return {};

    const bool artwork = !map.artworkEdits().isEmpty() || (prior && !prior->artworkIcons.isEmpty());
    quint32 backgroundOffset = (prior && prior->backgroundOffset) ? prior->backgroundOffset : 0x2325f76U;
    quint32 backgroundAllocation =
        (prior && prior->backgroundAllocation) ? prior->backgroundAllocation : u32(image, backgroundOffset) + 4U;
    if (map.artworkEdits().contains("background")) {
        const auto encoded = encodeLzss(map.backgroundBytes());
        const quint32 required = quint32((encoded.size() + 8 + 15) & ~qsizetype(15));
        const bool reuse = prior && prior->backgroundOffset >= 0x2800000U && required <= prior->backgroundAllocation;
        const quint32 allocation = reuse ? prior->backgroundAllocation : required;
        backgroundOffset = reuse ? prior->backgroundOffset : quint32((image.size() + 15) & ~qsizetype(15));
        backgroundAllocation = allocation;
        if (quint64(backgroundOffset) + allocation > 0x4000000ULL)
            throw Error("Map artwork exceeds the supported ROM size");
        if (qsizetype(backgroundOffset + allocation) > image.size())
            image.resize(qsizetype(backgroundOffset + allocation), char(0xff));
        QByteArray container(qsizetype(allocation), 3);
        put32(container, 0, allocation - 4U);
        put32(container, 4, quint32(map.backgroundBytes().size()));
        container.replace(8, encoded.size(), encoded);
        image.replace(qsizetype(backgroundOffset), qsizetype(allocation), container);
        if (decodeLzss(encoded, map.backgroundBytes().size()) != map.backgroundBytes())
            throw Error("Map artwork compression readback failed");
    }

    const auto roadCatalog = QJsonDocument::fromJson(resource("owners.json")).object();
    const auto originalRoads = QByteArray::fromHex(roadCatalog["originalRoads"].toString().toLatin1());
    if (originalRoads.size() != 80)
        throw Error("Missing original road flag identities");

    constexpr quint32 base = CampaignPlacement::dataRamBase;
    constexpr quint32 roadAddr = base + 128U;
    constexpr quint32 dotAddr = base + 320U;
    constexpr quint32 displayDirAddr = base + 5696U;
    constexpr quint32 displayPtsAddr = base + 6416U;

    QByteArray payload(6416, 0);
    put32(payload, 0, quint32(map.totalRoads()));
    payload.replace(4, 5, map.iconBytes());
    // +12 artworkPtr, +16 nameDirPtr filled below.
    const quint32 bgKey = backgroundOffset - 0x594280U;
    put32(payload, 20, bgKey);
    // +24 travelNext stays 0.
    for (int id = 1; id <= map.totalRoads(); ++id) {
        int flag = id <= 40 ? id : 0;
        const auto ends = map.road(id);
        if (id > 40 && ends.first && ends.second) {
            for (int n = 0; n < 40; ++n) {
                const auto a = u8(originalRoads, n * 2), b = u8(originalRoads, n * 2 + 1);
                if ((ends.first == a && ends.second == b) || (ends.first == b && ends.second == a)) {
                    flag = n + 1;
                    break;
                }
            }
        }
        put8(payload, 28 + id - 1, quint8(newCampaign ? 0 : flag));
    }
    const auto roadBytes = map.roadBytes();
    payload.replace(128, roadBytes.size(), roadBytes);
    const auto dotBytes = map.dotBytes();
    payload.replace(320, dotBytes.size(), dotBytes);

    // Node table at +6096 (40 entries x 8 bytes: s16 x, s16 y, u16 labelId, u16 pad).
    for (int id = 1; id <= CampaignMap::nodeCount; ++id) {
        const QPoint pt = map.position(id);
        const int lbl = map.label(id);
        const int off = 6096 + (id - 1) * 8;
        put16(payload, off, quint16(qint16(pt.x())));
        put16(payload, off + 2, quint16(qint16(pt.y())));
        put16(payload, off + 4, quint16(lbl >= 1 && lbl <= 53 ? lbl : 0));
    }

    quint32 displayCount = 0;
    for (int road = 1; road <= map.totalRoads(); ++road) {
        const auto dots = map.roadDots(road);
        if (dots.size() > 512)
            throw Error("World-map road has too many visible dots");
        for (const auto &point : dots) {
            QByteArray pair(4, 0);
            put16(pair, 0, quint16(point.x()));
            put16(pair, 2, quint16(point.y()));
            payload += pair;
        }
        displayCount += quint32(dots.size());
        put32(payload, 5696 + road * 4, displayCount);
    }
    payload += QByteArray(qsizetype(qMax(displayCount, quint32(96 * 7)) - displayCount) * 4, 0);
    while (payload.size() % 16)
        payload.append(char(0));

    quint32 nameDirectory = 0;
    const auto names = map.relocatedNames();
    if (!names.isEmpty()) {
        const int offset = int(payload.size());
        nameDirectory = base + quint32(offset);
        payload += QByteArray(160, 0);
        for (auto it = names.begin(); it != names.end(); ++it) {
            const quint32 pointer = base + quint32(payload.size());
            put32(payload, offset + (it.key() - 1) * 4, pointer);
            payload += QByteArray(1, char(14)) + it.value().toLatin1() + char(15) + char(0);
        }
        put32(payload, 16, nameDirectory);
        while (payload.size() % 16)
            payload.append(char(0));
    }

    if (artwork) {
        const int artOffset = int(payload.size());
        const quint32 artAddress = base + quint32(artOffset);
        const auto catalog = map.iconCatalog();
        const auto metadata = QJsonDocument(catalog).toJson(QJsonDocument::Compact);
        QByteArray art(96 + metadata.size(), 0);
        art.replace(0, 8, "LCMAPA01");
        put32(art, 8, backgroundOffset);
        put32(art, 12, backgroundAllocation);
        art.replace(16, 32, QByteArray::fromHex(sha256(image.mid(qsizetype(backgroundOffset), qsizetype(backgroundAllocation)))));
        art.replace(52, 40, map.iconAssignments());
        put32(art, 92, quint32(metadata.size()));
        art.replace(96, metadata.size(), metadata);
        while (art.size() % 16)
            art.append(char(0));
        const int records = int(art.size());
        put32(art, 48, artAddress + quint32(records));
        art += QByteArray(CampaignMap::iconCapacity * 12, 0);
        for (int id : map.iconIds()) {
            put32(art, records + id * 12, quint32(map.iconKind(id)));
            for (int state = 1; state <= 2; ++state) {
                put32(art, records + id * 12 + state * 4, artAddress + quint32(art.size()));
                for (int frame = 0; frame < 3; ++frame)
                    art += map.iconFrameBytes(id, state, frame);
            }
        }
        payload += art;
        put32(payload, 12, artAddress);
    }
    while (payload.size() % 16)
        payload.append(char(0));

    if (quint64(base) + quint64(payload.size()) > CampaignPlacement::dataRamLimit)
        throw Error("World-map artwork and connections exceed the map's memory allocation");

    const quint32 totalSize = 80U + quint32(payload.size());
    const bool reuseDesc =
        prior && prior->isWaveA && quint32(payload.size()) <= prior->overlaySize &&
        prior->descriptor >= 0x2800000U &&
        quint64(prior->descriptor) + totalSize <= quint64(image.size());
    quint32 descriptor = reuseDesc
                             ? prior->descriptor
                             : quint32((qMax<qsizetype>(image.size(), 0x2800000) + 15) & ~qsizetype(15));
    if (quint64(descriptor) + totalSize > 0x4000000ULL)
        throw Error("Campaign data would exceed the supported ROM size");
    if (qsizetype(descriptor + totalSize) > image.size())
        image += QByteArray(qsizetype(descriptor + totalSize) - image.size(), char(0xff));

    const int ver = newCampaign ? 7 : 6;
    QByteArray header(80, 0);
    header.replace(0, 8, "LCCAMPD2");
    put32(header, 8, quint32(ver));
    put32(header, 12, descriptor + 80U);
    put32(header, 16, quint32(payload.size()));
    put32(header, 20, quint32(map.totalRoads()));
    put32(header, 24, roadAddr);
    put32(header, 28, dotAddr);
    header.replace(32, 32, QByteArray::fromHex(sha256(payload)));
    put32(header, 64, displayDirAddr);
    put32(header, 68, displayPtsAddr);
    put32(header, 72, displayCount);
    put32(header, 76, nameDirectory);
    image.replace(qsizetype(descriptor), 80, header);
    image.replace(qsizetype(descriptor + 80U), payload.size(), payload);

    return {true, descriptor, descriptor + 80U, quint32(payload.size()), totalSize, ver};
}
} // namespace lordly
