#include "rebuild/retail_event_gate_runtime.h"
#include "engine/rom.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/elf_linker.h"
#include "rebuild/tu_patch_compiler.h"
#include <QByteArray>
#include <QString>
namespace lordly {
namespace {
constexpr int vmStart = 0x46854, vmBytes = 4672, tableStart = 0x66638, tableBytes = 1308;
constexpr int metadata = vmStart + vmBytes - 24;
const QByteArray marker("LCEVTVM1", 8);
}

quint32 eventVmFeatures(const QByteArray &image) {
    if (image.mid(metadata, 8) != marker) return 0;
    const auto flags = u32(image, metadata + 8);
    if (!flags || flags > 3 || u32(image, metadata + 12) != crc32(image.mid(vmStart, metadata - vmStart)) ||
        u32(image, metadata + 16) != crc32(image.mid(tableStart, tableBytes)))
        throw Error("Damaged event interpreter allocation");
    return flags;
}

CompiledModule buildRetailEventGateRuntime(const Compiler &compiler,const QString &directory,quint32 address) {
    if(address%16)throw Error("The event branch helper requires aligned resident storage");
    // These predicates use pure flag/property reads and cannot yield or call a
    // second interpreter. One private frame therefore brackets the inserted
    // condition without consuming any of the native VM's 32 shared stack slots.
    const auto source = readBuildFile(":/game/campaign/retail-event-gate.c");
    auto result=compiler.compileModule(source,directory,"retail_event_gate_lookup",address+16,
        {},{{"lc_event_gate_frame",address},{"lc_event_phase",0x80197b03},{"lc_mission_program",0x80197b18},{"lc_secondary_program",0x80197b1c}});
    result.address=address;result.bytes.prepend(QByteArray(16,0));
    while(result.bytes.size()%16)result.bytes.append(char(0));
    result.entries["lc_event_gate_frame"]=address;
    return result;
}

void linkEventVm(QByteArray &image, const Rom &source, const Compiler &compiler,
                 const QString &directory, quint32 gate, quint32 campaign) {
    const auto code = acceptedRomBytes(vmStart, vmBytes);
    const auto table = acceptedRomBytes(tableStart, tableBytes);
    if (!eventVmFeatures(source.bytes()) &&
        (source.bytes().mid(vmStart, vmBytes) != code || source.bytes().mid(tableStart, tableBytes) != table))
        throw Error("The event interpreter or its dispatch table contains unknown edits");
    if (image.mid(vmStart, vmBytes) != source.bytes().mid(vmStart, vmBytes) ||
        image.mid(tableStart, tableBytes) != source.bytes().mid(tableStart, tableBytes))
        throw Error("Another export owner changed the event interpreter");
    if (!gate && !campaign) {
        image.replace(vmStart, vmBytes, code);
        image.replace(tableStart, tableBytes, table);
        return;
    }

    TuPatch patch{quint32(vmStart)};
    patch.rebuildTables = true;
    QByteArray config;
    if (gate) {
        config += "#define LC_EVENT_GATES 1\n";
        patch.entries["lc_event_gate_lookup"] = gate;
    }
    if (campaign) {
        config += "#define LC_NEW_CAMPAIGN 1\n";
        patch.entries["lc_campaign_action"] = campaign;
    }
    patch.data = {
        {"g_battle_clash_descriptor", 0x801976d8},
        {"g_stage_clock", 0x80196a2c},
        {"g_event_readers", 0x8018f1b0},
        {"g_event_writers", 0x8018f220},
        {"g_event_secondary_readers", 0x8018f290},
        {"g_event_secondary_writers", 0x8018f2c0},
        {"g_event_indexed_writer", 0x8018f224},
        {"g_event_scene_masks", 0x8018f2f8},
        {"g_event_result_masks", 0x8018f304},
        {"g_event_group", 0x80197b00},
        {"g_event_step", 0x80197b01},
        {"g_request_pending", 0x80197b02},
        {"g_event_buffer", 0x80193a8c},
        {"g_scene_request", 0x8018f1a2},
        {"g_world_map_selector", 0x80196a9a},
        {"D_801939D7", 0x801939d7},
        {"g_event_node", 0x80196aea},
        {"g_event_replacement", 0x80196aeb},
        {"g_map_scroll_x", 0x80196a9c},
        {"g_map_scroll_y", 0x80196a9e},
        {"D_80197B62", 0x80197b62},
        {"D_8022A999", 0x8022a999},
        {"D_80197B60", 0x80197b60},
        {"g_staged_scenario", 0x8018f481},
        {"D_801936A7", 0x801936a7},
        {"D_8023DF10", 0x8023df10},
        {"D_801936B0", 0x801936b0},
        {"D_801936AE", 0x801936ae},
        {"g_story_year", 0x80193678},
        {"g_story_month", 0x8019367a},
        {"g_story_day", 0x8019367b},
        {"D_80196A72", 0x80196a72},
        {"D_80196A74", 0x80196a74},
        {"D_80196A75", 0x80196a75},
        {"g_campaign_year", 0x80196a30},
        {"g_campaign_month", 0x80196a32},
        {"g_campaign_day", 0x80196a33},
        {"g_event_word", 0x80197b08},
        {"g_chaos_frame", 0x801936a9}};
    const auto vm = compiler.compileTuPatch(config + readBuildFile(":/game/campaign/story-event-vm.c"),
                                            directory, "story_event_vm", patch);
    if (vm.functionExtent > metadata - vmStart || vm.tables.value(tableStart).size() != tableBytes)
        throw Error("The event interpreter exceeds its original allocations");
    image.replace(vmStart, vmBytes, vm.bytes);
    image.replace(tableStart, tableBytes, vm.tables.value(tableStart));
    image.replace(metadata, 8, marker);
    put32(image, metadata + 8, (gate ? 1U : 0U) | (campaign ? 2U : 0U));
    put32(image, metadata + 12, crc32(vm.bytes.first(metadata - vmStart)));
    put32(image, metadata + 16, crc32(vm.tables.value(tableStart)));
}
}
