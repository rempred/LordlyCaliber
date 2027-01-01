#include "engine/consumable_tree_runtime.h"
#include "engine/class_data.h"
#include "engine/promotion.h"
#include "engine/capacity_placement.h"
#include "engine/shiftable_manifest.h"
#include "engine/consumable_tree.h"
#include "engine/consumable_visual.h"
#include <QJsonArray>
#include <QJsonDocument>
namespace lordly {
QByteArray ConsumableTreePlacement::descriptor() const {
    QByteArray h(descriptorSize,0);h.replace(0,8,"LCITEMT1");put32(h,8,version);put32(h,12,offset);put32(h,16,address);put32(h,20,size);put32(h,24,crc32(data));
    if (version == 3) {
        put32(h, 28, romTailOffset);
        put32(h, 32, romTailSize);
        put32(h, 36, romTailCrc);
        put32(h, 40, jsonOffsetInTail);
        put32(h, 44, jsonLength);
    }
    put32(h,60,crc32(h.first(60)));return h;
}
std::optional<ConsumableTreePlacement> ConsumableTreePlacement::read(const Rom &rom){
    const auto h=rom.bytes().mid(descriptorOffset,descriptorSize);
    if(!h.startsWith("LCITEMT1"))return {};
    const quint32 ver = h.size() == 64 ? u32(h, 8) : 0U;
    if(h.size()!=64||(ver<1||ver>3)||u32(h,60)!=crc32(h.first(60)))throw Error("Damaged item-effect tree descriptor");
    ConsumableTreePlacement p;p.version=ver;p.offset=u32(h,12);p.address=u32(h,16);p.size=u32(h,20);
    const auto classes=ClassPlacement::read(rom);
    if(!classes||p.offset<0x2800000||p.size<256||p.size>0x60000||p.address<classes->layout.indexBase||quint64(p.address)+p.size>classes->layout.end||p.offset!=classes->dataRomOffset+p.address-classes->layout.indexBase||quint64(p.offset)+p.size>quint64(rom.bytes().size()))throw Error("Item-effect trees are outside their allocated data");
    p.data=rom.bytes().mid(p.offset,p.size);
    if(crc32(p.data)!=u32(h,24)||!p.data.startsWith("LCITEMD1"))throw Error("Damaged item-effect tree runtime");
    const auto json=u32(p.data,8),length=u32(p.data,12);p.directory=u32(p.data,16);p.count=u32(p.data,20);
    p.visualSelectEntry = u32(p.data, 24);
    QByteArray model;
    if (ver == 3) {
        p.romTailOffset = u32(h, 28);
        p.romTailSize = u32(h, 32);
        p.romTailCrc = u32(h, 36);
        p.jsonOffsetInTail = u32(h, 40);
        p.jsonLength = u32(h, 44);
        if (json || length || p.count || p.directory || p.romTailOffset < 0x2800000 ||
            ((p.romTailOffset | p.romTailSize | p.jsonOffsetInTail) & 15) ||
            quint64(p.romTailOffset) + p.romTailSize > quint64(rom.bytes().size()) ||
            quint64(p.jsonOffsetInTail) + p.jsonLength > p.romTailSize ||
            crc32(rom.bytes().mid(p.romTailOffset, p.romTailSize)) != p.romTailCrc)
            throw Error("Invalid item-effect ROM tail");
        model = rom.bytes().mid(p.romTailOffset + p.jsonOffsetInTail, p.jsonLength);
    } else {
        if (json < 256 || quint64(json) + length > p.size ||
            (ver == 2 && (p.count || p.directory)) ||
            (ver == 1 && (p.count != 6 || p.directory < 256 || quint64(p.directory) + p.count * 28 > p.size)))
            throw Error("Invalid item-effect tree directory");
        model = p.data.mid(json, length);
    }
    QJsonParseError error;
    p.model = QJsonDocument::fromJson(model, &error).object();
    if (error.error != QJsonParseError::NoError || p.model.isEmpty())
        throw Error("Invalid item-effect tree model");
    const auto trees = p.model.value("trees").toObject();
    const int entries = classes->layout.consumableCount > 45 ? 255 : 45;
    const auto visuals = p.model.value("visuals").toObject();
    const auto index = u32(p.data, 28) - p.address;
    if (ver == 3 && (index < 32U + entries * 4 || quint64(index) + entries * 4 > p.size ||
                     (index & 15) || (visuals.isEmpty() ? p.jsonOffsetInTail != 0 : p.jsonOffsetInTail < 2176)))
        throw Error("Invalid item visual index");
    for (int id = 0; id < entries; ++id) {
        const auto key = QString::number(id);
        const auto ptr = u32(p.data, 32 + id * 4);
        if (ptr || trees.contains(key)) {
            const auto program = ConsumableTree::compile(trees.value(key).toArray());
            if (!trees.contains(key) || ptr < p.address + 256 ||
                quint64(ptr - p.address) + program.size() > (ver == 3 ? index : json) ||
                p.data.mid(ptr - p.address, program.size()) != program)
                throw Error("Item effect bytecode differs from its model");
        }
        if (ver != 3) continue;
        const auto at = u32(p.data, index + id * 4);
        if (!at && !visuals.contains(key)) continue;
        if (!visuals.contains(key) || at < p.romTailOffset + 2176 || (at & 15) ||
            quint64(at) + 2080 > p.romTailOffset + p.jsonOffsetInTail)
            throw Error("Item visual lies outside the visual data");
        const auto visual = ConsumableVisual::fromJson(visuals.value(key).toObject());
        if (rom.bytes().mid(at, 2080) != visual.pixels + visual.palette)
            throw Error("Item visual differs from its model");
    }
    if (ver == 1) {
        for(quint32 i=0;i<p.count;++i){const auto row=p.directory+i*28;p.hookTargets.insert(u32(p.data,row),u32(p.data,row+8));}
        p.remove(rom);
    }
    return p;
}
QByteArray ConsumableTreePlacement::remove(const Rom &rom) const{
    auto image=rom.bytes();
    if ((version == 2 || version == 3) && count == 0) {
        image.replace(descriptorOffset, descriptorSize, QByteArray(descriptorSize, char(-1)));
        return image;
    }
    const auto manifest=ShiftableManifest::read(rom);
    if(manifest) ShiftableManifest::restoreShiftedWrites(image,*manifest);
    auto inShifted=[&](quint32 at){
        if(!manifest)return false;
        for(const auto &[off,sz]:manifest->shiftedWriteSpans)
            if(at>=off && at<off+sz) return true;
        return false;
    };
    const quint32 expected[]={0x41098,0xc4650,0xc9850,0x1ad8cc,0x1ad0e4,0x1a9290};
    for(quint32 i=0;i<count;i++){
        const auto row=directory+i*28,at=u32(data,row),extent=u32(data,row+4),target=u32(data,row+8);
        const bool shiftedHook=inShifted(at);
        if(at!=expected[i]||extent<8||quint64(at)+extent>quint64(image.size())||target<address||target>=address+size||target%4||(!shiftedHook && (u32(image,at)!=(0x08000000U|((target>>2)&0x3ffffff))||u32(image,at+4))))throw Error("Item-effect entry changed outside its runtime");
        image.replace(at,8,data.mid(row+12,8));
    }
    const auto restored=Rom::fromBytes(image);const auto capacity=CapacityPlacement::read(restored);
    const auto canonical=capacity?capacity->canonical(restored).bytes():image;
    for(quint32 i=0;i<count;i++){const auto row=directory+i*28;if(crc32(canonical.mid(u32(data,row),u32(data,row+4)))!=u32(data,row+20))throw Error("An item-effect owner changed outside its runtime");}
    image.replace(descriptorOffset,descriptorSize,QByteArray(descriptorSize,char(-1)));return image;
}
}
