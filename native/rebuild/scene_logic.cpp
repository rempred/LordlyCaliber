#include "rebuild/scene_logic.h"
#include "engine/class_data.h"
#include "engine/shiftable_manifest.h"
#include "engine/rom.h"
#include <QByteArray>
#include <QJsonObject>
#include <QSet>
#include <QFile>
#include <QJsonDocument>
static void initSceneLogic(){Q_INIT_RESOURCE(scene_logic_sources);}
namespace lordly {
namespace {
constexpr int originalStart=0x284288,originalSize=8000;
constexpr int spriteSweepCall=0x2a0738;
constexpr quint32 spriteSweepWord=0x0c08c3f5;
QByteArray read(const QString &path){initSceneLogic();QFile f(path);if(!f.open(QIODevice::ReadOnly))throw Error("Missing scene story-logic source");return f.readAll();}
quint32 jumpTarget(const QByteArray &b){return (u32(b,originalStart)&0x3ffffffU)*4U|0x80000000U;}
QByteArray originalOwner(const Rom &rom){
    auto owner=rom.bytes().mid(originalStart,originalSize);
    if((u32(owner,0)>>26)==2U){
        const auto classes=ClassPlacement::read(rom);if(!classes)throw Error("Cutscene dispatcher changed without owned runtime data");
        const auto target=jumpTarget(rom.bytes());
        if(target<classes->layout.indexBase+32||target>=classes->layout.end)throw Error("Unknown cutscene dispatcher target");
        const auto at=classes->dataRomOffset+target-classes->layout.indexBase-32;
        const auto header=rom.bytes().mid(at,32);
        if(header.first(8)!="LCSCLOG1"||u32(header,8)!=1||u32(header,12)>classes->layout.end-target||
           crc32(rom.bytes().mid(at+32,u32(header,12)))!=u32(header,16))throw Error("Damaged cutscene story-logic runtime");
        if(u32(rom.bytes(),spriteSweepCall)!=(0x0c000000U|((u32(header,28)>>2)&0x3ffffffU)))throw Error("Cutscene sprite update hook changed");
        put32(owner,0,u32(header,20));put32(owner,4,u32(header,24));
    }
    const auto config=QJsonDocument::fromJson(read(":/game/director/story-logic.json")).object();
    if(sha256(owner).toUpper()!=config["original"].toObject()["sha256"].toString().toLatin1().toUpper())throw Error("Cutscene dispatcher contains unknown edits");
    return owner;
}
}
bool needsSceneLogic(const Project &p){
    if(!p.scenePrograms())return false;
    for(const auto &id:p.scenePrograms()->scenes())for(const auto &c:p.scenePrograms()->program(id).commands)
        if((c.opcode==0x8e&&QSet<quint32>{0x4c430000U,0x4c500000U,0x4c510000U,0x4c4d0000U,0x4c4e0000U,0x4c540000U}.contains(c.operands[0]&0xffff0000U))||
           (c.opcode==0x8f&&QSet<quint32>{0x4c430000U,0x4c4d0000U}.contains(c.operands[2]&0xffff0000U)))return true;
    return false;
}
bool hasSceneLogicRuntime(const Rom &rom){
    if(rom.revision())return false;
    if(const auto manifest=ShiftableManifest::read(rom); manifest && manifest->sceneLogic.value_or(false))
        return true;
    if((u32(rom.bytes(),originalStart)>>26)!=2U)return false;
    const auto classes=ClassPlacement::read(rom);if(!classes)return false;
    const auto target=jumpTarget(rom.bytes());
    if(target<classes->layout.indexBase+32||target>=classes->layout.end)return false;
    const auto at=classes->dataRomOffset+target-classes->layout.indexBase-32;
    if(rom.bytes().mid(at,8)!="LCSCLOG1")return false;
    originalOwner(rom);return true;
}
}
