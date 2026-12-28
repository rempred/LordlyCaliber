#include "rebuild/new_campaign_runtime.h"
#include "engine/new_campaign.h"
#include "engine/rom.h"
#include "rebuild/elf_linker.h"
#include "rebuild/tu_patch_compiler.h"
#include <QByteArray>
#include <QJsonArray>
namespace lordly {
NewCampaignInput prepareNewCampaign(const Project &project) {
    NewCampaignInput result;
    if(!project.sceneEvents())return result;
    result.settings=NewCampaign::settings(*project.sceneEvents());
    NewCampaign::validate(result.settings);
    if(result.settings.isEmpty())return result;
    const auto map=project.campaignMap()?*project.campaignMap():CampaignMap(project.rom());
    result.location=map.position(result.settings.value("location").toInt());
    for(const auto &v:result.settings.value("armies").toArray()) {
        const int id=v.toObject().value("id").toInt();
        result.armies[id]=NewCampaign::armyMemory(project,NewCampaign::armyBytes(result.settings,id));
    }
    return result;
}
QVector<quint32> newCampaignArmyRelativeOffsets(const NewCampaignInput &input) {
    QVector<quint32> rel(16, 0U);
    if (input.settings.isEmpty())
        return rel;
    quint32 cursor = 96U; // 32-byte LCNCAMP1 header + 16 * 4-byte ROM offset table
    for (auto i = input.armies.cbegin(); i != input.armies.cend(); ++i) {
        if (i.key() < 0 || i.key() >= 16)
            throw Error("Starting army ID out of range");
        rel[i.key()] = cursor;
        cursor += (quint32(i.value().size()) + 15U) & ~15U;
    }
    return rel;
}
void writeNewCampaignData(QByteArray &image, const NewCampaignInput &input,
                          quint32 *romOffsetOut, quint32 *romSizeOut) {
    if (romOffsetOut) *romOffsetOut = 0U;
    if (romSizeOut) *romSizeOut = 0U;
    if (input.settings.isEmpty())
        return;
    while (image.size() < 0x2800000)
        image.append(char(-1));
    while (image.size() % 16)
        image.append(char(-1));
    const quint32 baseRom = quint32(image.size());
    const auto rel = newCampaignArmyRelativeOffsets(input);
    QByteArray table(64, 0);
    QByteArray blobs;
    quint32 blobBytes = 0U;
    for (auto i = input.armies.cbegin(); i != input.armies.cend(); ++i) {
        const quint32 padded = (quint32(i.value().size()) + 15U) & ~15U;
        if (!blobBytes)
            blobBytes = padded;
        else if (blobBytes != padded)
            throw Error("Starting army blobs have inconsistent sizes");
        put32(table, i.key() * 4, baseRom + rel[i.key()]);
        blobs += i.value();
        if (padded > quint32(i.value().size()))
            blobs += QByteArray(qsizetype(padded - quint32(i.value().size())), char(0));
    }
    QByteArray payload = table + blobs;
    QByteArray header(32, 0);
    header.replace(0, 8, "LCNCAMP1");
    put32(header, 8, 1U);
    put32(header, 12, blobBytes);
    put32(header, 16, crc32(payload));
    const quint32 totalSize = quint32(header.size() + payload.size());
    if (quint64(baseRom) + totalSize > 0x04000000ULL)
        throw Error("Starting army ROM table exceeds 64 MiB cartridge ceiling");
    image += header;
    image += payload;
    if (romOffsetOut) *romOffsetOut = baseRom;
    if (romSizeOut) *romSizeOut = totalSize;
}
}
