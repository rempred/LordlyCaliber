#include "engine/event_flag_links.h"
#include "engine/event_authoring.h"
#include "engine/event_script.h"
#include "engine/retail_event_gate.h"
#include "engine/scene_actions.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>
#include <array>
#include <optional>
namespace lordly {
namespace {
const QJsonObject &catalog() {
    static const auto value=[] { QFile file(":/game/director/event-semantics.json");
        if(!file.open(QIODevice::ReadOnly))throw Error("Missing event descriptions");
        return QJsonDocument::fromJson(file.readAll()).object(); }();
    return value;
}
using Constant = std::optional<int>;
using Registers = std::array<Constant,8>;
struct Frame { int pc=0; Registers registers{},gateRegisters{}; bool gateSaved=false; QVector<Constant> stack; QVector<bool> returns; };
struct Root { int entry=-1,group=-1; QString title,id; };
bool comparison(int op) {
    return op>=0xa0&&QSet<int>{1,2,3,6,7,11,12,13,14,15}.contains(op&15);
}
QString address(int at) { return QString("0x%1").arg(at,4,16,QChar('0')).toUpper(); }
QString key(const Frame &frame) {
    QString result=QString::number(frame.pc);
    if(frame.gateSaved)result+="/gate";
    // Saved data values merge at a join, like registers. Only return cursors
    // distinguish call contexts; keying arbitrary saved values can explode on
    // loops that update a counter before saving it.
    for(int n=0;n<frame.stack.size();++n)result+='/'+(frame.returns[n]&&frame.stack[n]?QString::number(*frame.stack[n]):QString("v"));
    return result;
}
Constant arithmetic(int operation,Constant left,Constant right) {
    if(!left||!right)return {};
    const quint32 a=*left,b=*right;quint32 value=0;
    switch(operation) {case 0:value=a&b;break;case 1:value=a|b;break;
    case 2:value=a+b;break;case 3:value=a-b;break;case 4:value=a*b;break;
    case 5:if(!b)return {};value=a/b;break;case 6:if(!b)return {};value=a%b;break;
    default:return {};}
    return int(value&65535);
}
Constant branch(const Registers &r,int op) {
    const bool single=(op&15)>=12;
    const auto a=r[single?(op&3):((op>>2)&3)];
    const auto b=single?Constant{0}:r[op&3];
    if(!a||!b)return {};
    const int family=op>>4,x=family<12?*a:qint16(*a),y=family<12?*b:qint16(*b);
    switch(family){case 10:return x==y;case 11:return x!=y;case 12:return x>y;
    case 13:return x<y;case 14:return x>=y;case 15:return x<=y;default:return {};}
}
void transfer(Frame &frame,const QByteArray &bytes) {
    const int op=u8(bytes,frame.pc),arg=u8(bytes,frame.pc+1),d=op&7;
    auto &r=frame.registers;
    if(op==8) {
        const int mode=RetailEventGate::transferMode(bytes,frame.pc);
        if(mode==1){frame.gateRegisters=r;frame.gateSaved=true;}
        if(mode==2){r=frame.gateSaved?frame.gateRegisters:Registers{};frame.gateSaved=false;}
    }
    else if(op>=0x68&&op<=0x6f)r[d]=arg;
    else if(op>=0x88&&op<=0x8f)r[d]=r[d]?Constant{(*r[d]&255)|(arg<<8)}:Constant{};
    else if(op>=0x60&&op<=0x67) {
        if(arg<8)r[d]=r[arg&7]?Constant{*r[arg&7]&255}:Constant{};
        else if(arg==0xf7){} // Native unhandled property preserves destination.
        else if((arg>>3)==26)r[d]=0;
        else r[d]={};
    }else if(op>=0x78&&op<=0x7f) {
        if(arg<0xe5||arg>=0xfd)r[d]={};
    }else if(op>=0x90&&op<=0x9f) {
        const bool immediate=op>=0x98;
        r[d]=arithmetic(arg>>(immediate?5:3),r[d],immediate?Constant{arg&31}:r[arg&7]);
    }else if(op==6) {
        r[arg&7]=frame.stack.isEmpty()?Constant{}:frame.stack.takeLast();
        if(!frame.returns.isEmpty())frame.returns.removeLast();
    }else if(op==0x28){r[6]={};r[7]={};}
    else if(op==0x10||op==0x11||op==0x13)r={};
}
QVector<Root> roots(const QByteArray &bytes,const QByteArray &retail,int row,
                    const QJsonObject &info,const SceneEvents &events,bool sourceQualified,
                    QSet<int> &tables) {
    QMap<int,Root> found;QMap<int,QString> titles;
    if(const int directory=RetailEventGate::directory(bytes);directory>=0)
        for(int at=directory;at<u16(bytes,0);at+=2)tables.insert(at);
    for(const auto &value:info["handlers"].toArray()) {
        const auto h=value.toObject();titles[h["entry"].toInt()]=h["title"].toString();
    }
    const bool replaced=events.flagEdits()[QString::number(row)].toObject()["replace"].toBool();
    const auto offsets=replaced?QSet<int>{}:EventScript::instructionOffsets(row);
    // Arrival/investigation and shared People programs have direct pointer tables.
    if(row==0||row==70||row==67) {
        const int header=replaced?(row==0?110:108):offsets.isEmpty()?0:*std::min_element(offsets.begin(),offsets.end());
        for(int at=0;at+1<header;at+=2) {
            tables.insert(at);const int entry=u16(bytes,at);
            if(entry>0&&entry+1<bytes.size()&&entry%2==0&&
               ((replaced&&entry>=header)||offsets.contains(entry)||entry>=retail.size()))found[entry]={entry,-1,{}, {}};
        }
    }else {
        const int groups=u16(bytes,0)==2?1:6;
        for(int group=0;group<groups;++group) {
            tables.insert(group*2);int at=u16(bytes,group*2);bool ended=false;
            for(;at>=groups*2&&at+1<bytes.size()&&at%2==0;at+=2) {
                // Retail training group3 deliberately has no sentinel. Its
                // first handler always yields before the native scheduler can
                // advance into code at0x12 (167 original scheduler/VM cases).
                if(row==68&&group==3&&at==0x12){ended=true;break;}
                tables.insert(at);const int entry=u16(bytes,at);
                if(entry==65535){ended=true;break;}
                if(entry<groups*2||entry+1>=bytes.size()||entry%2)
                    throw Error(QString("Event program %1 group %2 table %3 has invalid handler entry %4")
                        .arg(row).arg(group).arg(address(at),address(entry)));
                found[entry]={entry,group,{}, {}};
            }
            if(!ended)throw Error(QString("Event program %1 group %2 has invalid handler table at %3")
                .arg(row).arg(group).arg(address(at)));
        }
    }
    const auto rowEdits=events.flagEdits()[QString::number(row)].toObject();
    const auto trees=rowEdits["trees"].toArray();
    if(!trees.isEmpty()) {
        const auto positions=EventAuthoring::entries(events.authoredBase(row),row,trees,rowEdits["triggers"].toObject());
        for(const auto &value:trees) {
            const auto tree=value.toObject();const auto id=tree["id"].toString();const int entry=positions.value(id,-1);
            if(found.contains(entry)){found[entry].id=id;found[entry].title=tree["name"].toString();}
        }
    }
    QVector<Root> result;
    for(auto root:found) {
        if(root.title.isEmpty())root.title=sourceQualified?titles.value(root.entry):QString{};
        if(root.title.isEmpty())root.title=QString("%1 · event %2").arg(root.group<0?QString("Shared story logic"):EventScript::groupName(root.group),address(root.entry));
        result<<root;
    }
    return result;
}
}
static QVector<EventFlagWriter> scan(const Rom &rom,const SceneEvents &events,
                                    const ScenePrograms &scenes,int contextRow,int flag,
                                    bool includeProgramResets,int onlyRow=-1,bool includeReads=false) {
    QVector<EventFlagWriter> result;
    const bool all=onlyRow>=0;
    if((flag<0&&!all)||flag>=SceneEvents::firstCustomFlag+SceneEvents::customFlagCapacity)return result;
    const bool local=EventFlagLinks::programScoped(flag);
    auto rows=catalog()["rows"].toObject();
    for(int slot:{2,3})if(!events.missionName(slot).isEmpty())rows[QString::number(slot)]=QJsonObject{};
    for(int slot=SceneEvents::firstCustomRow;slot<SceneEvents::rowCapacity;++slot)
        if(!events.missionName(slot).isEmpty())rows[QString::number(slot)]=QJsonObject{};
    for(auto rowIt=rows.begin();rowIt!=rows.end();++rowIt) {
        const int row=rowIt.key().toInt();
        if(all&&row!=onlyRow)continue;
        if(local&&row!=contextRow) {
            if(!includeProgramResets)continue;
            bool switches=false;
            for(const auto &value:rowIt.value().toObject()["steps"].toArray())
                if((value.toArray()[3].toInt()>>8)==0x12){switches=true;break;}
            if(!switches&&events.flagEdits()[rowIt.key()].toObject()["trees"].toArray().isEmpty())continue;
        }
        // Custom flags are written only by authored event programs. Avoid
        // decoding the whole retail corpus for an unused custom flag.
        if(flag>=256&&row!=0&&events.flagEdits()[rowIt.key()].toObject()["trees"].toArray().isEmpty()&&events.flagEdits()[rowIt.key()].toObject()["gates"].toObject().isEmpty())continue;
        const auto retail=SceneEvents::retailRow(rom,row),bytes=events.program(row);
        const bool replaced=events.flagEdits()[rowIt.key()].toObject()["replace"].toBool();
        const auto info=replaced?QJsonObject{}:rowIt.value().toObject();QSet<int> tables;
        QMap<int,int> gateRegions;
        const auto structural=events.flagEdits()[rowIt.key()].toObject()["gates"].toObject();
        for(auto gate=structural.begin();gate!=structural.end();++gate) {
            const int original=gate.key().toInt();
            if(gate.value().toObject()["mode"]!="if")continue;
            const int start=RetailEventGate::originalComparison(bytes,original);
            if(start>=0)gateRegions[start]=original;
        }
        const int gateDirectory=RetailEventGate::directory(bytes);
        auto displayOffset=[&](int offset){
            if(gateDirectory<0||offset>=gateDirectory)return offset;
            auto next=gateRegions.upperBound(offset);if(next==gateRegions.begin())return offset;
            --next;return next.value();
        };
        const bool qualified=!replaced&&bytes==retail&&!scenes.modified();
        const auto handlers=roots(bytes,retail,row,info,events,qualified,tables);
        auto allowed=replaced?QSet<int>{}:EventScript::instructionOffsets(row);
        for(int at=replaced?0:retail.size();at+1<bytes.size();at+=2)if(!tables.contains(at))allowed.insert(at);
        for(int at:tables)allowed.remove(at);
        for(const auto &root:handlers) {
            QMap<QString,Frame> inputs;QVector<QString> pending;QSet<QString> queued;
            Frame initial;initial.pc=root.entry;const auto initialKey=key(initial);
            inputs[initialKey]=initial;pending<<initialKey;queued.insert(initialKey);
            int iterations=0;const int budget=qMax(4096,allowed.size()*128);
            while(!pending.isEmpty()) {
                if(++iterations>budget)throw Error(QString("Flag writer analysis exceeded its control-flow limit in program %1 event %2")
                    .arg(row).arg(address(root.entry)));
                const auto id=pending.takeLast();queued.remove(id);auto frame=inputs[id];const int at=frame.pc;
                if(!allowed.contains(at)||at<0||at+1>=bytes.size())continue;
                const int op=u8(bytes,at),arg=u8(bytes,at+1);const auto before=frame.registers;
                transfer(frame,bytes);
                QVector<int> next;
                if(op==8&&RetailEventGate::destination(bytes,at))next<<*RetailEventGate::destination(bytes,at);
                else if(op==1)next<<at+2+qint8(arg)*2;
                else if(comparison(op)) {
                    const auto taken=branch(before,op);
                    if(!taken||*taken)next<<at+2+qint8(arg)*2;
                    if(!taken||!*taken)next<<at+2;
                }else if(op==0x2d)next<<at+2<<at+2+qint8(arg)*2;
                else if(op==2||op==3) {
                    if(before[0]) {
                        if(op==3){if(frame.stack.size()>=32)continue;frame.stack<<Constant{at/2};frame.returns<<true;}
                        next<<int(quint16((at+2)/2+(arg<<8)+(*before[0]&255)))*2;
                    }
                }else if(op==4) {
                    if(!frame.stack.isEmpty()){const auto cursor=frame.stack.takeLast();frame.returns.removeLast();if(cursor)next<<(*cursor+1)*2;}
                }else if(op==5) {
                    if(frame.stack.size()>=32)continue;frame.stack<<before[arg&7];frame.returns<<false;next<<at+2;
                }else if(op!=0x11&&op!=0x12&&op!=0x2f)next<<at+2;
                for(int destination:next) {
                    if(!allowed.contains(destination))continue;
                    auto after=frame;after.pc=destination;const auto target=key(after);bool changed=false;
                    if(!inputs.contains(target)){
                        if(inputs.size()>=32768)throw Error(QString("Flag writer analysis exceeded its context limit in program %1 event %2 at %3")
                            .arg(row).arg(address(root.entry),address(destination)));
                        inputs[target]=after;changed=true;
                    }else {
                        for(int r=0;r<8;++r)if(inputs[target].registers[r]&&inputs[target].registers[r]!=after.registers[r]){inputs[target].registers[r]={};changed=true;}
                        if(after.gateSaved)for(int r=0;r<8;++r)if(inputs[target].gateRegisters[r]&&inputs[target].gateRegisters[r]!=after.gateRegisters[r]){inputs[target].gateRegisters[r]={};changed=true;}
                        for(int n=0;n<after.stack.size();++n)if(inputs[target].stack[n]&&inputs[target].stack[n]!=after.stack[n]){inputs[target].stack[n]={};changed=true;}
                    }
                    if(changed&&!queued.contains(target)){pending<<target;queued.insert(target);}
                }
            }
            // Read only converged register states. An early predecessor may
            // temporarily suggest an exact target that a later merge invalidates.
            for(const auto &frame:inputs) {
                const int at=frame.pc;if(!allowed.contains(at))continue;
                const int op=u8(bytes,at),arg=u8(bytes,at+1);const auto &before=frame.registers;
                auto record=[&](int writtenFlag,int state,bool reset,bool read=false) {
                    const int shown=displayOffset(at);
                    for(auto &existing:result)if(existing.row==row&&existing.entry==root.entry&&existing.offset==shown&&existing.flag==writtenFlag&&existing.programReset==reset&&existing.read==read) {
                        if(existing.state!=state)existing.state=-1;return;
                    }
                    EventFlagWriter writer;writer.row=row;writer.offset=shown;writer.entry=root.entry;writer.flag=writtenFlag;writer.state=state;
                    writer.title=root.title;writer.authoredId=root.id;writer.programReset=reset;writer.read=read;
                    writer.location=EditLocation{"story-event",row,shown};
                    writer.detail=reset?QString("Loading event program %1 clears flags %2 through %3 (upper bound excluded). This is program-reset behavior.").arg(arg).arg(*before[0]&255).arg(*before[0]>>8)
                        :QString("%1 %2 at %3").arg(read?"Read":state==1?"Set":state==0?"Clear":"Conditionally set or clear",events.flagName(writtenFlag,row,qualified?at:-1),address(at));
                    result<<writer;
                };
                if(includeReads&&(!local||row==contextRow)&&op>=0x60&&op<=0x67&&(arg>>3)==12&&before[arg&7]){
                    const int id=qAbs(qint16(*before[arg&7]));
                    if(id<SceneEvents::firstCustomFlag+SceneEvents::customFlagCapacity&&(all||id==flag))record(id,-1,false,true);
                }
                if((!local||row==contextRow)&&op>=0x70&&op<=0x77&&(arg>>3)==12&&before[arg&7]&&
                   (all||*before[arg&7]==flag)&&*before[arg&7]>=0&&*before[arg&7]<768)
                    record(*before[arg&7],before[op&7]?(*before[op&7]==1?1:0):-1,false);
                if(includeProgramResets&&op==0x12&&(!local||row==contextRow||arg==contextRow)&&before[0]&&flag>=(*before[0]&255)&&flag<(*before[0]>>8))record(flag,0,true);
            }
        }
    }
    if (includeReads && (!local || contextRow == 0) && (!all || onlyRow == 0)) {
        const auto row0 = events.flagEdits()["0"].toObject();
        for (auto it = row0.cbegin(); it != row0.cend(); ++it) {
            bool okNode = false;
            const int node = it.key().toInt(&okNode);
            if (!okNode || node < 1 || node > 40)
                continue;
            const auto rules = it->toArray();
            for (int r = 0; r < rules.size(); ++r) {
                const auto rule = rules[r].toObject();
                for (const auto &cv : rule["conditions"].toArray()) {
                    const auto cond = cv.toObject();
                    const int condFlag = cond["flag"].toInt(-1);
                    if (condFlag < 0 || (!all && condFlag != flag))
                        continue;
                    EventFlagWriter w;
                    w.row = 0;
                    w.offset = r;
                    w.entry = node;
                    w.flag = condFlag;
                    w.state = cond["value"].toBool() ? 1 : 0;
                    w.read = true;
                    w.title = QString("World Map location %1 · story branch %2").arg(node).arg(r + 1);
                    w.detail = QString("Checks %1 = %2 → Event row %3")
                                   .arg(events.flagName(condFlag, 0),
                                        w.state ? "ON" : "OFF")
                                   .arg(rule["event"].toInt());
                    w.location = EditLocation{"story-branch", node};
                    result << w;
                }
            }
        }
    }
    if (!all && !local) {
        auto inspectScene = [&](const SceneId &sceneId, const DirectorProgram &program) {
            const auto choices = SceneActions::choices(program);
            const auto &res = scenes.resource(sceneId);
            const int sel = res.selectors.value(0, -1);
            for (int i = 0; i < program.commands.size(); ++i) {
                const auto &c = program.commands[i];
                if (c.opcode == 0x8e && c.operands.size() == 2 &&
                    (c.operands[0] & 0xffff0000U) == SceneActions::storyFlagTag) {
                    const int hitFlag = int(c.operands[0] & 0xffffU);
                    if (hitFlag != flag)
                        continue;
                    const int st = c.operands[1] == 1 ? 1 : c.operands[1] == 0 ? 0 : -1;
                    QString branchCtx;
                    for (const auto &ch : choices)
                        if (const int opt = ch.option(i))
                            branchCtx = QString(" · Option %1").arg(opt);
                    EventFlagWriter w;
                    w.flag = hitFlag;
                    w.state = st;
                    w.read = false;
                    w.isCutscene = true;
                    w.offset = int(c.word);
                    w.title = QString("Cutscene %1 · %2").arg(sel).arg(scenes.displayName(sceneId));
                    w.detail = QString("%1 %2%3 at word %4")
                                   .arg(st == 1 ? "Set" : st == 0 ? "Clear" : "Toggle",
                                        events.flagName(hitFlag), branchCtx)
                                   .arg(c.word);
                    w.location = !sceneId.authoredId.isEmpty()
                                     ? EditLocation{"scene", sel, int(c.word), sceneId.authoredId}
                                     : EditLocation{"scene", int(sceneId.nativeKey), int(c.word), {}};
                    result << w;
                } else if (includeReads && c.opcode == 0x8f && c.operands.size() == 3) {
                    const bool tagged = (c.operands[2] & 0xffff0000U) == SceneActions::storyFlagTag;
                    const int hitFlag = tagged ? int(c.operands[2] & 0xffffU)
                                               : int(qint16(c.operands[2] + 0xaa));
                    if (hitFlag != flag || hitFlag < 0 || hitFlag >= 768)
                        continue;
                    EventFlagWriter w;
                    w.flag = hitFlag;
                    w.state = int(c.operands[1]);
                    w.read = true;
                    w.isCutscene = true;
                    w.offset = int(c.word);
                    w.title = QString("Cutscene %1 · %2").arg(sel).arg(scenes.displayName(sceneId));
                    w.detail = QString("Wait for %1 = %2 at word %3")
                                   .arg(events.flagName(hitFlag),
                                        c.operands[1] == 1 ? "ON" : "OFF")
                                   .arg(c.word);
                    w.location = !sceneId.authoredId.isEmpty()
                                     ? EditLocation{"scene", sel, int(c.word), sceneId.authoredId}
                                     : EditLocation{"scene", int(sceneId.nativeKey), int(c.word), {}};
                    result << w;
                }
            }
        };
        for (auto it = scenes.plan().cbegin(); it != scenes.plan().cend(); ++it)
            inspectScene(SceneId(it.key()), scenes.program(SceneId(it.key())));
        for (auto it = scenes.authoredScenes().cbegin(); it != scenes.authoredScenes().cend(); ++it)
            inspectScene(SceneId::authored(it.key()), it->current);
        if (includeReads && flag < 256) {
            for (const auto &entry : scenes.original().entries()) {
                if (scenes.plan().contains(entry.key) ||
                    !scenes.canonical(SceneId(entry.key)).authoredId.isEmpty())
                    continue;
                inspectScene(SceneId(entry.key), entry.program);
            }
        }
    }
    std::sort(result.begin(),result.end(),[](const auto &a,const auto &b){if(a.programReset!=b.programReset)return !a.programReset;
        if(a.isCutscene!=b.isCutscene)return !a.isCutscene;
        if(a.row!=b.row)return a.row<b.row;if(a.entry!=b.entry)return a.entry<b.entry;return a.offset<b.offset;});
    return result;
}
bool EventFlagLinks::programScoped(int flag){return (flag>=170&&flag<=173)||(flag>=200&&flag<=254);}
QVector<EventFlagWriter> EventFlagLinks::referencesInProgram(const Rom &rom,const SceneEvents &events,const ScenePrograms &scenes,int row){
    return scan(rom,events,scenes,row,-1,false,row,true);
}
QVector<EventFlagWriter> EventFlagLinks::references(const Rom &rom,const SceneEvents &events,const ScenePrograms &scenes,int contextRow,int flag){
    return scan(rom,events,scenes,contextRow,flag,true,-1,true);
}
QVector<EventFlagWriter> EventFlagLinks::writers(const Rom &rom,const SceneEvents &events,
                                               const ScenePrograms &scenes,int contextRow,int flag,
                                               bool includeProgramResets) {
    return scan(rom,events,scenes,contextRow,flag,includeProgramResets);
}
QVector<EventFlagWriter> EventFlagLinks::writersInProgram(const Rom &rom,const SceneEvents &events,
                                                       const ScenePrograms &scenes,int row) {
    return scan(rom,events,scenes,row,-1,false,row);
}
}
