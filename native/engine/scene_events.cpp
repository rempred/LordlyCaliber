#include "engine/scene_events.h"
#include "engine/new_campaign.h"
#include "engine/event_authoring.h"
#include "engine/retail_event_gate.h"
#include "engine/campaign_script.h"
#include "engine/event_script.h"
#include "engine/scene_program_resources.h"
#include "engine/scenario_resources.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <utility>
#include <QJsonDocument>
#include <algorithm>
#include <functional>
namespace lordly {
namespace {
const QJsonObject &catalog() {
    static const QJsonObject value = [] {
        QFile file(":/game/director/events.json");
        if (!file.open(QIODevice::ReadOnly))
            throw Error("Missing event launch catalog");
        const auto object = QJsonDocument::fromJson(file.readAll()).object();
        if (object["format"] != "lordly-event-sites" || object["version"] != 1 ||
            object["rows"].toArray().size() != SceneEvents::retailRowCount ||
            object["sites"].toArray().size() != 1998)
            throw Error("Invalid event launch catalog");
        return object;
    }();
    return value;
}
QJsonObject rowInfo(int row) {
    const auto rows = catalog()["rows"].toArray();
    if (row < 0 || row >= rows.size() || !rows[row].isObject())
        throw Error("Event row is absent from the catalog");
    return rows[row].toObject();
}
QByteArray decode(const Rom &rom, quint32 key) {
    const quint64 at = quint64(key) + SceneEvents::base;
    if (!key || key >= 0x10000000 || at + 8 > quint64(rom.bytes().size()))
        throw Error("Event row key is outside the ROM");
    const auto size = u32(rom.bytes(), at), decoded = u32(rom.bytes(), at + 4);
    if (size < 4 || size > 1024 * 1024 || !decoded || decoded > 131070 || decoded % 2 ||
        at + 4 + size > quint64(rom.bytes().size()))
        throw Error("Event row exceeds its resource or cursor bounds");
    return decodeLzssSlice(rom.bytes(), qsizetype(at + 8), qsizetype(size - 4), qsizetype(decoded));
}
bool isMissionVictory(const QJsonObject &tree) {
    return tree["id"] == "mission-victory" && tree["group"] == 5;
}
bool unlockBeforeCompletion(const QJsonValue &mission, const QJsonValue &unlocks,
                            const QJsonArray &trees) {
    if (mission.isUndefined() || unlocks.isUndefined())
        return false;
    for (const auto value : trees) {
        const auto tree = value.toObject();
        const auto nodes = tree["nodes"].toArray();
        if (isMissionVictory(tree) && !nodes.isEmpty() &&
            nodes.last().toObject()["type"] == "completeMission")
            return true;
    }
    return false;
}
void migrateMissionCompletion(QJsonObject &flags) {
    for (auto it = flags.begin(); it != flags.end(); ++it) {
        auto edits = it.value().toObject();
        if (!edits.contains("missionName"))
            continue;
        auto trees = edits["trees"].toArray();
        for (qsizetype i = 0; i < trees.size(); ++i) {
            auto tree = trees[i].toObject();
            if (!isMissionVictory(tree))
                continue;
            auto nodes = tree["nodes"].toArray();
            if (nodes.isEmpty())
                continue;
            auto terminal = nodes.last().toObject();
            if (terminal["type"] != "battleResults" && terminal["type"] != "returnToMap")
                continue;
            terminal["type"] = "completeMission";
            nodes.replace(nodes.size() - 1, terminal);
            tree["nodes"] = nodes;
            trees.replace(i, tree);
            edits["trees"] = trees;
            it.value() = edits;
        }
    }
}
bool hasExpandedMissionRows(const QJsonObject &flags) {
    const auto rows = SceneEvents::flagRows(flags);
    for (int row : rows)
        if (row >= SceneEvents::firstCustomRow)
            return true;
    return false;
}
bool hasMissionCompletionStep(const QJsonArray &nodes) {
    for (const auto value : nodes) {
        const auto node = value.toObject();
        if (node["type"] == "completeMission" || hasMissionCompletionStep(node["then"].toArray()) ||
            hasMissionCompletionStep(node["else"].toArray()))
            return true;
    }
    return false;
}
} // namespace
bool SceneEvents::hasMissionCompletion() const {
    for (const auto edit : flags_)
        for (const auto tree : edit.toObject()["trees"].toArray())
            if (hasMissionCompletionStep(tree.toObject()["nodes"].toArray())) return true;
    return false;
}
const QMap<QString, SceneEventSite> &SceneEvents::sites() {
    static const QMap<QString, SceneEventSite> result = [] {
        QMap<QString, SceneEventSite> rows;
        for (const auto value : catalog()["sites"].toArray()) {
            const auto item = value.toObject();
            SceneEventSite site{item["launchSiteId"].toString(),  item["name"].toString(),
                                item["role"].toString(),          item["mission"].toString(),
                                item["retailSceneId"].toString(), item["row"].toInt(),
                                item["offset"].toInt(),           item["selector"].toInt(),
                                item["entryCursor"].toInt(),      item["form"] == "short",
                                item["shared"].toBool()};
            if (site.id.isEmpty() || rows.contains(site.id) || site.row < 0 || site.row >= retailRowCount ||
                site.offset < (site.shortForm ? 2 : 4) || site.offset % 2 || site.selector < 0 ||
                site.selector > 65535)
                throw Error("Invalid or duplicated event launch identity");
            rows[site.id] = site;
        }
        return rows;
    }();
    return result;
}
const SceneEventSite &SceneEvents::site(const QString &id) {
    const auto found = sites().constFind(id);
    if (found == sites().cend())
        throw Error("Event launch site is not in the catalog");
    return found.value();
}
const QVector<SceneEventContext> &SceneEvents::contexts() {
    static const QVector<SceneEventContext> result = [] {
        QVector<SceneEventContext> result;
        for (const auto &v : catalog()["contexts"].toArray()) {
            const auto row = v.toObject();
            SceneEventContext context;
            context.id = row["id"].toString();
            context.site = row["site"].toString();
            context.parent = row["parent"].toString();
            context.invocation = row["invocation"].toInt(-1);
            context.parentInvocation = row["parentInvocation"].toInt(-1);
            context.ticks = qMax(1, row["ticks"].toInt(1));
            const auto translations = row["translations"].toArray();
            for (int i = 0; i < translations.size() && i < 256; ++i)
                if (translations[i].isDouble())
                    context.translations.set(i, quint16(translations[i].toInt()));
            result << context;
        }
        return result;
    }();
    return result;
}
quint32 SceneEvents::retailKey(int row) {
    if(customMissionRow(row))return 0;
    return quint32(rowInfo(row)["key"].toInteger());
}
QByteArray SceneEvents::retailRow(const Rom &rom, int row) {
    // Custom mission programs have no compressed preimage.
    // All six native handler lists initially point at one empty list.
    if(customMissionRow(row))return QByteArray::fromHex("000c000c000c000c000c000cffff");
    const auto info = rowInfo(row);
    const auto key = retailKey(row);
    if (u32(rom.bytes(), base + key) != quint32(info["storedLength"].toInteger()))
        throw Error("The preserved event preimage has changed");
    const auto bytes = decode(rom, key);
    if (bytes.size() != info["decodedLength"].toInt() ||
        sha256(bytes).toUpper() != info["decodedSha256"].toString().toLatin1())
        throw Error("The preserved event preimage differs from the audited program");
    return bytes;
}
QByteArray SceneEvents::readRow(const Rom &rom, int row) {
    if (row < 0 || row >= SceneProgramResources::eventRowCount(rom))
        throw Error("Invalid event directory row");
    return decode(rom, u32(rom.bytes(), SceneProgramResources::eventWord(row)));
}
QByteArray SceneEvents::bindRow(const QByteArray &retail, int row,
                                const QMap<QString, int> &bindings,
                                const QSet<QString> &forceStubs) {
    auto output = retail;
    if (retail.size() % 2)
        throw Error("Event row must contain complete word instructions");
    for (auto it = bindings.cbegin(); it != bindings.cend(); ++it) {
        const auto &entry = site(it.key());
        if (entry.row != row)
            continue;
        const auto at = entry.offset, selector = it.value();
        if (selector < 0 || selector > 65535)
            throw Error("Scene selector exceeds the event operand");
        if (entry.shortForm) {
            if (u8(retail, at - 2) != 0x68 || u8(retail, at - 1) != entry.selector ||
                u8(retail, at) != 0x10)
                throw Error("Short launch no longer matches its audited instruction sequence");
            if (selector <= 255 && !forceStubs.contains(entry.id)) {
                put8(output, at - 1, quint8(selector));
                continue;
            }
            const auto stub = output.size();
            if (stub + 10 > 131070)
                throw Error("Event launch stub exceeds the sixteen-bit cursor");
            const auto out = quint16((stub - (at + 2)) / 2),
                       back = quint16((at + 2 - (stub + 10)) / 2);
            output.replace(at - 2, 4, QByteArray::fromHex("68000200"));
            put8(output, at - 1, quint8(out));
            put8(output, at + 1, quint8(out >> 8));
            QByteArray code = QByteArray::fromHex("68008800100068000200");
            put8(code, 1, quint8(selector));
            put8(code, 3, quint8(selector >> 8));
            put8(code, 5, u8(retail, at + 1));
            put8(code, 7, quint8(back));
            put8(code, 9, quint8(back >> 8));
            output += code;
        } else {
            if (u8(retail, at - 4) != 0x68 || u8(retail, at - 3) != (entry.selector & 255) ||
                u8(retail, at - 2) != 0x88 || u8(retail, at - 1) != (entry.selector >> 8) ||
                u8(retail, at) != 0x10 || u8(retail, at + 1) != 0)
                throw Error("Long launch no longer matches its audited instruction sequence");
            put8(output, at - 3, quint8(selector));
            put8(output, at - 1, quint8(selector >> 8));
        }
    }
    return output;
}
QMap<QString, int> SceneEvents::discoverRow(const QByteArray &retail, const QByteArray &current,
                                            int row) {
    QMap<QString, int> bindings;
    QSet<QString> stubs;
    for (const auto &entry : sites()) {
        if (entry.row != row)
            continue;
        const auto at = entry.offset;
        int selector;
        if (!entry.shortForm)
            selector = u8(current, at - 3) | (int(u8(current, at - 1)) << 8);
        else if (u8(current, at) == 0x10)
            selector = u8(current, at - 1);
        else {
            if (u8(current, at - 2) != 0x68 || u8(current, at) != 2)
                throw Error("Unknown event launch rewrite");
            const auto relative = quint16(u8(current, at - 1) | (int(u8(current, at + 1)) << 8));
            const auto stub = int(quint16((at + 2) / 2 + relative)) * 2;
            if (stub < retail.size() || stub + 10 > current.size())
                throw Error("Event launch stub is outside its allocation");
            stubs.insert(entry.id);
            selector = u8(current, stub + 1) | (int(u8(current, stub + 3)) << 8);
        }
        if (selector != entry.selector || stubs.contains(entry.id))
            bindings[entry.id] = selector;
    }
    if (bindRow(retail, row, bindings, stubs) != current)
        throw Error("Event row contains edits outside supported launch bindings");
    for (auto it = bindings.begin(); it != bindings.end();) {
        if (it.value() == site(it.key()).selector)
            it = bindings.erase(it);
        else
            ++it;
    }
    return bindings;
}
SceneEvents SceneEvents::load(Rom rom) {
    rom.requireSupported();
    if (rom.revision())
        throw Error("Event bindings require US revision zero");
    const int count = SceneProgramResources::eventRowCount(rom);
    SceneEvents result(rom);
    const auto placement = SceneProgramResources::placement(rom);
    if (placement) {
        result.bindings_ = placement->eventBindings;
        result.flags_ = placement->eventFlags;
    }
    const auto catalogRows = catalog()["rows"].toArray();
    for (int row = 0; row < count; ++row) {
        const auto info = row < retailRowCount ? catalogRows[row].toObject() : QJsonObject{};
        const auto key = u32(rom.bytes(), SceneProgramResources::eventWord(row));
        if (key == quint32(info["key"].toInteger()))
            continue;
        if (placement && placement->eventRows.contains(row))
            continue;
        if(customMissionRow(row))throw Error("An unrecognized event row already occupies a custom scenario slot");
        const auto found = discoverRow(retailRow(rom, row), readRow(rom, row), row);
        for (auto it = found.cbegin(); it != found.cend(); ++it)
            result.bindings_[it.key()] = it.value();
    }
    result.original_ = result.bindings_;
    result.originalFlags_ = result.flags_;
    migrateMissionCompletion(result.flags_);
    return result;
}
QSet<int> SceneEvents::flagRows(const QJsonObject &flags) {
    QSet<int> rows;
    for (auto it = flags.begin(); it != flags.end(); ++it) {
        bool ok; const int row = it.key().toInt(&ok);
        if (!ok || QString::number(row) != it.key() || row < 0 || row >= rowCapacity ||
            !it.value().isObject() || it.value().toObject().isEmpty())
            throw Error("Invalid event flag row");
        rows.insert(row);
    }
    return rows;
}
QByteArray SceneEvents::flagRow(const QByteArray &retail, int row, const QJsonObject &flags,bool structural,const QByteArray *enemies) {
    auto edits=flags[QString::number(row)].toObject();
    const auto replacement=edits.take("replace");
    if(!replacement.isUndefined()&&(!replacement.isBool()||!replacement.toBool()))throw Error("Invalid event replacement");
    const auto campaign=edits.take("campaign");
    if(!campaign.isUndefined()) {
        if(row!=1||!campaign.isObject())throw Error("Campaign settings belong to New Game");
        NewCampaign::validate(campaign.toObject());
    }
    QByteArray base=retail;
    if(replacement.toBool()) {
        base=row==0?QByteArray(110,0):row==70?QByteArray(108,0):QByteArray::fromHex("000c000c000c000c000c000cffff");
        if(row==0||row==70) {
            const int endOfTable=base.size()-2;
            if(row==0) {
                // Selector 0 starts New Game when flag 99 is clear.
                base+=QByteArray::fromHex("69636061ac010103680088001201");
            }
            const int noEvent=base.size();
            base+=QByteArray::fromHex("2f00");
            // Native direct dispatch executes base + offset even for zero.
            // Empty arrival and investigation routes must point to a return.
            for(int at=0;at<endOfTable;at+=2)put16(base,at,noEvent);
            put16(base,endOfTable,65535);
            if(row==0)put16(base,0,endOfTable+2);
        }
    }
    const auto mission=edits.take("missionName");
    if(!mission.isUndefined()&&(!customMissionRow(row)||!mission.isString()||
       mission.toString().trimmed().isEmpty()||mission.toString().size()>100))throw Error("Invalid custom mission name");
    if(row>=firstCustomRow&&mission.isUndefined())throw Error("An expanded event row needs a custom mission name");
    const auto customFlags=edits.take("customFlags");
    if(!customFlags.isUndefined()&&(row!=0||!customFlags.isArray()))throw Error("Invalid custom story flag definitions");
    const auto flagNotes=edits.take("flagNotes");
    if(!flagNotes.isUndefined()&&(row!=0||!flagNotes.isObject()))throw Error("Invalid story flag notes");
    const auto trees=edits.take("trees"),triggers=edits.take("triggers");
    const auto gates=edits.take("gates");
    const auto skips=edits.take("skips");
    if(!gates.isUndefined()&&(!gates.isObject()||(!gates.toObject().isEmpty()&&!EventAuthoring::supported(row))))throw Error("Invalid event condition edits");
    if(!skips.isUndefined()&&(!skips.isObject()||(!skips.toObject().isEmpty()&&(row<4||customMissionRow(row)||!EventAuthoring::supported(row)))))throw Error("Invalid skipped event steps");
    if((!trees.isUndefined()&&!trees.isArray())||(!triggers.isUndefined()&&!triggers.isObject()))throw Error("Invalid event authoring data");
    const auto operands=edits.take("operands");
    if(!operands.isUndefined()&&!operands.isObject())throw Error("Invalid event operands");
    if(row==70 && replacement.toBool()) {
        if(!edits.isEmpty()||!trees.isUndefined()||!triggers.isUndefined()||!operands.isUndefined()||!gates.isUndefined()||!skips.isUndefined())throw Error("Investigation routing needs location entry rules");
        return base;
    }
    if(row==0) {if(!trees.isUndefined()||!triggers.isUndefined()||!skips.isUndefined())throw Error("Arrival events use location entry rules");return compileWorldEntries(operands.toObject().isEmpty()?base:EventScript::applyOperands(base,row,operands.toObject()),edits);}
    const auto unlocks=edits.take("unlockNodes");
    if(!unlocks.isUndefined() && !unlocks.isObject())throw Error("Invalid world-node unlock data");
    const auto authoredTrees = trees.toArray();
    const bool completesMission = unlockBeforeCompletion(mission, unlocks, authoredTrees);
    auto source = EventScript::applyOperands(EventScript::apply(base, edits), row, operands.toObject());
    if (!completesMission)
        source = appendWorldUnlocks(source, unlocks.toObject());
    auto compiled = EventAuthoring::compile(source, row, authoredTrees, triggers.toObject(), enemies);
    if (completesMission)
        compiled = appendWorldUnlocks(compiled, unlocks.toObject());
    if (!structural)
        return compiled;
    compiled = RetailEventGate::compile(compiled, base, row, gates.toObject());
    const auto skipMap = skips.toObject();
    if (!skipMap.isEmpty()) {
        const auto validOffsets = EventScript::instructionOffsets(row);
        auto isCmp = [](int op) {
            return op >= 0xa0 && op <= 0xff && QSet<int>{1, 2, 3, 6, 7, 11, 12, 13, 14, 15}.contains(op & 15);
        };
        for (auto it = skipMap.begin(); it != skipMap.end(); ++it) {
            bool anchorOk = false;
            const int anchor = it.key().toInt(&anchorOk);
            if (!anchorOk || QString::number(anchor) != it.key() || anchor < 12 || anchor % 2 ||
                !it.value().isArray() || it.value().toArray().isEmpty())
                throw Error("Invalid skipped event step entry");
            for (const auto &v : it.value().toArray()) {
                const int at = v.toInt(-1);
                if (!v.isDouble() || v.toDouble() != at || at < 12 || at % 2 || at + 2 > base.size() ||
                    at + 2 > compiled.size() || !validOffsets.contains(at))
                    throw Error("Skipped event instruction offset is outside the retail script");
                const int op = u8(compiled, at);
                if (op == 1 || op == 2 || op == 3 || op == 4 || op == 5 || op == 6 || op == 8 ||
                    op == 0x11 || op == 0x12 || op == 0x2d || op == 0x2f || isCmp(op))
                    throw Error("Control-flow instructions cannot be skipped directly");
                put8(compiled, at, 0);
                put8(compiled, at + 1, 0);
            }
        }
    }
    return compiled;
}
QByteArray SceneEvents::program(int row,bool structural,const QByteArray *enemies) const {
    return bindRow(flagRow(retailRow(rom_, row), row, flags_,structural,enemies), row, bindings_);
}
QByteArray SceneEvents::authoredBase(int row) const {
    const auto rowKey = QString::number(row);
    auto edits = flags_[rowKey].toObject();
    const auto trees = edits.take("trees").toArray();
    edits.remove("triggers");
    edits.remove("gates");
    edits.remove("skips");
    if (unlockBeforeCompletion(edits.value("missionName"), edits.value("unlockNodes"), trees))
        edits.remove("unlockNodes");
    return flagRow(retailRow(rom_, row), row, {{rowKey, edits}}, false);
}
QVector<int> SceneEvents::scenarioKeys(int row) const {
    if (customMissionRow(row) && missionName(row).isEmpty()) return {};
    const auto bytes = program(row);
    static const auto stores = QByteArray::fromHex("70e970e7");
    QSet<int> keys;
    for (int at = 0; at + 6 <= bytes.size(); at += 2)
        if (u8(bytes, at) == 0x68 && bytes.mid(at + 2, 4) == stores)
            keys.insert(u8(bytes, at + 1));
    auto result = keys.values();
    std::sort(result.begin(), result.end());
    return result;
}
QVector<int> SceneEvents::scenarioRows(int key) const {
    QVector<int> result;
    if (key < 0 || key > 255) return result;
    for (int row = 2; row < rowCapacity; ++row)
        if (scenarioKeys(row).contains(key)) result << row;
    return result;
}
void SceneEvents::editFlag(int row, int offset, int flag, bool value) {
    const auto retail = retailRow(rom_, row);
    const auto controls = EventScript::flagSteps(retail);
    if (!controls.contains(offset)) throw Error("This event command is not an editable flag control");
    auto edits = flags_.value(QString::number(row)).toObject();
    auto operands=edits["operands"].toObject();
    operands.remove(QString::number(offset));
    if(controls[offset].check)operands.remove(QString("comparison:%1").arg(offset+4));
    if(!controls[offset].check)operands.remove(QString::number(offset+2));
    if(operands.isEmpty())edits.remove("operands");else edits["operands"]=operands;
    auto instruction = edits[QString::number(offset)].toObject();
    if (controls[offset].flag == flag && controls[offset].value == value) {
        instruction.remove("flag"); instruction.remove("value");
    } else { instruction["flag"] = flag; instruction["value"] = value; }
    if (instruction.isEmpty()) edits.remove(QString::number(offset));
    else edits[QString::number(offset)] = instruction;
    auto check=flags_;check[QString::number(row)]=edits;flagRow(retail,row,check);
    if (edits.isEmpty()) flags_.remove(QString::number(row));
    else flags_[QString::number(row)] = edits;
}
void SceneEvents::editBranch(int row, int offset, int target) {
    const auto retail = retailRow(rom_, row);
    const auto controls = EventScript::branchSteps(retail);
    if (!controls.contains(offset)) throw Error("This instruction is not a branch");
    auto edits = flags_[QString::number(row)].toObject();
    auto operands=edits["operands"].toObject();operands.remove(QString::number(offset+controls[offset].length-2));
    if(operands.isEmpty())edits.remove("operands");else edits["operands"]=operands;
    auto instruction = edits[QString::number(offset)].toObject();
    if (target == controls[offset].target) instruction.remove("target");
    else instruction["target"] = target;
    if (instruction.isEmpty()) edits.remove(QString::number(offset));
    else edits[QString::number(offset)] = instruction;
    auto check=flags_;check[QString::number(row)]=edits;flagRow(retail,row,check);
    if (edits.isEmpty()) flags_.remove(QString::number(row));
    else flags_[QString::number(row)] = edits;
}
void SceneEvents::editParameter(int row,int offset,const QString &key,int value,const ScenePrograms &scenes) {
    const auto retail=retailRow(rom_,row);
    // Scene selectors use the existing relocatable launch binding path, including
    // widening a one-byte selector into a stub. Never give two writers that operand.
    for(const auto &launch:sites())if(launch.row==row) {
        const int low=launch.offset-(launch.shortForm?2:4),high=launch.offset-2;
        if((offset==low&&key=="value")||(!launch.shortForm&&offset==high&&key=="value")) {
            const int selector=offset==high&&!launch.shortForm ? (target(launch.id)&255)|(value<<8) : value;
            bind(launch.id,selector,scenes);return;
        }
    }
    auto next=*this;
    const auto current=flagRow(retail,row,flags_,false);
    const auto patch=EventScript::parameterEdit(current,row,offset,key,value);
    auto edits=flags_[QString::number(row)].toObject();
    auto operands=edits["operands"].toObject();
    auto without=edits;without.remove("operands");auto baseFlags=flags_;baseFlags[QString::number(row)]=without;
    const auto baseBytes=flagRow(retail,row,baseFlags,false);
    for(auto p=patch.begin();p!=patch.end();++p) {
        const bool comparison=p.key().startsWith("comparison:");
        const int at=comparison?p.key().mid(11).toInt():p.key().toInt();
        const int baseline=comparison?u8(baseBytes,at)>>4:u8(baseBytes,at+1);
        if(p.value().toInt()==baseline)operands.remove(p.key());else operands[p.key()]=p.value();
    }
    if(operands.isEmpty())edits.remove("operands");else edits["operands"]=operands;
    if(edits.isEmpty())next.flags_.remove(QString::number(row));else next.flags_[QString::number(row)]=edits;
    next.validate(scenes);*this=std::move(next);
}
void SceneEvents::restoreRawOperands(int row, int offset) {
    const auto key = QString::number(row);
    auto edits = flags_.value(key).toObject();
    const auto loaded = originalFlags_.value(key).toObject();
    if (offset < 0) {
        edits.insert("operands", loaded.value("operands"));
        if (loaded.contains("skips"))
            edits.insert("skips", loaded.value("skips"));
        else
            edits.remove("skips");
        // Numeric keys on row 0 are location rules, not instruction offsets.
        if (row != 0) {
            for (const auto &field : edits.keys() + loaded.keys()) {
                bool numeric = false;
                field.toInt(&numeric);
                if (numeric)
                    edits.insert(field, loaded.value(field));
            }
        }
    } else {
        const auto bytes = retailRow(rom_, row);
        QSet<int> parts{offset};
        for (const auto &field : EventScript::parameters(bytes, row, offset))
            for (const auto &part : field.parts)
                parts.insert(part.offset);
        if (row != 0) {
            const auto instruction = QString::number(offset);
            edits.insert(instruction, loaded.value(instruction));
        }
        // The raw view can group a flag operation and its comparison into one step.
        for (const auto &handler : EventScript::display(bytes, row))
            for (const auto &step : handler.steps)
                if (step.offset == offset && step.flag >= 0)
                    for (int n = 2; n < step.length; n += 2)
                        parts.insert(offset + n);
        auto operands = edits.value("operands").toObject();
        const auto original = loaded.value("operands").toObject();
        for (int part : parts) {
            const auto operand = QString::number(part);
            const auto comparison = QString("comparison:%1").arg(part);
            operands.insert(operand, original.value(operand));
            operands.insert(comparison, original.value(comparison));
        }
        if (operands.isEmpty())
            edits.remove("operands");
        else
            edits["operands"] = operands;
    }
    if (edits.isEmpty())
        flags_.remove(key);
    else
        flags_[key] = edits;

    for (const auto &site : sites()) {
        if (site.row != row)
            continue;
        const int low = site.offset - (site.shortForm ? 2 : 4);
        if (offset >= 0 && offset != low && offset != site.offset - 2 && offset != site.offset)
            continue;
        if (original_.contains(site.id))
            bindings_[site.id] = original_.value(site.id);
        else
            bindings_.remove(site.id);
    }
}

void SceneEvents::resetProgram(int row) {
    restoreRawOperands(row);
    restoreFlags(row);
}

void SceneEvents::restoreFlags(int row) {
    const auto original = originalFlags_.value(QString::number(row));
    if (original.isUndefined()) flags_.remove(QString::number(row));
    else flags_[QString::number(row)] = original;
}
void SceneEvents::setWorldRules(int node, const QJsonArray &rules) {
    const auto choices=flagChoices();
    for (const auto rule : rules) {
        const auto entry = rule.toObject();
        const int row = entry["event"].toInt(-1);
        if (row >= firstCustomRow && missionName(row).isEmpty())
            throw Error("The arrival rule refers to a missing custom mission");
        for (const auto condition : entry["conditions"].toArray())
            if (!choices.contains(condition.toObject()["flag"].toInt(-1)))
                throw Error("The arrival rule refers to a missing flag");
    }
    auto entries=flags_["0"].toObject();
    if(rules.isEmpty())entries.remove(QString::number(node));else entries[QString::number(node)]=rules;
    auto test=flags_;test["0"]=entries;flagRow(retailRow(rom_,0),0,test);
    if(entries.isEmpty())flags_.remove("0");else flags_["0"]=entries;
}
bool SceneEvents::worldNodeReplaced(int node) const {
    if (node < 1 || node > 40) return false;
    return flags_["0"].toObject()["replaceNodes"].toObject()[QString::number(node)].toBool();
}
void SceneEvents::setWorldNodeReplace(int node, bool replace) {
    if (node < 1 || node > 40)
        throw Error("Choose a valid World Map location");
    auto entries = flags_["0"].toObject();
    auto rep = entries["replaceNodes"].toObject();
    if (replace)
        rep[QString::number(node)] = true;
    else
        rep.remove(QString::number(node));
    if (rep.isEmpty())
        entries.remove("replaceNodes");
    else
        entries["replaceNodes"] = rep;
    auto test = flags_;
    if (entries.isEmpty()) test.remove("0"); else test["0"] = entries;
    flagRow(retailRow(rom_, 0), 0, test);
    if (entries.isEmpty()) flags_.remove("0"); else flags_["0"] = entries;
}
QString SceneEvents::missionName(int row) const {
    return flags_[QString::number(row)].toObject()["missionName"].toString();
}
int SceneEvents::createMission(int location,int key,const QString &name,int openingScene,int victoryScene,
                               const ScenePrograms &scenes,int prerequisiteFlag) {
    if(location<1||location>40||key<1||key>=ScenarioResources::keyCount||name.trimmed().isEmpty()||name.size()>100)
        throw Error("Choose a map location, battlefield and scenario name");
    int row = firstCustomRow;
    while (row < rowCapacity && flags_.contains(QString::number(row)))
        ++row;
    if (row == rowCapacity)
        throw Error("All 64 new scenario event rows are in use");
    auto next=*this;
    const int flag=next.createFlag(name.trimmed()+" completed");
    next.flags_[QString::number(row)]=QJsonObject{{"missionName",name.trimmed()}};
    next.setTrees(row,EventAuthoring::missionTemplates(key,location,flag,openingScene,victoryScene),scenes);
    QJsonArray conditions;
    if (prerequisiteFlag != -1) {
        if (!flagChoices().contains(prerequisiteFlag))
            throw Error("Choose an existing prerequisite flag");
        conditions.append(QJsonObject{{"flag", prerequisiteFlag}, {"value", true}});
    }
    conditions.append(QJsonObject{{"flag", flag}, {"value", false}});
    auto rules = next.flags_["0"].toObject()[QString::number(location)].toArray();
    rules.append(QJsonObject{{"conditions",conditions},{"event",row},{"clearFrom",0},{"clearTo",0}});
    next.setWorldRules(location, rules);
    next.validate(scenes);*this=std::move(next);return row;
}
void SceneEvents::setTrees(int row,const QJsonArray &trees,const ScenePrograms &scenes){
    auto next=*this;auto edits=next.flags_[QString::number(row)].toObject();
    if(row==1&&!edits["campaign"].toObject().isEmpty()) {
        for(const auto &value:trees) {
            const auto tree=value.toObject();if(tree["id"]!="campaign-opening")continue;
            const auto nodes=tree["nodes"].toArray();
            if(nodes.size()>1&&nodes[1].toObject()["type"]=="startingArmy") {
                auto config=edits["campaign"].toObject();config["army"]=nodes[1].toObject()["army"];edits["campaign"]=config;
            }
        }
    }
    if(trees.isEmpty())edits.remove("trees");else edits["trees"]=trees;
    if(edits.isEmpty())next.flags_.remove(QString::number(row));else next.flags_[QString::number(row)]=edits;
    next.validate(scenes);*this=std::move(next);
}
void SceneEvents::setRetailGate(int row,int comparison,const QJsonObject &gate,const ScenePrograms &scenes){
    auto next=*this;auto edits=next.flags_[QString::number(row)].toObject();auto gates=edits["gates"].toObject();
    if(gate.isEmpty())gates.remove(QString::number(comparison));else gates[QString::number(comparison)]=gate;
    if(gates.isEmpty())edits.remove("gates");else edits["gates"]=gates;
    if(edits.isEmpty())next.flags_.remove(QString::number(row));else next.flags_[QString::number(row)]=edits;
    next.validate(scenes);*this=std::move(next);
}
void SceneEvents::setRetailSkip(int row, int anchorOffset, const QVector<int> &offsets, const ScenePrograms &scenes) {
    auto next = *this;
    auto edits = next.flags_[QString::number(row)].toObject();
    auto skips = edits["skips"].toObject();
    if (offsets.isEmpty()) {
        skips.remove(QString::number(anchorOffset));
    } else {
        auto sorted = offsets;
        std::sort(sorted.begin(), sorted.end());
        sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
        QJsonArray arr;
        for (int pc : sorted) arr.append(pc);
        skips[QString::number(anchorOffset)] = arr;
    }
    if (skips.isEmpty()) edits.remove("skips"); else edits["skips"] = skips;
    if (edits.isEmpty()) next.flags_.remove(QString::number(row)); else next.flags_[QString::number(row)] = edits;
    next.validate(scenes);
    *this = std::move(next);
}
void SceneEvents::setTrigger(int row,int entry,const QJsonObject &trigger,const ScenePrograms &scenes){
    auto next=*this;auto edits=next.flags_[QString::number(row)].toObject(),triggers=edits["triggers"].toObject();
    if(trigger.isEmpty())triggers.remove(QString::number(entry));else triggers[QString::number(entry)]=trigger;
    if(triggers.isEmpty())edits.remove("triggers");else edits["triggers"]=triggers;
    if(edits.isEmpty())next.flags_.remove(QString::number(row));else next.flags_[QString::number(row)]=edits;
    next.validate(scenes);*this=std::move(next);
}
QJsonArray SceneEvents::customFlags()const{return flags_["0"].toObject()["customFlags"].toArray();}
bool SceneEvents::hasCustomFlags()const{
    for(const auto &v:customFlags())
        if(!v.toObject()["deleted"].toBool())return true;
    return false;
}
bool SceneEvents::hasFlagNotes()const{return !flags_["0"].toObject()["flagNotes"].toObject().isEmpty();}
QString SceneEvents::flagNote(int id)const{
    if(id<0||id>=firstCustomFlag)return {};
    return flags_["0"].toObject()["flagNotes"].toObject().value(QString::number(id)).toString();
}
void SceneEvents::setFlagNote(int id,const QString &note){
    if(id<0||id>=firstCustomFlag)throw Error("Project notes apply to retail flags 0–255; rename custom flags directly");
    const auto trimmed=note.trimmed();
    if(trimmed.size()>120||trimmed.contains('\n')||trimmed.contains('\r'))throw Error("Enter a flag note of up to 120 characters");
    auto row=flags_["0"].toObject();auto notes=row["flagNotes"].toObject();
    if(trimmed.isEmpty())notes.remove(QString::number(id));else notes[QString::number(id)]=trimmed;
    if(notes.isEmpty())row.remove("flagNotes");else row["flagNotes"]=notes;
    if(row.isEmpty())flags_.remove("0");else flags_["0"]=row;
}
QString SceneEvents::flagName(int id,int row,int offset)const{
    if(id<firstCustomFlag){
        const auto base=EventScript::flagName(id,row,offset);
        const auto note=flagNote(id);
        return note.isEmpty()?base:QString("%1 · %2").arg(base,note);
    }
    for(const auto &v:customFlags()){const auto flag=v.toObject();if(flag["id"].toInt()==id&&!flag["deleted"].toBool())return QString("Flag %1 (%2)").arg(id).arg(flag["name"].toString());}
    return QString("Unknown custom flag ID %1").arg(id);
}
QMap<int,QString> SceneEvents::flagChoices(int row)const{
    QMap<int,QString> out;for(int i=0;i<256;++i)out[i]=flagName(i,row);
    for(const auto &v:customFlags()){const auto flag=v.toObject();if(!flag["deleted"].toBool())out[flag["id"].toInt()]=flagName(flag["id"].toInt(),row);}return out;
}
namespace {
QString customFlagName(const QString &value){const auto name=value.trimmed();if(name.isEmpty()||name.size()>120||name.contains('\n')||name.contains('\r'))throw Error("Enter a flag name of 1–120 characters");return name;}
void checkFlagName(const QJsonArray &flags,const QString &name,int except=-1){for(const auto &v:flags){const auto f=v.toObject();if(f["id"].toInt()!=except&&!f["deleted"].toBool()&&f["name"].toString().compare(name,Qt::CaseInsensitive)==0)throw Error("A custom flag already uses that name");}}
}
int SceneEvents::createFlag(const QString &value, bool initialOn){
    const auto name=customFlagName(value);auto flags=customFlags();checkFlagName(flags,name);int id=firstCustomFlag;
    for(const auto &v:flags)id=qMax(id,v.toObject()["id"].toInt()+1);
    if(id>=firstCustomFlag+customFlagCapacity)throw Error("All 512 custom flag IDs have been allocated");
    QJsonObject entry{{"id",id},{"name",name}};
    if(initialOn)entry["initialValue"]=true;
    flags<<entry;auto row=flags_["0"].toObject();row["customFlags"]=flags;flags_["0"]=row;return id;
}
bool SceneEvents::flagInitialValue(int id)const{
    if(id<firstCustomFlag)return false;
    for(const auto &v:customFlags()){const auto f=v.toObject();if(f["id"].toInt()==id&&!f["deleted"].toBool())return f["initialValue"].toBool();}
    return false;
}
void SceneEvents::setFlagInitialValue(int id,bool initialOn){
    auto flags=customFlags();bool found=false;
    for(int i=0;i<flags.size();++i){
        auto f=flags[i].toObject();
        if(f["id"].toInt()==id&&!f.value("deleted").toBool()){
            if(initialOn)f["initialValue"]=true;else f.remove("initialValue");
            flags[i]=f;found=true;break;
        }
    }
    if(!found)throw Error("Select a custom flag");
    auto row=flags_["0"].toObject();row["customFlags"]=flags;flags_["0"]=row;
}
QByteArray SceneEvents::customFlagDefaultBytes()const{
    QByteArray out(customFlagCapacity/8,0);
    for(const auto &v:customFlags()){
        const auto f=v.toObject();
        if(f["deleted"].toBool()||!f["initialValue"].toBool())continue;
        const int idx=f["id"].toInt(-1)-firstCustomFlag;
        if(idx>=0&&idx<customFlagCapacity)
            out[idx>>3]=char(quint8(out[idx>>3])|(1U<<(idx&7)));
    }
    return out;
}
void SceneEvents::renameFlag(int id,const QString &value){
    const auto name=customFlagName(value);auto flags=customFlags();checkFlagName(flags,name,id);bool found=false;
    for(int i=0;i<flags.size();++i){auto f=flags[i].toObject();if(f["id"].toInt()==id&&!f.value("deleted").toBool()){f["name"]=name;flags[i]=f;found=true;break;}}
    if(!found)throw Error("Select a custom flag");auto row=flags_["0"].toObject();row["customFlags"]=flags;flags_["0"]=row;
}
void SceneEvents::removeFlag(int id,const ScenePrograms *scenes){
    const auto arrivals=flags_["0"].toObject();
    for(auto it=arrivals.begin();it!=arrivals.end();++it){
        if(it.key()=="customFlags"||it.key()=="flagNotes"||it.key()=="operands"||it.key()=="replace"||it.key()=="replaceNodes")continue;
        for(auto rule:it.value().toArray())for(auto condition:rule.toObject()["conditions"].toArray())
            if(condition.toObject()["flag"].toInt(-1)==id)throw Error("This flag is used by a map location entry rule");
    }
    std::function<bool(const QJsonValue &)> used=[&](const QJsonValue &v){if(v.isArray()){for(const auto &x:v.toArray())if(used(x))return true;}else if(v.isObject()){const auto o=v.toObject();if(o["type"]=="flag"&&o["flag"].toInt(-1)==id)return true;for(auto i=o.begin();i!=o.end();++i)if(used(i.value()))return true;}return false;};
    for(auto row=flags_.begin();row!=flags_.end();++row)if(used(row.value().toObject()["trees"]))throw Error("This flag is used by an event tree");
    for(auto row:flags_)if(used(row.toObject()["gates"]))throw Error("This flag is used by a scenario condition");
    if(scenes){
        auto checkScene=[&](const SceneId &sid,const DirectorProgram &prog){
            for(const auto &c:prog.commands){
                if(c.opcode==0x8e&&c.operands.size()==2&&(c.operands[0]&0xffff0000U)==0x4c430000U&&int(c.operands[0]&0xffffU)==id)
                    throw Error(QString("This flag is set by cutscene “%1”").arg(scenes->displayName(sid)));
                if(c.opcode==0x8f&&c.operands.size()==3&&(c.operands[2]&0xffff0000U)==0x4c430000U&&int(c.operands[2]&0xffffU)==id)
                    throw Error(QString("This flag is checked by cutscene “%1”").arg(scenes->displayName(sid)));
            }
        };
        for(auto it=scenes->plan().cbegin();it!=scenes->plan().cend();++it)
            checkScene(SceneId(it.key()),scenes->program(SceneId(it.key())));
        for(auto it=scenes->authoredScenes().cbegin();it!=scenes->authoredScenes().cend();++it)
            checkScene(SceneId::authored(it.key()),it->current);
    }
    auto definitions=customFlags();bool found=false;for(int i=0;i<definitions.size();++i){auto flag=definitions[i].toObject();if(flag["id"].toInt()==id&&!flag["deleted"].toBool()){flag["deleted"]=true;definitions[i]=flag;found=true;break;}}
    if(!found)throw Error("Select a custom flag");auto row=flags_["0"].toObject();row["customFlags"]=definitions;flags_["0"]=row;
}
void SceneEvents::unlockNodeAfter(int row,int node,bool enabled) {
    if(row<2 || row>=rowCapacity)throw Error("Choose a mission event row for the unlock");
    auto edits=flags_[QString::number(row)].toObject();auto unlocks=edits["unlockNodes"].toObject();
    if(enabled)unlocks[QString::number(node)]=true;else unlocks.remove(QString::number(node));
    if(unlocks.isEmpty())edits.remove("unlockNodes");else edits["unlockNodes"]=unlocks;
    auto check=flags_;check[QString::number(row)]=edits;flagRow(retailRow(rom_,row),row,check);
    if(edits.isEmpty())flags_.remove(QString::number(row));else flags_[QString::number(row)]=edits;
}
QVector<SceneEventReference> SceneEvents::sceneReferences(int row) const {
    QVector<SceneEventReference> result;
    for (const auto &site : sites()) {
        if ((row >= 0 && row != site.row) ||
            flags_[QString::number(site.row)].toObject()["replace"].toBool())
            continue;
        result.append({site.row, target(site.id), site.offset, site.name, {}, {}});
    }
    for (auto it = flags_.cbegin(); it != flags_.cend(); ++it) {
        bool ok = false;
        const int at = it.key().toInt(&ok);
        if (!ok || (row >= 0 && at != row))
            continue;
        const auto trees = it->toObject()["trees"].toArray();
        for (const auto &value : trees) {
            const auto tree = value.toObject();
            const auto refs = EventAuthoring::sceneReferences(tree["nodes"].toArray());
            for (auto [path, selector] : refs.asKeyValueRange())
                result.append({at, selector, -1, tree["name"].toString("Authored rule"),
                               tree["id"].toString(), path});
        }
    }
    return result;
}

int SceneEvents::target(const QString &id) const {
    return bindings_.value(id, site(id).selector);
}
void SceneEvents::bind(const QString &id, int selector, const ScenePrograms &scenes) {
    const auto &entry = site(id);
    auto next = *this;
    if (selector == entry.selector)
        next.bindings_.remove(id);
    else
        next.bindings_[id] = selector;
    next.validate(scenes);
    *this = std::move(next);
}
void SceneEvents::restore(const QString &id) {
    site(id);
    bindings_.remove(id);
}
void SceneEvents::validate(const ScenePrograms &scenes) const {
    const auto campaign=NewCampaign::settings(*this);
    NewCampaign::validate(campaign);
    if(!campaign.isEmpty()) {
        bool openingFound=false;
        for(const auto &value:flags_["1"].toObject()["trees"].toArray()) {
            const auto tree=value.toObject();if(tree["id"]!="campaign-opening")continue;
            openingFound=true;const auto nodes=tree["nodes"].toArray();
            if(tree["group"].toInt(-1)!=0||nodes.size()<3||
               nodes.first().toObject()["type"]!="initializeCampaign"||
               nodes[1].toObject()["type"]!="startingArmy"||
               nodes.last().toObject()["type"]!="beginCampaign")
                throw Error("Keep Initialize campaign settings and the default starting army first, and Begin campaign on world map last. Add opening choices between them.");
        }
        if(!openingFound)throw Error("New Campaign needs its opening event");
    }
    std::function<void(const QJsonValue &,int)> validateCampaignAction=[&](const QJsonValue &value,int row) {
        if(value.isArray())for(const auto &v:value.toArray())validateCampaignAction(v,row);
        if(value.isObject()) {
            const auto n=value.toObject();const auto type=n["type"].toString();
            if(type=="startingArmy"||type=="beginCampaign"||type=="initializeCampaign") {
                if(row!=1||campaign.isEmpty())throw Error("Starting armies can only be assigned in a New Campaign opening");
                if(type=="startingArmy")NewCampaign::armyBytes(campaign,n["army"].toInt(-1));
            }
            for(auto v:n)if(v.isArray()||v.isObject())validateCampaignAction(v,row);
        }
    };
    for(auto row=flags_.begin();row!=flags_.end();++row)validateCampaignAction(row.value().toObject()["trees"],row.key().toInt());
    QSet<int> customIds;QSet<QString> customNames;
    for(const auto &v:customFlags()){const auto f=v.toObject();const int id=f["id"].toInt(-1);const auto name=customFlagName(f["name"].toString());
        if(!v.isObject()||f["id"].toDouble()!=id||id<firstCustomFlag||id>=firstCustomFlag+customFlagCapacity||customIds.contains(id)||
            (f.contains("deleted")&&!f["deleted"].isBool())||(f.contains("initialValue")&&!f["initialValue"].isBool()))throw Error("Invalid custom flag ID");
        customIds.insert(id);if(!f["deleted"].toBool()){if(customNames.contains(name.toCaseFolded()))throw Error("Duplicate custom flag name");customNames.insert(name.toCaseFolded());}}
    for (int row : flagRows(flags_)) flagRow(retailRow(rom_, row), row, flags_);
    const auto choices=flagChoices();const auto arrivals=flags_["0"].toObject();
    for (const auto rules : arrivals) {
        for (const auto rule : rules.toArray()) {
            const auto entry = rule.toObject();
            const int row = entry["event"].toInt(-1);
            if (row >= firstCustomRow && missionName(row).isEmpty())
                throw Error("A location entry rule refers to a missing custom mission");
            for (const auto condition : entry["conditions"].toArray())
                if (!choices.contains(condition.toObject()["flag"].toInt(-1)))
                    throw Error("A location entry rule refers to a missing flag");
        }
    }
    QSet<int> selectors;
    for (const auto &id : scenes.scenes())
        for (const auto selector : scenes.resource(id).selectors)
            selectors.insert(selector);
    const auto flagOptions=flagChoices();const auto availableFlags=QSet<int>(flagOptions.keyBegin(),flagOptions.keyEnd());
    for(auto row=flags_.begin();row!=flags_.end();++row)EventAuthoring::validateReferences(row.value().toObject()["trees"].toArray(),selectors,availableFlags);
    for(auto row:flags_)for(auto gate:row.toObject()["gates"].toObject())
        if(gate.toObject()["mode"]=="if")EventAuthoring::validateReferences({gate.toObject()["condition"]},selectors,availableFlags);
    QSet<int> deletedFlagIds;
    for(const auto &v:customFlags()){const auto f=v.toObject();if(f["deleted"].toBool())deletedFlagIds.insert(f["id"].toInt(-1));}
    if(!deletedFlagIds.isEmpty()){
        auto checkSceneDeleted=[&](const SceneId &sid,const DirectorProgram &prog){
            for(const auto &c:prog.commands){
                if(c.opcode==0x8e&&c.operands.size()==2&&(c.operands[0]&0xffff0000U)==0x4c430000U&&deletedFlagIds.contains(int(c.operands[0]&0xffffU)))
                    throw Error(QString("Cutscene “%1” refers to deleted custom flag %2").arg(scenes.displayName(sid)).arg(c.operands[0]&0xffffU));
                if(c.opcode==0x8f&&c.operands.size()==3&&(c.operands[2]&0xffff0000U)==0x4c430000U&&deletedFlagIds.contains(int(c.operands[2]&0xffffU)))
                    throw Error(QString("Cutscene “%1” refers to deleted custom flag %2").arg(scenes.displayName(sid)).arg(c.operands[2]&0xffffU));
            }
        };
        for(auto it=scenes.plan().cbegin();it!=scenes.plan().cend();++it)
            checkSceneDeleted(SceneId(it.key()),scenes.program(SceneId(it.key())));
        for(auto it=scenes.authoredScenes().cbegin();it!=scenes.authoredScenes().cend();++it)
            checkSceneDeleted(SceneId::authored(it.key()),it->current);
    }
    for (auto it = bindings_.cbegin(); it != bindings_.cend(); ++it) {
        site(it.key());
        if (!selectors.contains(it.value()))
            throw Error(QString("Launch %1 targets an absent scene selector %2")
                            .arg(it.key())
                            .arg(it.value()));
    }
}
bool SceneEvents::hasCampaignEdits(const QJsonObject &flags) {
    if(flags.contains("0")){auto arrival=flags["0"].toObject();arrival.remove("customFlags");arrival.remove("flagNotes");if(!arrival.isEmpty())return true;}
    for(auto row=flags.begin();row!=flags.end();++row) {
        const auto edits=row.value().toObject();
        if(edits.contains("unlockNodes"))return true;
        for(auto it=edits.begin();it!=edits.end();++it)if(it.value().toObject().contains("target"))return true;
    }
    return false;
}
QJsonObject SceneEvents::json() const {
    QJsonObject bindings;
    for (auto it = bindings_.cbegin(); it != bindings_.cend(); ++it)
        bindings[it.key()] = it.value();
    if (flags_.isEmpty()) return {{"version", 1}, {"bindings", bindings}};
    bool parameters=false;for(auto r=flags_.begin();r!=flags_.end();++r)parameters|=r.value().toObject().contains("operands");
    bool authored=false;for(auto r=flags_.begin();r!=flags_.end();++r)authored|=r.value().toObject().contains("trees")||r.value().toObject().contains("triggers");
    bool structural=false;for(auto row:flags_)structural|=row.toObject().contains("gates")||row.toObject().contains("missionName")||row.toObject().contains("skips");
    return {{"version", !NewCampaign::settings(*this).isEmpty() ? 9 : hasExpandedMissionRows(flags_) ? 8 : structural ? 7 : (hasCustomFlags() || hasFlagNotes()) ? 6 : authored ? 5 : parameters ? 4 : hasCampaignEdits(flags_) ? 3 : 2}, {"bindings", bindings}, {"flags", flags_}};
}
void SceneEvents::apply(const QJsonObject &value, const ScenePrograms &scenes) {
    const int version = value["version"].toInt();
    if (version < 1 || version > 9 || !value["bindings"].isObject() ||
        (value["version"].toInt() >= 2 && !value["flags"].isObject()) ||
        (value["version"] == 1 && value.contains("flags")))
        throw Error("Invalid saved event bindings");
    auto next = *this;
    next.flags_ = value["flags"].toObject();
    if (version < 8 && hasExpandedMissionRows(next.flags_))
        throw Error("Expanded event rows require event project version 8");
    migrateMissionCompletion(next.flags_);
    next.bindings_.clear();
    const auto values = value["bindings"].toObject();
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const auto selector = it.value().toInt(-1);
        if (selector < 0 || selector > 65535 || it.value().toDouble() != selector)
            throw Error("Invalid saved event target selector");
        if (selector != site(it.key()).selector)
            next.bindings_[it.key()] = selector;
    }
    next.validate(scenes);
    *this = std::move(next);
}
SceneEventBuild SceneEvents::plan(const QByteArray *enemies) const {
    SceneEventBuild result;
    result.bindings = bindings_;
    result.flags = flags_;
    for (int row : flagRows(flags_)) result.rows[row] = program(row, true, enemies);
    for (auto it = bindings_.cbegin(); it != bindings_.cend(); ++it) {
        const auto row = site(it.key()).row;
        if (!result.rows.contains(row))
            result.rows[row] = program(row, true, enemies);
    }
    return result;
}
int SceneEvents::changedSites() const {
    QSet<QString> keys;
    for (auto it = bindings_.cbegin(); it != bindings_.cend(); ++it)
        keys.insert(it.key());
    for (auto it = original_.cbegin(); it != original_.cend(); ++it)
        keys.insert(it.key());
    int count = 0;
    for (const auto &id : keys)
        count += bindings_.value(id, site(id).selector) != original_.value(id, site(id).selector);
    auto rows = flagRows(flags_); rows.unite(flagRows(originalFlags_));
    for (int row : rows) {
        const auto before = originalFlags_[QString::number(row)].toObject(), after = flags_[QString::number(row)].toObject();
        auto offsets = before.keys();
        for (const auto &key : after.keys()) if (!offsets.contains(key)) offsets << key;
        for (const auto &offset : offsets) count += before[offset] != after[offset];
    }
    return count;
}
} // namespace lordly
