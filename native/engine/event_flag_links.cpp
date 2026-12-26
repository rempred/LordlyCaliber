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
                    throw Error(QString("Event row %1 group %2 table %3 has invalid handler entry %4")
                        .arg(row).arg(group).arg(address(at),address(entry)));
                found[entry]={entry,group,{}, {}};
            }
            if(!ended)throw Error(QString("Event row %1 group %2 has invalid handler table at %3")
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
struct RowFlagFacts {
    struct RawHit {
        int entry = -1, offset = -1, shownOffset = -1, flag = -1, state = -1;
        QString title, authoredId;
        bool read = false;
    };
    struct ProgramReset {
        int entry = -1, offset = -1, shownOffset = -1, targetRow = -1, from = 0, to = 0;
        QString title, authoredId;
    };
    QVector<RawHit> hits;
    QVector<ProgramReset> resets;
};

const RowFlagFacts &analyzeRowFlags(const Rom &rom, const SceneEvents &events, int row,
                                    const QJsonObject &rowCatalogInfo, bool qualified) {
    const QString rowKey = QString::number(row);
    const auto rowEdits = events.flagEdits()[rowKey].toObject();
    const auto retail = SceneEvents::retailRow(rom, row);
    const auto bytes = events.program(row);
    const bool replaced = rowEdits["replace"].toBool();
    const QByteArray treesJson = QJsonDocument(rowEdits["trees"].toArray()).toJson(QJsonDocument::Compact);
    const QByteArray gatesJson = QJsonDocument(rowEdits["gates"].toObject()).toJson(QJsonDocument::Compact);

    static QHash<QByteArray, RowFlagFacts> cache;
    QByteArray cacheKey;
    cacheKey.reserve(bytes.size() + treesJson.size() + gatesJson.size() + 16);
    cacheKey.append(char(row & 0xff)).append(char((row >> 8) & 0xff))
        .append(char(replaced ? 1 : 0)).append(char(qualified ? 1 : 0))
        .append(char(retail.size() & 0xff)).append(char((retail.size() >> 8) & 0xff))
        .append(char(bytes.size() & 0xff)).append(char((bytes.size() >> 8) & 0xff));
    cacheKey.append(bytes);
    cacheKey.append('\0').append(treesJson).append('\0').append(gatesJson);
    if (const auto hit = cache.constFind(cacheKey); hit != cache.cend())
        return *hit;

    RowFlagFacts facts;
    const auto info = replaced ? QJsonObject{} : rowCatalogInfo;
    QSet<int> tables;
    QMap<int, int> gateRegions;
    const auto structural = rowEdits["gates"].toObject();
    for (auto gate = structural.begin(); gate != structural.end(); ++gate) {
        const int original = gate.key().toInt();
        if (gate.value().toObject()["mode"] != "if") continue;
        const int start = RetailEventGate::originalComparison(bytes, original);
        if (start >= 0) gateRegions[start] = original;
    }
    const int gateDirectory = RetailEventGate::directory(bytes);
    auto displayOffset = [&](int offset) {
        if (gateDirectory < 0 || offset >= gateDirectory) return offset;
        auto next = gateRegions.upperBound(offset);
        if (next == gateRegions.begin()) return offset;
        --next;
        return next.value();
    };
    const auto handlers = roots(bytes, retail, row, info, events, qualified, tables);
    auto allowed = replaced ? QSet<int>{} : EventScript::instructionOffsets(row);
    for (int at = replaced ? 0 : retail.size(); at + 1 < bytes.size(); at += 2)
        if (!tables.contains(at)) allowed.insert(at);
    for (int at : tables) allowed.remove(at);

    for (const auto &root : handlers) {
        QMap<QString, Frame> inputs;
        QVector<QString> pending;
        QSet<QString> queued;
        Frame initial;
        initial.pc = root.entry;
        const auto initialKey = key(initial);
        inputs[initialKey] = initial;
        pending << initialKey;
        queued.insert(initialKey);
        int iterations = 0;
        const int budget = qMax(4096, allowed.size() * 128);
        while (!pending.isEmpty()) {
            if (++iterations > budget)
                throw Error(QString("Flag writer analysis exceeded its control-flow limit in program %1 event %2")
                                .arg(row).arg(address(root.entry)));
            const auto id = pending.takeLast();
            queued.remove(id);
            auto frame = inputs[id];
            const int at = frame.pc;
            if (!allowed.contains(at) || at < 0 || at + 1 >= bytes.size()) continue;
            const int op = u8(bytes, at), arg = u8(bytes, at + 1);
            const auto before = frame.registers;
            transfer(frame, bytes);
            QVector<int> next;
            if (op == 8 && RetailEventGate::destination(bytes, at))
                next << *RetailEventGate::destination(bytes, at);
            else if (op == 1)
                next << at + 2 + qint8(arg) * 2;
            else if (comparison(op)) {
                const auto taken = branch(before, op);
                if (!taken || *taken) next << at + 2 + qint8(arg) * 2;
                if (!taken || !*taken) next << at + 2;
            } else if (op == 0x2d)
                next << at + 2 << at + 2 + qint8(arg) * 2;
            else if (op == 2 || op == 3) {
                if (before[0]) {
                    if (op == 3) {
                        if (frame.stack.size() >= 32) continue;
                        frame.stack << Constant{at / 2};
                        frame.returns << true;
                    }
                    next << int(quint16((at + 2) / 2 + (arg << 8) + (*before[0] & 255))) * 2;
                }
            } else if (op == 4) {
                if (!frame.stack.isEmpty()) {
                    const auto cursor = frame.stack.takeLast();
                    frame.returns.removeLast();
                    if (cursor) next << (*cursor + 1) * 2;
                }
            } else if (op == 5) {
                if (frame.stack.size() >= 32) continue;
                frame.stack << before[arg & 7];
                frame.returns << false;
                next << at + 2;
            } else if (op != 0x11 && op != 0x12 && op != 0x2f)
                next << at + 2;
            for (int destination : next) {
                if (!allowed.contains(destination)) continue;
                auto after = frame;
                after.pc = destination;
                const auto target = key(after);
                bool changed = false;
                if (!inputs.contains(target)) {
                    if (inputs.size() >= 32768)
                        throw Error(QString("Flag writer analysis exceeded its context limit in program %1 event %2 at %3")
                                        .arg(row).arg(address(root.entry), address(destination)));
                    inputs[target] = after;
                    changed = true;
                } else {
                    for (int r = 0; r < 8; ++r)
                        if (inputs[target].registers[r] && inputs[target].registers[r] != after.registers[r]) {
                            inputs[target].registers[r] = {};
                            changed = true;
                        }
                    if (after.gateSaved)
                        for (int r = 0; r < 8; ++r)
                            if (inputs[target].gateRegisters[r] && inputs[target].gateRegisters[r] != after.gateRegisters[r]) {
                                inputs[target].gateRegisters[r] = {};
                                changed = true;
                            }
                    for (int n = 0; n < after.stack.size(); ++n)
                        if (inputs[target].stack[n] && inputs[target].stack[n] != after.stack[n]) {
                            inputs[target].stack[n] = {};
                            changed = true;
                        }
                }
                if (changed && !queued.contains(target)) {
                    pending << target;
                    queued.insert(target);
                }
            }
        }
        // Read only converged register states.
        for (const auto &frame : inputs) {
            const int at = frame.pc;
            if (!allowed.contains(at)) continue;
            const int op = u8(bytes, at), arg = u8(bytes, at + 1);
            const auto &before = frame.registers;
            const int shown = displayOffset(at);
            auto recordHit = [&](int writtenFlag, int state, bool read) {
                for (auto &existing : facts.hits) {
                    if (existing.entry == root.entry && existing.shownOffset == shown &&
                        existing.flag == writtenFlag && existing.read == read) {
                        if (existing.state != state) existing.state = -1;
                        return;
                    }
                }
                facts.hits.append({root.entry, at, shown, writtenFlag, state, root.title, root.id, read});
            };
            if (op >= 0x60 && op <= 0x67 && (arg >> 3) == 12 && before[arg & 7]) {
                const int id = qAbs(qint16(*before[arg & 7]));
                if (id < SceneEvents::firstCustomFlag + SceneEvents::customFlagCapacity)
                    recordHit(id, -1, true);
            }
            if (op >= 0x70 && op <= 0x77 && (arg >> 3) == 12 && before[arg & 7] &&
                *before[arg & 7] >= 0 && *before[arg & 7] < 768) {
                recordHit(*before[arg & 7], before[op & 7] ? (*before[op & 7] == 1 ? 1 : 0) : -1, false);
            }
            if (op == 0x12 && before[0]) {
                const int from = *before[0] & 255, to = *before[0] >> 8;
                bool dup = false;
                for (const auto &pr : facts.resets)
                    if (pr.entry == root.entry && pr.shownOffset == shown && pr.targetRow == arg &&
                        pr.from == from && pr.to == to) {
                        dup = true;
                        break;
                    }
                if (!dup)
                    facts.resets.append({root.entry, at, shown, arg, from, to, root.title, root.id});
            }
        }
    }
    if (cache.size() >= 512) cache.clear();
    return *cache.insert(cacheKey, std::move(facts));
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
        const bool qualified=!replaced&&bytes==retail&&!scenes.modified();
        const auto &facts = analyzeRowFlags(rom, events, row, rowIt.value().toObject(), qualified);
        if (!local || row == contextRow) {
            for (const auto &h : facts.hits) {
                if (h.read && !includeReads) continue;
                if (!all && h.flag != flag) continue;
                EventFlagWriter writer;
                writer.row = row;
                writer.offset = h.shownOffset;
                writer.entry = h.entry;
                writer.flag = h.flag;
                writer.state = h.state;
                writer.title = h.title;
                writer.authoredId = h.authoredId;
                writer.programReset = false;
                writer.read = h.read;
                writer.location = EditLocation{"story-event", row, h.shownOffset};
                writer.detail = QString("%1 %2 at %3")
                                    .arg(h.read ? "Read"
                                         : h.state == 1 ? "Set"
                                         : h.state == 0 ? "Clear"
                                                        : "Conditionally set or clear",
                                         events.flagName(h.flag, row, qualified ? h.offset : -1),
                                         address(h.offset));
                result << writer;
            }
        }
        if (includeProgramResets) {
            for (const auto &pr : facts.resets) {
                if ((!local || row == contextRow || pr.targetRow == contextRow) &&
                    flag >= pr.from && flag < pr.to) {
                    bool dup = false;
                    for (const auto &existing : result)
                        if (existing.row == row && existing.entry == pr.entry &&
                            existing.offset == pr.shownOffset && existing.flag == flag &&
                            existing.programReset) {
                            dup = true;
                            break;
                        }
                    if (dup) continue;
                    EventFlagWriter writer;
                    writer.row = row;
                    writer.offset = pr.shownOffset;
                    writer.entry = pr.entry;
                    writer.flag = flag;
                    writer.state = 0;
                    writer.title = pr.title;
                    writer.authoredId = pr.authoredId;
                    writer.programReset = true;
                    writer.read = false;
                    writer.location = EditLocation{"story-event", row, pr.shownOffset};
                    writer.detail = QString("Loading event row %1 clears flags %2 through %3 (upper bound excluded). This is row-reset behavior.")
                                        .arg(pr.targetRow).arg(pr.from).arg(pr.to);
                    result << writer;
                }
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
namespace {
// Scan a single compiled (structural=true) event program for world-map updates
// (0x1b reveal streams, bank 22 Set map location, bank 10 Set/Clear active
// scenario marker) and persistent flag writes (bank 12). NOPed (0x00 0x00)
// skipped instructions are naturally ignored while preserving stream phase.
struct WorldProgramFacts {
    struct NodeEffect {
        int entry = -1, offset = -1, node = -1;
        QString title;
        bool hides = false, clearsMarker = false, opens = false;
        bool isRetail = false;
        int skipAnchor = -1;
        QVector<int> skipOffsets;
        bool sharedChain = false;
    };
    QVector<NodeEffect> nodeEffects;
    QVector<QPair<int, bool>> flags;
};

enum RevealPhase { PhaseLoc = 0, PhaseAct = 1, PhaseNext = 2, PhaseEnd = 3, PhaseUnk = 4 };

int advanceRevealPhase(int p, int v) {
    if (p == PhaseLoc) return v == 255 ? PhaseEnd : PhaseAct;
    if (p == PhaseAct) return PhaseNext;
    if (p == PhaseNext) return v == 255 ? PhaseLoc : PhaseAct;
    return p;
}

struct ChainSkip {
    int anchor = -1;
    QVector<int> offsets;
    bool shared = false;
};

void addWorldNodeEffect(WorldProgramFacts &facts, int entry, int offset, const QString &title,
                        int node, bool hides, bool clearsMarker, bool opens,
                        bool isRetail = false, int skipAnchor = -1,
                        const QVector<int> &skipOffsets = {}, bool sharedChain = false) {
    if (node < 1 || node > 40) return;
    for (const auto &e : facts.nodeEffects) {
        if (e.node == node && e.entry == entry && e.hides == hides &&
            e.clearsMarker == clearsMarker && e.opens == opens && e.skipAnchor == skipAnchor)
            return;
    }
    facts.nodeEffects.append({entry, offset, node, title, hides, clearsMarker, opens,
                              isRetail, skipAnchor, skipOffsets, sharedChain});
}

void scanRevealStreamEffects(const QByteArray &bytes, const QByteArray &retail,
                             const QSet<int> &allowed, const QSet<int> &reachableOffsets,
                             const Root &root, bool skippableRow, int budget,
                             WorldProgramFacts &facts) {
    // Track 0x1b world-map reveal stream phases over reachable instructions (preserving phase across 0x00 NOPs).
    QMap<int, ChainSkip> chainAtAct;
    QMap<int, QPair<int, int>> phaseAt; // pc -> (phaseMask, lastLoc if unique else -1)
    QVector<int> wPending{root.entry};
    QSet<int> wQueued{root.entry};
    phaseAt[root.entry] = {1 << PhaseUnk, -1};
    int wIter = 0;
    while (!wPending.isEmpty() && ++wIter <= budget) {
        const int at = wPending.takeLast();
        wQueued.remove(at);
        if (!reachableOffsets.contains(at) || at + 1 >= bytes.size()) continue;
        const int op = u8(bytes, at), arg = u8(bytes, at + 1);
        const int mask = phaseAt[at].first;
        const int loc = phaseAt[at].second;
        int nextMask = mask, nextLoc = loc;
        if (op == 0x6f) {
            nextMask = 1 << (arg == 0 ? PhaseLoc : PhaseUnk);
            nextLoc = -1;
        } else if (op == 0x1b) {
            if (mask == (1 << PhaseLoc) && arg >= 1 && arg <= 40) {
                nextLoc = arg;
                if (skippableRow && at >= 12 && at + 2 <= retail.size() && !chainAtAct.contains(at + 2)) {
                    QVector<int> offs;
                    QVector<QPair<int, int>> pairs;
                    QVector<int> actPcs;
                    int cp = PhaseLoc, curLoc = -1;
                    bool closed = false;
                    for (int p = at; p + 1 < retail.size() && allowed.contains(p) && u8(bytes, p) == 0x1b; p += 2) {
                        const int v = u8(bytes, p + 1);
                        if (cp == PhaseLoc || cp == PhaseNext) {
                            if (v == 255) {
                                if (cp == PhaseNext) {
                                    offs << p;
                                    closed = true;
                                }
                                break;
                            }
                            if (v >= 1 && v <= 40) {
                                curLoc = v;
                                offs << p;
                                cp = PhaseAct;
                            } else {
                                break;
                            }
                        } else if (cp == PhaseAct) {
                            if (v <= 6) {
                                offs << p;
                                pairs.append({curLoc, v});
                                actPcs << p;
                                cp = PhaseNext;
                            } else {
                                break;
                            }
                        } else {
                            break;
                        }
                    }
                    if (closed && !pairs.isEmpty()) {
                        for (int k = 0; k < pairs.size(); ++k) {
                            bool shared = false;
                            for (int m = 0; m < pairs.size(); ++m) {
                                if (pairs[m].first != pairs[k].first &&
                                    (pairs[m].second == 0 || pairs[m].second == 2 ||
                                     pairs[m].second == 5 || pairs[m].second == 6)) {
                                    shared = true;
                                    break;
                                }
                            }
                            ChainSkip skip;
                            skip.anchor = at;
                            skip.offsets = offs;
                            skip.shared = shared;
                            chainAtAct.insert(actPcs[k], skip);
                        }
                    }
                }
            } else if (mask == (1 << PhaseNext) && arg >= 1 && arg <= 40) {
                nextLoc = arg;
            } else if (mask == (1 << PhaseAct) && loc >= 1 && loc <= 40) {
                ChainSkip ch;
                if (const auto chIt = chainAtAct.constFind(at); chIt != chainAtAct.cend())
                    ch = *chIt;
                const bool hasSkip = ch.anchor >= 0 && !ch.offsets.isEmpty();
                if (arg == 0) addWorldNodeEffect(facts, root.entry, at, root.title, loc, true, false, false,
                                                 hasSkip, ch.anchor, ch.offsets, ch.shared);
                else if (arg == 5) addWorldNodeEffect(facts, root.entry, at, root.title, loc, false, true, false,
                                                      hasSkip, ch.anchor, ch.offsets, ch.shared);
                else if (arg == 2 || arg == 6) addWorldNodeEffect(facts, root.entry, at, root.title, loc, false, false, true,
                                                                  hasSkip, ch.anchor, ch.offsets, ch.shared);
                nextLoc = -1;
            } else {
                nextLoc = -1;
            }
            nextMask = 0;
            for (int p = 0; p <= PhaseUnk; ++p)
                if (mask & (1 << p)) nextMask |= 1 << advanceRevealPhase(p, arg);
        } else if (op == 0x00) {
            // Skipped (NOPed) instruction preserves phase and pending loc unchanged.
        } else if (op == 0x67 || op == 0x7f || op == 0x8f || op == 0x97 || op == 0x9f ||
                   op == 0x28 || (op == 6 && (arg & 7) == 7) || op == 0x10 || op == 0x13) {
            nextMask = 1 << PhaseUnk;
            nextLoc = -1;
        }
        QVector<int> succ;
        if (op == 8 && RetailEventGate::destination(bytes, at))
            succ << *RetailEventGate::destination(bytes, at);
        else if (op == 1)
            succ << at + 2 + qint8(arg) * 2;
        else if (comparison(op) || op == 0x2d)
            succ << at + 2 << at + 2 + qint8(arg) * 2;
        else if (op == 2 || op == 3) {
            if (op == 3) succ << at + 2;
        } else if (op != 4 && op != 0x11 && op != 0x12 && op != 0x2f)
            succ << at + 2;
        for (int to : succ) {
            if (!reachableOffsets.contains(to)) continue;
            if (!phaseAt.contains(to)) {
                phaseAt[to] = {nextMask, nextLoc};
                if (!wQueued.contains(to)) { wPending << to; wQueued.insert(to); }
            } else {
                auto &cur = phaseAt[to];
                const int mergedMask = cur.first | nextMask;
                const int mergedLoc = (cur.second == nextLoc) ? cur.second : -1;
                if (mergedMask != cur.first || mergedLoc != cur.second) {
                    cur = {mergedMask, mergedLoc};
                    if (!wQueued.contains(to)) { wPending << to; wQueued.insert(to); }
                }
            }
        }
    }
}

void scanHandlerWorldEffects(const QByteArray &bytes, const QByteArray &retail,
                             const QSet<int> &allowed, const Root &root,
                             bool skippableRow, WorldProgramFacts &facts) {
    QMap<QString, Frame> inputs;
    QVector<QString> pending;
    QSet<QString> queued;
    Frame initial;
    initial.pc = root.entry;
    const auto initialKey = key(initial);
    inputs[initialKey] = initial;
    pending << initialKey;
    queued.insert(initialKey);
    int iterations = 0;
    const int budget = qMax(4096, allowed.size() * 64);
    while (!pending.isEmpty() && ++iterations <= budget) {
        const auto id = pending.takeLast();
        queued.remove(id);
        auto frame = inputs[id];
        const int at = frame.pc;
        if (!allowed.contains(at) || at < 0 || at + 1 >= bytes.size()) continue;
        const int op = u8(bytes, at), arg = u8(bytes, at + 1);
        const auto before = frame.registers;
        transfer(frame, bytes);
        QVector<int> next;
        if (op == 8 && RetailEventGate::destination(bytes, at))
            next << *RetailEventGate::destination(bytes, at);
        else if (op == 1)
            next << at + 2 + qint8(arg) * 2;
        else if (comparison(op)) {
            const auto taken = branch(before, op);
            if (!taken || *taken) next << at + 2 + qint8(arg) * 2;
            if (!taken || !*taken) next << at + 2;
        } else if (op == 0x2d)
            next << at + 2 << at + 2 + qint8(arg) * 2;
        else if (op == 2 || op == 3) {
            if (before[0]) {
                if (op == 3) {
                    if (frame.stack.size() >= 32) continue;
                    frame.stack << Constant{at / 2};
                    frame.returns << true;
                }
                next << int(quint16((at + 2) / 2 + (arg << 8) + (*before[0] & 255))) * 2;
            }
        } else if (op == 4) {
            if (!frame.stack.isEmpty()) {
                const auto cursor = frame.stack.takeLast();
                frame.returns.removeLast();
                if (cursor) next << (*cursor + 1) * 2;
            }
        } else if (op == 5) {
            if (frame.stack.size() >= 32) continue;
            frame.stack << before[arg & 7];
            frame.returns << false;
            next << at + 2;
        } else if (op != 0x11 && op != 0x12 && op != 0x2f)
            next << at + 2;
        for (int destination : next) {
            if (!allowed.contains(destination)) continue;
            auto after = frame;
            after.pc = destination;
            const auto target = key(after);
            bool changed = false;
            if (!inputs.contains(target)) {
                if (inputs.size() >= 16384) continue;
                inputs[target] = after;
                changed = true;
            } else {
                for (int r = 0; r < 8; ++r)
                    if (inputs[target].registers[r] && inputs[target].registers[r] != after.registers[r]) {
                        inputs[target].registers[r] = {};
                        changed = true;
                    }
                if (after.gateSaved)
                    for (int r = 0; r < 8; ++r)
                        if (inputs[target].gateRegisters[r] &&
                            inputs[target].gateRegisters[r] != after.gateRegisters[r]) {
                            inputs[target].gateRegisters[r] = {};
                            changed = true;
                        }
                for (int n = 0; n < after.stack.size(); ++n)
                    if (inputs[target].stack[n] && inputs[target].stack[n] != after.stack[n]) {
                        inputs[target].stack[n] = {};
                        changed = true;
                    }
            }
            if (changed && !queued.contains(target)) {
                pending << target;
                queued.insert(target);
            }
        }
    }
    // Inspect converged register writes (flags, Set map location, Set/Clear scenario marker).
    QSet<int> reachableOffsets;
    for (const auto &frame : inputs) {
        const int at = frame.pc;
        if (!allowed.contains(at)) continue;
        reachableOffsets.insert(at);
        const int op = u8(bytes, at), arg = u8(bytes, at + 1);
        const auto &before = frame.registers;
        // Bank 12: persistent story flags.
        if (op >= 0x70 && op <= 0x77 && (arg >> 3) == 12 && before[arg & 7] && before[op & 7]) {
            const int fid = *before[arg & 7];
            const bool on = (*before[op & 7] == 1);
            if (fid >= 0 && fid < 768 && !EventFlagLinks::programScoped(fid)) {
                const QPair<int, bool> pair{fid, on};
                if (!facts.flags.contains(pair)) facts.flags << pair;
            }
        }
        // Bank 22: Set map location state (0=Hidden, 1=Cleared, 2=Open for scenario).
        if (op >= 0x70 && op <= 0x77 && (arg >> 3) == 22 && before[arg & 7] && before[op & 7]) {
            const int loc = *before[arg & 7] & 255;
            const int val = *before[op & 7] & 255;
            const bool retailOp = skippableRow && at >= 12 && at + 2 <= retail.size();
            const QVector<int> singleOff = retailOp ? QVector<int>{at} : QVector<int>{};
            if (val == 0) addWorldNodeEffect(facts, root.entry, at, root.title, loc, true, false, false,
                                             retailOp, retailOp ? at : -1, singleOff, false);
            else if (val == 2) addWorldNodeEffect(facts, root.entry, at, root.title, loc, false, false, true,
                                                  retailOp, retailOp ? at : -1, singleOff, false);
        }
        // Alternate bank 10: Set/Clear active scenario marker (0=Clear, 1=Set).
        if (op >= 0x80 && op <= 0x87 && (arg >> 3) == 10 && before[arg & 7] && before[op & 7]) {
            const int loc = *before[arg & 7] & 255;
            const int val = *before[op & 7] & 255;
            const bool retailOp = skippableRow && at >= 12 && at + 2 <= retail.size();
            const QVector<int> singleOff = retailOp ? QVector<int>{at} : QVector<int>{};
            if (val == 0) addWorldNodeEffect(facts, root.entry, at, root.title, loc, false, true, false,
                                             retailOp, retailOp ? at : -1, singleOff, false);
            else if (val == 1) addWorldNodeEffect(facts, root.entry, at, root.title, loc, false, false, true,
                                                  retailOp, retailOp ? at : -1, singleOff, false);
        }
    }
    scanRevealStreamEffects(bytes, retail, allowed, reachableOffsets, root, skippableRow, budget, facts);
}

WorldProgramFacts cacheWorldProgramFacts(QHash<QByteArray, WorldProgramFacts> &cache,
                                         const QByteArray &cacheKey,
                                         const WorldProgramFacts &val) {
    if (cache.size() >= 512) cache.clear();
    cache.insert(cacheKey, val);
    return val;
}

WorldProgramFacts scanWorldAndCompletion(const Rom &rom, const SceneEvents &events, int row,
                                         bool group5Only, bool unskippedRetail = false) {
    WorldProgramFacts facts;
    const auto allRows = catalog()["rows"].toObject();
    const QString rowKey = QString::number(row);
    const bool customRow = SceneEvents::customMissionRow(row);
    if (customRow && events.missionName(row).isEmpty())
        return facts;
    if (!customRow && !allRows.contains(rowKey))
        return facts;
    const auto retail = SceneEvents::retailRow(rom, row);
    const auto bytes = events.program(row, /*structural=*/!unskippedRetail);
    const bool replaced = events.flagEdits()[rowKey].toObject()["replace"].toBool();
    const bool skippableRow =
        row >= 4 && !EventAuthoring::newMissionSlot(row) && EventAuthoring::supported(row) && !replaced;
    // Byte-keyed cache keeps World Map location switching instant while invalidating immediately on any edit.
    static QHash<QByteArray, WorldProgramFacts> cache;
    QByteArray cacheKey;
    cacheKey.reserve(bytes.size() + 10);
    cacheKey.append(char(row & 0xff)).append(char((row >> 8) & 0xff))
        .append(char(group5Only ? 1 : 0)).append(char(replaced ? 1 : 0))
        .append(char(unskippedRetail ? 1 : 0))
        .append(char(retail.size() & 0xff)).append(char((retail.size() >> 8) & 0xff));
    cacheKey.append(bytes);
    if (const auto hit = cache.constFind(cacheKey); hit != cache.cend())
        return *hit;
    // Fast pre-check when only scanning for world-location impacts across all rows.
    if (!group5Only) {
        bool hasWorldOp = false;
        for (int i = 0; i + 1 < bytes.size(); i += 2) {
            const int op = u8(bytes, i), arg = u8(bytes, i + 1);
            if (op == 0x1b || (op >= 0x70 && op <= 0x77 && (arg >> 3) == 22) ||
                (op >= 0x80 && op <= 0x87 && (arg >> 3) == 10)) {
                hasWorldOp = true;
                break;
            }
        }
        if (!hasWorldOp) return cacheWorldProgramFacts(cache, cacheKey, facts);
    }
    const auto info = replaced ? QJsonObject{} : allRows[rowKey].toObject();
    QSet<int> tables;
    QVector<Root> handlers;
    try {
        handlers = roots(bytes, retail, row, info, events, !replaced && bytes == retail, tables);
    } catch (const Error &) {
        return facts;
    }
    auto allowed = replaced ? QSet<int>{} : EventScript::instructionOffsets(row);
    for (int at = replaced ? 0 : retail.size(); at + 1 < bytes.size(); at += 2)
        if (!tables.contains(at)) allowed.insert(at);
    for (int at : tables) allowed.remove(at);

    for (const auto &root : handlers) {
        if (group5Only && root.group != 5)
            continue;
        scanHandlerWorldEffects(bytes, retail, allowed, root, skippableRow, facts);
    }
    return cacheWorldProgramFacts(cache, cacheKey, facts);
}

void addSkipTarget(QVector<QPair<int, QVector<int>>> &list, int anchor, const QVector<int> &offs) {
    if (anchor < 0 || offs.isEmpty()) return;
    for (const auto &existing : list)
        if (existing.first == anchor) return;
    list.append({anchor, offs});
}

bool allTargetsSkipped(const QJsonObject &skips, const QVector<QPair<int, QVector<int>>> &targets) {
    if (targets.isEmpty()) return false;
    for (const auto &t : targets)
        if (!skips.contains(QString::number(t.first))) return false;
    return true;
}
} // namespace

QVector<WorldLocationImpact> EventFlagLinks::worldLocationImpacts(const Rom &rom,
                                                                  const SceneEvents &events,
                                                                  const ScenePrograms &,
                                                                  int node,
                                                                  bool includeSkipped) {
    QVector<WorldLocationImpact> result;
    if (node < 1 || node > 40) return result;
    // Identify which event rows belong to `node` itself so normal self-completion
    // marker clearing (e.g. Row 28 clearing Capitrium's own marker) is not listed
    // as an external lockout.
    QSet<int> ownRows;
    const auto row0Bytes = events.program(0, /*structural=*/true);
    if (row0Bytes.size() >= node * 2 + 2) {
        const int entry = u16(row0Bytes, node * 2);
        QVector<int> pStack{entry};
        QSet<int> pSeen;
        while (!pStack.isEmpty()) {
            const int pc = pStack.takeLast();
            if (pSeen.contains(pc) || pc < 110 || pc + 2 > row0Bytes.size()) continue;
            pSeen.insert(pc);
            const int op = u8(row0Bytes, pc), arg = u8(row0Bytes, pc + 1);
            if (op == 0x12) { ownRows.insert(arg); continue; }
            if (op == 0x2f) continue;
            if (op == 1) { pStack << pc + 2 + qint8(arg) * 2; continue; }
            if (op == 2 && pc >= 2 && u8(row0Bytes, pc - 2) == 0x68) {
                pStack << int(quint16((pc + 2) / 2 + (arg << 8) + u8(row0Bytes, pc - 1))) * 2;
                continue;
            }
            if (comparison(op)) pStack << pc + 2 + qint8(arg) * 2;
            pStack << pc + 2;
        }
    }

    const QString nodeKey = QString::number(node);
    const auto allRows = catalog()["rows"].toObject();
    QVector<int> rowsToScan;
    for (int row = 2; row < SceneEvents::rowCapacity; ++row) {
        if (row == 67 || row == 70) continue;
        const bool custom = SceneEvents::customMissionRow(row);
        if (custom && events.missionName(row).isEmpty()) continue;
        if (!custom && !allRows.contains(QString::number(row))) continue;
        rowsToScan << row;
    }
    for (int row : rowsToScan) {
        const auto rowEdits = events.flagEdits()[QString::number(row)].toObject();
        const bool customUnlock = rowEdits["unlockNodes"].toObject()[nodeKey].toBool();
        const auto skips = rowEdits["skips"].toObject();
        const auto activeFacts = scanWorldAndCompletion(rom, events, row, /*group5Only=*/false, false);
        const auto rawFacts = (includeSkipped && !skips.isEmpty())
                                  ? scanWorldAndCompletion(rom, events, row, /*group5Only=*/false, true)
                                  : activeFacts;
        bool hides = false, clearsMarker = false, opens = customUnlock;
        int bestOffset = -1, bestEntry = -1;
        QString bestTitle;
        for (const auto &ef : activeFacts.nodeEffects) {
            if (ef.node != node) continue;
            const bool externalMarkerClear = ef.clearsMarker && !ownRows.contains(row);
            const bool wasHides = hides;
            if (ef.hides) hides = true;
            if (externalMarkerClear) clearsMarker = true;
            if (ef.opens) opens = true;
            if ((ef.hides || externalMarkerClear || ef.opens) &&
                (bestOffset < 0 || (ef.hides && !wasHides))) {
                bestOffset = ef.offset;
                bestEntry = ef.entry;
                bestTitle = ef.title;
            }
        }
        bool isRetailOpen = false, isRetailHide = false;
        bool rawHides = false, rawClearsMarker = false, rawOpens = false;
        bool openShared = false, hideShared = false;
        QVector<QPair<int, QVector<int>>> openTargets, hideTargets;
        for (const auto &ef : rawFacts.nodeEffects) {
            if (ef.node != node) continue;
            const bool externalMarkerClear = ef.clearsMarker && !ownRows.contains(row);
            if (ef.opens) {
                rawOpens = true;
                if (ef.isRetail) {
                    isRetailOpen = true;
                    addSkipTarget(openTargets, ef.skipAnchor, ef.skipOffsets);
                    if (ef.sharedChain) openShared = true;
                }
            }
            if (ef.hides || externalMarkerClear) {
                if (ef.hides) rawHides = true;
                if (externalMarkerClear) rawClearsMarker = true;
                if (ef.isRetail) {
                    isRetailHide = true;
                    addSkipTarget(hideTargets, ef.skipAnchor, ef.skipOffsets);
                    if (ef.sharedChain) hideShared = true;
                }
            }
            if (bestOffset < 0 && (ef.hides || externalMarkerClear || ef.opens)) {
                bestOffset = ef.offset;
                bestEntry = ef.entry;
                bestTitle = ef.title;
            }
        }
        const bool openSkipped = isRetailOpen && !opens && allTargetsSkipped(skips, openTargets);
        const bool hideSkipped = isRetailHide && !hides && !clearsMarker && allTargetsSkipped(skips, hideTargets);
        if (!includeSkipped) {
            if (!hides && !clearsMarker && !opens)
                continue;
        } else {
            if (!hides && !clearsMarker && !opens && !openSkipped && !hideSkipped)
                continue;
            if (hideSkipped) {
                hides = rawHides;
                clearsMarker = rawClearsMarker;
            }
            if (openSkipped)
                opens = rawOpens;
        }
        if (bestTitle.isEmpty())
            bestTitle = events.missionName(row).isEmpty() ? EventScript::rowName(row) : events.missionName(row);
        QStringList parts;
        if (hides) parts << "hides location";
        if (clearsMarker) parts << "clears active marker";
        if (opens) parts << "opens location";
        QVector<int> compFlags;
        if (includeSkipped) {
            const auto g5 = scanWorldAndCompletion(rom, events, row, /*group5Only=*/true, false);
            QVector<int> primary, secondary;
            for (const auto &p : g5.flags) {
                if (!p.second) continue;
                if ((p.first >= 100 && p.first <= 169) || p.first >= SceneEvents::firstCustomFlag) {
                    if (!primary.contains(p.first)) primary << p.first;
                } else {
                    if (!secondary.contains(p.first)) secondary << p.first;
                }
            }
            compFlags = !primary.isEmpty() ? primary : secondary;
        }
        WorldLocationImpact imp;
        imp.row = row;
        imp.entry = bestEntry;
        imp.offset = bestOffset;
        imp.title = bestTitle;
        imp.detail = parts.join(", ");
        imp.hidesLocation = hides;
        imp.clearsMarker = clearsMarker;
        imp.opensLocation = opens;
        imp.isRetailOpen = isRetailOpen;
        imp.isRetailHide = isRetailHide;
        imp.isCustomUnlock = customUnlock;
        imp.openSkipped = openSkipped;
        imp.hideSkipped = hideSkipped;
        imp.openSharedChain = openShared;
        imp.hideSharedChain = hideShared;
        imp.completionFlags = compFlags;
        imp.openSkipTargets = openTargets;
        imp.hideSkipTargets = hideTargets;
        result.append(std::move(imp));
    }
    return result;
}

RowCompletionSummary EventFlagLinks::completionSummary(const Rom &rom, const SceneEvents &events,
                                                       const ScenePrograms &, int row, int ownNode) {
    RowCompletionSummary out;
    if (row < 2 || row >= SceneEvents::rowCapacity || row == 67 || row == 70)
        return out;
    const auto facts = scanWorldAndCompletion(rom, events, row, /*group5Only=*/true);
    out.flags = facts.flags;
    for (const auto &ef : facts.nodeEffects) {
        if (ef.opens && !out.opensLocations.contains(ef.node))
            out.opensLocations << ef.node;
        if (ef.hides && !out.hidesLocations.contains(ef.node))
            out.hidesLocations << ef.node;
        if (ef.clearsMarker && ef.node != ownNode && !out.clearsOtherMarkers.contains(ef.node))
            out.clearsOtherMarkers << ef.node;
    }
    const auto unlocks = events.flagEdits()[QString::number(row)].toObject()["unlockNodes"].toObject();
    for (auto it = unlocks.begin(); it != unlocks.end(); ++it) {
        if (!it.value().toBool()) continue;
        bool ok = false;
        const int loc = it.key().toInt(&ok);
        if (ok && loc >= 1 && loc <= 40 && !out.opensLocations.contains(loc))
            out.opensLocations << loc;
    }
    std::sort(out.opensLocations.begin(), out.opensLocations.end());
    std::sort(out.hidesLocations.begin(), out.hidesLocations.end());
    std::sort(out.clearsOtherMarkers.begin(), out.clearsOtherMarkers.end());
    return out;
}
}
