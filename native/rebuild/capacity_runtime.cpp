#include "rebuild/training_runtime.h"
#include "engine/mission_tables.h"
#include "engine/encounter_rate.h"
#include "engine/creature_rewards.h"
#include "engine/class_text.h"
#include "engine/display_tool.h"
#include "engine/game_rules.h"
#include "engine/status_rules.h"
#include "engine/tool_artwork.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/capacity_runtime.h"
#include "engine/capacity_placement.h"
#include "engine/pose_runtime.h"
#include "engine/custom_runtime.h"
#include "engine/scenario_member_runtime.h"
#include "engine/goth_runtime.h"
#include "engine/shop_runtime.h"
#include "rebuild/tu_patch_compiler.h"
#include <QByteArray>
#include <QFile>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QtTypes>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

namespace lordly {
namespace {
QByteArray source(const QString &name) {
    QFile f(":/game/" + name);
    if (!f.open(QIODevice::ReadOnly)) throw Error("Missing capacity source: " + name);
    return f.readAll();
}
QJsonObject catalog(const QString &name) {
    const auto doc = QJsonDocument::fromJson(source("scenarios/" + name + ".json"));
    if (!doc.isObject()) throw Error("Invalid capacity catalog: " + name);
    return doc.object();
}
struct Allocation { const char *group; const char *symbol; quint32 old, size, offset; };
constexpr Allocation arrays[] = {
    {"characters", "lc_enemy_characters", 0x80195560, 0x1450, 0},
    {"soldier_hp", "lc_enemy_soldier_hp", 0x8019532c, 1, 0x3500},
    {"soldier_state", "lc_enemy_soldier_state", 0x80195480, 1, 0x3700},
    {"sources", "lc_capacity_sources", 0x801971f0, 1250, 0x3800},
    {"active_sources", "lc_capacity_active_sources", 0x801977d8, 50, 0x3e00},
    {"objects", "lc_capacity_objects", 0x801f1080, 50*192, 0x3e40},
    {"pointers", "lc_capacity_pointers", 0x801f0cb0, 50*4, 0x6c00},
    {"availability", "lc_capacity_availability", 0x801f0bd8, 200, 0x6d00},
    {"drops", "lc_capacity_drops", 0x801936b8, 40, 0x6e80},
    {"backups", "lc_capacity_backups", 0x801910f0, 50*192, 0x6f00},
};
quint32 groupBase(const CapacityRuntimeBuild &b, const QString &name) {
    if (name == "drops_source_index") return b.base + 0x6e80 - 60;
    for (const auto &a : arrays) if (name == a.group) return b.base + a.offset;
    throw Error("Unknown capacity allocation " + name);
}
quint32 number(QJsonValue value) { return quint32(value.toInteger()); }
void word(CapacityRuntimeBuild &b, quint32 site, quint32 before, quint32 after, bool replace=false) {
    if (b.expected.contains(site) && b.expected[site] != before)
        throw Error("Conflicting capacity guards at z64 " + QString::number(site,16));
    if (!replace && b.words.contains(site) && b.words[site] != after)
        throw Error("Conflicting capacity patches at z64 " + QString::number(site,16));
    b.expected[site] = before; b.words[site] = after;
}
void pair(CapacityRuntimeBuild &b, quint32 hi, quint32 lo, quint32 hw, quint32 lw, quint32 address,
          bool pureRef = false) {
    const auto upper = (address + ((lw >> 26) == 13 ? 0U : 0x8000U)) >> 16;
    word(b,hi,hw,(hw & 0xffff0000U) | upper);
    word(b,lo,lw,(lw & 0xffff0000U) | (address & 65535U));
    if (pureRef) {
        b.pureReferenceSites.insert(hi);
        b.pureReferenceSites.insert(lo);
    }
}
void linkShopCapacity(CapacityRuntimeBuild &build) {
    // Pinned shop C for func_001977E0 changes instruction scheduling. Its
    // authenticated replacement keeps these four pool references.
    struct Reference {
        quint32 retailHigh, retailLow, high, low, highWord, lowWord;
        const char *group;
        quint32 addend;
    };
    constexpr Reference references[] = {
        {0x197bc8, 0x197bd0, 0x197bb0, 0x197bb8, 0x3c04801f, 0x8c840cb0, "pointers", 0},
        {0x19828c, 0x198294, 0x198278, 0x198280, 0x3c038019, 0x906371f2, "sources", 2},
        {0x1983b8, 0x1983bc, 0x1983a4, 0x1983a8, 0x3c028019, 0x244271fd, "sources", 13},
        {0x1986f8, 0x1986fc, 0x1986e4, 0x1986e8, 0x3c058019, 0x24a571fd, "sources", 13},
    };
    for (const auto &ref : references) {
        for (const auto at : {ref.retailHigh, ref.retailLow}) {
            build.expected.remove(at);
            build.words.remove(at);
            build.pureReferenceSites.remove(at);
        }
        pair(build, ref.high, ref.low, ref.highWord, ref.lowWord,
             groupBase(build, ref.group) + ref.addend, true);
    }
}
bool rewritten(const CapacityRuntimeBuild &b, quint32 site) {
    for (auto it=b.rewrittenOwners.cbegin();it!=b.rewrittenOwners.cend();++it)
        if (site >= it.key() && site < it.key()+it.value()) return true;
    return false;
}
}
quint32 CapacityRuntimeBuild::relocated(quint32 a, const ClassDataLayout &classes) const {
    for (const auto &row : arrays)
        if (a >= row.old && a < row.old + row.size) return base + row.offset + a-row.old;
    if (a >= 0x80187bcc && a < 0x8018aa70) return classes.indexBase+a-0x80187bcc;
    if (attackRecords && a >= 0x8018aa7c && a < 0x8018ba7c) return attackRecords + a - 0x8018aa7c;
    if (classes.items && a >= 0x8018c40c && a < 0x8018e6cc) return classes.items + a - 0x8018c400;
    if (classes.consumables && a >= 0x8018e6ccU && a < 0x8018e6ccU + 45U * 12U)
        return classes.consumables + (a - 0x8018e6ccU);
    if (classes.itemInventory && a >= 0x80193ac0U && a < 0x80193ac0U + 40U * 4U)
        return classes.itemInventory + (a - 0x80193ac0U);
    return a;
}
CapacityRuntimeBuild prepareCapacityRuntime(quint32 base, const Rom &rom) {
    if (base < 0x80250000 || (base & 0xffff) || base+0xad00 >= 0x80400000)
        throw Error("Invalid permanent capacity storage allocation");
    CapacityRuntimeBuild b; b.base=base; b.storage=QByteArray(0xad00,0);
    for (const auto &a : arrays) b.symbols[a.symbol]=base+a.offset;
    b.symbols["lc_enemy_types"]=base+0x3400;
    b.symbols["lc_capacity_name_work"]=base+0x9cc0;
    b.symbols["lc_capacity_quick_descriptor"]=base+0xacc0;
    b.symbols["lc_enemy_soldier_max_hp"]=0x801953f2;
    b.symbols["lc_capacity_deployment_rows"]=0x801969b8;
    auto descriptor=rom.bytes().mid(0x5d518,64);
    if (descriptor.size()!=64 || u32(descriptor,0)!=0x80195560 ||
        u32(descriptor,4)!=52 || u32(descriptor,12)!=100 ||
        u32(descriptor,16)!=0x801974de || u32(descriptor,20)!=25 ||
        u32(descriptor,28)!=20 || u32(descriptor,48)!=0)
        throw Error("Unrecognized enemy save descriptor");
    put32(descriptor,0,base); put32(descriptor,12,256);
    put32(descriptor,16,b.symbols["lc_capacity_sources"]+30*25); put32(descriptor,28,31);
    b.storage.replace(0xacc0,64,descriptor);
    auto guardEntry=[&](quint32 at) { b.entryGuards[at]=u32(rom.bytes(),at);b.entryGuards[at+4]=u32(rom.bytes(),at+4); };
    const auto classes=ClassPlacement::read(rom);
    auto ownerBytes=[&](quint32 at,quint32 size) {
        auto bytes=MissionTables::canonicalCode(rom,at,size);
        return classes?classes->canonicalReferences(bytes,at):bytes;
    };
    const auto custom = CustomPlacement::read(rom);
    for(const auto v:catalog("capacity/owners")["owners"].toArray()) {
        const auto o=v.toObject();const auto at=number(o["start"]);
        const auto bytes=ownerBytes(at,number(o["size"]));
        if(sha256(bytes)!=o["retailSha256"].toString().toLatin1()) {
            if (at == 0x23b048 && custom && !custom->waveA) {
                verifyCustomCallers(rom, custom);
                b.ownerGuards[at] = bytes;
                guardEntry(at);
                continue;
            }
            throw Error("Expanded armies cannot replace unrecognized code at z64 "+QString::number(at,16));
        }
        b.ownerGuards[at]=bytes;guardEntry(at);
        for(const auto e:o["entryPoints"].toArray())guardEntry(number(e.toObject()["start"]));
    }
    for (const auto &value : catalog("capacity/patches")["owners"].toArray()) {
        const auto owner = value.toObject();
        const auto start = number(owner["start"]);
        const auto size = number(owner["size"]);
        // Class relocation verifies the complete DMA extent, including 12
        // trailing bytes beyond the last accepted formation instruction.
        auto bytes = ownerBytes(start, start == 0x209f74 ? size + 12 : size).first(size);
        if (start == 0x159fd4) {
            const auto tool = DisplayTool::load(rom, ToolLabel::Alignment);
            if (tool.installation() == DisplayTool::Installation::Native) {
                b.selectionAlignment = tool.enabled();
                if (b.selectionAlignment) {
                    const auto alignDef = DisplayTool::definition(ToolLabel::Alignment);
                    const auto alignMod = alignDef["sites"].toArray().last().toObject();
                    const int alignRom = alignMod["rom"].toInt();
                    b.alignmentTexture =
                        (rom.bytes().mid(alignRom, 4) != QByteArray(4, char(-1)) &&
                         rom.bytes().size() >= alignRom + 0x520 + 512)
                            ? rom.bytes().mid(alignRom + 0x520, 512)
                            : displayToolTexture(rom, ToolLabel::Alignment);
                }
                bytes = acceptedRomBytes(start, size);
            }
        }
        if (start == 0x55b28) bytes = ClassTextPlacement::canonicalAll(rom, bytes, start);
        if (sha256(bytes) != owner["retailSha256"].toString().toLatin1()) {
            if (start == 0x15e498 && classes && classes->descriptionEntry) {
                verifyClassDescriptionRouting(rom.bytes(), classes->descriptionEntry);
            } else if ((start == 0x2142c4 || start == 0x219a14) && custom && !custom->waveA) {
                verifyCustomCallers(rom, custom);
            } else if (start == 0x133be0 || start == 0x21d450) {
                auto expected = acceptedRomBytes(start, size);
                if (start == 0x133be0)
                    applyCompiledGameRule("restHealing", GameRules::load(rom).value("restHealing"), expected);
                else
                    expected = withStatusAttributes(expected, true);
                if (expected != bytes) throw Error("Unrecognized capacity game rule owner");
            } else {
                throw Error("Unrecognized capacity C owner at z64 " + QString::number(start, 16));
            }
        }
        guardEntry(start);
    }
    for(const auto v:catalog("capacity-save-owners")["owners"].toArray()) {
        const auto o=v.toObject();const auto at=number(o["start"]);
        const auto bytes=ownerBytes(at,number(o["size"]));
        if(sha256(bytes)!=o["retailSha256"].toString().toLatin1())
            throw Error("Expanded armies cannot replace unrecognized suspend code at z64 "+QString::number(at,16));
        b.ownerGuards[at]=bytes;
    }
    guardEntry(0x23a5ec);
    guardEntry(0x19554c);
    b.ownerGuards[0x23a5ec]=ownerBytes(0x23a5ec,0xa5c);
    const auto member=ownerBytes(0x19554c,0x284);
    if(sha256(member)!=QByteArray("5985a5dfc866d4effb58c0e412aa76a8e0ae8da0ef19bb8e44a6bf278c2a5e2b") &&
       !scenarioMemberRuntimeInstalled(rom))
        throw Error("Expanded armies cannot replace an unrecognized scenario member constructor");
    b.ownerGuards[0x19554c]=member;
    return b;
}
void compileCapacityRuntime(CapacityRuntimeBuild &b, quint32 codeAddress,
                            const ClassDataLayout &classes, const Compiler &compiler,
                            const QString &directory) {
    if (!b.code.isEmpty() || codeAddress%16 || codeAddress < b.base+b.storage.size())
        throw Error("Invalid capacity code allocation");
    b.codeAddress=codeAddress;
    QMap<QString,QByteArray> headers{{"enemy-capacity.h",source("scenarios/enemy-capacity.h")},
        {"capacity-save.h",source("scenarios/capacity-save.h")},
        {"custom.h",source("encounters/custom.h")}};
    headers.insert(gameHeaders({"common/types.h", "game/army_records.h", "game/character_record.h",
                                "game/battle_clash.h", "game/battle_roster_types.h",
                                "game/combat_draw_commands.h", "game/display_list_cursor.h",
                                "game/selection_display_rows.h"}));
    auto bindings=b.symbols;
    bindings.insert({{"g_squad_records", b.symbols["lc_capacity_sources"]},
                     {"g_player_character_records", 0x80193bc0}, {"g_scenario_character_records", b.base},
                     {"g_battle_side0_source", 0x801976dc}, {"g_battle_side1_source", 0x801976e8}, {"lc_encounter_level", 0x801936ac},
                     {"lc_special_encounter", 0x801936e0}, {"lc_encounter_key", 0x801936a7},
                     {"lc_encounter_active", 0x80193671}});
    bindings.insert({{"lc_capacity_clear",0x80093380},{"lc_capacity_character",0x802150bc},
        {"lc_capacity_finalize",0x801d4928},{"lc_capacity_player_construct",0x80215340},
        {"lc_capacity_create_record",0x801d0840},{"lc_capacity_original_persuasion",0x801d168c},
        {"lc_capacity_original_talk_target",0x801c940c},{"lc_capacity_pack",0x80074494},
        {"lc_capacity_unpack",0x800742f4},{"lc_capacity_name_encode",0x8017aa18},
        {"lc_capacity_name_decode",0x8017aaf4}});
    bindings.insert(b.custom);
    auto append=[&](QByteArray bytes) {
        b.code+=bytes;
        while(b.code.size()%16)b.code.append(char(0));
        if (quint64(b.codeAddress)+b.code.size()>0x80400000)
            throw Error("Capacity runtime exceeds 4 MB RAM");
    };
    auto module=[&](const QString &name,const QByteArray &text,QMap<QString,quint32> symbols,
                    const QJsonArray &dependencies = {}) {
        auto includes = headers;
        if (name == "training") includes.insert(trainingHeaders());
        for (const auto &value : dependencies) {
            const auto header = value.toObject();
            const auto key = header["path"].toString().sliced(8); // include/
            const auto bytes = source(header["file"].toString().sliced(5)); // game/
            if (sha256(bytes).toUpper() != header["sha256"].toString().toLatin1())
                throw Error("Accepted capacity header changed: " + key);
            includes.insert(key, bytes);
        }
        symbols.insert(bindings); symbols.insert(b.entries);
        const auto compiled=compiler.compileModule(text,directory,"capacity_"+name,
            b.codeAddress+quint32(b.code.size()),includes,symbols,true);
        b.entries.insert(compiled.entries); append(compiled.bytes); return compiled;
    };
    auto core=source("scenarios/enemy-capacity.c")+"\n"+source("scenarios/capacity-tags.c")+
        "\n"+source("scenarios/capacity-quick-save.c")+"\n"+source("scenarios/capacity-neutral.c");
    if(!b.custom.isEmpty())core="#define LC_CAPACITY_CUSTOM 1\n#define LC_ENEMY_CAPACITY 1\n"+core;
    module("core",core,{});
    if (b.selectionAlignment) {
        const QByteArray &texture = b.alignmentTexture;
        if (texture.size() != 512)
            throw Error("Missing 4 MiB capacity alignment display texture");
        QByteArray texBytes;
        texBytes.reserve(texture.size() * 5);
        for (int ti = 0; ti < texture.size(); ++ti) {
            if (ti) texBytes += ',';
            texBytes += QByteArray::number(quint8(texture[ti]));
        }
        QByteArray alignCode =
            "#include \"game/character_record.h\"\n"
            "#include \"game/combat_draw_commands.h\"\n"
            "#include \"game/army_records.h\"\n"
            "#include \"game/selection_display_rows.h\"\n"
            "extern SelectionState *D_80213778;\n"
            "extern const SquadRecord *lc_active_squads;\n"
            "extern const s32 *lc_selection_order;\n"
            "static const u16 lc_align_pal[16] __attribute__((aligned(8))) = {0, 0x2907, 0xf7b5, 0x94d3};\n"
            "static const u8 lc_align_tex[512] __attribute__((aligned(8))) = {" + texBytes + "};\n"
            "#define LC_SYNC {0xe7000000U, 0}\n"
            "#define LC_TEX_SETUP LC_SYNC, {0xfd100000U, 0}, {0xe8000000U, 0}, "
            "{0xf5000100U, 0x07000000U}, {0xe6000000U, 0}, {0xf0000000U, 0x0703c000U}, "
            "LC_SYNC, {0xfd500000U, 0}, {0xf5500000U, 0x07000000U}, "
            "{0xe6000000U, 0}, {0xf3000000U, 0x070ff200U}, LC_SYNC, {0xf5400800U, 0}, "
            "{0xf2000000U, 0x000fc03cU}, LC_SYNC\n"
            "#define LC_RECT(x, y, w, h, uv) "
            "{0xe4000000U | (((u32)((x) + (w))) << 14) | (((u32)((y) + (h))) << 2), (((u32)(x)) << 14) | (((u32)(y)) << 2)}, "
            "{0xe1000000U, (uv)}, {0xf1000000U, 0x04000400U}, LC_SYNC\n"
            "#define LC_DIGIT(x, y) LC_RECT(x, y, 6, 8, 0x03000000U)\n"
            "#define LC_ALI(y, lbl) {LC_TEX_SETUP, LC_RECT(136, 20, 18, 8, lbl), LC_DIGIT(135, y), LC_DIGIT(141, y), LC_DIGIT(147, y)}\n"
            "static const CombatDrawCommand lc_align_tmpl[6][31] = {\n"
            "    LC_ALI(31, 0), LC_ALI(47, 0x03000000U), LC_ALI(63, 0x03000000U),\n"
            "    LC_ALI(79, 0x03000000U), LC_ALI(95, 0x03000000U), LC_ALI(111, 0x03000000U)\n"
            "};\n"
            "static void lc_align_draw_value(unsigned row, unsigned value) {\n"
            "    CombatDrawCommand *out = g_display_list_cursor;\n"
            "    unsigned i, column = 3, digits;\n"
            "    if (value > 100) value = 100;\n"
            "    for (i = 0; i < 31; ++i) out[i] = lc_align_tmpl[row][i];\n"
            "    out[1].second = (u32)lc_align_pal;\n"
            "    out[7].second = (u32)lc_align_tex;\n"
            "    g_display_list_cursor = out + 31;\n"
            "    digits = value < 10 ? 1 : value < 100 ? 2 : 3;\n"
            "    while (digits--) {\n"
            "        out[20 + 4 * --column].second = (value % 10) * 0x00c00000U | 0x100;\n"
            "        value /= 10;\n"
            "    }\n"
            "}\n"
            "void lc_alignment_draw(const SelectionDisplayRow *rows, u32 count, u32 first) {\n"
            "    u32 i;\n"
            "    if (!g_display_list_cursor || !lc_active_squads || !rows || count > 6) return;\n"
            "    for (i = 0; i < count; ++i) {\n"
            "        u32 idx;\n"
            "        const SelectionDisplayRow *r = &rows[i];\n"
            "        if ((r->field04 & 1) || r->source_index < 129 || r->source_index >= 159) continue;\n"
            "        if (D_80213778->mode == 3) {\n"
            "            u32 j, src = 0;\n"
            "            for (j = 0; j < first + i; ++j)\n"
            "                if (D_80213778->mode_three_rows[j].source_index != 0xfe) ++src;\n"
            "            idx = (u32)lc_selection_order[src];\n"
            "        } else if (D_80213778->mode == 2) {\n"
            "            idx = D_80213778->list.units[first + i + D_80213778->pad5F6[1]].key;\n"
            "        } else if (D_80213778->mode == 0) {\n"
            "            idx = D_80213778->list.units[first + i].key;\n"
            "        } else {\n"
            "            continue;\n"
            "        }\n"
            "        if (idx < SQUAD_RECORD_COUNT) {\n"
            "            const SquadRecord *sq = &lc_active_squads[idx];\n"
            "            u32 slot, total = 0, cnt = 0;\n"
            "            for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {\n"
            "                u8 cid = sq->members[slot];\n"
            "                if (!cid || cid >= 99) continue;\n"
            "                total += g_player_character_records[cid].record.alignment;\n"
            "                ++cnt;\n"
            "            }\n"
            "            lc_align_draw_value(i, cnt ? total / cnt : 50);\n"
            "        }\n"
            "    }\n"
            "}\n";
        module("alignment_display", alignCode,
               {{"g_display_list_cursor", 0x800E9BA0U},
                {"g_player_character_records", 0x80193BC0U},
                {"D_80213778", 0x80213778U},
                {"lc_selection_order", 0x800E7A94U},
                {"lc_active_squads", 0x80187454U}});
    }
    {
        const auto owner=scenarioMemberOwner();QMap<QString,quint32> symbols;
        const auto original=owner["symbols"].toObject();
        for(auto it=original.begin();it!=original.end();++it)symbols[it.key()]=b.relocated(number(it.value()),classes);
        module("scenario_member",source("scenarios/squad-member.c"),symbols);
        b.rewrittenOwners[0x19554c]=0x284;
    }
    const auto owners=catalog("capacity/owners")["owners"].toArray();
    for(const auto v:owners) {
        const auto o=v.toObject(); const auto start=number(o["start"]);
        b.rewrittenOwners[start]=number(o["size"]);
        auto text=source(o["adaptedSource"].toString().mid(5));
        if(sha256(text)!=o["adaptedSha256"].toString().toLatin1())
            throw Error("Capacity C and owner catalog disagree");
        QMap<QString,quint32> symbols;
        const auto original=o["symbols"].toObject();
        for(auto it=original.begin();it!=original.end();++it)
            symbols[it.key()]=b.relocated(number(it.value()),classes);
        if (start == 0x1960a8) {
            symbols["lc_stage_drops"] = groupBase(b, "drops");
            if (b.missionWorldTable) symbols["D_801E7E16"] = b.missionWorldTable + 6;
        }
        if (start == 0x124520 || start == 0x1960a8) {
            text.prepend("#define LC_ENEMY_CAPACITY 1\n");
            if (b.movementRuleEntry) {
                text.prepend("#define LC_MOVEMENT 1\nextern int lc_movement_rule(int type, int field);\n");
                symbols["lc_movement_rule"] = b.movementRuleEntry;
            }
            if (start == 0x124520 && b.movementWorkingTable)
                symbols["D_801F36D8"] = b.movementWorkingTable;
        }
        if (classes.itemInventoryCapacity > 40) {
            const quint32 bagBytes = quint32(classes.itemInventoryCapacity) * 4U;
            if (start == 0x1960a8)
                text.replace("bzero(g_item_inventory, 0xA0);",
                             QString("bzero(g_item_inventory, 0x%1);").arg(bagBytes, 0, 16).toLatin1());
            if (o["adaptedSource"].toString().endsWith("map_unit_defeat_and_cleanup.c"))
                text.replace("end = inventory + 160;",
                             QString("end = inventory + %1;").arg(bagBytes).toLatin1());
        }
        module(QFileInfo(o["adaptedSource"].toString()).baseName(),text,symbols,
               o["headers"].toArray());
    }
    const auto training = trainingSymbols();
    b.trainingVariant=compiler.compileModule(source("tools/training-constructor.c"),directory,
        "capacity_training_legacy",0x801d0a8c,trainingHeaders(),training).fitOwner(0xa5c);
    if(b.ownerGuards[0x23a5ec]!=b.trainingVariant &&
       sha256(b.ownerGuards[0x23a5ec])!=QByteArray("0c893885b08c8c8a42810d57327bd7c86fbaca2dbdd286c1599868903563721c"))
        throw Error("Expanded armies cannot replace an unrecognized training constructor");
    module("training","#define LC_ENEMY_CAPACITY 1\n"+source("tools/training-constructor.c"),training);
    b.rewrittenOwners[0x23a5ec]=0xa5c;
    // The class runtime compiles the complete naming owner with these pools and tags.
    b.rewrittenOwners[PersonalNames::ownerOffset]=PersonalNames::ownerSize;
    for(const auto v:catalog("capacity-save-owners")["owners"].toArray()) {
        const auto o=v.toObject();
        b.rewrittenOwners[number(o["start"])]=number(o["size"]);
    }
    // Keep every changed member in its own TU context. Only the public entry
    // moves. Calls to other overlay members retain their installed game addresses.
    QFile patchFile(":/generated/capacity-patches.json");
    if (!patchFile.open(QIODevice::ReadOnly)) throw Error("Missing capacity C patches");
    const auto patches = QJsonDocument::fromJson(patchFile.readAll()).object();
    const auto patchOwners = catalog("capacity/patches")["owners"].toArray();
    const auto config = QByteArray("#define LC_REST_HEALING ") + QByteArray::number(b.restHealing) +
                        "\n#define LC_WIDE_STATUS " + QByteArray::number(int(b.wideStatus)) + "\n";
    for (const auto &value : patchOwners) {
        const auto owner = value.toObject();
        const auto start = number(owner["start"]);
        const auto symbol = owner["symbol"].toString();
        b.rewrittenOwners[start] = number(owner["size"]);
        TuPatch patch{start};
        const auto address = b.codeAddress + quint32(b.code.size());
        patch.expansion = TuPatch::Allocation{address, 0x80400000U - address};
        patch.headers = {{"enemy-capacity.h", headers.value("enemy-capacity.h")},
                         {"member.h", source("scenarios/capacity/member.h")},
                         {"battle-members.h", source("scenarios/capacity/battle-members.h")}};
        if (start == 0x1587dc || start == 0x159474 || start == 0x159fd4)
            patch.headers["ovl09_legion_slot.h"] = source("accepted/library/include/game/ovl09_legion_slot.h");
        patch.relocate = [&](quint32 address) { return b.relocated(address, classes); };
        patch.data = b.symbols;
        if (start == 0x20db10) {
            patch.data["g_battle_clash_descriptor"] = 0x801976d8;
            patch.data["lc_battle_session_flags"] = 0x80197b60;
            patch.data["lc_formation_remaps"] = 0x801cfc98;
        }
        if (start == 0x21b894) patch.data["lc_battle_results"] = 0x801ceaa8;
        if (start == 0x133be0) {
            patch.data["g_player_soldier_pool"] = 0x80190f80;
            patch.data["g_player_character_records"] = 0x80193bc0;
            patch.data["g_scenario_character_records"] = b.base;
        }
        auto text = patches[QString::number(start)].toString().toUtf8();
        if (text.isEmpty()) throw Error("Missing capacity member " + symbol);
        if (start == 0x159fd4 && b.selectionAlignment) {
            if (!b.entries.contains("lc_alignment_draw"))
                throw Error("Missing 4 MiB capacity alignment display entry");
            text.prepend("#define LC_SELECTION_DISPLAY 1\n");
        }
        if (start == 0x55b28) {
            text.prepend("#define LC_ACTION_KEY " + QByteArray::number(b.actionTextKey) +
                         "\n#define LC_CLASS_KEY " + QByteArray::number(b.classTextKey) +
                         "\n#define LC_ITEM_KEY " + QByteArray::number(b.itemTextKey) + "\n");
            if (b.consumableTextKey != 0x01de31caU)
                text.replace("0x01DE31CA", QString("0x%1U").arg(b.consumableTextKey, 0, 16).toLatin1());
        }
        if (start == 0x1d207c && classes.itemInventoryCapacity > 40) {
            const QByteArray capBytes = QByteArray::number(classes.itemInventoryCapacity * 4);
            if (!text.contains("bzero(g_item_inventory, 0xA0);"))
                throw Error("Unexpected func_001D207C item inventory clear");
            text.replace("bzero(g_item_inventory, 0xA0);",
                         "bzero(g_item_inventory, " + capBytes + ");");
        }
        for (auto it = b.entries.cbegin(); it != b.entries.cend(); ++it)
            if (it.key().startsWith("lc_"))
                patch.entries.insert(it.key(), it.value());
        const auto compiled = compiler.compileTuPatch(config + text, directory,
            "army_" + QString::number(start, 16), patch);
        if (!compiled.entries.contains(symbol)) throw Error("Missing capacity entry " + symbol);
        b.entries.insert(symbol, compiled.entries.value(symbol));
        append(compiled.bytes);
    }
    // The remaining owners still use their verified pool reference pairs.
    for(const auto v:catalog("capacity-references")["owners"].toArray()) {
        const auto o=v.toObject(); if(rewritten(b,number(o["start"])))continue;
        for(const auto p:o["references"].toArray()) {
            const auto ref=p.toObject();
            for(const auto q:ref["uses"].toArray()) {
                const auto use=q.toObject();
                pair(b,number(ref["high"]),number(use["low"]),number(ref["highWord"]),
                    number(use["lowWord"]),groupBase(b,use["group"].toString())+number(use["addend"]), true);
            }
        }
    }
    for(const auto v:catalog("capacity-bounds")["owners"].toArray())
        for(const auto p:v.toObject()["patches"].toArray()) {
            const auto patch=p.toObject();const auto at=number(patch["site"]);
            if(!rewritten(b,at))word(b,at,number(patch["expected"]),number(patch["value"]));
        }
    for(const auto v:catalog("capacity-save-owners")["owners"].toArray()) {
        const auto o=v.toObject();
        const auto start=number(o["start"]),size=number(o["size"]);
        QJsonArray qualHeaders;
        for(const auto &value:o["headers"].toArray()) {
            const auto header=value.toObject();
            qualHeaders.append(QJsonObject{
                {"name", header["path"].toString().sliced(8)},
                {"source", header["file"].toString().sliced(5)},
                {"sha256", header["sha256"].toString().toLower()}
            });
        }
        QJsonObject qualSymbols;
        const auto original=o["symbols"].toObject();
        for(auto it=original.begin();it!=original.end();++it)
            qualSymbols[it.key()]=qint64(b.relocated(number(it.value()),classes));
        qualSymbols["D_801936B8"]=qint64(groupBase(b,"drops"));
        qualSymbols["suspend_records_801910F0"]=qint64(groupBase(b,"backups"));
        const QJsonObject qualOwner{
            {"source", o["adaptedSource"].toString().sliced(5)},
            {"sourceSha256", o["adaptedSha256"].toString().toLower()},
            {"headers", qualHeaders},
            {"symbols", qualSymbols},
            {"address", o["address"]},
            {"size", o["size"]},
            {"relocated", true}
        };
        const auto compiled=compiler.compileQualifiedOwner(qualOwner,directory,
            "capacity_"+o["symbol"].toString()).code;
        const auto &retail=b.ownerGuards[start];
        QSet<quint32> allowed;
        for(const auto p:o["patches"].toArray())allowed.insert(number(p.toObject()["site"]));
        for(const auto p:o["references"].toArray()) {
            const auto r=p.toObject();allowed.insert(number(r["high"]));allowed.insert(number(r["low"]));
        }
        for(quint32 off=0;off<size;off+=4) {
            const auto before=u32(retail,off),after=u32(compiled,off);
            if(before==after)continue;
            if(!allowed.contains(start+off))
                throw Error("Compiled capacity suspend C changed an undeclared instruction at z64 "+QString::number(start+off,16));
            word(b,start+off,before,after);
        }
    }
    auto redirect=[&](quint32 at,const QString &name) {
        if(!b.entries.contains(name)||!b.entryGuards.contains(at))throw Error("Missing capacity C entry: "+name);
        word(b,at,b.entryGuards[at],0x08000000U|((b.entries[name]>>2)&0x3ffffffU));
        word(b,at+4,b.entryGuards[at+4],0);
    };
    for(const auto v:owners) {
        const auto o=v.toObject();const auto entries=o["entryPoints"].toArray();
        if(entries.isEmpty())redirect(number(o["start"]),QFileInfo(o["adaptedSource"].toString()).baseName());
        else for(const auto e:entries)redirect(number(e.toObject()["start"]),e.toObject()["name"].toString());
    }
    for (const auto &value : patchOwners) {
        const auto owner = value.toObject();
        redirect(number(owner["start"]), owner["symbol"].toString());
    }
    redirect(0x23a5ec,"training_constructor");
    redirect(0x19554c,"lc_scenario_member");
    // Normal saves retain their original counts and player roster. Their bases
    // follow the relocated source arrays and the legacy Soldier index interval.
    word(b,0x5d354,0x801971f0,b.symbols["lc_capacity_sources"]);
    word(b,0x5d3c4,0x801977d8,b.symbols["lc_capacity_active_sources"]);
    word(b,0x5d424,0x801953f4,b.symbols["lc_enemy_soldier_hp"]+200);
    word(b,0x5d434,0x801954e4,b.symbols["lc_enemy_soldier_state"]+100);
    word(b,0x3864c+28+16,0x8016d068,b.entries["lc_capacity_quick_load"]);
    word(b,0x3864c+28+20,0x8016d100,b.entries["lc_capacity_quick_save"]);
    word(b,0x3864c+3*28+24,0xecc,9964);
}
namespace {
CapacityRuntimeBuild resolveCapacitySelection(const QByteArray &rom, const CapacityRuntimeBuild &b) {
    const auto input=Rom::fromBytes(rom);
    auto selected = b;
    // Complete C variants can schedule the same pool accesses differently.
    // Authenticate the owner, then move only its declared references.
    auto replacePair = [&](quint32 oldHigh, quint32 oldLow, quint32 high, quint32 low,
                           quint32 highWord, quint32 lowWord, const QString &group, int addend = 0) {
        for (auto at : {oldHigh, oldLow}) {
            selected.expected.remove(at);
            selected.words.remove(at);
            selected.pureReferenceSites.remove(at);
        }
        pair(selected, high, low, highWord, lowWord, groupBase(b, group) + addend, true);
    };
    if (selected.words.contains(0x1f160c) && PoseRuntimeImage::battleTransferMode(input) == 1)
        replacePair(0x1f160c, 0x1f1614, 0x1f1608, 0x1f1610,
                    u32(rom, 0x1f1608), u32(rom, 0x1f1610), "characters", 0x14);
    if (selected.words.contains(0x159fd4) &&
        (u32(rom, 0x159fd4) != selected.expected.value(0x159fd4) ||
         u32(rom, 0x159fd8) != selected.expected.value(0x159fd8))) {
        const auto alignment = DisplayTool::load(input, ToolLabel::Alignment);
        if (alignment.installation() == DisplayTool::Installation::Native &&
            alignment.enabled() == b.selectionAlignment) {
            for (const auto at : {0x159fd4, 0x159fd8}) selected.expected[at] = u32(rom, at);
        }
    }
    if (selected.words.contains(0x13c114) && EncounterRate::hasPolicy(rom)) {
        EncounterRate::load(input);
        replacePair(0x13c114, 0x13c11c, 0x13c114, 0x13c11c, 0x3c03801f, 0x8c630cb0, "pointers");
        replacePair(0x13c2b8, 0x13c2c0, 0x13c2ac, 0x13c2b0, 0x3c08801f, 0x25080cb0, "pointers");
    }
    if (selected.words.contains(0x101e78) &&
        input.bytes().mid(CreatureRewards::descriptorOffset, 8) == "LC05REWD" &&
        u32(input.bytes(), CreatureRewards::descriptorOffset + 8) == 1U &&
        CreatureRewards::placement(input)) {
        replacePair(0x101e78, 0x101e7c, 0x101e78, 0x101e7c, 0x3c118019, 0x263171f0, "sources");
        selected.expected[0x101eac] = 0x2a420032;
        selected.words[0x101eac] = (selected.words.value(0x101eac) & 0xffffU) | 0x2a420000U;
    }
    if (selected.words.contains(0x216418)) {
        if (const auto custom = CustomPlacement::read(input); custom && !custom->waveA) {
            verifyCustomCallers(input, custom);
            replacePair(0x216418, 0x216420, 0x2163d0, 0x2163d8, 0x3c028019, 0x90427207, "sources", 23);
            replacePair(0x21642c, 0x216434, 0x2163e4, 0x2163ec, 0x3c018019, 0xa0247207, "sources", 23);
        }
    }
    if (selected.words.contains(0x197bc8)) {
        if (const auto shop = ShopPlacement::read(input); shop && shop->version == 5)
            linkShopCapacity(selected);
    }
    if (const auto goth = GothRuntime::read(input)) {
        // Only reference locations changed in the complete C settlement owner.
        for (auto at = GothRuntime::offset; at < GothRuntime::offset + GothRuntime::size; at += 4) {
            selected.expected.remove(at);
            selected.words.remove(at);
            selected.pureReferenceSites.remove(at);
        }
        const auto owner = GothRuntime::definition()[goth->reserve ? "reserve" : "plain"].toObject();
        for (const auto &v : owner["capacityReferences"].toArray()) {
            const auto ref = v.toObject();
            pair(selected, GothRuntime::offset + number(ref["high"]), GothRuntime::offset + number(ref["low"]),
                 number(ref["highWord"]), number(ref["lowWord"]),
                 groupBase(b, ref["group"].toString()) + number(ref["addend"]), true);
        }
    }
    return selected;
}
} // namespace
QVector<ExportRange> CapacityRuntimeBuild::pureReferenceRanges(const QByteArray &rom) const {
    const auto selected = resolveCapacitySelection(rom, *this);
    QVector<ExportRange> out;
    out.reserve(selected.pureReferenceSites.size());
    for (const quint32 at : selected.pureReferenceSites)
        if (selected.words.contains(at))
            out.append({qsizetype(at), qsizetype(at) + 4});
    return out;
}
void applyCapacityRuntime(QByteArray &rom,const CapacityRuntimeBuild &b) {
    // A partial install is never published: authenticate all operands first.
    // Independent scenario templates may have installed their maintained C
    // helper earlier in this same export. Both whole owners are authenticated;
    // capacity replaces its entry with the same helper linked to the new pools.
    const auto input=Rom::fromBytes(rom);
    const auto selected = resolveCapacitySelection(rom, b);
    const auto classes=ClassPlacement::read(input);
    bool memberVariant=false,trainingVariant=false,materializerVariant=false;
    for(auto it=b.ownerGuards.cbegin();it!=b.ownerGuards.cend();++it) {
        auto bytes=MissionTables::canonicalCode(input,it.key(),it.value().size());
        if(classes)bytes=classes->canonicalReferences(bytes,it.key());
        if(bytes==it.value())continue;
        if(it.key()==0x19554c && scenarioMemberRuntimeInstalled(input)){memberVariant=true;continue;}
        if(it.key()==0x23a5ec && bytes==b.trainingVariant){trainingVariant=true;continue;}
        if(it.key()==0x23b048) {
            if (const auto custom = CustomPlacement::read(input); custom && !custom->waveA) {
                verifyCustomCallers(input, custom);
                materializerVariant = true;
                continue;
            }
        }
        throw Error("Expanded-army owner changed during export at z64 "+QString::number(it.key(),16));
    }
    if(u32(rom,0x19554c)!=b.entryGuards.value(0x19554c) || u32(rom,0x195550)!=b.entryGuards.value(0x195550))
        memberVariant=scenarioMemberRuntimeInstalled(Rom::fromBytes(rom));
    for(auto it=selected.expected.cbegin();it!=selected.expected.cend();++it)
        if(u32(rom,it.key())!=it.value() && !(memberVariant && (it.key()==0x19554c || it.key()==0x195550)) &&
           !(trainingVariant && (it.key()==0x23a5ec || it.key()==0x23a5f0)) &&
           !(materializerVariant && (it.key()==0x23b048 || it.key()==0x23b04c)))
            throw Error("Unrecognized capacity operand at z64 "+QString::number(it.key(),16));
    for(auto it=selected.words.cbegin();it!=selected.words.cend();++it)put32(rom,it.key(),it.value());
}
QByteArray installCapacityRuntime(const Rom &rom,const CapacityRuntimeBuild &b,
                                 const std::optional<CapacityPlacement> &prior) {
    auto classes=ClassPlacement::read(rom);
    if(!classes || !classes->saves.installed() || b.base<classes->layout.indexBase ||
        quint64(b.codeAddress)+b.code.size()>classes->layout.end)
        throw Error("Capacity code is outside the installed permanent allocation");
    const auto data=rom.bytes().mid(classes->dataRomOffset,classes->layout.end-classes->layout.indexBase);
    if(data.mid(b.base-classes->layout.indexBase,b.storage.size())!=b.storage ||
        data.mid(b.codeAddress-classes->layout.indexBase,b.code.size())!=b.code)
        throw Error("Installed capacity data differs from its linked source");
    auto before=rom.bytes();Rom::updateChecksum(before);
    auto image=before;applyCapacityRuntime(image,b);
    classes->saves.ownerChecksum=saveRuntimeOwnerChecksum(image,classes->saves.version);
    image.replace(ClassPlacement::descriptorRomOffset,ClassPlacement::descriptorSize,
        classes->descriptor(data,image.mid(ClassPlacement::codeRomOffset,classes->codeBytes)));
    Rom::updateChecksum(image);
    image=CapacityPlacement::record(before,image,b.base,b.codeAddress,prior);
    ClassPlacement::read(Rom::fromBytes(image));
    return image;
}
} // namespace lordly
