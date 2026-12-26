#include "rebuild/movement_runtime.h"
#include "rebuild/tu_patch_compiler.h"
#include <QJsonObject>
#include <QMap>
#include <QVector>
#include "engine/capacity_placement.h"
#include "engine/class_data.h"
#include "engine/game_rules.h"
#include "engine/mission_tables.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <bit>
namespace lordly {
namespace {
QByteArray read(const QString &p) {
    QFile f(":/" + p);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Missing movement source: " + p);
    return f.readAll();
}
void align(QByteArray &b) {
    while (b.size() % 16)
        b.append(char(0));
}
} // namespace
MovementDataRuntime buildMovementDataRuntime(const MovementInput &input, quint32 address, quint32 offset,
                                             const Compiler &compiler, const QString &dir,
                                             const std::function<quint32(quint32)> &relocate) {
    MovementDataRuntime r;
    r.address = address;
    r.offset = offset;
    auto &b = r.data;
    b = QByteArray(64, 0);
    b.replace(0, 8, "LCMOVD02");
    const int rows = input.types.entries().lastKey() + 1;
    const int count = int(input.types.entries().size());
    r.rows = rows;
    r.count = count;
    const auto initial = quint32(b.size());
    b += QByteArray(rows * 64, char(-1));
    b.replace(initial, 64, input.source.bytes().mid(0x13fa58, 64));
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i)
        for (int t = 0; t < 32; ++t)
            put16(b, initial + i.key() * 64 + t * 2, quint16(i->costs[t]));
    const auto working = quint32(b.size());
    b += b.mid(initial, rows * 64);
    const auto kinds = quint32(b.size());
    b += QByteArray(256, char(7));
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i)
        put8(b, kinds + i.key(), quint8(i->behavior));
    const auto speeds = quint32(b.size());
    b += QByteArray(1024, 0);
    for (int i = 0; i < 256; i++)
        put32(b, speeds + i * 4, std::bit_cast<quint32>(35.f));
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i)
        put32(b, speeds + i.key() * 4, std::bit_cast<quint32>(float(i->baseSpeed)));
    const auto priority = quint32(b.size());
    b += input.types.priorityBytes();
    align(b);
    const auto rules = quint32(b.size());
    b += QByteArray(256 * 16, 0);
    for (int id = 0; id < 256; ++id) {
        put8(b, rules + id * 16 + 6, 2);
        put8(b, rules + id * 16 + 7, 2);
        put8(b, rules + id * 16 + 8, 1);
        put8(b, rules + id * 16 + 9, 3);
        put8(b, rules + id * 16 + 10, 2);
    }
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i) {
        const auto &mr = i->rules;
        int n = 0;
        for (int v : {int(mr.canMove), int(mr.mapFlight), int(mr.crossRegions), int(mr.airborne),
                      int(mr.forcedPlain), mr.flightProfile, mr.fatigue, mr.groupFatigue,
                      mr.nightFatigue, mr.recovery, mr.nightRecovery})
            put8(b, rules + i.key() * 16 + n++, quint8(v));
    }
    const auto curve = quint32(b.size());
    for (float v : input.types.curve()) {
        auto at = b.size();
        b += QByteArray(4, 0);
        put32(b, at, std::bit_cast<quint32>(v));
    }
    align(b);
    put32(b, 16, rules);
    put32(b, 24, initial);
    put32(b, 28, working);
    put32(b, 32, speeds);
    put32(b, 36, kinds);
    put32(b, 40, priority);
    put32(b, 44, rows);
    put32(b, 48, count);
    put32(b, 52, curve);
    r.initialAddr = address + initial;
    r.workingAddr = address + working;
    r.speedsAddr = address + speeds;
    r.kindsAddr = address + kinds;
    r.priorityAddr = address + priority;
    r.rulesAddr = address + rules;
    r.curveAddr = address + curve;

    const QByteArray config =
        QByteArray("#define LC_MOVE_COUNT ") + QByteArray::number(count) +
        "\n#define LC_MOVE_ROWS " + QByteArray::number(rows) + "\n#define LC_MOVE_CLASSES " +
        QByteArray::number(input.classCount) + "\n";
    auto policyHeaders = gameHeaders({"common/types.h", "game/army_records.h", "game/character_record.h",
                                      "game/class_entry.h", "game/class_field_lookups.h"});
    policyHeaders["movement_config.h"] = config;
    policyHeaders["save-cache.h"] = read("game/movement/save-cache.h");
    const QByteArray rawHelper =
        "\n#include \"game/class_field_lookups.h\"\n"
        "extern unsigned char lc_movement_class_records[];\n"
        "u8 lc_movement_raw(int primary_class_id, int secondary_class_id)\n"
        "{\n"
        "    CharacterClassRecord *classes = (CharacterClassRecord *)lc_movement_class_records;\n"
        "    int primary_class = primary_class_id & 0xFF;\n"
        "    int alternate_class = secondary_class_id & 0xFF;\n"
        "    if (classes[primary_class].related_class_id == alternate_class)\n"
        "        return classes[primary_class].movement_type;\n"
        "    return classes[alternate_class].movement_type;\n"
        "}\n";
    const auto policy = compiler.compileModule(
        read("game/movement/policy.c") + "\n" + read("game/movement/save-cache.c") + rawHelper, dir,
        "movement_policy_wave_a", address + quint32(b.size()), policyHeaders,
        {{"lc_movement_kinds", r.kindsAddr},
         {"lc_movement_rules", r.rulesAddr},
         {"lc_movement_speeds", r.speedsAddr},
         {"lc_movement_priority", r.priorityAddr},
         {"g_squad_records", relocate(0x801971f0)},
         {"g_legion_records", relocate(0x801969b8)},
         {"g_player_character_records", relocate(0x80193bc0)},
         {"g_class_records", relocate(0x80187c14)},
         {"lc_movement_class_records", relocate(0x80187c14)}},
        true);
    r.kindEntry = policy.entries.value("lc_movement_kind");
    r.ruleEntry = policy.entries.value("lc_movement_rule");
    r.factorEntry = policy.entries.value("lc_movement_factor");
    r.profileSelectorEntry = policy.entries.value("lc_movement_profile_selector");
    r.refreshSavedEntry = policy.entries.value("lc_movement_refresh_saved");
    r.rawEntry = policy.entries.value("lc_movement_raw");
    for (quint32 entry : {r.kindEntry, r.ruleEntry, r.factorEntry, r.profileSelectorEntry,
                          r.refreshSavedEntry, r.rawEntry}) {
        if (entry < policy.address || entry >= policy.address + quint32(policy.bytes.size()))
            throw Error("Missing Wave A movement policy entry");
    }
    b += policy.bytes;
    align(b);

    const auto setup = compiler.compileModule(
        read("game/movement/setup.c"), dir, "movement_setup_wave_a", address + quint32(b.size()),
        {{"movement_config.h", config}},
        {{"lc_movement_initial", r.initialAddr},
         {"lc_movement_working", r.workingAddr},
         {"lc_movement_scenario", 0x8018f481},
         {"lc_movement_copy", 0x80093060},
         {"lc_movement_flag", 0x80186210}});
    r.setupEntry = setup.entries.value("lc_movement_setup");
    if (r.setupEntry < setup.address || r.setupEntry >= setup.address + quint32(setup.bytes.size()))
        throw Error("Missing Wave A movement setup entry");
    put32(b, 56, r.setupEntry);
    b += setup.bytes;
    align(b);

    r.size = quint32(b.size());
    if (quint64(address) + r.size > 0x80400000U || r.size > 0x80000U)
        throw Error("Movement data runtime exceeds permanent game storage");
    return r;
}
MovementPlacement buildMovementRuntime(const MovementInput &input, quint32 address, quint32 offset,
                                       const Compiler &compiler, const QString &dir,
                                       const std::function<quint32(quint32)> &relocate) {
    MovementPlacement p;
    p.address = address;
    p.offset = offset;
    p.model = input.types.json();
    auto &b = p.data;
    b = QByteArray(64, 0);
    b.replace(0, 8, "LCMOVDAT");
    const int rows = input.types.entries().lastKey() + 1;
    const auto initial = quint32(b.size());
    b += QByteArray(rows * 64, char(-1));
    b.replace(initial, 64, input.source.bytes().mid(0x13fa58, 64));
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i)
        for (int t = 0; t < 32; ++t)
            put16(b, initial + i.key() * 64 + t * 2, quint16(i->costs[t]));
    const auto working = quint32(b.size());
    b += b.mid(initial, rows * 64);
    const auto kinds = quint32(b.size());
    b += QByteArray(256, char(7));
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i)
        put8(b, kinds + i.key(), quint8(i->behavior));
    const auto speeds = quint32(b.size());
    b += QByteArray(1024, 0);
    for (int i = 0; i < 256; i++)
        put32(b, speeds + i * 4, std::bit_cast<quint32>(35.f));
    for (auto i = input.types.entries().begin(); i != input.types.entries().end(); ++i)
        put32(b, speeds + i.key() * 4, std::bit_cast<quint32>(float(i->baseSpeed)));
    const auto priority = quint32(b.size());
    b += input.types.priorityBytes();
    align(b);
    const auto rules = quint32(b.size());
    b += QByteArray(256 * 16, 0);
    for(int id=0;id<256;++id) {
        put8(b,rules+id*16+6,2);put8(b,rules+id*16+7,2);put8(b,rules+id*16+8,1);
        put8(b,rules+id*16+9,3);put8(b,rules+id*16+10,2);
    }
    for (auto i=input.types.entries().begin();i!=input.types.entries().end();++i) {
        const auto &r=i->rules;
        int n=0;
        for (int v:{int(r.canMove),int(r.mapFlight),int(r.crossRegions),int(r.airborne),
                    int(r.forcedPlain),r.flightProfile,r.fatigue,r.groupFatigue,r.nightFatigue,
                    r.recovery,r.nightRecovery}) put8(b,rules+i.key()*16+n++,quint8(v));
    }
    const auto curve = quint32(b.size());
    for (float v : input.types.curve()) {
        auto at = b.size();
        b += QByteArray(4, 0);
        put32(b, at, std::bit_cast<quint32>(v));
    }
    const auto json = QJsonDocument(p.model).toJson(QJsonDocument::Compact);
    put32(b, 8, b.size());
    put32(b, 12, json.size());
    b += json;
    align(b);
    put32(b, 24, initial);
    put32(b, 28, working);
    put32(b, 32, speeds);
    put32(b, 36, kinds);
    put32(b, 40, priority);
    put32(b, 44, rows);
    put32(b, 48, input.types.entries().size());
    put32(b, 52, curve);
    const QByteArray config =
        QByteArray("#define LC_MOVE_COUNT ") + QByteArray::number(input.types.entries().size()) +
        "\n#define LC_MOVE_ROWS " + QByteArray::number(rows) + "\n#define LC_MOVE_CLASSES " +
        QByteArray::number(input.classCount) + "\n";
    auto policyHeaders = gameHeaders({"common/types.h", "game/army_records.h", "game/character_record.h",
                                      "game/class_entry.h"});
    policyHeaders["movement_config.h"] = config;
    policyHeaders["save-cache.h"] = read("game/movement/save-cache.h");
    auto policy = compiler.compileModule(
        read("game/movement/policy.c") + "\n" + read("game/movement/save-cache.c"), dir,
        "movement_policy", address + b.size(),
        policyHeaders,
        {{"lc_movement_kinds", address + kinds},
         {"lc_movement_rules", address + rules},
         {"lc_movement_speeds", address + speeds},
         {"lc_movement_priority", address + priority},
         {"g_squad_records", relocate(0x801971f0)},
         {"g_legion_records", relocate(0x801969b8)},
         {"g_player_character_records", relocate(0x80193bc0)},
         {"g_class_records", relocate(0x80187c14)}},
        true);
    b += policy.bytes;
    align(b);
    const auto catalog =
        QJsonDocument::fromJson(read("game/movement/owners.json")).object()["owners"].toArray();
    struct Hook {
        quint32 start, target;
    };
    QVector<Hook> hooks;
    const auto placement = ClassPlacement::read(input.source);
    quint32 rawMovement = 0;
    for (const auto &value : catalog) {
        const auto o = value.toObject();
        const auto name = o["name"].toString();
        auto source = read(o["source"].toString());
        if (sha256(source) != o["sha256"].toString().toLatin1())
            throw Error("Movement C source has changed: " + name);
        if (o["shared"].toBool()) {
            source.prepend("#define LC_MOVEMENT 1\nextern int lc_movement_rule(unsigned, unsigned);\n");
            if (input.capacity) source.prepend("#define LC_ENEMY_CAPACITY 1\n");
        }
        QMap<QString, QByteArray> headers{
            {"movement_config.h", QByteArray("#define LC_MOVE_COUNT ") +
                                      QByteArray::number(input.types.entries().size()) +
                                      "\n#define LC_MOVE_ROWS " + QByteArray::number(rows) + "\n"}};
        for (const auto &hv : o["headers"].toArray()) {
            const auto h = hv.toObject();
            const auto data = read(h["file"].toString());
            if (sha256(data).toUpper() != h["sha256"].toString().toLatin1().toUpper())
                throw Error("Movement header has changed");
            auto key = h["path"].toString();
            if (key.startsWith("include/"))
                key.remove(0, 8);
            headers[key] = data;
            headers[key.section('/', -1)] = data;
        }
        QMap<QString, quint32> bindings;
        const auto symbols = o["bindings"].toObject();
        for (auto i = symbols.begin(); i != symbols.end(); ++i) {
            auto a = quint32(i->toDouble());
            if (a >= 0x801f36d8 && a < 0x801f38d8)
                a = address + working + a - 0x801f36d8;
            else if (a >= 0x801eb318 && a < 0x801eb518)
                a = address + initial + a - 0x801eb318;
            else if (a == 0x80186fbc)
                a = address + priority;
            else if (a == 0x801e862c)
                a = address + curve;
            else
                a = relocate(a);
            bindings[i.key()] = a;
        }
        bindings["lc_movement_refresh_saved"] = policy.entries.value("lc_movement_refresh_saved");
        bindings["lc_movement_kind"] = policy.entries.value("lc_movement_kind");
        bindings["lc_movement_factor"] = policy.entries.value("lc_movement_factor");
        bindings["lc_movement_rule"] = policy.entries.value("lc_movement_rule");
        bindings["lc_movement_profile_selector"] = policy.entries.value("lc_movement_profile_selector");
        if(rawMovement)bindings["lc_movement_raw"]=rawMovement;
        // Capacity's maintained variant refers to its explicit expanded data.
        if (input.capacity) {
            if (bindings.contains("lc_stage_drops"))
                bindings["lc_stage_drops"] = input.bindings.value("lc_capacity_drops");
            bindings["lc_enemy_records"] = relocate(0x80195560);
            bindings["lc_enemy_sources"] = relocate(0x801971d0);
            bindings["lc_enemy_types"] = relocate(0x80195560) + 0x3400;
        }
        if (input.capacity) {
            headers["enemy-capacity.h"] = read("game/scenarios/enemy-capacity.h");
            for (auto i = input.bindings.begin(); i != input.bindings.end(); ++i)
                if (!bindings.contains(i.key()))
                    bindings[i.key()] = i.value();
        }
        // A capacity module can export this same function. Its old entry is not
        // an external symbol of the movement replacement being compiled here.
        bool isArmyOrgMovement = false;
        for (const auto &pv : o["parts"].toArray()) {
            const auto part = pv.toObject();
            const auto start = quint32(part["start"].toInteger());
            if (start == 0x000bd154u)
                isArmyOrgMovement = true;
            const auto own = QString("func_%1").arg(start, 8, 16, QChar('0'));
            const auto entryName = part["entry"].toString();
            for (auto i = bindings.begin(); i != bindings.end();)
                if (i.key().compare(own, Qt::CaseInsensitive) == 0 ||
                    i.key().compare(name, Qt::CaseInsensitive) == 0 ||
                    (!entryName.isEmpty() && i.key().compare(entryName, Qt::CaseInsensitive) == 0))
                    i = bindings.erase(i);
                else
                    ++i;
        }
        bindings["lc_movement_class_records"] = relocate(0x80187c14);
        if (isArmyOrgMovement) {
            if (!rawMovement)
                throw Error("Missing raw movement lookup");
            bindings["class_get_movement_type"] = rawMovement;
        }
        const auto code = compiler.compileModule(source, dir, "movement_" + name,
                                                 address + b.size(), headers, bindings, true);
        if (code.entries.contains("lc_movement_raw"))
            rawMovement = code.entries["lc_movement_raw"];
        for (const auto &pv : o["parts"].toArray()) {
            const auto part = pv.toObject();
            auto start = quint32(part["start"].toDouble()), size = quint32(part["size"].toDouble());
            auto original = MissionTables::canonicalCode(input.source, start, size);
            if (placement)
                original = placement->canonicalReferences(original, start);
            if (sha256(original) != part["sha256"].toString().toLatin1())
                throw Error("Unrecognized movement owner at z64 " + QString::number(start, 16));
            const auto wanted = part["entry"].toString().isEmpty()
                                    ? QString("func_%1").arg(start, 8, 16, QChar('0'))
                                    : part["entry"].toString();
            quint32 entry = 0;
            for (auto i = code.entries.begin(); i != code.entries.end(); ++i)
                if (i.key().compare(wanted, Qt::CaseInsensitive) == 0)
                    entry = i.value();
            if (entry < code.address || entry >= code.address + code.bytes.size())
                throw Error("Missing movement entry: " + wanted);
            hooks.append({start, entry});
        }
        b += code.bytes;
        align(b);
    }
    // The original cycle owners are not accepted C. Authenticate their supported
    // Tools variants before replacing them with the ROM-traced implementation.
    const auto gameRules=GameRules::load(input.source);
    for (const auto &name:{QString("fatigue"),QString("recovery")})
        if(!gameRules.unavailable(name).isEmpty())throw Error("Unrecognized movement " + name + " owner: " + gameRules.unavailable(name));
    auto cycles=compiler.compileModule(read("game/movement/cycles.c"),dir,"movement_cycles",address+b.size(),
        gameHeaders({"common/types.h", "game/army_records.h", "game/map_unit.h", "game/stage_site.h"}),
        {{"lc_movement_rule",policy.entries.value("lc_movement_rule")},
         {"g_stage_site_records",relocate(0x801951b0)},{"g_legion_records",relocate(0x801969b8)},
         {"g_map_unit_ptrs",relocate(0x801f0cb0)},{"lc_cycle_hour",0x801f0e0a},{"lc_cycle_pause",0x801f0de0},
         {"lc_cycle_fatigue_period",0x801df2b2},{"lc_cycle_rest_period",0x801df16e},
         {"lc_cycle_has_item",0x801dcd40},{"lc_cycle_town_rest",0x801dd244},
         {"lc_cycle_group",0x801da228},{"lc_cycle_gain",0x801df34c},{"lc_cycle_recover",0x801df4a0}},true);
    for (const auto start:{0x133700u,0x133944u}) {
        const auto name=QString("func_%1").arg(start,8,16,QChar('0'));
        const auto entry=cycles.entries.value(name);
        if(entry<cycles.address || entry>=cycles.address+cycles.bytes.size())throw Error("Missing movement cycle entry");
        hooks.append({start,entry});
    }
    b+=cycles.bytes;align(b);
    const auto setup = compiler.compileModule(read("game/movement/setup.c"), dir,
        "movement_setup", address + b.size(), {{"movement_config.h", config}},
        {{"lc_movement_initial", address + initial}, {"lc_movement_working", address + working},
         {"lc_movement_scenario", 0x8018f481}, {"lc_movement_copy", 0x80093060},
         {"lc_movement_flag", 0x80186210}});
    const auto setupEntry = setup.entries.value("lc_movement_setup");
    if (setupEntry < setup.address || setupEntry >= setup.address + setup.bytes.size())
        throw Error("Missing movement table initialization entry");
    b += setup.bytes; align(b);
    p.patches = b.size();
    p.patchCount = hooks.size() * 2 + 3;
    put32(b, 16, p.patches);
    put32(b, 20, p.patchCount);
    for (const auto &h : hooks)
        for (int i = 0; i < 2; i++) {
            const auto at = b.size();
            b += QByteArray(12, 0);
            put32(b, at, h.start + i * 4);
            put32(b, at + 4, u32(input.source.bytes(), h.start + i * 4));
            put32(b, at + 8, i ? 0 : 0x08000000U | ((h.target >> 2) & 0x3ffffff));
        }
    // Preserve the copy call's original delay slot. The following branch skips
    // only the native eight-row storm loop; its own delay slot must be NOP.
    for (const auto &[site, word] : std::initializer_list<std::pair<quint32,quint32>>{
             {0x102db0, 0x0c000000U | ((setupEntry >> 2) & 0x3ffffff)},
             {0x102db8, 0x1000001eU}, {0x102dbc, 0U}}) {
        const auto at = b.size(); b += QByteArray(12,0);
        put32(b,at,site); put32(b,at+4,u32(input.source.bytes(),site)); put32(b,at+8,word);
    }
    // Keep the pre-install directory too, so unwrapping restores the exact class
    // allocation checksummed by an earlier capacity exporter.
    put32(b, 56, b.size());
    for (quint32 i = 0; i < p.patchCount; ++i) {
        auto at = b.size();
        const auto word = u32(b, p.patches + i * 12 + 4);
        b += QByteArray(4, 0);
        put32(b, at, word);
    }
    align(b);
    p.size = b.size();
    if (quint64(address) + p.size > 0x80400000 || p.size > 0x80000)
        throw Error("Movement runtime exceeds permanent game storage");
    return p;
}
void installMovementRuntime(QByteArray &image, const MovementPlacement &built) {
    auto p = built;
    const auto cls = ClassPlacement::read(Rom::fromBytes(image));
    if (!cls)
        throw Error("Movement runtime needs its class allocation");
    if (image.mid(p.descriptorOffset, p.descriptorSize) != QByteArray(p.descriptorSize, char(-1)))
        throw Error("Movement descriptor overlaps unrelated data");
    // Verify the entire skipped US Rev 0 block, including instructions which
    // aren't rewritten. A competing inner hook must not be silently bypassed.
    const auto setupOriginal = QByteArray::fromHex(
        "0c024c18240602003c0380199063f4812402000d1462000e24020011"
        "0c0618842404000e104000173403ffff240201c03c01801f00220821"
        "a42337062442ffc004400010000000000806b9a8000000001462000c"
        "000000000c0618842404000f104000083403ffff240201c03c01801f"
        "00220821a42337062442ffc00441fffb00000000");
    if (image.mid(0x102db0,0x84) != setupOriginal)
        throw Error("Another export changed the movement table initialization block");
    p.originalDataCrc = u32(image, ClassPlacement::descriptorRomOffset + 52);
    p.originalClassHeaderCrc = u32(image, ClassPlacement::descriptorRomOffset + 124);
    // Other supported exporters can relocate the original entry operands or
    // install an expanded-capacity entry. Preserve those exact words for reopening.
    for (quint32 i = 0; i < p.patchCount; i++) {
        const auto a = p.patches + i * 12, at = u32(p.data, a);
        put32(p.data, a + 4, u32(image, at));
        put32(image, at, u32(p.data, a + 8));
    }
    image.replace(p.offset, p.size, p.data);
    image.replace(p.descriptorOffset, p.descriptorSize, p.descriptor());
    const auto data = image.mid(cls->dataRomOffset, cls->layout.end - cls->layout.indexBase);
    const auto code = image.mid(ClassPlacement::codeRomOffset, cls->codeBytes);
    image.replace(ClassPlacement::descriptorRomOffset, ClassPlacement::descriptorSize,
                  cls->descriptor(data, code));
}
} // namespace lordly
