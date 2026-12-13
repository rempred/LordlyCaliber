#include "engine/scene_playback_inputs.h"
#include "engine/pose_bank.h"
#include "engine/rom.h"
#include "engine/scene_camera.h"
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMap>
#include <QPair>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <set>
#include <utility>
namespace lordly {
namespace {
QByteArray bytes(const QJsonValue &v, int size) {
    const auto hex = v.toString().toLatin1(), data = QByteArray::fromHex(hex);
    if (!v.isString() || data.size() != size || data.toHex() != hex.toLower())
        throw Error("Playback input has an incomplete byte record");
    return data;
}
float real(const QByteArray &data, int at) { return std::bit_cast<float>(u32(data, at)); }
QByteArray memory(const QJsonArray &regions, quint32 address, int size, bool required = true) {
    for (const auto &value : regions) {
        const auto region = value.toObject();
        const auto base = region["address"].toInteger(-1);
        const auto hex = region["hex"].toString().toLatin1();
        if (base < 0x80000000LL || base > 0x80400000LL || hex.size() % 2) throw Error("Invalid captured memory region");
        const auto data = QByteArray::fromHex(hex);
        if (data.toHex() != hex.toLower() || base + data.size() > 0x80400000LL)
            throw Error("Invalid captured memory bytes");
        if (address >= base && quint64(address) + size <= quint64(base + data.size()))
            return data.mid(address - base, size);
    }
    if (required)
        throw Error(QString("Captured input is missing RAM %1 (%2 bytes)").arg(address, 8, 16, QChar('0')).arg(size));
    return {};
}
SceneCamera camera(const QJsonObject &object) {
    const auto values = object["values"].toArray();
    QByteArray bank(56, 0);
    if (values.size() != 14 || values[0].toDouble() < 1)
        throw Error("Playback camera requires fourteen values and a valid field of view");
    for (int i = 0; i < 14; ++i) {
        if (!values[i].isDouble()) throw Error("Playback camera values must be numbers");
        put32(bank, i * 4, std::bit_cast<quint32>(float(values[i].toDouble())));
    }
    return SceneCamera(bank, float(object["modelScale"].toDouble()));
}

// Playback files carry observations of native records. Validate the JSON types
// before narrowing anything to the corresponding machine field.
constexpr qint64 wordMax = 0xffffffffLL, signedMin = -0x80000000LL, signedMax = 0x7fffffff;
constexpr qint64 lastTick = 29999;

qint64 integer(const QJsonValue &v, qint64 low, qint64 high, const char *field) {
    const auto n = v.toInteger(low - 1);
    if (n < low || n > high)
        throw Error(QString("Playback %1 must be an integer from %2 to %3").arg(field).arg(low).arg(high));
    return n;
}
void fields(const QJsonObject &row, std::initializer_list<const char *> keys, qint64 low, qint64 high) {
    for (const auto key : keys)
        integer(row[key], low, high, key);
}
QJsonArray list(const QJsonValue &value, const char *name, int length = -1) {
    if (!value.isArray() || (length >= 0 && value.toArray().size() != length))
        throw Error(QString("Invalid playback array: %1").arg(name));
    return value.toArray();
}
void numbers(const QJsonValue &value, const char *name, int length, qint64 low, qint64 high) {
    for (const auto &n : list(value, name, length))
        integer(n, low, high, name);
}
QString identity(const QJsonValue &value, const char *name, int limit = 131072) {
    const auto id = value.toString();
    if (id.isEmpty() || id.size() > limit)
        throw Error(QString("Invalid playback identity: %1").arg(name));
    return id;
}
void oneOf(const QJsonValue &value, const char *name, std::initializer_list<const char *> choices) {
    for (const auto choice : choices)
        if (value == choice) return;
    throw Error(QString("Invalid playback %1").arg(name));
}
template<class T> void unique(QSet<T> &seen, const T &key, const char *name) {
    if (seen.contains(key))
        throw Error(QString("Duplicate playback %1").arg(name));
    seen.insert(key);
}
void validateHelper(const QJsonObject &helper) {
    fields(helper, {"address"}, 0, wordMax);
    fields(helper, {"result"}, signedMin, wordMax);
    if (helper["preservesOtherRegisters"] != true)
        throw Error("Dialogue helper must preserve other registers");
    numbers(helper["args"], "helper arguments", -1, 0, wordMax);
    for (const QJsonValue write : list(helper["writes"], "helper writes")) {
        const auto address = integer(write["address"], 0, wordMax, "write address");
        const auto data = list(write["bytes"], "helper bytes");
        if (data.size() > 131072 || address + data.size() > wordMax + 1)
            throw Error("Dialogue helper write exceeds memory");
        for (const QJsonValue v : data) integer(v, 0, 255, "write byte");
    }
    if (helper.contains("registerWrites"))
        for (const QJsonValue write : list(helper["registerWrites"], "register writes")) {
            if (integer(write["register"], 1, 30, "register") == 29)
                throw Error("Dialogue helper cannot change the stack pointer");
            integer(write["value"], 0, wordMax, "register value");
        }
    for (const auto key : {"hi", "lo"})
        if (helper.contains(key)) integer(helper[key], 0, wordMax, key);
}
void validateEvent(const QJsonObject &event) {
    const auto kind = event["kind"];
    if (kind == "request-dispatch" || kind == "request-reset") {
        oneOf(event["context"], "request context", {"A", "B"});
        return;
    }
    oneOf(kind, "producer service", {"menu", "color", "dialogue"});
    identity(event["ownerId"], "owner", 160);
    if (!event["eligible"].isBool()) throw Error("Producer eligibility must be explicit");
    if (kind == "menu") {
        fields(event, {"slot"}, 0, 65535);
        identity(event["entityId"], "menu entity", 160);
        if (event.contains("readiness") && !event["readiness"].isNull()) {
            const auto ready = event["readiness"].toObject();
            fields(ready, {"readyByte"}, 0, 255);
            fields(ready, {"alpha"}, -32768, 32767);
            fields(ready, {"cooldown"}, 0, 65535);
        }
        for (const auto key : {"actionMask", "directionMask"})
            if (event.contains(key)) integer(event[key], 0, 65535, key);
    } else if (kind == "dialogue") {
        const auto service = event["service"];
        oneOf(service, "dialogue service", {"initialize", "callback", "opening", "closing", "priority"});
        if (service == "initialize" || service == "callback") fields(event, {"slot"}, 0, 5);
        if (event.contains("controller") && !event["controller"].isNull())
            fields(event["controller"].toObject(),
                   {"actionMask", "directionMask", "dummyMask", "historyMask", "queueHead"}, 0, 65535);
        if (event.contains("registeredOwners"))
            for (const QJsonValue owner : list(event["registeredOwners"], "registered owners")) {
                integer(owner["slot"], 0, 5, "dialogue slot");
                identity(owner["ownerId"], "registered owner", 160);
            }
        for (const QJsonValue helper : list(event["helpers"], "helpers")) validateHelper(helper.toObject());
        if (event.contains("releaseHelpers"))
            for (const QJsonValue helper : list(event["releaseHelpers"], "release helpers"))
                validateHelper(helper.toObject());
    }
}
void validateHistory(const QJsonValue &events, int through) {
    int previous = -1;
    auto check = [&](const QJsonValue &tick, const QJsonObject &event) {
        oneOf(event["phase"], "service phase", {"before-director", "after-director"});
        const int order = 2 * int(integer(tick, 0, through, "service tick")) + (event["phase"] == "after-director");
        if (order < previous) throw Error("External service history is out of order");
        previous = order;
    };
    if (events.isArray()) {
        for (const QJsonValue event : events.toArray()) {
            check(event["tick"], event.toObject());
            validateEvent(event.toObject());
        }
        return;
    }
    const auto templates = list(events["templates"], "service templates");
    const auto sequence = list(events["sequence"], "service sequence");
    if (sequence.size() > 60000) throw Error("Service sequence is too long");
    for (const QJsonValue entry : templates)
        if (!entry.isObject() || entry.toObject().contains("tick"))
            throw Error("Service templates must be objects without a tick");
    QSet<int> checked;
    for (const QJsonValue entry : sequence) {
        const auto pair = list(entry, "tick/template pair", 2);
        const int index = int(integer(pair[1], 0, templates.size() - 1, "service template"));
        const auto event = templates[index].toObject();
        check(pair[0], event);
        if (!checked.contains(index)) {
            validateEvent(event);
            checked.insert(index);
        }
    }
}
using Occurrences = QSet<QPair<QString, qint64>>;
void checkOccurrence(const QJsonObject &row, Occurrences &seen, bool producer = false,
                     qint64 limit = lastTick) {
    const auto id = identity(row["nodeId"], "command", producer ? 160 : 131072);
    const auto occurrence = integer(row["occurrence"], 0, limit, "occurrence");
    unique(seen, qMakePair(id, occurrence), "command occurrence");
}
void validateProducers(const QJsonObject &value) {
    const int through = int(integer(value["throughTick"], 0, lastTick, "last service tick"));
    if (value.contains("directorLaunch") && (!value["directorLaunch"].isObject() ||
                                             !value["resourceSchedule"].isObject()))
        throw Error("Director initialization requires a resource schedule");
    if (value.contains("initialMenusEmpty") && value["initialMenusEmpty"] != true)
        throw Error("Initial menu slots must be empty");
    if (value.contains("initialRequests"))
        fields(value["initialRequests"].toObject(), {"A", "B"}, signedMin, signedMax);
    for (const QString key : {"menuCreates", "colorCreates", "dialogueCreates"}) {
        if (key == "dialogueCreates" && !value.contains(key)) continue;
        Occurrences seen;
        QSet<QString> owners;
        for (const QJsonValue entry : list(value[key], "producer creations")) {
            const auto row = entry.toObject();
            checkOccurrence(row, seen, true);
            unique(owners, identity(row["ownerId"], "creation owner", 160), "creation owner");
            if (key == "menuCreates") {
                identity(row["entityId"], "menu entity", 160);
                fields(row, {"preset"}, 1, 24);
                fields(row, {"substate"}, 0, 255);
                fields(row, {"selection", "cancel", "optionCount"}, -128, 127);
            } else if (key == "colorCreates") {
                if (row["allocationReady"] != true || row["registrationReturned"] != true)
                    throw Error("Color creation needs allocation and registration");
            } else {
                fields(row, {"slot"}, 0, 5);
                numbers(row["directorWords"], "Director words", 14, 0, wordMax);
                bytes(row["recordHex"], 168);
            }
        }
    }
    validateHistory(value["events"], through);
    for (const QJsonValue entry : list(value["poseCalls"], "pose calls")) {
        const auto row = entry.toObject();
        identity(row["actorId"], "pose actor", 160);
        fields(row, {"bank", "stateIndex"}, -32768, 32767);
        fields(row, {"recordOrdinal"}, 0, 255);
        fields(row, {"opcode"}, 17, 20);
        if (row.contains("projectionReturned") && !row["projectionReturned"].isBool())
            throw Error("Projection outcome must be explicit");
        if (!row.contains("alternate")) continue;
        const auto alt = row["alternate"].toObject();
        if (!alt["childPresent"].isBool() || (alt.contains("metadataPresent") && !alt["metadataPresent"].isBool()))
            throw Error("Invalid alternate pose presence flags");
        if (alt.contains("type")) fields(alt, {"type"}, 0, 65535);
        if (alt.contains("projectedX")) fields(alt, {"projectedX"}, signedMin, signedMax);
        if (alt.contains("predicateKey")) fields(alt, {"predicateKey"}, 4, 5);
        for (const auto key : {"ownerMetaB", "classification"})
            if (alt.contains(key)) integer(alt[key], 0, wordMax, key);
    }
}

void validateTuple(const QJsonObject &row, bool alternate) {
    fields(row, {"sourceArt"}, signedMin, signedMax);
    fields(row, {"flagA"}, 0, 255);
    if (alternate) {
        fields(row, {"ownerContext"}, signedMin, signedMax);
        fields(row, {"flagB"}, -32768, 32767);
    }
}
void validateRegistry(const QJsonObject &registry) {
    for (const QString kind : {"ordinary", "alternate"}) {
        const bool alternate = kind == "alternate";
        std::set<std::array<int, 4>> tuples;
        for (const QJsonValue entry : list(registry[kind], "pose directory")) {
            const auto row = entry.toObject();
            validateTuple(row, alternate);
            if (alternate) fields(row, {"handle"}, 1, 4095);
            if (!tuples.insert({row["sourceArt"].toInt(), row["flagA"].toInt(),
                                alternate ? row["ownerContext"].toInt() : 0,
                                alternate ? row["flagB"].toInt() : 0}).second)
                throw Error("Ambiguous pose registry tuple");
            QSet<qint64> states;
            for (const QJsonValue program : list(row["programs"], "pose programs")) {
                unique(states, integer(program["state"], -32768, 32767, "pose state"), "pose state");
                const auto hex = program["programHex"];
                if (hex.toString().isEmpty()) throw Error("Missing pose program bytes");
                const auto pose = PoseBank::parseProgram(bytes(hex, int(hex.toString().size() / 2)));
                // Launch recordings use the native instruction set, without the extended state jump.
                for (const auto &record : pose.records)
                    if (record.opcode > 21) throw Error("Unsupported playback pose opcode");
            }
        }
    }
}
void validateEffects(const QJsonValue &effects) {
    if (effects.isNull() || effects.isUndefined()) return;
    if (!effects.isObject()) throw Error("Invalid roster effects");
    for (const QString key : {"actors", "rows"}) {
        if (!effects.toObject().contains(key)) continue;
        const bool actor = key == "actors";
        QSet<qint64> changed;
        for (const QJsonValue row : list(effects[key], "roster effects")) {
            const auto index = actor ? "slot" : "ordinal";
            unique(changed, integer(row[index], 0, actor ? 27 : 19, index), "changed record");
            bytes(row[actor ? "beforeRecordHex" : "beforeHex"], actor ? 336 : 248);
            bytes(row[actor ? "afterRecordHex" : "afterHex"], actor ? 336 : 248);
        }
    }
}
void validateRosterState(const QJsonObject &service) {
    for (const QString key : {"appearances", "preparations", "poseEffects", "markerLookups"}) {
        if ((key == "poseEffects" || key == "markerLookups") && !service.contains(key)) continue;
        QSet<qint64> calls;
        for (const QJsonValue row : list(service[key], "roster responses")) {
            if (key == "markerLookups") {
                integer(row["opcode"], signedMin, wordMax, "marker opcode");
            } else {
                integer(row["slot"], signedMin, wordMax, "service slot");
                if (key == "poseEffects") {
                    unique(calls, integer(row["call"], 0, wordMax, "pose call"), "pose call");
                    bytes(row["beforeRecordHex"], 336);
                } else {
                    oneOf(row["status"], "roster response", {"returned", "unavailable"});
                    if (key == "appearances") {
                        numbers(row["halfwords"], "appearance", 4, 0, 65535);
                        integer(row["response"], signedMin, wordMax, "appearance response");
                    } else {
                        numbers(row["values"], "preparation", 5, 0, wordMax);
                        if (row.toObject().contains("localValues"))
                            numbers(row["localValues"], "local preparation", 5, 0, wordMax);
                    }
                }
            }
            validateEffects(row["effects"]);
        }
    }
}
quint32 decimalKey(const QString &key, quint32 low, quint32 high) {
    bool ok = false;
    const auto n = key.toUInt(&ok);
    if (!ok || n < low || n > high || !std::all_of(key.begin(), key.end(),
            [](QChar c) { return c >= '0' && c <= '9'; }))
        throw Error("Invalid playback record key");
    return n;
}
void validateReset(const QJsonObject &row) {
    if (!row["unitHex"].isNull()) bytes(row["unitHex"], 25);
    fields(row, {"sceneRoot"}, 1, 4294940000LL);
    fields(row, {"currentUnit"}, 0, 255);
    auto records = [](const QJsonValue &v, bool children) {
        if (!v.isObject()) throw Error("Missing roster reset record directory");
        const auto dir = v.toObject();
        for (auto it = dir.begin(); it != dir.end(); ++it) {
            decimalKey(it.key(), children ? 1 : 0, children ? wordMax : 99);
            bytes(it.value(), children ? 256 : 52);
        }
    };
    records(row["records"], false);
    records(row["objects"], true);
    for (const auto key : {"releases", "preparations", "decodes", "random"}) list(row[key], key);
    for (const auto key : {"primaryRegistry", "secondaryRegistry"}) {
        const auto pointers = list(row[key], key);
        if (pointers.size() > 256) throw Error("Roster reset registry is too large");
        for (const QJsonValue p : pointers) integer(p, 1, wordMax, key);
    }
    for (const auto key : {"art", "handle", "variant", "orientationA", "orientationB", "context"})
        for (const QJsonValue v : list(row["scratch"][key], key, 9))
            if (!v.isNull()) integer(v, 0, wordMax, key);
    for (const QJsonValue f : list(row["rowFinalizers"], "row finalizers")) {
        integer(f["row"], 0, 19, "finalizer row");
        integer(f["mode"], 0, 1, "finalizer mode");
        oneOf(f["status"], "finalizer status", {"returned", "unavailable"});
        bytes(f["beforeRowHex"], 248);
        bytes(f["afterRowHex"], 248);
        records(f["objects"], true);
    }
    for (const QJsonValue d : list(row["descriptions"], "descriptions")) {
        integer(d["row"], 0, 19, "description row");
        integer(d["variant"], signedMin, wordMax, "description variant");
        integer(d["handle"], 0, wordMax, "description handle");
        bytes(d["rowHex"], 248);
    }
}
void validateRoster(const QJsonObject &roster) {
    fields(roster, {"presentationByte"}, 0, 255);
    fields(roster, {"route"}, -128, 127);
    QSet<qint64> seen;
    for (const QJsonValue entry : list(roster["links"], "roster links")) {
        unique(seen, integer(entry["pointer"], 1, wordMax, "link pointer"), "link pointer");
        fields(entry.toObject(), {"x", "y", "z"}, -32768, 32767);
        const auto height = entry["terrainHeight"];
        if (!entry["allocationSucceeded"].isBool() || (!height.isNull() &&
            (!height.isDouble() || double(float(height.toDouble())) != height.toDouble())))
            throw Error("Roster link requires allocation status and an exact float height or null");
    }
    if (roster.contains("excludedRows"))
        for (const QJsonValue v : list(roster["excludedRows"], "excluded rows", 20))
            if (!v.isNull() && !v.isBool()) throw Error("Invalid roster exclusion");
    if (roster.contains("sceneKey")) fields(roster, {"sceneKey"}, -32768, 32767);
}
void validateActorServices(const QString &key, const QJsonValue &value) {
    const auto rows = list(value, "actor services");
    const bool direct = key == "directActorCreates";
    if (direct && rows.size() > 256) throw Error("Too many direct actor creations");
    Occurrences seen;
    for (const QJsonValue entry : rows) {
        const auto row = entry.toObject();
        checkOccurrence(row, seen, false, direct ? wordMax : lastTick);
        if (direct) {
            numbers(row["words"], "creation command", 10, 0, wordMax);
            identity(row["evidenceReference"], "creation evidence");
            fields(row, {"presentationByte"}, 0, 255);
            fields(row, {"stateIndex"}, 0, 32767);
            if (row["registration"] != "existing" ||
                integer(row["allocationAddress"], 0x80000000LL, 0x80400000LL - 336, "allocation address") % 4)
                throw Error("Actor creation requires an aligned allocation and existing registration");
        } else if (key == "bodyPoseSetups") {
            numbers(row["words"], "body setup", 7, signedMin, wordMax);
            if (row["otherActorsUnchanged"] != true) throw Error("Body setup must preserve other actors");
            bytes(row["recordHex"], 336);
        } else if (key == "subordinateServices") {
            const auto allocations = list(row["allocations"], "allocations");
            const auto preparations = list(row["preparations"], "preparations");
            if (allocations.size() > 2 || preparations.size() > 3)
                throw Error("Too many subordinate service outcomes");
            for (const QJsonValue v : allocations)
                if (!v.isBool()) throw Error("Invalid subordinate allocation");
            for (const QJsonValue p : preparations) {
                validateTuple(p.toObject(), true);
                integer(p["equipment"], 0, 277, "equipment");
                oneOf(p["status"], "preparation status", {"ready", "unavailable", "cache-full"});
            }
        } else if (key == "rosterResets") {
            validateReset(row);
        } else {
            validateRosterState(row);
        }
    }
}
void validateArmyMenu(const QJsonObject &army) {
    auto name = [](const QJsonValue &value) {
        const auto text = value.toString();
        if (!value.isString() || text.size() > 63 || !std::all_of(text.begin(), text.end(),
                [](QChar c) { return c >= ' ' && c <= '~'; }))
            throw Error("Invalid army help name");
    };
    if (army.contains("subject") && !army["subject"].isNull()) fields(army, {"subject"}, 0, 255);
    if (army.contains("peopleUnlocked") && !army["peopleUnlocked"].isNull() && !army["peopleUnlocked"].isBool())
        throw Error("Invalid army help unlock flag");
    if (army.contains("selectedName") && !army["selectedName"].isNull()) name(army["selectedName"]);
    if (army.contains("subjectNames") && !army["subjectNames"].isNull()) {
        if (!army["subjectNames"].isObject()) throw Error("Invalid army help directory");
        const auto names = army["subjectNames"].toObject();
        for (auto it = names.begin(); it != names.end(); ++it) {
            if (QString::number(decimalKey(it.key(), 0, 255)) != it.key())
                throw Error("Invalid army help subject");
            name(it.value());
        }
    }
}

void validateActors(const QJsonObject &actors, bool captured, const ScenePlaybackInputs &input) {
    if (captured) {
        fields(actors, {"sceneMode"}, 0, 255);
        fields(actors, {"observedParserCursor"}, 0, wordMax);
        if (actors["resumeState"] != "unknown" || actors["otherJobOwners"] != "unknown" ||
            actors.contains("otherJobsEmpty") || input.known("existingActors").isObject() ||
            (input.known("externalProducers").isObject() &&
             input.known("capturedResume")["entry"] != "normal-director-continuous"))
            throw Error("Captured snapshot conflicts with launch or scheduler state");
    } else if (actors["otherJobsEmpty"] != true) {
        throw Error("Existing actors require empty unsupported job owners");
    }
    const auto entries = list(actors["slots"], "actor slots", 28);
    QSet<QString> seen;
    for (int slot = 0; slot < entries.size(); ++slot) {
        const auto row = entries[slot];
        if (row.isNull()) continue;
        unique(seen, identity(row["identity"], "actor"), "actor identity");
        const auto record = bytes(row["recordHex"], 336);
        if (u32(record, 0xe4) != quint32(slot)) throw Error("Actor record belongs to another slot");
        for (int offset : {0x11c, 0x120, 0x124})
            if (!std::isfinite(real(record, offset))) throw Error("Nonfinite actor position");
        if (!row["movementHex"].isNull()) {
            const auto motion = bytes(row["movementHex"], 16);
            for (int offset : {0, 4, 8})
                if (!std::isfinite(real(motion, offset))) throw Error("Nonfinite actor movement");
        }
    }
}
void validatePresentation(const QJsonObject &presentation, const QJsonValue &snapshot) {
    const int mode = snapshot["sceneMode"].toInt(-1);
    if ((mode != 0 && mode != 2) ||
        presentation["scope"] != (mode == 2 ? "mode-two-main-actor-geometry" : "mode-zero-main-actor-geometry") ||
        (mode == 0 && presentation["actorCamera"]["modelScale"] != 1))
        throw Error("Captured presentation does not match the snapshot mode");
    camera(presentation["actorCamera"].toObject());
    camera(presentation["registeredCamera"].toObject());
    const auto channels = list(presentation["channels"], "scene channels", 20);
    for (const QJsonValue c : channels) {
        if (c.isNull()) continue;
        if (mode == 2 || c["rotationX"] != 0 || c["rotationY"] != 0 || c["uniformScale"] != 1)
            throw Error("Unsupported captured scene channel");
        for (const auto key : {"translateX", "translateY", "translateZ"})
            if (!c[key].isDouble() || !std::isfinite(float(c[key].toDouble())))
                throw Error("Invalid captured scene translation");
    }
    for (const QJsonValue row : snapshot["slots"].toArray()) {
        if (row.isNull()) continue;
        const auto record = bytes(row["recordHex"], 336);
        const auto scale = real(record, 0x104);
        const auto channel = u8(record, 0x13e);
        if (!std::isfinite(scale) || scale <= 0 || real(record, 0x108) != scale || real(record, 0x10c) != scale ||
            (mode == 0 && (u8(record, 0x13d) || channel >= channels.size() || !channels[channel].isObject())))
            throw Error("Invalid captured actor scale, channel or decoder");
    }
}
void validateResume(const QJsonObject &resume, const ScenePlaybackInputs &input) {
    const auto snapshot = input.known("capturedSnapshot");
    const auto entry = resume["entry"];
    oneOf(entry, "resume entry", {"normal-mode-two-held-movement-window", "normal-mode-two-continuous",
                                 "normal-director-held-movement-query", "normal-director-continuous"});
    const bool modeTwo = entry == "normal-mode-two-held-movement-window" || entry == "normal-mode-two-continuous";
    const bool single = entry == "normal-director-held-movement-query";
    if (input.known("schedulerBranch") != "normal" || snapshot["sceneMode"] != (modeTwo ? 2 : 0) ||
        resume["origin"] != "prospective-captured-state" || resume["registeredCounter"] != 0 ||
        (!single && resume["directorControllerMask"] != 0))
        throw Error("Resume requires a matching captured mode and normal scheduler state");
    fields(resume, {"updates"}, 1, single ? 1 : 30000);
    fields(resume, {"tailTimer"}, -128, -1);
    const auto primary = bytes(resume["primaryOwnerHex"], 0x1cb2);
    if (u8(primary, 0x1cb1)) throw Error("Active captured scheduler owner");
    for (const auto &[offset, count] : std::initializer_list<QPair<int, int>>{{0x1bb4, 20}, {0x1bb0, 1}, {0x19b4, 1}, {0x1a4c, 1},
                                      {0x1a44, 1}, {0x19f4, 20}, {0x1a50, 28}, {0x168, 28},
                                      {0x1d8, 28}, {0x2b8, 28}, {0x1ca4, 1}})
        for (int i = 0; i < count; ++i)
            if (u32(primary, offset + i * 4)) throw Error("Resume requires empty non-actor owner tables");

    // Include the scheduler globals in the overlap check, even for a single update.
    QVector<QPair<qint64, qint64>> ranges{{0x8018fdc0, 0x8018fdc4}, {0x8022a950, 0x8022a99c},
                                          {0x801cfc70, 0x801cfc71}, {0x800e7a32, 0x800e7a33}};
    auto reserve = [&](const QJsonValue &v, int size) {
        const auto address = integer(v, 0x80000000LL, 0x80400000LL - size, "resume address");
        if (address % 4) throw Error("Unaligned resume address");
        for (const auto &[start, end] : ranges)
            if (address < end && start < address + size) throw Error("Overlapping resume memory");
        ranges.append({address, address + size});
    };
    reserve(resume["primaryOwnerAddress"], 0x1cb2);
    if (!(modeTwo && resume["secondaryOwnerAddress"] == 0 && resume["secondaryOwnerHex"].isNull())) {
        const auto secondary = bytes(resume["secondaryOwnerHex"], 0x844);
        if (u32(secondary, 0x824) || u32(secondary, 0x82c) || u8(secondary, 0x840))
            throw Error("Resume requires inactive secondary scheduler fields");
        reserve(resume["secondaryOwnerAddress"], 0x844);
    }
    reserve(resume["menuRootAddress"], 0xd8);
    if (u32(bytes(resume["menuRootHex"], 0xd8), 4)) throw Error("Resume requires an empty selected menu list");
    const auto owners = list(resume["menuOwners"], "menu owners", 14);
    for (int i = 0; i < owners.size(); ++i) {
        const auto pointer = u32(primary, 0x19b8 + 4 * i);
        const auto owner = owners[i];
        if (owner.isNull() ? pointer != 0 : owner["address"].toInteger(-1) != pointer)
            throw Error("Menu owner pointer disagrees with supplied record");
        if (owner.isNull()) continue;
        bytes(owner["recordHex"], 22);
        reserve(qint64(pointer), 22);
    }
    const auto entries = snapshot["slots"].toArray();
    for (int i = 0; i < entries.size(); ++i) {
        const auto actor = u32(primary, 0x18 + 4 * i), job = u32(primary, 0xf8 + 4 * i);
        const auto row = entries[i];
        if (row.isNull()) {
            if (actor || job) throw Error("Empty actor slot has a native owner");
            continue;
        }
        reserve(qint64(actor), 336);
        if (!modeTwo && u8(bytes(row["recordHex"], 336), 0x13d))
            throw Error("Resume requires ordinary captured actors");
        if (row["movementHex"].isNull()) {
            if (job) throw Error("Movement pointer lacks a record");
        } else {
            const auto motion = bytes(row["movementHex"], 16);
            if (u8(motion, 14) || qint16(u16(motion, 12)) <= 1)
                throw Error("Resume requires advancing movement");
            reserve(qint64(job), 16);
        }
    }
    for (const QJsonValue row : input.known("directActorCreates").toArray())
        reserve(row["allocationAddress"], 336);
}

void validateLaunch(const ScenePlaybackInputs &input, const QString &assetId) {
    const auto &json = input.json();
    if (json["schema"] != "ob64-cutscene-launch-inputs.v1" || assetId.isEmpty() || json["assetId"] != assetId)
        throw Error("Playback inputs must match the selected scene asset and launch schema");
    identity(json["invocationId"], "invocation");
    identity(json["sourceIdentity"], "source");
    oneOf(json["evidenceGrade"], "evidence grade", {"Candidate", "Supported", "Verified", "Editor-ready"});
    for (const QString key : {"actorInputRows", "actorProfileGenders", "armyMenu", "existingActors",
                              "capturedSnapshot", "capturedPresentation", "currentUnitMembers",
                              "schedulerBranch", "poseRegistry", "bodyPoseSetups", "subordinateServices",
                              "rosterConstruction", "rosterResets", "rosterStateServices",
                              "externalProducers", "directActorCreates", "capturedResume"}) {
        if (!json.contains(key)) continue;
        const auto group = json[key].toObject();
        if (group["status"] == "unknown") continue;
        const auto value = group["value"];
        if (group["status"] != "known" || value.isUndefined() || value.isNull())
            throw Error(key + " requires known inputs or unknown status");
        if (key == "actorInputRows") {
            for (const QJsonValue row : list(value, "actor inputs", 20)) bytes(row, 248);
        } else if (key == "actorProfileGenders") {
            const auto members = list(value, "actor profiles");
            if (members.size() > 200) throw Error("Too many actor profiles");
            QSet<QPair<QString, qint64>> used;
            for (const QJsonValue row : members) {
                oneOf(row["table"], "profile table", {"persistent", "deployed"});
                const auto index = integer(row["index"], 0, 99, "profile index");
                unique(used, qMakePair(row["table"].toString(), index), "actor profile");
                integer(row["gender"], 0, 255, "profile gender");
            }
        } else if (key == "armyMenu") {
            if (!value.isObject()) throw Error("Invalid army help inputs");
            validateArmyMenu(value.toObject());
        } else if (key == "currentUnitMembers") {
            numbers(value, "unit members", 5, 0, 255);
        } else if (key == "schedulerBranch") {
            oneOf(value, "scheduler branch", {"normal", "alternate"});
        } else if (key == "existingActors" || key == "capturedSnapshot") {
            validateActors(value.toObject(), key == "capturedSnapshot", input);
        } else if (key == "capturedPresentation") {
            validatePresentation(value.toObject(), input.known("capturedSnapshot"));
        } else if (key == "capturedResume") {
            validateResume(value.toObject(), input);
        } else if (key == "poseRegistry") {
            validateRegistry(value.toObject());
        } else if (key == "rosterConstruction") {
            validateRoster(value.toObject());
        } else if (key == "externalProducers") {
            validateProducers(value.toObject());
        } else {
            validateActorServices(key, value);
        }
    }
}
} // namespace
ScenePlaybackInputs ScenePlaybackInputs::parse(const QByteArray &data, const QString &assetId) {
    if (data.size() > 128 * 1024) throw Error("Playback inputs exceed 128 KiB");
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        throw Error("Invalid playback-input JSON: " + error.errorString());
    ScenePlaybackInputs result;
    result.json_ = document.object();
    validateLaunch(result, assetId);
    const auto services = result.services();
    const auto color = services["initialColor"];
    if (!color.isUndefined() && !color.isNull()) {
        identity(color["ownerId"], "color owner", 160);
        bytes(color["recordHex"], 12);
    }
    if (services.contains("resourceSchedule")) {
        if (!services["initialDialogue"].isObject())
            throw Error("Resource scheduling requires initial dialogue memory");
        const auto schedule = services["resourceSchedule"].toObject();
        if (schedule.contains("directorSlot")) fields(schedule, {"directorSlot"}, 0, 5);
        if (schedule.contains("directorCallback")) fields(schedule, {"directorCallback"}, 0, wordMax);
        if (schedule["dialogueChoicePolicy"] == "sequence")
            numbers(schedule["dialogueChoiceSequence"], "dialogue choices", -1, 1, 2);
        const auto controller = schedule["controller"].toObject();
        const auto limit = controller["throughPass"].toInt(-1);
        if (schedule["kind"] != "resident-resource-pass-v1" || limit < 0 || limit > 29999)
            throw Error("Playback input requires a bounded resource controller");
        int previous = -1;
        for (const auto &value : controller["changes"].toArray()) {
            const auto row = value.toObject();
            const int at = row["pass"].toInt(-1);
            if (at <= previous || at > limit || (previous < 0 && at != 0))
                throw Error("Playback controller changes must start at zero and increase");
            fields(row, {"actionMask", "directionMask", "historyMask", "dummyMask"}, 0, 65535);
            result.controls_.append({at, quint16(row["actionMask"].toInt()),
                quint16(row["directionMask"].toInt()), quint16(row["historyMask"].toInt())});
            previous = at;
        }
        if (result.controls_.isEmpty()) throw Error("Playback controller history is empty");
    }
    return result;
}
QJsonValue ScenePlaybackInputs::known(const QString &name) const {
    const auto group = json_[name].toObject();
    return group["status"] == "known" ? group["value"] : QJsonValue{};
}
QJsonObject ScenePlaybackInputs::services() const {
    const auto external = known("externalProducers");
    return external.isObject() ? external.toObject() : known("capturedResume").toObject()["resourceServices"].toObject();
}
quint16 ScenePlaybackInputs::textSpeed(quint16 fallback) const {
    const auto initial = services()["initialDialogue"].toObject();
    return initial.isEmpty() ? fallback : u16(memory(initial["memory"].toArray(), 0x800e9c0c, 2), 0);
}
bool ScenePlaybackInputs::automaticPages() const {
    return services()["resourceSchedule"].toObject()["pageAdvancePolicy"] == "automatic";
}
int ScenePlaybackInputs::choice(int index) const {
    const auto schedule = services()["resourceSchedule"].toObject();
    const auto policy = schedule["dialogueChoicePolicy"].toString();
    if (policy == "first") return 1;
    if (policy == "second") return 2;
    if (policy == "sequence") {
        const auto choices = schedule["dialogueChoiceSequence"].toArray();
        return index < choices.size() ? choices[index].toInt(1) : 1;
    }
    return 0;
}
std::array<qint16, 3> ScenePlaybackInputs::globalColor() const {
    const auto world = services()["directorLaunch"].toObject()["world"].toObject();
    return {qint16(world["red"].toInt(255)), qint16(world["green"].toInt(255)), qint16(world["blue"].toInt(255))};
}
bool ScenePlaybackInputs::omitBackground() const {
    return services()["framebuffer"].toObject()["backgroundPolicy"] == "omit";
}
int ScenePlaybackInputs::updateLimit() const {
    if (resumeLimit() >= 0) return resumeLimit();
    const auto controller = services()["resourceSchedule"].toObject()["controller"].toObject();
    return controller.isEmpty() ? -1 : controller["throughPass"].toInt() + 1;
}
QString ScenePlaybackInputs::description() const {
    auto result = QString("Playback inputs: %1\nSource: %2 · declared %3")
        .arg(json_["invocationId"].toString(), json_["sourceIdentity"].toString(), json_["evidenceGrade"].toString());
    if (captured() && !known("actorInputRows").isArray()) result += "\nCaptured body artwork uses class-default equipment when army rows are absent.";
    if (captured() && !known("capturedPresentation").isObject()) result += "\nCamera and lighting use editor defaults; they were not captured.";
    return result;
}
int ScenePlaybackInputs::mode(int fallback) const {
    if (captured()) return known("capturedSnapshot").toObject()["sceneMode"].toInt(fallback);
    return known("externalProducers").toObject()["directorLaunch"].toObject()["sceneMode"].toInt(fallback);
}
void ScenePlaybackInputs::configure(ScenePlaybackStart &start, SceneCameras &cameras) const {
    start.mode = mode(start.mode);
    if (known("schedulerBranch").isString()) start.alternate = known("schedulerBranch") == "alternate";
    const auto resume = known("capturedResume").toObject();
    if (!resume.isEmpty()) start.delayedCounter = quint8(resume["tailTimer"].toInt());
    if (!resume.isEmpty() && start.mode == 2) {
        const auto scheduler = resume["nativeScheduler"].toObject();
        const auto expected = resume["entry"] == "normal-mode-two-continuous" ? "native-captured-continuous-v1" : "native-held-movement-v1";
        if (scheduler["kind"] != expected) throw Error("Captured mode-two resume requires native scheduler memory");
        const auto regions = scheduler["memory"].toArray();
        start.sceneFlags = u32(memory(regions, 0x80197b14, 4), 0);
        if (*start.sceneFlags & 8) throw Error("Captured movement requires its proximity helper inputs");
        const auto bank = memory(regions, 0x8022a720, 144);
        const auto scale = cameras.actor().modelScale();
        const auto actor = SceneCamera(bank.first(56), scale);
        cameras = SceneCameras(actor, SceneCamera(bank.mid(88,56), scale), actor);
    }
    const auto launch = known("externalProducers").toObject()["directorLaunch"].toObject();
    if (!launch.isEmpty()) {
        const auto kind = launch["kind"].toString();
        if (!((start.mode == 0 && (kind == "mode-zero-director-v1" || kind == "rom-mode-zero-director-v1")) ||
              (start.mode == 2 && kind == "rom-mode-two-director-v1")))
            throw Error("Playback launch requires a supported Director mode");
        const auto world = launch["world"].toObject();
        for (const auto field : {"mapKind", "scenarioByte", "red", "green", "blue"}) {
            const double value = world[field].toDouble(-1);
            if (value < 0 || value > 255 || value != std::floor(value))
                throw Error("Playback world inputs require unsigned bytes");
        }
        start.presentation = quint8(launch["actorPresentationWord"].toInteger());
        const auto translations = launch["operandTranslations"].toObject();
        for (auto it = translations.begin(); it != translations.end(); ++it) {
            bool ok = false; const int index = it.key().toInt(&ok);
            const auto value = it.value().toDouble(-1);
            if (!ok || index < 0 || index > 255 || value < 0 || value > 65535 || value != std::floor(value))
                throw Error("Invalid playback operand translation");
            start.translations.set(index, quint16(value));
        }
        if (launch.contains("cameraBaseHex")) {
            auto bank = bytes(launch["cameraBaseHex"], 144);
            const float scale = start.mode == 2 ? cameras.actor().modelScale() :
                float(known("externalProducers").toObject()["sharedActor"].toObject()["worldScale"].toDouble(.1));
            // Mode-zero initializer ROM2819EC resets these seven fields in each
            // bank, preserving the caller's aspect, clipping and up vector.
            if (start.mode == 0) {
                for (int base : {0, 88}) {
                    put32(bank, base, std::bit_cast<quint32>(38.f));
                    for (int field = 20; field <= 40; field += 4) put32(bank, base + field, 0);
                    put32(bank, base + (base ? 28 : 20), std::bit_cast<quint32>(360.f));
                }
            } else {
                // The caller's clipping/up fields survive the mode-two reset.
                for (int field : {0, 20, 24, 28, 32, 36, 40})
                    put32(bank, field, u32(cameras.actor().bank(), field));
            }
            // The input contains the screen bank at0 and independent world bank at88.
            const auto actor = SceneCamera(bank.first(56), start.mode == 0 ? 1 : scale);
            const auto registered = SceneCamera(bank.mid(88,56), scale);
            cameras = SceneCameras(actor, registered, start.mode == 0 ? registered : actor);
        }
    }
    const auto presentation = known("capturedPresentation").toObject();
    if (!presentation.isEmpty()) {
        const auto actor = camera(presentation["actorCamera"].toObject());
        const auto registered = camera(presentation["registeredCamera"].toObject());
        cameras = SceneCameras(actor, registered, start.mode == 0 ? registered : actor);
    }
}
void ScenePlaybackInputs::validatePoseRegistry(const Rom &rom, BodyAnimationData::Pointer bodyData) const {
    const auto registry = known("poseRegistry").toObject();
    for (const auto kind : {"ordinary", "alternate"})
        for (const auto &entry : registry[kind].toArray()) {
            const auto row = entry.toObject();
            const auto art = QString::fromLatin1(kind) == "ordinary"
                ? ActorArt::load(rom, row["sourceArt"].toInt())
                : ActorArt::loadBody(rom, row["sourceArt"].toInt(), row["ownerContext"].toInt(),
                                     row["flagA"].toInt(), row["flagB"].toInt(), bodyData);
            for (const auto &value : row["programs"].toArray()) {
                const auto program = value.toObject();
                int state = program["state"].toInt(-1);
                while (state >= 0 && state < art.poses().size() && art.poses()[state].source.isEmpty()) ++state;
                const auto hex = program["programHex"].toString().toLatin1();
                if (state < 0 || state >= art.poses().size() || art.poses()[state].source != QByteArray::fromHex(hex))
                    throw Error("Imported pose registration differs from the current ROM/project animation");
            }
        }
}
void ScenePlaybackInputs::supply(ScenePlayback &playback) const {
    playback.actors().allowCapturedBodyPreview(captured());
    const auto army = known("armyMenu").toObject();
    if (!army.isEmpty()) {
        QMap<int, QByteArray> names;
        const auto roster = army["subjectNames"].toObject();
        for (auto it = roster.begin(); it != roster.end(); ++it)
            names[it.key().toInt()] = it.value().toString().toLatin1();
        playback.panels().supplyArmySubject(army["subject"].toInt(-1), names,
                                            army.contains("selectedName")
                                                ? army["selectedName"].toString().toLatin1()
                                                : QByteArray{});
        playback.panels().supplyArmyFlag(army["peopleUnlocked"].toBool());
    }
    const auto genders = known("actorProfileGenders");
    if (!genders.isUndefined() && !genders.isNull()) {
        if (!genders.isArray())
            throw Error("Actor profile genders require character records");
        for (const auto &entry : genders.toArray()) {
            const auto row = entry.toObject();
            const auto table = row["table"].toString();
            if (table != "persistent" && table != "deployed")
                throw Error("Unknown character table for actor profile");
            playback.actors().supplyMemberGender(table == "deployed", row["index"].toInt(-1),
                                                 row["gender"].toInt(-1));
        }
    }
    const auto rows = known("actorInputRows").toArray();
    const auto members = known("currentUnitMembers").toArray();
    if (!rows.isEmpty()) {
        ActorBindingInputs binding;
        for (int i = 0; i < 20; ++i) binding.rows[i] = bytes(rows[i], 248);
        binding.unitMembersKnown = !members.isEmpty();
        if (binding.unitMembersKnown) for (int i = 0; i < 5; ++i) binding.unitMembers[i] = quint8(members[i].toInt());
        playback.actors().supplyBindingInputs(std::move(binding));
    }
    const auto actors = (captured() ? known("capturedSnapshot") : known("existingActors")).toObject();
    ScenePlayback::BriefingCalls briefing;
    for (const auto &entry : known("subordinateServices").toArray()) {
        const auto row = entry.toObject();
        BriefingCall call;
        for (const auto &allocation : row["allocations"].toArray())
            call.allocations << allocation.toBool();
        for (const auto &preparation : row["preparations"].toArray()) {
            const auto p = preparation.toObject();
            call.preparations << BriefingPreparation{p["sourceArt"].toInt(), p["ownerContext"].toInt(),
                p["flagA"].toInt(), p["flagB"].toInt(), p["equipment"].toInt(), p["status"].toString()};
        }
        briefing.insert({row["nodeId"].toString(), row["occurrence"].toInt()}, std::move(call));
    }
    playback.supplyBriefingCalls(json_["assetId"].toString(), std::move(briefing),
                                !actors.isEmpty() || services()["directorLaunch"].isObject());
    if (!actors.isEmpty()) {
        const auto entries = actors["slots"].toArray();
        for (int slot = 0; slot < 28; ++slot) {
            playback.actors().vacate(slot);
            playback.actors().supplyMotion(slot, {});
            if (entries[slot].isNull()) continue;
            const auto entry = entries[slot].toObject();
            playback.actors().supplyActor(slot, bytes(entry["recordHex"], 336));
            if (!entry["movementHex"].isNull()) {
                const auto m = bytes(entry["movementHex"], 16);
                playback.actors().supplyMotion(slot, {real(m,0), real(m,4), real(m,8), u16(m,12), u8(m,14), u8(m,15), 1});
            }
        }
    }
    const auto channels = known("capturedPresentation").toObject()["channels"].toArray();
    const char *fields[]{"rotationX", "rotationY", "translateX", "translateY", "translateZ", "uniformScale"};
    for (int i = 0; i < channels.size(); ++i) if (channels[i].isObject()) {
        auto record = playback.transforms().channel(i);
        for (int f = 0; f < 6; ++f) put32(record, 64 + f * 4, std::bit_cast<quint32>(float(channels[i].toObject()[fields[f]].toDouble())));
        playback.transforms().supplyChannel(i, record);
    }
    const auto external = services();
    const auto initial = external["initialDialogue"].toObject();
    if (!initial.isEmpty()) {
        const int director = external["resourceSchedule"].toObject()["directorSlot"].toInt(-1);
        const auto pool = memory(initial["memory"].toArray(), 0x800e82c8, 6 * 168);
        for (int i = 0; i < 6; ++i)
            if (i != director && (u16(pool, i * 168) & 0x8000))
                throw Error("Imported initial dialogue contains an active inherited owner requiring its payload");
        if (playback.dialogue())
            playback.dialogue()->resources.setContext({1,
                qint32(u32(memory(initial["memory"].toArray(), 0x800c4c20, 4), 0)),
                u16(memory(initial["memory"].toArray(), 0x800c4c26, 2), 0)});
    }
    const auto color = external["initialColor"].toObject();
    if (!color.isEmpty()) playback.fade() = SceneFade(bytes(color["recordHex"], 12), true);
    const auto resume = known("capturedResume").toObject();
    if (!resume.isEmpty()) {
        if (mode(2) == 2) {
            const auto regions = resume["nativeScheduler"].toObject()["memory"].toArray();
            const auto primaryAddress = quint32(resume["primaryOwnerAddress"].toInteger());
            const auto primary = bytes(resume["primaryOwnerHex"], 0x1cb2);
            if (memory(regions, primaryAddress, primary.size()) != primary ||
                u32(memory(regions, 0x8022a974, 4), 0) != primaryAddress ||
                u8(memory(regions, 0x8018fc19, 1), 0) != 2 ||
                u32(memory(regions, 0x8022a950, 4), 0) != actors["observedParserCursor"].toInteger())
                throw Error("Captured scheduler memory disagrees with the declared scene");
            const auto entries = actors["slots"].toArray();
            for (int i = 0; i < 28; ++i) if (!entries[i].isNull()) {
                const auto entry = entries[i].toObject();
                if (memory(regions, u32(primary, 24 + 4*i), 336) != bytes(entry["recordHex"], 336))
                    throw Error("Captured scheduler Actor disagrees with its imported record");
                if (!entry["movementHex"].isNull() && memory(regions, u32(primary, 0xf8 + 4*i), 16) != bytes(entry["movementHex"], 16))
                    throw Error("Captured scheduler movement disagrees with its imported record");
            }
            for (int i = 0; i < 30; ++i) if (u32(primary, 0x1ac0 + 4*i))
                throw Error("Captured scheduler requires its active secondary sprite records");
            const auto projection = u32(primary, 0x19f0);
            if (projection) playback.projection() = SceneProjection(memory(regions, projection, 76));
            if (resume["entry"] == "normal-mode-two-continuous") {
                std::array<quint32, 4> gains{};
                for (int i = 0; i < 4; ++i) gains[i] = u32(memory(regions, 0x800eb2e0 + 8*i, 4), 0);
                SceneAudio audio({0, {}, 0, 1}, gains);
                audio.setGainReader([regions](quint32 address) -> std::optional<quint32> {
                    const auto word = memory(regions, address, 4, false);
                    if (word.isEmpty()) return {};
                    return u32(word, 0);
                });
                playback.supplyAudio(std::move(audio));
            }
        }
        const auto query = playback.director().restoreMovementQuery(actors["observedParserCursor"].toInt(-1));
        const int slot = qint32(query.operands[2]);
        if (slot < 0 || slot >= 28 || !playback.actors().actor(slot))
            throw Error("Captured movement query requires its Actor");
        const auto &motion = playback.actors().motion(slot);
        if (!motion.present || motion.pause || qint16(motion.remaining) <= 1)
            throw Error("Captured movement query requires an advancing movement owner");
        const bool continuous = resume["entry"].toString().endsWith("continuous");
        if (!continuous) {
            const int remaining = qint16(motion.remaining) - resumeLimit();
            const int target = qint32(query.operands[1]), comparison = qint32(query.operands[0]);
            const bool passes = comparison == 0 ? remaining == target : comparison == 1 ? remaining != target :
                                comparison == 2 ? remaining >= target : comparison == 3 ? remaining <= target :
                                comparison == 4 ? remaining > target : comparison == 5 && remaining < target;
            if (remaining <= 0 || passes)
                throw Error("Captured movement must remain blocked throughout its declared update window");
        }
        // Captured profiles do not provide a terrain service. Preserve the
        // capture boundary instead of using the editor's flat terrain.
        for (int i = 0; i < 28; ++i)
            if (playback.actors().actor(i) && playback.actors().motion(i).present &&
                (u8(playback.actors().actor(i)->record(), 0x145) & 1))
                throw Error("Captured movement requires its terrain input");
    }
}
std::optional<quint16> ScenePlaybackInputs::controller(int update) const {
    const auto found = control(update);
    return found ? std::optional<quint16>(found->action) : std::nullopt;
}
const ScenePlaybackInputs::Control *ScenePlaybackInputs::control(int update) const {
    const auto found = std::upper_bound(controls_.cbegin(), controls_.cend(), update,
        [](int at, const Control &row) { return at < row.update; });
    return found == controls_.cbegin() ? nullptr : &*std::prev(found);
}
quint16 ScenePlaybackInputs::direction(int update) const {
    const auto found = control(update); return found ? found->direction : 0;
}
quint16 ScenePlaybackInputs::history(int update) const {
    const auto found = control(update); return found ? found->history : 0;
}
QString ScenePlaybackInputs::boundary() const {
    if (captured() && resumeLimit() < 0) return "Captured Actor snapshot: no elapsed updates. Parser cursor is an observation; resume state is unknown.";
    QStringList unsupported;
    for (const auto name : {"bodyPoseSetups", "rosterConstruction", "rosterResets", "rosterStateServices", "directActorCreates"})
        if (!known(name).isNull() && !known(name).isUndefined()) unsupported << QString::fromLatin1(name);
    const auto external = services();
    for (const auto name : {"menuCreates", "colorCreates", "poseCalls", "dialogueCreates"})
        if (!external[name].toArray().isEmpty()) unsupported << "externalProducers." + QString::fromLatin1(name);
    const auto events = external["events"];
    if (!events.toArray().isEmpty() || !events.toObject()["sequence"].toArray().isEmpty())
        unsupported << "externalProducers.events";
    if (!unsupported.isEmpty()) return "Imported callback outcomes require native adapters: " + unsupported.join(", ");
    return {};
}
} // namespace lordly
