#include "rebuild/consumable_tree_runtime.h"
#include "engine/consumable_tree.h"
#include "engine/consumable_visual.h"
#include "engine/resource.h"
#include "engine/capacity_placement.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
namespace lordly {
namespace {
QByteArray read(const QString &name){QFile f(":/game/"+name);if(!f.open(QIODevice::ReadOnly))throw Error("Missing item tree source: "+name);return f.readAll();}
void align(QByteArray &b){while(b.size()%16)b.append(char(0));}
}
QByteArray ConsumableTreeInput::buildRomTail(const Rom &source) {
    QByteArray tail;
    if (effects.hasVisuals()) {
        tail = ConsumableVisual::retailPixels(source) + ConsumableVisual::retailPalettes(source);
        QHash<QByteArray, quint32> offsets;
        for (auto it = effects.visuals().begin(); it != effects.visuals().end(); ++it) {
            const auto visual = ConsumableVisual::fromJson(it->toObject());
            const auto record = visual.pixels + visual.palette;
            if (!offsets.contains(record)) {
                offsets.insert(record, quint32(tail.size()));
                tail += record;
            }
            visualOffsets.insert(it.key().toInt(), offsets.value(record));
        }
    }
    jsonOffsetInTail = quint32(tail.size());
    const auto json = QJsonDocument(effects.json()).toJson(QJsonDocument::Compact);
    jsonLength = quint32(json.size());
    tail += json;
    align(tail);
    romTailSize = quint32(tail.size());
    romTailCrc = crc32(tail);
    return tail;
}

ConsumableTreePlacement buildConsumableTrees(const ConsumableTreeInput &input,quint32 address,quint32 offset,const Compiler &compiler,const QString &directory,const std::function<quint32(quint32)> &relocate,quint32 customFlagsRam,int consumableCount,int bagCapacity,quint32 nativeServicesRam,int equipmentInventoryCapacity){
    if (!nativeServicesRam)
        throw Error("Consumable trees require the LC05CLAS native service table");
    ConsumableTreePlacement p;p.address=address;p.offset=offset;p.model=input.effects.json();
    p.romTailOffset = input.romTailOffset;
    p.romTailSize = input.romTailSize;
    p.romTailCrc = input.romTailCrc;
    p.jsonOffsetInTail = input.jsonOffsetInTail;
    p.jsonLength = input.jsonLength;
    const int headerSize = consumableCount > 45 ? 1056 : 256;
    const int visualSlots = consumableCount > 45 ? 255 : 45;
    auto &data=p.data;data=QByteArray(headerSize,0);data.replace(0,8,"LCITEMD1");
    for(auto it=input.effects.trees().begin();it!=input.effects.trees().end();++it){
        const int id = it.key().toInt();
        if (id < 1 || id >= (consumableCount > 45 ? 255 : 45))
            throw Error("Consumable effect tree ID exceeds its runtime table");
        put32(data,32+id*4,address+data.size());data+=ConsumableTree::compile(it->toArray());
    }
    align(data);
    const auto params=address+data.size();
    for(const auto &v:ConsumableEffects::definitions()) {const auto d=v.toObject(),m=input.effects.models()[d["key"].toString()].toObject();const int at=data.size();data+=QByteArray(d["kind"]=="magnitude"?2:4,0);put16(data,at,quint16(m[d["kind"]=="magnitude"?"magnitude":"minimum"].toInt()));if(d["kind"]!="magnitude")put16(data,at+2,m["maximum"].toInt()-m["minimum"].toInt()+1);}
    align(data);
    const auto visualIndex = address + data.size(); const auto visualIndexOffset = data.size();
    data += QByteArray(visualSlots * 4, 0); align(data);
    for (auto it = input.visualOffsets.cbegin(); it != input.visualOffsets.cend(); ++it) {
        if (it.key() < 1 || it.key() >= visualSlots)
            throw Error("Consumable visual ID exceeds its runtime table");
        put32(data, visualIndexOffset + it.key() * 4, p.romTailOffset + it.value());
    }
    const auto state = address + data.size();
    data += QByteArray(ConsumableTreePlacement::stateBytes, 0);
    QMap<QString,QByteArray> headers{{"item-context.h", read("consumables/item-context.h")}};
    for (const auto &hv : ConsumableEffects::runtimeOwner()["headers"].toArray()) {
        const auto h = hv.toObject();
        headers[h["name"].toString()] = read(h["source"].toString());
    }
    headers["game/army_org.h"] = read("accepted/library/include/game/army_org.h");
    headers["game/clock420.h"] = read("accepted/library/include/game/clock420.h");
    headers["native-services.h"] = read("classes/native-services.h");
    QMap<QString,quint32> symbols;const auto base=ConsumableEffects::runtimeOwner()["symbols"].toObject();
    for(auto it=base.begin();it!=base.end();++it) {
        if (it.key() == "character_apply_level_up") continue;
        symbols[it.key()]=relocate?relocate(quint32(it->toInteger())):quint32(it->toInteger());
    }
    symbols["g_squad_records"] = relocate ? relocate(0x801971f0) : 0x801971f0;
    symbols["g_legion_records"] = 0x801969b8;
    symbols["g_player_goth"] = 0x80196a6cU;
    symbols["g_chaos_frame"] = 0x801936a9U;
    symbols["g_stage_clock_hour"] = 0x80196a2cU;
    symbols["g_equipment_inventory"] = relocate ? relocate(0x80196b00U) : 0x80196b00U;
    symbols["g_item_inventory"] = relocate ? relocate(0x80193ac0U) : 0x80193ac0U;
    symbols["D_8018E6CC"] = relocate ? relocate(0x8018e6ccU) : 0x8018e6ccU;
    symbols["D_8018E6D2"] = relocate ? relocate(0x8018e6d2U) : 0x8018e6d2U;
    symbols["D_80193AC2"] = relocate ? relocate(0x80193ac2U) : 0x80193ac2U;
    symbols["D_80193AC3"] = relocate ? relocate(0x80193ac3U) : 0x80193ac3U;
    symbols["g_class_records"] = relocate ? relocate(0x80187c14U) : 0x80187c14U;
    symbols["g_army_org_workspace"] = 2149149432U;
    symbols["lc_effect_parameters"]=params;symbols["lc_tree_index"]=address+32;symbols["lc_tree_state"]=state;
    symbols["lc_item_visual_index"] = visualIndex;
    symbols["lc_item_native_pixels"] = p.romTailOffset;
    symbols["lc_item_native_palettes"] = p.romTailOffset + 2048;
    symbols["func_0002de50"] = 0x8009da50;
    symbols["osWritebackDCache"] = 0x80090140;
    symbols["lc_native_services"] = nativeServicesRam;
    // Wave A owns func_00041098 and all 5 Army/Scenario menu hooks directly in shiftable C,
    // reclaiming ~19 KiB of permanent 4 MiB RAM from LCITEMD1. Only bytecode trees, visual offsets,
    // scratch state, effect parameters, and the compact tree.c evaluator live in LC05CLAS.
    const QByteArray treeSource =
        QString("#define LC_TREE_WAVE_A 1\n#define LC_CUSTOM_STORY_FLAGS_ADDR 0x%1U\n#define LC_CONSUMABLE_COUNT %2\n#define LC_BAG_CAPACITY %3\n#define LC_EQUIP_INV_CAPACITY %4\n")
            .arg(customFlagsRam, 0, 16)
            .arg(consumableCount)
            .arg(bagCapacity)
            .arg(std::clamp(equipmentInventoryCapacity, 278, 510))
            .toLatin1() +
        read("consumables/tree.c");
    const auto runtime=compiler.compileModule(treeSource,directory,"item_tree_execute",address+data.size(),headers,symbols,true);data+=runtime.bytes;align(data);
    for(auto it=runtime.entries.begin();it!=runtime.entries.end();++it)symbols[it.key()]=it.value();
    p.treeHasEntry = symbols.value("lc_tree_has");
    p.treeContextEntry = symbols.value("lc_tree_context");
    p.treeAllowedEntry = symbols.value("lc_tree_allowed");
    p.treeBeginEntry = symbols.value("lc_tree_begin");
    p.treePrepareEntry = symbols.value("lc_tree_prepare");
    p.treeEffectEntry = symbols.value("lc_tree_effect");
    p.treeDisplayKindEntry = symbols.value("lc_tree_display_kind");
    p.fixedHealEntry = symbols.value("lc_fixed_heal");
    p.visualSelectEntry = symbols.value("lc_item_visual_select");
    p.effectParamsAddress = params;
    if (!p.treeHasEntry || !p.treeContextEntry || !p.treeAllowedEntry ||
        !p.treeBeginEntry || !p.treePrepareEntry || !p.treeEffectEntry || !p.treeDisplayKindEntry ||
        !p.fixedHealEntry || !p.visualSelectEntry)
        throw Error("Missing compiled item tree evaluator entry point");
    put32(data, 16, 0U);
    put32(data, 20, 0U);
    put32(data, 24, p.visualSelectEntry);
    put32(data, 28, visualIndex);
    p.directory = 0;
    p.count = 0;
    align(data);p.size=data.size();if(p.size>0x60000||quint64(address)+p.size>0x80800000ULL)throw Error("Item effect trees exceed their allocated memory");return p;
}
QByteArray installConsumableTrees(const QByteArray &source,const ConsumableTreePlacement &p){
    auto image=source;const auto old=image.mid(p.descriptorOffset,p.descriptorSize);
    if(old!=QByteArray(p.descriptorSize,char(-1)))throw Error("Item tree descriptor overlaps unrelated data");
    if (p.count > 0) {
        const auto rom=Rom::fromBytes(source);const auto capacity=CapacityPlacement::read(rom);const auto canonical=capacity?capacity->canonical(rom).bytes():source;
        for(quint32 i=0;i<p.count;i++) {const auto row=p.directory+i*28,at=u32(p.data,row),extent=u32(p.data,row+4),target=u32(p.data,row+8);if(crc32(canonical.mid(at,extent))!=u32(p.data,row+20))throw Error("Another exporter changed an item tree owner");put32(image,at,0x08000000U|((target>>2)&0x3ffffff));put32(image,at+4,0);}
    }
    const auto d=p.descriptor();image.replace(p.descriptorOffset,d.size(),d);return image;
}
}
