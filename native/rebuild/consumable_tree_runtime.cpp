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
ConsumableTreePlacement buildConsumableTrees(const ConsumableTreeInput &input,quint32 address,quint32 offset,const Compiler &compiler,const QString &directory,const std::function<quint32(quint32)> &relocate,quint32 customFlagsRam,int consumableCount,int bagCapacity){
    ConsumableTreePlacement p;p.address=address;p.offset=offset;p.model=input.effects.json();
    const auto capacity=CapacityPlacement::read(input.source);
    const auto sourceRom=capacity?capacity->canonical(input.source):input.source;
    const int headerSize = consumableCount > 45 ? 1056 : 256;
    const int visualSlots = consumableCount > 45 ? 255 : 45;
    auto &data=p.data;data=QByteArray(headerSize,0);data.replace(0,8,"LCITEMD1");
    for(auto it=input.effects.trees().begin();it!=input.effects.trees().end();++it){
        const int id = it.key().toInt();
        if (id < 1 || id >= (consumableCount > 45 ? 255 : 45))
            throw Error("Consumable effect tree ID exceeds its runtime table");
        put32(data,32+id*4,address+data.size());data+=ConsumableTree::compile(it->toArray());
    }
    align(data);const auto json=QJsonDocument(p.model).toJson(QJsonDocument::Compact);put32(data,8,data.size());put32(data,12,json.size());data+=json;align(data);
    const auto params=address+data.size();
    for(const auto &v:ConsumableEffects::definitions()) {const auto d=v.toObject(),m=input.effects.models()[d["key"].toString()].toObject();const int at=data.size();data+=QByteArray(d["kind"]=="magnitude"?2:4,0);put16(data,at,quint16(m[d["kind"]=="magnitude"?"magnitude":"minimum"].toInt()));if(d["kind"]!="magnitude")put16(data,at+2,m["maximum"].toInt()-m["minimum"].toInt()+1);}
    align(data);
    const auto visualIndex = address + data.size(); const auto visualIndexOffset = data.size();
    data += QByteArray(visualSlots * 4, 0); align(data);
    for (auto it = input.effects.visuals().begin(); it != input.effects.visuals().end(); ++it) {
        const int id = it.key().toInt();
        if (id < 1 || id >= visualSlots)
            throw Error("Consumable visual ID exceeds its runtime table");
        const auto visual = ConsumableVisual::fromJson(it->toObject());
        put32(data, visualIndexOffset + id * 4, address + data.size());
        data += visual.pixels; data += visual.palette;
    }
    const auto nativePixels = address + data.size(); data += ConsumableVisual::retailPixels(input.source);
    const auto nativePalettes = address + data.size(); data += ConsumableVisual::retailPalettes(input.source);
    align(data);const auto state=address+data.size();data+=QByteArray(32768,0);
    QMap<QString,QByteArray> headers{{"item-context.h", read("consumables/item-context.h")}};
    for (const auto &hv : ConsumableEffects::runtimeOwner()["headers"].toArray()) {
        const auto h = hv.toObject();
        headers[h["name"].toString()] = read(h["source"].toString());
    }
    headers["game/army_org.h"] = read("accepted/library/include/game/army_org.h");
    headers["game/clock420.h"] = read("accepted/library/include/game/clock420.h");
    QMap<QString,quint32> symbols;const auto base=ConsumableEffects::runtimeOwner()["symbols"].toObject();
    for(auto it=base.begin();it!=base.end();++it)symbols[it.key()]=relocate?relocate(quint32(it->toInteger())):quint32(it->toInteger());
    symbols["g_squad_records"] = relocate ? relocate(0x801971f0) : 0x801971f0;
    symbols["g_legion_records"] = 0x801969b8;
    symbols["g_player_goth"] = 0x80196a6cU;
    symbols["g_chaos_frame"] = 0x801936a9U;
    symbols["g_stage_clock_hour"] = 0x80196a2cU;
    symbols["event_flag_test"] = 0x8016fef4U;
    symbols["event_flag_set"] = 0x8016fe78U;
    symbols["g_equipment_inventory"] = 0x80196b00U;
    symbols["g_item_inventory"] = relocate ? relocate(0x80193ac0U) : 0x80193ac0U;
    symbols["D_8018E6CC"] = relocate ? relocate(0x8018e6ccU) : 0x8018e6ccU;
    symbols["D_8018E6D2"] = relocate ? relocate(0x8018e6d2U) : 0x8018e6d2U;
    symbols["D_80193AC2"] = relocate ? relocate(0x80193ac2U) : 0x80193ac2U;
    symbols["D_80193AC3"] = relocate ? relocate(0x80193ac3U) : 0x80193ac3U;
    symbols["g_class_records"] = relocate ? relocate(0x80187c14U) : 0x80187c14U;
    symbols["inventory_find_equipment_index"] = 0x8016b6fcU;
    symbols["equipment_get_rank"] = 0x8016f614U;
    symbols["g_army_org_workspace"] = 2149149432U;
    symbols["D_8021E3C8"] = 0x8021e3c8;
    symbols["D_8021E3C4"] = 0x8021e3c4;
    symbols["lc_effect_parameters"]=params;symbols["lc_tree_index"]=address+32;symbols["lc_tree_state"]=state;symbols["func_00040FF4"]=0x8016b0f4;
    symbols["lc_item_visual_index"] = visualIndex;
    symbols["lc_item_native_pixels"] = nativePixels;
    symbols["lc_item_native_palettes"] = nativePalettes;
    symbols["D_80214A6C"] = 0x80214a6c;
    symbols["D_80214EAC"] = 0x80214eac;
    symbols["osWritebackDCache"] = 0x80090140;
    symbols["item_get_name"] = symbols["func_000453e0"] = 0x8016f4e0;
    symbols["item_get_target_mode"] = symbols["func_00045440"] = 0x8016f540;
    auto source=read("consumables/effects.c");source.replace("func_00041098(","lc_base_effect(");
    const auto native=compiler.compileModule(source,directory,"item_tree_base",address+data.size(),headers,symbols,true);data+=native.bytes;align(data);symbols["lc_base_effect"]=native.entries.value("lc_base_effect");
    const QByteArray treeSource =
        QString("#define LC_CUSTOM_STORY_FLAGS_ADDR 0x%1U\n#define LC_CONSUMABLE_COUNT %2\n#define LC_BAG_CAPACITY %3\n")
            .arg(customFlagsRam, 0, 16)
            .arg(consumableCount)
            .arg(bagCapacity)
            .toLatin1() +
        read("consumables/tree.c");
    const auto runtime=compiler.compileModule(treeSource,directory,"item_tree_execute",address+data.size(),headers,symbols,true);data+=runtime.bytes;align(data);
    for(auto it=runtime.entries.begin();it!=runtime.entries.end();++it)symbols[it.key()]=it.value();
    p.treeHasEntry = symbols.value("lc_tree_has");
    put32(data, 24, symbols.value("lc_item_visual_select"));
    put32(data, 28, visualIndex);
    struct Hook{quint32 at,size,target;};QVector<Hook> hooks{{0x41098,1380,symbols["lc_tree_effect"]}};
    const auto owners=QJsonDocument::fromJson(read("consumables/tree-owners.json")).object()["owners"].toArray();
    for(const auto &v:owners){
        const auto owner=v.toObject();auto bindings=symbols;const auto original=owner["bindings"].toObject();
        for(auto it=original.begin();it!=original.end();++it)if(!bindings.contains(it.key()))bindings[it.key()]=relocate?relocate(quint32(it->toInteger())):quint32(it->toInteger());
        QMap<QString,QByteArray> inc=headers;
        for(const auto &h:owner["headers"].toArray()){const auto hdr=h.toObject();auto name=hdr["path"].toString();if(name.startsWith("include/"))name.remove(0,8);auto file=hdr["file"].toString();if(file.startsWith("game/"))file.remove(0,5);const auto content=read(file);if(sha256(content).toLower()!=hdr["sha256"].toString().toLatin1().toLower())throw Error("Accepted item header changed");inc[name]=content;}
        auto text=read(owner["source"].toString());if(sha256(text)!=owner["sourceSha256"].toString().toLatin1())throw Error("Item tree source changed without regeneration");
        if (consumableCount > 45 &&
            owner["name"].toString().compare("func_001A9290", Qt::CaseInsensitive) == 0) {
            const QByteArray oldGuard = "if (*item >= 24) {";
            if (!text.contains(oldGuard))
                throw Error("Unexpected func_001a9290 consumable guard");
            text.replace(oldGuard,
                         "if (*item >= 24 && !(*item >= 45 && lc_tree_has(*item) && "
                         "(item_get_target_mode(*item) == 1 || item_get_target_mode(*item) == 2))) {");
        }
        const auto part=owner["parts"].toArray()[0].toObject();const auto at=quint32(part["start"].toInteger()),size=quint32(part["size"].toInteger());
        for (const auto &pv : owner["parts"].toArray()) {
            const auto region = pv.toObject();
            const auto bytes = sourceRom.bytes().mid(region["start"].toInteger(), region["size"].toInt());
            if (sha256(bytes).toLower() != region["sha256"].toString().toLatin1().toLower())
                throw Error("An item owner or its table has unrecognized changes");
        }
        const auto code=compiler.compileModule(text,directory,owner["name"].toString()+"_item_tree",address+data.size(),inc,bindings,true);data+=code.bytes;align(data);
        const auto entry=code.entries.value(owner["name"].toString());if(!entry)throw Error("Missing compiled item menu entry");hooks.append({at,size,entry});
    }
    p.directory=data.size();p.count=hooks.size();put32(data,16,p.directory);put32(data,20,p.count);
    for(const auto &h:hooks){const auto at=data.size();data+=QByteArray(28,0);put32(data,at,h.at);put32(data,at+4,h.size);put32(data,at+8,h.target);data.replace(at+12,8,sourceRom.bytes().mid(h.at,8));put32(data,at+20,crc32(sourceRom.bytes().mid(h.at,h.size)));p.hookTargets.insert(h.at,h.target);}
    align(data);p.size=data.size();if(p.size>0x60000||quint64(address)+p.size>0x80400000)throw Error("Item effect trees exceed their allocated memory");return p;
}
QByteArray installConsumableTrees(const QByteArray &source,const ConsumableTreePlacement &p){
    auto image=source;const auto old=image.mid(p.descriptorOffset,p.descriptorSize);
    const auto rom=Rom::fromBytes(source);const auto capacity=CapacityPlacement::read(rom);const auto canonical=capacity?capacity->canonical(rom).bytes():source;
    if(old!=QByteArray(p.descriptorSize,char(-1)))throw Error("Item tree descriptor overlaps unrelated data");
    for(quint32 i=0;i<p.count;i++) {const auto row=p.directory+i*28,at=u32(p.data,row),extent=u32(p.data,row+4),target=u32(p.data,row+8);if(crc32(canonical.mid(at,extent))!=u32(p.data,row+20))throw Error("Another exporter changed an item tree owner");put32(image,at,0x08000000U|((target>>2)&0x3ffffff));put32(image,at+4,0);}
    const auto d=p.descriptor();image.replace(p.descriptorOffset,d.size(),d);return image;
}
}
