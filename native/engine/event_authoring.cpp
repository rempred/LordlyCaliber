#include "engine/event_authoring.h"
#include "engine/event_script.h"
#include "engine/scene_events.h"
#include "engine/scenario_resources.h"
#include <QSet>
#include <algorithm>
#include <functional>
namespace lordly {
namespace {
int number(const QJsonObject &o,const QString &key,int low,int high,int fallback=0) {
    const auto v=o.value(key);const int n=v.isUndefined()?fallback:v.toInt(low-1);
    if((!v.isUndefined()&&(!v.isDouble()||v.toDouble()!=n))||n<low||n>high)
        throw Error("Invalid event value: "+key);
    return n;
}
void word(QByteArray &b,int op,int arg=0){b+=char(op);b+=char(arg);}
void load(QByteArray &b,int reg,int value){word(b,0x68+reg,value&255);word(b,0x88+reg,(value>>8)&255);}
int jump(QByteArray &b){const int at=b.size();word(b,0x68);word(b,2);return at;}
void link(QByteArray &b,int at,int target){
    if(target<0||target>65534||target%2)throw Error("Event jump exceeds its native pointer range");
    const auto delta=quint16((target-at-4)/2);b[at+1]=char(delta);b[at+3]=char(delta>>8);
}
int shortBranch(QByteArray &b,int op){const int at=b.size();word(b,op,0);return at;}
void patchShort(QByteArray &b,int at,int target){
    const int delta=(target-at-2)/2;
    if(delta<-128||delta>127)throw Error("Internal event branch exceeds short range");
    b[at+1]=char(qint8(delta));
}
bool boolOrInt(const QJsonObject &o,const QString &key,int def){
    const auto v=o.value(key);
    if(v.isUndefined())return def!=0;
    if(v.isBool())return v.toBool();
    return number(o,key,0,1,def)!=0;
}
void emitFindArmyCharacter(QByteArray &b,int character,bool opposing,bool requireAlive,
                           QVector<int> &notFoundBranches){
    // Searches slots 0..99 in R2. On match leaves slot in R2 and falls through;
    // on miss jumps to all patched notFoundBranches.
    const int identityBase=opposing?0x40:0x18;
    const int hpBase=opposing?0x38:0x10;
    const int statusBase=opposing?0x50:0x28;
    load(b,2,0);
    load(b,3,100);
    const int loopTop=b.size();
    notFoundBranches<<shortBranch(b,0xeb); // R2 >= R3 (100) -> not found
    word(b,0x60,identityBase|2);           // R0 = primary identity(R2)
    load(b,1,character);
    const int mismatch=shortBranch(b,0xb1); // R0 != R1 -> next slot
    QVector<int> aliveFails;
    if(requireAlive){
        word(b,0x60,hpBase|2);             // R0 = HP(R2)
        aliveFails<<shortBranch(b,0xac);   // R0 == 0 -> next slot
        word(b,0x60,statusBase|2);         // R0 = status(R2)
        word(b,0x98,4);                    // R0 &= 4 (Petrification)
        aliveFails<<shortBranch(b,0xbc);   // R0 != 0 -> next slot
    }
    const int foundSkip=shortBranch(b,0x01);
    const int nextSlot=b.size();
    patchShort(b,mismatch,nextSlot);
    for(int at:aliveFails)patchShort(b,at,nextSlot);
    word(b,0x9a,0x41);                     // R2 += 1
    const int loopBack=shortBranch(b,0x01);
    patchShort(b,loopBack,loopTop);
    patchShort(b,foundSkip,b.size());
}
struct Compiler {
    QByteArray bytes;int count=0,group=0;
    int wanted=-1;QVector<int> selected;
    QMap<QVector<int>, int> *sceneRequests = nullptr;
    QMap<QVector<int>, int> *stepOffsets = nullptr;
    const QByteArray *enemies = nullptr;
    void locate(int start,const QVector<int> &path) {
        if (stepOffsets) stepOffsets->insert(path, start);
        if (wanted >= start && wanted < bytes.size() && path.size() > selected.size()) selected = path;
    }
    void budget(int depth){if(depth>16||++count>1024)throw Error("An event supports 1,024 steps and 16 nesting levels");}
    // Each predicate uses a short branch over a long jump. Tree size cannot
    // silently overflow an eight-bit conditional displacement.
    QPair<QVector<int>,QVector<int>> condition(const QJsonObject &c,int depth,const QVector<int> &path) {
        const int start=bytes.size();
        budget(depth);const auto type=c["type"].toString();
        if(type=="all"||type=="any") {
            const auto children=c["conditions"].toArray();if(children.isEmpty()||!c["conditions"].isArray())throw Error("Add a condition to AND / OR");
            QPair<QVector<int>,QVector<int>> out;
            for(int child=0;child<children.size();++child){const auto v=children[child];if(!v.isObject())throw Error("Invalid condition");
                auto next=condition(v.toObject(),depth+1,wanted<0&&!stepOffsets?path:path+QVector<int>{child});
                if(type=="all"){out.first+=next.first;out.second+=next.second;
                    if(child+1<children.size()){for(int at:out.first)link(bytes,at,bytes.size());out.first.clear();}}
                else {out.first+=next.first;out.second+=next.second;
                    if(child+1<children.size()){for(int at:out.second)link(bytes,at,bytes.size());out.second.clear();}}
            }return out;
        }
        if(type=="not") {if(!c["condition"].isObject())throw Error("NOT needs a condition");auto out=condition(c["condition"].toObject(),depth+1,wanted<0&&!stepOffsets?path:path+QVector<int>{0});return {out.second,out.first};}
        int relation=number(c,"comparison",10,15,10);
        if((type=="squad"&&(group!=3&&group!=4))||(type=="town"&&(group!=1&&group!=2))||
           ((type=="squadState"||type=="visitingLeaderReady")&&(group<1||group>3))||
           (type=="targetLeaderDefeated"&&group!=4))
            throw Error("This condition does not match the selected WHEN trigger");
        if(type=="flag") {load(bytes,2,number(c,"flag",0,767));word(bytes,0x61,0x62);load(bytes,2,number(c,"value",0,1));}
        else if(type=="chaos") {word(bytes,0x61,0xff);load(bytes,2,number(c,"value",0,100,50));}
        else if(type=="answer") {load(bytes,2,3);word(bytes,0x61,0x92);load(bytes,2,number(c,"value",0,255,255));}
        else if(type=="squad"||type=="town") {
            const QString valKey = (type == "town" && !c.contains("value") && c.contains("town"))
                                       ? QString("town")
                                   : (type == "squad" && !c.contains("value") && c.contains("squad"))
                                       ? QString("squad")
                                       : QString("value");
            if (!c.contains(valKey))
                throw Error(QString("Condition \"%1\" requires integer field \"value\" (%2..255)")
                                .arg(type)
                                .arg(type == "town" ? 1 : 0));
            word(bytes,0x61,type=="town"?0xf8:0xfd);
            load(bytes,2,number(c,valKey,type=="town"?1:0,255));
        }
        else if(type=="squadState") {word(bytes,0x67,0xfe);word(bytes,0x61,0x6f);load(bytes,2,129);word(bytes,0x91,2);load(bytes,2,number(c,"value",0,129,1));
            if(c["value"].toInt(1)!=0&&c["value"].toInt(1)!=1&&c["value"].toInt(1)!=128&&c["value"].toInt(1)!=129)throw Error("Unknown squad state");
            if(relation!=10&&relation!=11)throw Error("Choose is / is not for a squad state");}
        else if(type=="visitingLeaderReady") {
            const int want=boolOrInt(c,"value",1)?1:0;
            if(relation!=10&&relation!=11)throw Error("Choose is / is not for visitingLeaderReady");
            // Retail Group 1 / Group 3 idiom: contacting squad (0xFE) is present & friendly
            // (flags & 0x81 == 1) and its slot-0 leader is non-empty, HP > 0, and not Petrified.
            QVector<int> fails;
            word(bytes,0x67,0xfe);             // R7 = contacting squad (0xFE)
            word(bytes,0x60,0x6f);             // R0 = saved squad flags[R7]
            word(bytes,0x6a,0x81);             // R2 = 0x81 (present | hostile)
            word(bytes,0x90,0x02);             // R0 &= R2
            word(bytes,0x6a,0x01);             // R2 = 1 (present & friendly)
            fails<<shortBranch(bytes,0xb2);    // R0 != R2 -> fail
            word(bytes,0x6a,0x00);             // R2 = 0 (leader slot)
            word(bytes,0x66,0x0a);             // R6 = squadMember(R7, R2)
            word(bytes,0x60,0x06);             // R0 = lowByte(R6)
            fails<<shortBranch(bytes,0xac);    // R0 == 0 (empty) -> fail
            word(bytes,0x6b,0x1e);             // R3 = 30
            word(bytes,0x60,0x07);             // R0 = lowByte(R7)
            const int oppArm=shortBranch(bytes,0xe3); // R0 >= 30 -> opposing roster
            word(bytes,0x60,0x16);             // R0 = player HP[R6]
            fails<<shortBranch(bytes,0xac);    // R0 == 0 -> fail
            word(bytes,0x60,0x2e);             // R0 = player status[R6]
            word(bytes,0x98,0x04);             // R0 &= 4 (Petrification)
            fails<<shortBranch(bytes,0xbc);    // R0 != 0 -> fail
            const int playerOk=shortBranch(bytes,0x01);
            patchShort(bytes,oppArm,bytes.size());
            word(bytes,0x60,0x3e);             // R0 = opposing HP[R6]
            fails<<shortBranch(bytes,0xac);    // R0 == 0 -> fail
            word(bytes,0x60,0x56);             // R0 = opposing status[R6]
            word(bytes,0x98,0x04);             // R0 &= 4 (Petrification)
            fails<<shortBranch(bytes,0xbc);    // R0 != 0 -> fail
            patchShort(bytes,playerOk,bytes.size());
            word(bytes,0x69,1);                // R1 = 1 (ready)
            const int done=shortBranch(bytes,0x01);
            const int failAt=bytes.size();
            for(int at:fails)patchShort(bytes,at,failAt);
            word(bytes,0x69,0);                // R1 = 0 (not ready)
            patchShort(bytes,done,bytes.size());
            load(bytes,2,want);
        }
        else if(type=="targetLeaderDefeated") {
            const int want=boolOrInt(c,"value",1)?1:0;
            if(relation!=10&&relation!=11)throw Error("Choose is / is not for targetLeaderDefeated");
            // Retail Group 4 idiom: target squad (0xFD) slot-0 leader is empty, HP == 0,
            // or Petrified (status & 4 != 0).
            QVector<int> defeated;
            word(bytes,0x67,0xfd);             // R7 = target squad (0xFD)
            word(bytes,0x6a,0x00);             // R2 = 0 (leader slot)
            word(bytes,0x64,0x0a);             // R4 = squadMember(R7, R2)
            word(bytes,0x61,0x04);             // R1 = lowByte(R4)
            defeated<<shortBranch(bytes,0xad); // R1 == 0 -> defeated
            word(bytes,0x61,0x07);             // R1 = lowByte(R7)
            word(bytes,0x6a,0x1e);             // R2 = 30
            const int oppArm=shortBranch(bytes,0xe6); // R1 >= 30 -> opposing roster
            word(bytes,0x61,0x14);             // R1 = player HP[R4]
            defeated<<shortBranch(bytes,0xad); // R1 == 0 -> defeated
            word(bytes,0x61,0x2c);             // R1 = player status[R4]
            word(bytes,0x99,0x04);             // R1 &= 4 (Petrification)
            defeated<<shortBranch(bytes,0xbd); // R1 != 0 -> defeated
            const int playerAlive=shortBranch(bytes,0x01);
            patchShort(bytes,oppArm,bytes.size());
            word(bytes,0x61,0x3c);             // R1 = opposing HP[R4]
            defeated<<shortBranch(bytes,0xad); // R1 == 0 -> defeated
            word(bytes,0x61,0x54);             // R1 = opposing status[R4]
            word(bytes,0x99,0x04);             // R1 &= 4 (Petrification)
            defeated<<shortBranch(bytes,0xbd); // R1 != 0 -> defeated
            patchShort(bytes,playerAlive,bytes.size());
            word(bytes,0x69,0);                // R1 = 0 (still alive)
            const int done=shortBranch(bytes,0x01);
            const int defAt=bytes.size();
            for(int at:defeated)patchShort(bytes,at,defAt);
            word(bytes,0x69,1);                // R1 = 1 (defeated or petrified)
            patchShort(bytes,done,bytes.size());
            load(bytes,2,want);
        }
        else if(type=="itemCount") {
            const int item=number(c,"item",1,511);
            const QString inv=c["inventory"].toString("consumable");
            if(inv!="consumable"&&inv!="equipment")throw Error("Inventory must be \"consumable\" or \"equipment\"");
            const bool equip=(inv=="equipment");
            load(bytes,7,item);
            word(bytes,0x79,equip?0x2f:0x0f); // R1 = slot or 511
            load(bytes,2,511);
            const int missing=shortBranch(bytes,0xa6); // R1 == 511 -> missing
            word(bytes,0x79,equip?0x31:0x11); // R1 = owned count
            const int haveCount=shortBranch(bytes,0x01);
            patchShort(bytes,missing,bytes.size());
            word(bytes,0x69,0);               // R1 = 0
            patchShort(bytes,haveCount,bytes.size());
            load(bytes,2,number(c,"value",0,99,1));
        }
        else if(type=="characterInArmy") {
            const int character=number(c,"character",1,511);
            const bool requireAlive=boolOrInt(c,"requireAlive",1);
            const int want=boolOrInt(c,"value",1)?1:0;
            if(relation!=10&&relation!=11)throw Error("Choose is / is not for characterInArmy");
            QVector<int> misses;
            emitFindArmyCharacter(bytes,character,false,requireAlive,misses);
            load(bytes,1,1);
            const int done=shortBranch(bytes,0x01);
            const int missAt=bytes.size();
            for(int at:misses)patchShort(bytes,at,missAt);
            load(bytes,1,0);
            patchShort(bytes,done,bytes.size());
            load(bytes,2,want);
        }
        else if(type=="characterAlignment") {
            const int threshold=number(c,"value",0,100,50);
            if(c.contains("slot")) {
                load(bytes,2,number(c,"slot",0,99));
                word(bytes,0x61,0xe2);        // R1 = alignment(R2)
                load(bytes,2,threshold);
            } else {
                const int character=number(c,"character",1,511);
                QVector<int> misses;
                emitFindArmyCharacter(bytes,character,false,false,misses);
                word(bytes,0x61,0xe2);        // R1 = alignment(R2)
                load(bytes,2,threshold);
                word(bytes,(relation<<4)|6,2);
                const int no=jump(bytes),yes=jump(bytes);
                const int missAt=bytes.size();
                for(int at:misses)patchShort(bytes,at,missAt);
                const int missNo=jump(bytes);
                locate(start,path);
                return {{yes},{no,missNo}};
            }
        }
        else if(type=="worldRoad") {
            const int road=number(c,"road",1,127);
            const bool want=boolOrInt(c,"value",1);
            if(relation!=10&&relation!=11)throw Error("Choose is / is not for worldRoad");
            load(bytes,2,road);
            word(bytes,0x61,0xba);            // R1 = world road bit (0 or nonzero)
            load(bytes,2,0);
            const bool wantNonZero=(relation==10)?want:!want;
            relation=wantNonZero?11:10;
        }
        else if(type=="townOwner") {
            const int town=number(c,"town",1,255);
            const QString owner=c["owner"].toString("player");
            if(owner!="player"&&owner!="enemy"&&owner!="neutral")throw Error("Town owner must be \"player\", \"enemy\", or \"neutral\"");
            const bool want=boolOrInt(c,"value",1);
            if(relation!=10&&relation!=11)throw Error("Choose is / is not for townOwner");
            load(bytes,2,town-1);
            word(bytes,0x61,owner=="player"?0x9a:owner=="enemy"?0xa2:0xaa);
            load(bytes,2,0);
            const bool wantNonZero=(relation==10)?want:!want;
            relation=wantNonZero?11:10;
        }
        else if(type=="calendar") {
            const QString field=c["field"].toString("month");
            int prop=0xf5;
            if(field=="year")prop=0xf4;
            else if(field=="month")prop=0xf5;
            else if(field=="day")prop=0xf6;
            else throw Error("Calendar field must be \"year\", \"month\", or \"day\"");
            word(bytes,0x61,prop);
            load(bytes,2,number(c,"value",0,65535,1));
        }
        else if(type=="goth") {
            const int amount=c.contains("amount")?number(c,"amount",0,65535):number(c,"value",0,65535);
            const int cmp=c.contains("comparison")?number(c,"comparison",13,14,14):14;
            load(bytes,0,amount);
            word(bytes,0x2d,2);               // branch if g_player_goth < R0
            const int geJump=jump(bytes);
            const int ltJump=jump(bytes);
            locate(start,path);
            if(cmp==14)return {{geJump},{ltJump}};
            return {{ltJump},{geJump}};
        }
        else if(type=="random") {
            word(bytes,0x61,0xea);            // R1 = 15-bit PRNG
            if(c.contains("chance")) {
                const int chance=number(c,"chance",1,99,50);
                load(bytes,2,100);
                word(bytes,0x91,(6<<3)|2);    // R1 %= 100
                load(bytes,2,chance);
                relation=13;                  // R1 < chance
            } else {
                const int max=number(c,"max",2,32767,100);
                load(bytes,2,max);
                word(bytes,0x91,(6<<3)|2);    // R1 %= max
                load(bytes,2,number(c,"value",0,max-1,0));
            }
        }
        else if(type=="transientFlag") {
            const int flag=number(c,"flag",0,255);
            const bool want=boolOrInt(c,"value",1);
            if(relation!=10&&relation!=11)throw Error("Choose is / is not for transientFlag");
            load(bytes,2,flag);
            word(bytes,0x61,0xda);            // R1 = transient flag(R2)
            load(bytes,2,0);
            const bool wantNonZero=(relation==10)?want:!want;
            relation=wantNonZero?11:10;
        }
        else throw Error("Unknown authored condition: "+type);
        word(bytes,(relation<<4)|6,2);const int no=jump(bytes),yes=jump(bytes);locate(start,path);return {{yes},{no}};
    }
    void body(const QJsonArray &nodes,int depth=0,const QVector<int> &parent={}) {
        for(int i=0;i<nodes.size();++i){const auto v=nodes[i];budget(depth);if(!v.isObject())throw Error("Invalid event step");const auto n=v.toObject();const auto type=n["type"].toString();
            const bool trackPath = wanted >= 0 || sceneRequests;
            const int start=bytes.size();const auto path=trackPath?parent+QVector<int>{i}:parent;
            if(type=="if") {if(!n["condition"].isObject()||!n["then"].isArray()||(n.contains("else")&&!n["else"].isArray()))throw Error("IF needs a condition object, a then array, and an optional else array");
                auto branches=condition(n["condition"].toObject(),depth+1,wanted<0&&!stepOffsets?path:path+QVector<int>{0});for(int at:branches.first)link(bytes,at,bytes.size());
                body(n["then"].toArray(),depth+1,trackPath?path+QVector<int>{1}:path);const int end=jump(bytes);for(int at:branches.second)link(bytes,at,bytes.size());
                body(n.contains("else")?n["else"].toArray():QJsonArray{},depth+1,trackPath?path+QVector<int>{2}:path);link(bytes,end,bytes.size());
            }else if(type=="flag") {load(bytes,0,number(n,"flag",0,767));load(bytes,1,number(n,"value",0,1,1));word(bytes,0x71,0x60);}
            else if(type=="squadState") {
                const int squad=number(n,"squad",0,255);
                auto boolOrBit=[&](const QString &key,int def)->bool{
                    const auto v=n.value(key);
                    if(v.isUndefined())return def!=0;
                    if(v.isBool())return v.toBool();
                    return number(n,key,0,1,def)!=0;
                };
                const bool present=boolOrBit("present",1);
                const bool hostile=boolOrBit("hostile",1);
                load(bytes,0,squad);load(bytes,1,(present?1:0)|(hostile?128:0));word(bytes,0x71,0x68);
            }
            else if(type=="startingArmy") {load(bytes,0,number(n,"army",0,15));word(bytes,9,0);}
            else if(type=="initializeCampaign") {word(bytes,9,1);}
            else if(type=="beginCampaign") {
                if(group!=0)throw Error("Begin campaign belongs in New Game");
                word(bytes,9,2);load(bytes,0,99);load(bytes,1,1);word(bytes,0x71,0x60);
                load(bytes,0,0);word(bytes,0x70,0xe8);load(bytes,0,3);word(bytes,0x11);
            }
            else if(type=="scene") {
                load(bytes,0,number(n,"scene",0,16383));
                if (sceneRequests) sceneRequests->insert(path, int(bytes.size()));
                word(bytes,0x10);
            }
            else if(type=="recruit") {
                const int mode = number(n, "mode", 0, 1, 1);
                if (n.contains("solo") && !n["solo"].isBool())
                    throw Error("Invalid solo recruit setting");
                int tpl = 0;
                if (n["solo"].toBool()) {
                    EventAuthoring::soloRecruitRecord(n);
                    if (enemies) {
                        tpl = EventAuthoring::findSoloRecruitTemplate(*enemies, n);
                        if (tpl < 0)
                            throw Error("Solo recruitment template was not allocated in enemy data");
                    }
                } else {
                    tpl = number(n, "template", 0, 16383);
                }
                load(bytes, 0, tpl);
                word(bytes, 0x16, mode);
                word(bytes, 0x13, 22);
            }
            else if(type=="goth"||type=="days") {int amount=number(n,"amount",-32767,32767);if(type=="goth")amount=-amount;load(bytes,0,amount&255);word(bytes,type=="goth"?0x2e:0x17,(amount>>8)&255);}
            else if(type=="chaos") {load(bytes,0,number(n,"value",0,100,50));word(bytes,0x70,0xff);}
            else if(type=="chaosDelta") {
                const int delta=number(n,"delta",-100,100,0);
                if(delta!=0) {
                    word(bytes,0x60,0xff);    // R0 = Chaos Frame
                    if(delta>0) {
                        load(bytes,1,delta);
                        word(bytes,0x90,(2<<3)|1); // R0 += delta
                        load(bytes,1,100);
                        const int ok=shortBranch(bytes,0xf1); // R0 <= 100 -> ok
                        load(bytes,0,100);
                        patchShort(bytes,ok,bytes.size());
                    } else {
                        load(bytes,1,-delta);
                        const int ok=shortBranch(bytes,0xe1); // R0 >= -delta -> ok
                        load(bytes,0,0);
                        const int clamped=shortBranch(bytes,0x01);
                        patchShort(bytes,ok,bytes.size());
                        word(bytes,0x90,(3<<3)|1); // R0 -= -delta
                        patchShort(bytes,clamped,bytes.size());
                    }
                    word(bytes,0x70,0xff);
                }
            }
            else if(type=="giveItem") {
                const int item=number(n,"item",1,511);
                const QString inv=n["inventory"].toString("consumable");
                if(inv!="consumable"&&inv!="equipment")throw Error("Inventory must be \"consumable\" or \"equipment\"");
                const bool equip=(inv=="equipment");
                const int qty=number(n,"count",1,99,1);
                const int slotBound=equip?278:40;
                // Exact retail consumable (40-slot) / equipment (278-slot) award idiom.
                load(bytes,7,item);
                word(bytes,0x79,equip?0x2f:0x0f); // R1 = existing slot or 511
                load(bytes,2,511);
                const int allocArm=shortBranch(bytes,0xa6); // R1 == 511 -> allocate empty slot
                // Existing stack arm: R3 = owned + qty, clamped to 99.
                word(bytes,0x7b,equip?0x31:0x11); // R3 = owned count(R1)
                load(bytes,0,qty);
                word(bytes,0x93,(2<<3)|0);        // R3 += qty
                load(bytes,0,99);
                const int underCap=shortBranch(bytes,0xe3); // R0(99) >= R3 -> underCap
                load(bytes,3,99);
                patchShort(bytes,underCap,bytes.size());
                word(bytes,0x83,equip?0x31:0x11); // write owned count(R1) = R3
                const int doneExisting=shortBranch(bytes,0x01);
                // Empty slot allocation arm: search R1 in 0..slotBound-1.
                patchShort(bytes,allocArm,bytes.size());
                load(bytes,1,0);
                load(bytes,2,slotBound);
                const int scanLoop=bytes.size();
                const int scanFull=shortBranch(bytes,0xe6); // R1 >= R2 (slotBound) -> full
                word(bytes,0x78,equip?0x39:0x19); // R0 = item ID(R1)
                const int occupied=shortBranch(bytes,0xbc); // R0 != 0 -> next slot
                word(bytes,0x87,equip?0x39:0x19); // write item ID(R1) = R7
                load(bytes,6,qty);
                word(bytes,0x86,equip?0x31:0x11); // write owned count(R1) = qty
                load(bytes,5,0);
                word(bytes,0x85,equip?0x41:0x21); // write assigned count(R1) = 0
                const int doneAlloc=shortBranch(bytes,0x01);
                patchShort(bytes,occupied,bytes.size());
                word(bytes,0x99,0x41);            // R1 += 1
                const int scanBack=shortBranch(bytes,0x01);
                patchShort(bytes,scanBack,scanLoop);
                const int endAt=bytes.size();
                patchShort(bytes,doneExisting,endAt);
                patchShort(bytes,scanFull,endAt);
                patchShort(bytes,doneAlloc,endAt);
            }
            else if(type=="takeItem") {
                const int item=number(n,"item",1,511);
                const QString inv=n["inventory"].toString("consumable");
                if(inv!="consumable"&&inv!="equipment")throw Error("Inventory must be \"consumable\" or \"equipment\"");
                const bool equip=(inv=="equipment");
                const int qty=number(n,"count",1,99,1);
                load(bytes,7,item);
                word(bytes,0x79,equip?0x2f:0x0f); // R1 = existing slot or 511
                load(bytes,2,511);
                const int missing=shortBranch(bytes,0xa6); // R1 == 511 -> done
                word(bytes,0x7b,equip?0x31:0x11); // R3 = owned count(R1)
                word(bytes,0x7a,equip?0x41:0x21); // R2 = assigned count(R1)
                load(bytes,0,qty);
                // If R3 <= R0 (owned <= qty), candidate = 0; else candidate = R3 - qty.
                const int enough=shortBranch(bytes,0xd3); // R0(qty) < R3(owned) -> subtract
                load(bytes,3,0);
                const int afterSub=shortBranch(bytes,0x01);
                patchShort(bytes,enough,bytes.size());
                word(bytes,0x93,(3<<3)|0);        // R3 -= R0
                patchShort(bytes,afterSub,bytes.size());
                // Clamp R3 >= R2 (never go below currently equipped/assigned count).
                const int aboveAssigned=shortBranch(bytes,0xfb); // R3 >= R2 -> ok
                word(bytes,0x63,0x02);            // R3 = R2 low byte (assigned <= 99)
                patchShort(bytes,aboveAssigned,bytes.size());
                word(bytes,0x83,equip?0x31:0x11); // write owned count(R1) = R3
                // If R3 == 0, clear slot item ID so inventory slot becomes free.
                const int keepSlot=shortBranch(bytes,0xbf); // R3 != 0 -> keep slot
                load(bytes,0,0);
                word(bytes,0x80,equip?0x39:0x19); // write item ID(R1) = 0
                patchShort(bytes,keepSlot,bytes.size());
                patchShort(bytes,missing,bytes.size());
            }
            else if(type=="worldRoad") {
                const int road=number(n,"road",1,127);
                const bool open=boolOrInt(n,"open",1);
                load(bytes,0,road);load(bytes,1,open?1:0);word(bytes,0x71,0xb8);
            }
            else if(type=="worldLocationState") {
                const int location=number(n,"location",1,40);
                const int state=number(n,"state",0,3,1);
                load(bytes,0,location);load(bytes,1,state);word(bytes,0x71,0xb0);
                if(n.contains("activeMarker")) {
                    load(bytes,1,boolOrInt(n,"activeMarker",0)?1:0);
                    word(bytes,0x81,0x50);
                }
            }
            else if(type=="townOwner") {
                const int town=number(n,"town",1,255);
                const QString owner=n["owner"].toString("player");
                if(owner!="player"&&owner!="enemy"&&owner!="neutral")throw Error("Town owner must be \"player\", \"enemy\", or \"neutral\"");
                load(bytes,0,0);
                load(bytes,1,town-1);
                word(bytes,0x71,0xa8);            // clear bits 2 and 4
                if(owner=="player")word(bytes,0x71,0x98);
                else if(owner=="enemy")word(bytes,0x71,0xa0);
            }
            else if(type=="sceneSubstitution") {
                const QString slot=n["slot"].toString("rewardText");
                int base=0xd0;
                if(slot=="primaryClass")base=0xc0;
                else if(slot=="secondaryClass")base=0xc8;
                else if(slot=="rewardText")base=0xd0;
                else throw Error("Scene substitution slot must be \"primaryClass\", \"secondaryClass\", or \"rewardText\"");
                load(bytes,0,number(n,"index",0,255,255));
                load(bytes,1,number(n,"value",0,65535,0));
                word(bytes,0x71,base);
            }
            else if(type=="removeCharacter") {
                const int side=number(n,"side",0,1,0);
                if(n.contains("slot")) {
                    load(bytes,0,number(n,"slot",0,99));
                    load(bytes,1,side);
                    word(bytes,0x81,0x48);        // altSetter 9 (index R0, value R1)
                } else {
                    const int character=number(n,"character",1,511);
                    QVector<int> misses;
                    emitFindArmyCharacter(bytes,character,side!=0,false,misses);
                    load(bytes,1,side);
                    word(bytes,0x81,0x4a);        // altSetter 9 (index R2, value R1)
                    const int missAt=bytes.size();
                    for(int at:misses)patchShort(bytes,at,missAt);
                }
            }
            else if(type=="choice") {
                if(!n["branches"].isArray()||n["branches"].toArray().isEmpty())
                    throw Error("Choice needs a cutscene and at least one branch");
                if(n.contains("otherwise")&&!n["otherwise"].isArray())
                    throw Error("Choice otherwise must be an array");
                load(bytes,0,number(n,"scene",0,16383));
                if(sceneRequests)sceneRequests->insert(path,int(bytes.size()));
                word(bytes,0x10);
                const auto branches=n["branches"].toArray();
                QVector<int> endJumps;
                for(int bIdx=0;bIdx<branches.size();++bIdx) {
                    if(!branches[bIdx].isObject())throw Error("Invalid choice branch");
                    const auto br=branches[bIdx].toObject();
                    if(!br["nodes"].isArray())throw Error("Each choice branch needs a \"nodes\" array");
                    const int ans=number(br,"answer",0,255,bIdx+1);
                    load(bytes,2,3);word(bytes,0x61,0x92); // R1 = dialogue answer
                    load(bytes,2,ans);
                    word(bytes,0xa6,2);           // if R1 == ans -> taken
                    const int nextBranch=jump(bytes);
                    body(br["nodes"].toArray(),depth+1,trackPath?path+QVector<int>{bIdx}:path);
                    endJumps<<jump(bytes);
                    link(bytes,nextBranch,bytes.size());
                }
                if(n.contains("otherwise"))
                    body(n["otherwise"].toArray(),depth+1,trackPath?path+QVector<int>{int(branches.size())}:path);
                for(int at:endJumps)link(bytes,at,bytes.size());
            }
            else if(type=="historyEntry") {
                const int entry=number(n,"entry",0,255);
                if(n.contains("year")||n.contains("month")||n.contains("day")) {
                    load(bytes,0,number(n,"year",0,999,251));
                    load(bytes,1,number(n,"month",1,12,1));
                    load(bytes,2,number(n,"day",1,31,1));
                } else {
                    word(bytes,0x60,0xf4);        // current year -> R0
                    word(bytes,0x61,0xf5);        // current month -> R1
                    word(bytes,0x62,0xf6);        // current day -> R2
                }
                word(bytes,0x15,entry);
            }
            else if(type=="reportSection") {
                const int section=number(n,"section",0,1023);
                const bool include=boolOrInt(n,"include",1);
                load(bytes,0,0);
                load(bytes,1,section&255);
                word(bytes,include?0x1c:0x1d,(section>>8)&255);
            }
            else if(type=="reportVariant") {
                load(bytes,0,number(n,"subject",0,255));
                word(bytes,0x1e,number(n,"variant",0,255));
            }
            else if(type=="reportScene") {
                word(bytes,0x1f,number(n,"scene",0,255));
            }
            else if(type=="promoteClass") {
                const int matchClass=number(n,"matchClass",1,255);
                const int newPrimary=number(n,"newPrimary",1,255);
                const int newSecondary=number(n,"newSecondary",0,255,0);
                load(bytes,0,((newSecondary&255)<<8)|(newPrimary&255));
                word(bytes,0x22,matchClass);
            }
            else if(type=="transitionRequest") {
                const int tok=number(n,"token",0,65535);
                load(bytes,0,tok&255);
                word(bytes,0x11,(tok>>8)&255);
            }
            else if(type=="rawStep") {
                const auto hex=n["hex"].toString().toLatin1();
                const auto raw=QByteArray::fromHex(hex);
                if(raw.isEmpty()||raw.size()%2!=0||raw.size()>128||raw.toHex()!=hex.toLower())
                    throw Error("Preserved retail step requires valid even-length hex bytes");
                bytes+=raw;
            }
            else if(type=="deathSubject") {
                if(group!=4)throw Error("Set scripted death subject belongs in Character defeated");
                load(bytes,0,number(n,"subject",0,255,255));
                word(bytes,0x70,0xe4);
            }
            else if(type=="transientFlag") {
                load(bytes,0,number(n,"flag",0,255));
                load(bytes,1,boolOrInt(n,"value",1)?1:0);
                word(bytes,0x71,0xd8);
            }
            else if(type=="program") {throw Error("Load event row (opcode 0x12) is only valid in world-map routing; use Arrival or Scenario completion rules instead");}
            else if(type=="prepareBattlefield") {
                if(group!=0)throw Error("Prepare battlefield belongs in Scenario entry");
                word(bytes,0x68,number(n,"battlefield",1,ScenarioResources::keyCount-1));word(bytes,0x70,0xe9);
                word(bytes,0x70,0xe7);word(bytes,0x29);
            }
            else if(type=="startBattlefield") {
                if(group!=0)throw Error("Start battle belongs in Scenario entry");
                word(bytes,0x68,2);word(bytes,0x11);
            }
            else if(type=="completeMission") {
                if(group!=5)throw Error("Return to the world map belongs in Scenario completion");
                const int location=number(n,"location",1,40);
                if(n.contains("nextMission")&&!n["nextMission"].isBool())throw Error("Invalid following-mission setting");
                if(n.contains("saveMenu")&&!n["saveMenu"].isBool())throw Error("Invalid save-menu setting");
                const bool nextMission=n["nextMission"].toBool();
                const bool saveMenu=n["saveMenu"].toBool();
                // Group 5 is dispatched AFTER settlement and the death-result
                // owner (Angel Knight/Zombie checks and undead recovery). Do not
                // run them twice. Finish the location like a retail victory.
                load(bytes,0,location);load(bytes,1,nextMission?2:1);word(bytes,0x71,0xb0);
                load(bytes,1,nextMission?1:0);word(bytes,0x81,0x50);
                load(bytes,0,0x80|location);word(bytes,0x70,0xf9);word(bytes,0x29);
                load(bytes,0,0);word(bytes,0x70,0xe8);
                // Token 3 returns straight to World Map (0x8005); token 27 opens the
                // chapter-end Save Menu (0x8016 subtype 3) after resetting Row 0 above.
                word(bytes,0x68,saveMenu?27:3);word(bytes,0x11);
            }
            else if(type=="returnToMap"||type=="battleResults") {
                // Authenticate earlier exported templates before SceneEvents
                // migrates their generated victory node to completeMission.
                if(group!=5)throw Error("Return to the world map belongs in Scenario completion");
                word(bytes,0x68,0x80|number(n,"location",1,40));word(bytes,0x70,0xf9);
                word(bytes,0x29);word(bytes,0x68,type=="battleResults"?27:3);word(bytes,0x11);
            }
            else if(type=="stop") {load(bytes,0,1);word(bytes,0x11);}
            else if(type=="return") {load(bytes,0,0);word(bytes,0x11);}
            else if(type=="continue")word(bytes,0x2f);
            else throw Error("Unknown authored action: "+type);
            locate(start,path);
        }
    }
    void eventBody(const QJsonObject &tree,int target){
        if(group>=1&&group<=4&&target>=0){word(bytes,0x61,group<=2?0xf8:0xfd);load(bytes,2,target);word(bytes,0xa6,1);word(bytes,0x2f);}
        const QJsonArray stepNodes =
            tree["nodes"].isArray() ? tree["nodes"].toArray() : tree["steps"].toArray();
        body(stepNodes);
    }
};
int programGroupCount(const QByteArray &source) {
    return (source.size() >= 2 && u16(source, 0) == 2) ? 1 : 6;
}
QVector<QVector<int>> tables(const QByteArray &source, int row = -1){
    const int groupCount = programGroupCount(source);
    const int headerBytes = groupCount * 2;
    if(source.size()<headerBytes||source.size()%2)throw Error("Invalid event row");
    QVector<QVector<int>> result(6);
    for(int group=0;group<groupCount;++group){int at=u16(source,group*2);QSet<int> seen;
        for(;;at+=2){
            if(at<headerBytes||at+2>source.size()||at%2)throw Error("Unsupported event handler table");
            // Retail training group 3 omits its trailing 0xFFFF and abuts code at 0x12.
            if(row == 68 && group == 3 && at == 0x12)break;
            const int entry=u16(source,at);if(entry==65535)break;
            if(entry<headerBytes||entry+2>source.size()||entry%2||seen.contains(entry))throw Error("Invalid event handler entry");
            seen.insert(entry);result[group]<<entry;}}
    return result;
}
QByteArray compileAll(const QByteArray &source,int row,const QJsonArray &trees,const QJsonObject &changes,QMap<QString,int> *entries,const QByteArray *enemies = nullptr){
    if(trees.isEmpty()&&changes.isEmpty())return source;
    if(!EventAuthoring::supported(row))throw Error("This shared program does not use editable event triggers");
    const int groupCount=programGroupCount(source);
    auto groups=tables(source,row);Compiler c;c.bytes=source;c.enemies=enemies;QSet<int> changed,disabledEntries;
    for(auto it=changes.begin();it!=changes.end();++it){bool ok=false;const int entry=it.key().toInt(&ok);const auto change=it.value().toObject();
        if(!ok||QString::number(entry)!=it.key()||!it.value().isObject())throw Error("Invalid trigger edit");
        for(const auto &k:change.keys())if(k!="group"&&k!="guard"&&k!="target"&&k!="disabled")throw Error("Invalid trigger edit");
        if(change.contains("disabled")&&!change["disabled"].isBool())throw Error("Invalid trigger disabled state");
        const bool disabled=change["disabled"].toBool();
        int old=-1;for(int g=0;g<6;++g)if(groups[g].contains(entry)){if(old>=0)throw Error("Shared handlers cannot change triggers independently");old=g;}
        if(old<0)throw Error("Trigger handler is absent");
        const int group=change.contains("group")?number(change,"group",0,groupCount-1):old;
        const int guard=number(change,"guard",-1,65534,-1),target=number(change,"target",-1,255,-1);
        const bool contact=group>=1&&group<=4;
        if(guard>=0){if(guard+8>source.size()||u8(source,guard)!=0x61||(u8(source,guard+1)!=0xf8&&u8(source,guard+1)!=0xfd)||
            u8(source,guard+2)!=0x6a||u16(source,guard+4)!=0xa601||u16(source,guard+6)!=0x2f00)throw Error("The event's original target guard has changed");
            if(contact&&target>=0){c.bytes[guard+1]=char(group<=2?0xf8:0xfd);c.bytes[guard+3]=char(target);}
            else { // Always take the existing true edge, without moving its body.
                c.bytes.replace(guard,6,QByteArray::fromHex("69006a00a601"));}
        }else if(contact&&target>=0)throw Error("This handler needs an explicit target condition; choose Any or create a new event");
        if(old!=group){groups[old].removeAll(entry);groups[group]<<entry;}
        if(disabled)disabledEntries.insert(entry);
        changed.insert(old);changed.insert(group);
    }
    if(trees.size()>128)throw Error("A program supports up to 128 added events");
    QMap<QString,int> authoredEntries;
    QMap<int,int> authoredGroups;
    for(const auto &v:trees){if(!v.isObject())throw Error("Invalid event tree");const auto tree=v.toObject();const auto id=tree["id"].toString(),name=tree["name"].toString().trimmed();
        const bool hasNodes = tree["nodes"].isArray() || tree["steps"].isArray();
        if(id.isEmpty()||authoredEntries.contains(id))throw Error("Each event tree requires a unique non-empty string \"id\"");
        if(name.isEmpty()||name.size()>120)throw Error(QString("Event tree \"%1\" requires a non-empty \"name\" (1..120 chars)").arg(id));
        if(!hasNodes)throw Error(QString("Event tree \"%1\" requires a \"nodes\" array of event actions/branches").arg(id));
        const int group=number(tree,"group",0,groupCount-1),target=number(tree,"target",-1,255,-1);if(group<=2&&group>=1&&target==0)throw Error("Town IDs start at 1");
        const int entry=c.bytes.size();authoredEntries[id]=entry;authoredGroups[entry]=group;c.count=0;c.group=group;
        c.eventBody(tree,target);
        word(c.bytes,0x2f);changed.insert(group);
    }
    if(entries)*entries=authoredEntries;
    QVector<QMap<int,QVector<int>>> before(6),after(6);
    QVector<QVector<int>> first(6),last(6);
    for(const auto &value:trees) {
        const auto tree=value.toObject();
        const int entry=authoredEntries.value(tree["id"].toString()), group=authoredGroups.value(entry);
        const auto anchor=tree.value("relativeTo");
        const int target=anchor.isString()?authoredEntries.value(anchor.toString(),-1):anchor.toInt(-1);
        const bool follows=tree["after"].toBool();
        // A deleted rule or one moved to another trigger no longer anchors this rule.
        if((anchor.isString() && authoredGroups.value(target,-1)==group) ||
           (anchor.isDouble() && groups[group].contains(target)))
            (follows?after:before)[group][target]<<entry;
        else
            (follows?last:first)[group]<<entry;
    }
    for(int group=0;group<groupCount;++group){
        if(!changed.contains(group))continue;
        int activeRetail=0;
        for(int entry:groups[group])if(!disabledEntries.contains(entry))++activeRetail;
        QVector<int> order;
        auto writeRule=[&](auto &self,int entry)->void {
            for(int other:before[group].value(entry))self(self,other);
            if(!disabledEntries.contains(entry))order<<entry;
            for(int other:after[group].value(entry))self(self,other);
        };
        for(int entry:first[group]+groups[group]+last[group])writeRule(writeRule,entry);
        if(order.size()!=activeRetail+authoredGroups.values().count(group))
            throw Error("These rules refer to each other for their position. Choose a different rule.");

        // Retail mission-completion handlers end with `68 token; 11 00` (an outer
        // game-mode transition such as post-mission save menu 27 or return 0),
        // which exits Group 5 dispatch immediately. When authored rules are placed
        // AFTER a retail completion handler, defer that transition to a trailing
        // Group 5 epilogue handler so the authored post-ending rules actually run.
        if(group==5 && row>=2 && !EventAuthoring::newMissionSlot(row)){
            QVector<int> retailNeedingDeferral;
            for(int idx=0;idx<order.size();++idx){
                if(order[idx]>=source.size())continue;
                bool hasLaterAuthored=false;
                for(int j=idx+1;j<order.size();++j)
                    if(order[j]>=source.size()){hasLaterAuthored=true;break;}
                if(hasLaterAuthored)retailNeedingDeferral<<order[idx];
            }
            if(!retailNeedingDeferral.isEmpty()){
                auto isCmp=[](int op){
                    return op>=0xa0 && op<=0xff &&
                           QSet<int>{1,2,3,6,7,11,12,13,14,15}.contains(op&15);
                };
                QSet<int> exitOffsets;
                int deferredToken=-1;
                bool canDefer=true;
                for(int startEntry:retailNeedingDeferral){
                    QVector<int> pending{startEntry};
                    QSet<int> seen;
                    while(!pending.isEmpty()){
                        const int p=pending.takeLast();
                        if(seen.contains(p)||p<12||p+2>source.size())continue;
                        seen.insert(p);
                        const int op=u8(c.bytes,p),arg=u8(c.bytes,p+1),next=p+2;
                        if(op==0x11){
                            if(p>=2 && u8(c.bytes,p-2)==0x68 && u8(c.bytes,p-1)==1 && arg==0)
                                continue;
                            if(arg==0 && p>=2 && u8(c.bytes,p-2)==0x68){
                                const int tok=u8(c.bytes,p-1);
                                if(deferredToken<0)deferredToken=tok;
                                else if(deferredToken!=tok)canDefer=false;
                                exitOffsets.insert(p);
                            }else{
                                canDefer=false;
                            }
                            continue;
                        }
                        if(op==0x12||op==0x2f)continue;
                        if((op==2||op==3) && p>=2 && u8(c.bytes,p-2)==0x68){
                            const int target=quint16(next/2+(arg<<8)+u8(c.bytes,p-1))*2;
                            pending<<target;
                            if(op==3)pending<<next;
                            continue;
                        }
                        if(op==2)continue;
                        if(op==1){pending<<(next+qint8(arg)*2);continue;}
                        if(isCmp(op)||op==0x2d){pending<<next<<(next+qint8(arg)*2);continue;}
                        pending<<next;
                    }
                }
                if(canDefer && deferredToken>=0 && !exitOffsets.isEmpty()){
                    for(int p:exitOffsets){
                        c.bytes[p-2]=static_cast<char>(quint8(0x90));
                        c.bytes[p-1]=char(0);
                        c.bytes[p]=char(0x2f);
                        c.bytes[p+1]=char(0);
                    }
                    const int epilogue=c.bytes.size();
                    word(c.bytes,0x68,deferredToken);
                    word(c.bytes,0x11,0);
                    order<<epilogue;
                }
            }
        }

        const int at=c.bytes.size();
        if(at>65534)throw Error("Event table exceeds its native pointer range");
        for(int entry:order)word(c.bytes,entry>>8,entry);
        word(c.bytes,255,255);put16(c.bytes,group*2,at);
    }
    if(c.bytes.size()>65534)throw Error("Event row exceeds its native pointer range");return c.bytes;
}
}
bool EventAuthoring::newMissionSlot(int row){return SceneEvents::customMissionRow(row);}
bool EventAuthoring::isWorldMapRow(int row){return row==0||row==70;}
bool EventAuthoring::isCampaignGlobalRow(int row){return row==1||(row>=62&&row<=69)||(row>=110&&row<=114);}
bool EventAuthoring::supported(int row){return newMissionSlot(row)||(row>=1&&row<=114&&row!=67&&row!=70);}
QByteArray EventAuthoring::compileCondition(const QJsonObject &condition,int group,int origin,
                                          int yesSelector,int noSelector) {
    if(group<0||group>5||origin<0||origin%2||origin>65534||yesSelector<0||yesSelector>255||noSelector<0||noSelector>255)
        throw Error("Invalid condition placement");
    Compiler c;c.group=group;c.bytes=QByteArray(origin,0);
    const auto exits=c.condition(condition,0,{});
    for(int at:exits.first)link(c.bytes,at,c.bytes.size());
    word(c.bytes,8,yesSelector);
    for(int at:exits.second)link(c.bytes,at,c.bytes.size());
    word(c.bytes,8,noSelector);
    if(c.bytes.size()>65534)throw Error("Event condition exceeds its native pointer range");
    return c.bytes.mid(origin);
}
QJsonArray EventAuthoring::missionTemplates(int battlefield,int location,int completionFlag,
                                            int openingScene,int victoryScene) {
    QJsonArray opening{QJsonObject{{"type","prepareBattlefield"},{"battlefield",battlefield}},
                       QJsonObject{{"type","flag"},{"flag",180},{"value",0}},
                       QJsonObject{{"type","flag"},{"flag",179},{"value",1}},
                       QJsonObject{{"type","scene"},{"scene",1078}},
                       QJsonObject{{"type","flag"},{"flag",179},{"value",0}}};
    if(openingScene>=0){
        opening.append(QJsonObject{{"type","flag"},{"flag",180},{"value",0}});
        opening.append(QJsonObject{{"type","flag"},{"flag",179},{"value",1}});
        opening.append(QJsonObject{{"type","scene"},{"scene",openingScene}});
        opening.append(QJsonObject{{"type","flag"},{"flag",179},{"value",0}});
    }
    opening.append(QJsonObject{{"type","startBattlefield"}});
    QJsonArray closing;
    if(victoryScene>=0)closing.append(QJsonObject{{"type","scene"},{"scene",victoryScene}});
    closing.append(QJsonObject{{"type","flag"},{"flag",completionFlag},{"value",1}});
    closing.append(QJsonObject{{"type","completeMission"},{"location",location}});
    return {QJsonObject{{"id","mission-opening"},{"name","Start the battle"},{"group",0},{"nodes",opening}},
            QJsonObject{{"id","mission-victory"},{"name","Record victory and return to the map"},{"group",5},{"nodes",closing}}};
}
QVector<int> EventAuthoring::stepPath(const QJsonObject &tree,int offset){
    Compiler c;c.group=tree["group"].toInt();c.wanted=offset;c.eventBody(tree,tree["target"].toInt(-1));return c.selected;
}
QMap<QVector<int>, int> EventAuthoring::sceneRequests(const QJsonObject &tree,
                                                      QMap<QVector<int>, int> *stepOffsets) {
    QMap<QVector<int>, int> offsets;
    Compiler compiler;
    compiler.sceneRequests = &offsets;
    compiler.stepOffsets = stepOffsets;
    compiler.group = tree["group"].toInt();
    compiler.eventBody(tree, tree["target"].toInt(-1));
    return offsets;
}
QMap<int,QString> EventAuthoring::triggers(){return {{0,"Scenario entry"},{1,"Arrive at town"},{2,"Enter Stronghold"},{3,"Squad encounter"},{4,"Character defeated"},{5,"Scenario completion"}};}
QVector<EventConditionType> EventAuthoring::conditionTypes() {
    return {{"flag", "Story flag", "Story and campaign"},
            {"transientFlag", "Transient gameplay flag", "Story and campaign"},
            {"chaos", "Chaos Frame", "Story and campaign"},
            {"answer", "Last dialogue answer", "Story and campaign"},
            {"calendar", "Calendar date", "Story and campaign"},
            {"town", "Visited town", "Battlefield context"},
            {"squad", "Encountered / defeated squad", "Battlefield context"},
            {"squadState", "Contacting squad state", "Battlefield context"},
            {"visitingLeaderReady", "Visiting squad leader alive & unpetrified", "Battlefield context"},
            {"targetLeaderDefeated", "Target squad leader defeated or petrified", "Battlefield context"},
            {"itemCount", "Item count in inventory", "Army and inventory"},
            {"characterInArmy", "Character in army", "Army and inventory"},
            {"characterAlignment", "Character alignment", "Army and inventory"},
            {"goth", "War Funds (Goth)", "Army and inventory"},
            {"worldRoad", "World road unlocked", "World map"},
            {"townOwner", "Town ownership", "World map"},
            {"random", "Random chance", "Logic and chance"},
            {"all", "All conditions (AND)", "Logic and chance"},
            {"any", "Any condition (OR)", "Logic and chance"},
            {"not", "Not (invert condition)", "Logic and chance"}};
}
QVector<EventConditionType> EventAuthoring::conditionTypesFor(int group) {
    QVector<EventConditionType> out;
    for (const auto &c : conditionTypes()) {
        if (c.type == "town" && group != 1 && group != 2) continue;
        if (c.type == "squad" && group != 3 && group != 4) continue;
        if ((c.type == "squadState" || c.type == "visitingLeaderReady") && (group < 1 || group > 3)) continue;
        if (c.type == "targetLeaderDefeated" && group != 4) continue;
        out << c;
    }
    return out;
}
QMap<QString,QString> EventAuthoring::conditions(){
    QMap<QString,QString> out;
    for (const auto &c : conditionTypes()) out[c.type] = c.name;
    return out;
}
QVector<EventActionType> EventAuthoring::actionTypes() {
    return {{"scene", "Play cutscene", "Dialogue and cutscenes"},
            {"choice", "Dialogue choice branch", "Dialogue and cutscenes"},
            {"sceneSubstitution", "Set cutscene portrait / reward text", "Dialogue and cutscenes"},
            {"flag", "Set / clear story flag", "Flags and event flow"},
            {"transientFlag", "Set / clear transient flag", "Flags and event flow"},
            {"chaosDelta", "Adjust Chaos Frame (+/-)", "Time and campaign"},
            {"chaos", "Set Chaos Frame", "Time and campaign"},
            {"days", "Advance / rewind calendar", "Time and campaign"},
            {"worldRoad", "Open / close world road", "World map and towns"},
            {"worldLocationState", "Set map location state", "World map and towns"},
            {"townOwner", "Set town ownership", "World map and towns"},
            {"historyEntry", "Record dated history entry", "Time and campaign"},
            {"reportSection", "Unlock / hide report section", "Time and campaign"},
            {"giveItem", "Give item (consumable / equipment)", "Items and money"},
            {"takeItem", "Take item from inventory", "Items and money"},
            {"goth", "Give / take Goth", "Items and money"},
            {"recruit", "Add characters", "Characters and squads"},
            {"promoteClass", "Promote matching character class", "Characters and squads"},
            {"removeCharacter", "Remove character from army", "Characters and squads"},
            {"squadState", "Set squad presence / allegiance", "Characters and squads"},
            {"deathSubject", "Set scripted death subject (0xE4)", "Characters and squads"},
            {"reportVariant", "Set report subject variant", "Story and dialogue"},
            {"reportScene", "Set report grid scene", "Story and dialogue"},
            {"transitionRequest", "Request transition (map / save menu)", "Flags and event flow"},
            {"startingArmy","Use starting army","New campaign"},
            {"beginCampaign","Begin campaign on world map","New campaign"},
            {"prepareBattlefield","Select battlefield","Scenario opening and victory"},
            {"startBattlefield","Start battle","Scenario opening and victory"},
            {"completeMission","Finish scenario and return to world map","Scenario opening and victory"},
            {"program", "Load event row", "Flags and event flow"},
            {"stop", "Restart this trigger from Rule 1", "Flags and event flow"},
            {"return", "Return to gameplay", "Flags and event flow"},
            {"continue", "Continue with other events", "Flags and event flow"}};
}
QVector<EventActionType> EventAuthoring::actionTypesFor(int row, int group) {
    QVector<EventActionType> filtered;
    for (const auto &action : actionTypes()) {
        if (action.type == "program" || action.type == "stop")
            continue;
        if ((action.type == "startingArmy" || action.type == "beginCampaign") && (row != 1 || group != 0))
            continue;
        if ((action.type == "prepareBattlefield" || action.type == "startBattlefield") && (row == 1 || group != 0))
            continue;
        if (action.type == "deathSubject" && (row == 1 || group != 4))
            continue;
        if (action.type == "completeMission" && (row == 1 || group != 5))
            continue;
        filtered << action;
    }
    return filtered;
}
QMap<QString,QString> EventAuthoring::actions() {
    QMap<QString,QString> result;
    for (const auto &action : actionTypes()) result[action.type] = action.name;
    return result;
}
bool EventAuthoring::endsHandler(const QString &type) {
    static const QSet<QString> exits{"program","stop","continue","return","beginCampaign",
        "startBattlefield","completeMission","returnToMap","battleResults","transitionRequest"};
    return exits.contains(type);
}
bool EventAuthoring::fallsThrough(const QJsonArray &nodes) {
    for(const auto &value:nodes) {
        const auto node=value.toObject();const auto type=node["type"].toString();
        if(endsHandler(type))return false;
        if(type=="if" && !fallsThrough(node["then"].toArray()) && !fallsThrough(node["else"].toArray()))return false;
        if(type=="choice") {
            bool allExit = node.contains("otherwise") && !fallsThrough(node["otherwise"].toArray());
            if (allExit) {
                for (const auto &br : node["branches"].toArray())
                    if (fallsThrough(br.toObject()["nodes"].toArray())) { allExit = false; break; }
            }
            if (allExit) return false;
        }
    }
    return true;
}
QByteArray EventAuthoring::compile(const QByteArray &s,int row,const QJsonArray &t,const QJsonObject &r,const QByteArray *enemies){return compileAll(s,row,t,r,nullptr,enemies);}
QMap<QString,int> EventAuthoring::entries(const QByteArray &s,int row,const QJsonArray &t,const QJsonObject &r){QMap<QString,int> out;compileAll(s,row,t,r,&out);return out;}
bool EventAuthoring::isSoloRecruit(const QJsonObject &node) {
    return node["type"].toString() == "recruit" && node["solo"].toBool();
}
QByteArray EventAuthoring::soloRecruitRecord(const QJsonObject &node) {
    if (node.contains("solo") && !node["solo"].isBool())
        throw Error("Invalid solo recruit setting");
    const int classId = number(node, "classId", 1, 255);
    const int levelOffset = number(node, "levelOffset", -128, 127, 0);
    const int gear1 = number(node, "gear1", 0, 65535, 0);
    const int gear2 = number(node, "gear2", 0, 65535, 0);
    QByteArray record(35, 0);
    record[0] = char(quint8(classId));
    record[1] = char(qint8(levelOffset));
    put16(record, 2, quint16(gear1));
    put16(record, 4, quint16(gear2));
    // Formation position 5 (center cell, 1-based) is valid for both 1-slot and
    // 2-slot solo units when forming a squad (mode 0) and ignored in reserve (mode 1).
    record[6] = char(5);
    return record;
}
int EventAuthoring::findSoloRecruitTemplate(const QByteArray &enemies, const QJsonObject &node) {
    const int classId = number(node, "classId", 1, 255);
    const int levelOffset = number(node, "levelOffset", -128, 127, 0);
    const int gear1 = number(node, "gear1", 0, 65535, 0);
    const int gear2 = number(node, "gear2", 0, 65535, 0);
    const int mode = number(node, "mode", 0, 1, 1);
    const bool needPosition = (mode == 0);
    const int count = enemies.size() / 35;
    for (int id = 0; id < count; ++id) {
        const int base = id * 35;
        if (u8(enemies, base) != classId) continue;
        if (qint8(u8(enemies, base + 1)) != levelOffset) continue;
        if (u16(enemies, base + 2) != gear1) continue;
        if (u16(enemies, base + 4) != gear2) continue;
        if (needPosition) {
            const int pos = u8(enemies, base + 6);
            if (pos < 1 || pos > 9) continue;
        }
        bool hasFollowers = false;
        for (int offset : {13, 14, 15, 22, 23, 24}) {
            if (u8(enemies, base + offset) != 0) {
                hasFollowers = true;
                break;
            }
        }
        if (!hasFollowers) return id;
    }
    return -1;
}
static void visitSoloRecruitNodes(const QJsonValue &value, int depth,
                                  const std::function<void(const QJsonObject &)> &fn) {
    if (depth > 64)
        throw Error("Event nesting is too deep");
    if (value.isArray()) {
        for (const auto &item : value.toArray())
            visitSoloRecruitNodes(item, depth + 1, fn);
    } else if (value.isObject()) {
        const auto obj = value.toObject();
        if (EventAuthoring::isSoloRecruit(obj))
            fn(obj);
        for (auto it = obj.cbegin(); it != obj.cend(); ++it)
            if (it.value().isArray() || it.value().isObject())
                visitSoloRecruitNodes(it.value(), depth + 1, fn);
    }
}
bool EventAuthoring::hasSoloRecruitNodes(const QJsonObject &flagEdits) {
    bool found = false;
    for (auto it = flagEdits.cbegin(); it != flagEdits.cend(); ++it) {
        if (!it.value().isObject()) continue;
        const auto trees = it.value().toObject()["trees"];
        if (!trees.isArray()) continue;
        visitSoloRecruitNodes(trees, 0, [&](const QJsonObject &) { found = true; });
        if (found) return true;
    }
    return false;
}
bool EventAuthoring::appendSoloRecruitTemplates(const QJsonObject &flagEdits, QByteArray &enemies) {
    bool appended = false;
    QStringList rowKeys = flagEdits.keys();
    std::sort(rowKeys.begin(), rowKeys.end(), [](const QString &a, const QString &b) {
        return a.toInt() < b.toInt();
    });
    for (const auto &key : rowKeys) {
        const auto rowObj = flagEdits.value(key).toObject();
        const auto trees = rowObj["trees"];
        if (!trees.isArray()) continue;
        visitSoloRecruitNodes(trees, 0, [&](const QJsonObject &node) {
            const auto record = soloRecruitRecord(node);
            if (findSoloRecruitTemplate(enemies, node) >= 0) return;
            const int nextId = int(enemies.size() / 35);
            if (nextId > 16383)
                throw Error("Solo recruitment templates exceed the event template ID limit");
            enemies += record;
            appended = true;
        });
    }
    return appended;
}
void EventAuthoring::validateSoloRecruitReferences(const QJsonObject &flagEdits, int classCount,
                                                   int itemCount) {
    for (auto it = flagEdits.cbegin(); it != flagEdits.cend(); ++it) {
        if (!it.value().isObject()) continue;
        const auto trees = it.value().toObject()["trees"];
        if (!trees.isArray()) continue;
        visitSoloRecruitNodes(trees, 0, [&](const QJsonObject &node) {
            soloRecruitRecord(node);
            const int classId = number(node, "classId", 1, 255);
            const int gear1 = number(node, "gear1", 0, 65535, 0);
            const int gear2 = number(node, "gear2", 0, 65535, 0);
            if (classId >= classCount)
                throw Error(QString("Solo recruit refers to unavailable class ID %1").arg(classId));
            if (gear1 >= itemCount)
                throw Error(QString("Solo recruit refers to unavailable item ID %1").arg(gear1));
            if (gear2 >= itemCount)
                throw Error(QString("Solo recruit refers to unavailable item ID %1").arg(gear2));
        });
    }
}
QMap<QVector<int>, int> EventAuthoring::sceneReferences(const QJsonArray &nodes) {
    QMap<QVector<int>, int> result;
    auto visit = [&](auto &&self, const QJsonArray &items, const QVector<int> &parent) -> void {
        if (parent.size() > 64)
            throw Error("Event nesting is too deep");
        for (int i = 0; i < items.size(); ++i) {
            const auto node = items[i].toObject();
            const auto path = parent + QVector<int>{i};
            const auto type = node["type"].toString();
            if (type == "scene" || type == "choice")
                result.insert(path, node["scene"].toInt(-1));
            if (type == "if") {
                self(self, node["then"].toArray(), path + QVector<int>{1});
                self(self, node["else"].toArray(), path + QVector<int>{2});
            } else if (type == "choice") {
                const auto answers = node["branches"].toArray();
                for (int j = 0; j < answers.size(); ++j)
                    self(self, answers[j].toObject()["nodes"].toArray(), path + QVector<int>{j});
                self(self, node["otherwise"].toArray(), path + QVector<int>{int(answers.size())});
            }
        }
    };
    visit(visit, nodes, {});
    return result;
}

void EventAuthoring::validateReferences(const QJsonArray &trees,const QSet<int> &scenes,const QSet<int> &flags){
    std::function<void(QJsonValue,int)> walk=[&](QJsonValue value,int depth){if(depth>64)throw Error("Event nesting is too deep");
        if(value.isArray()){for(const auto &v:value.toArray())walk(v,depth+1);}
        else if(value.isObject()){const auto n=value.toObject();
            const auto t=n["type"].toString();

            if(t=="flag"&&!flags.contains(n["flag"].toInt(-1)))throw Error("Event refers to a missing or deleted flag");
            for(auto i=n.begin();i!=n.end();++i)if(i.value().isArray()||i.value().isObject())walk(i.value(),depth+1);}};
    for (const auto &tree : trees)
        for (int selector : sceneReferences(tree.toObject()["nodes"].toArray()))
            if (!scenes.contains(selector))
                throw Error("Event refers to a missing cutscene");
    walk(trees,0);
}
}
