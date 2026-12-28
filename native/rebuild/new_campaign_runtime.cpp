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
CompiledModule buildNewCampaignRuntime(const NewCampaignInput &input,const Compiler &compiler,
    const QString &directory,quint32 address,const std::function<quint32(quint32)> &relocate,quint32 customFlags,
    quint32 itemInventoryRam,int bagCapacity) {
    CompiledModule result;if(input.settings.isEmpty())return result;
    QByteArray data(16*4,0),config;
    for(auto i=input.armies.begin();i!=input.armies.end();++i) {
        put32(data,i.key()*4,address+data.size());data+=i.value();
    }
    while(data.size()%16)data.append(char(0));
    config+="#define LC_SPANS {";int offset=0;
    for(auto [at,size]:NewCampaign::armySpans()) {
        if(offset)config+=',';
        config+="{(u8 *)"+QByteArray::number(relocate(at))+"U,"+QByteArray::number(size)+","+QByteArray::number(offset)+"}";
        offset+=size;
    }
    config+="}\n#define LC_LOCATIONS {";
    for(int id=1;id<=40;++id) {if(id>1)config+=',';config+=input.settings["locations"].toArray().contains(id)?'1':'0';}
    config+="}\n#define LC_START "+QByteArray::number(input.settings["location"].toInt())+
        "\n#define LC_GOTH "+QByteArray::number(input.settings["goth"].toInt())+
        "U\n#define LC_CHAOS "+QByteArray::number(input.settings["chaos"].toInt())+
        "\n";
    const int x=qBound(0,input.location.x()-128,256),y=qBound(0,input.location.y()-96,124);
    config+="#define LC_SCROLL_X "+QByteArray::number(x)+"\n#define LC_SCROLL_Y "+QByteArray::number(y)+
        "\n#define LC_CURSOR_X "+QByteArray::number(input.location.x()-x+32)+
        "\n#define LC_CURSOR_Y "+QByteArray::number(input.location.y()-y+24)+"\n";
    auto headers = gameHeaders({"common/types.h", "game/character_record.h"});
    headers["new_campaign_config.h"] = config;
    auto symbols = QMap<QString, quint32>{
        {"lc_starting_armies", address}, {"lc_expand_saved_name", 0x8017aaf4},
        {"g_player_character_records", relocate(0x80193bc0)}, {"D_801936A8", 0x801936a8},
        {"g_story_flags", 0x80193686}, {"g_road_unlocks", 0x80196a81},
        {"g_location_states", 0x80196a86}, {"g_mission_markers", 0x80196a93},
        {"g_player_goth", 0x80196a6c}, {"g_chaos_frame", 0x801936a9},
        {"g_world_map_selector", 0x80196a9a}, {"D_801936AA", 0x801936aa},
        {"g_event_word", 0x80197b08}, {"g_map_position", 0x80196a9c}};
    if (customFlags) {
        symbols["g_custom_flags"] = customFlags;
        symbols["g_custom_flags_defaults"] = customFlags + 64U;
        headers["new_campaign_config.h"] += "#define LC_CUSTOM_FLAGS 1\n";
    }
    if (itemInventoryRam && bagCapacity > 40) {
        symbols["g_item_inventory_extra"] = itemInventoryRam + 40U * 4U;
        headers["new_campaign_config.h"] +=
            QString("#define LC_EXTRA_BAG_BYTES %1U\n").arg((bagCapacity - 40) * 4).toLatin1();
    }
    result = compiler.compileModule(readBuildFile(":/game/campaign/new-campaign.c"), directory,
                                    "new_campaign", address + data.size(), headers, symbols, true);
    result.address = address;
    result.bytes.prepend(data);
    while (result.bytes.size() % 16) result.bytes.append(char(0));
    return result;
}
}
