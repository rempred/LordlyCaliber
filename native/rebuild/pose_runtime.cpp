#include "rebuild/accepted_rom.h"
#include "rebuild/tu_patch_compiler.h"
#include "rebuild/pose_runtime.h"
#include "rebuild/body_selection.h"
#include "engine/body_visual_policy.h"
#include "engine/pose_runtime.h"
#include "engine/shiftable_manifest.h"
#include <QFile>
namespace lordly {
namespace {
constexpr int heightOffset = 0x20d590, heightSize = 196;
constexpr auto heightOriginal = "38270a9b760cbe658a0af98d94d8dff3fec5fb70baf3260f766f696defd91baa";
constexpr auto heightEntry = "fa4624c6c2578fbb6827660bf2970f035f65943b4e19456286e89f70a6257346";
QByteArray source(const QString &name, const QString &extension = ".c") {
    QFile file(":/game/art/" + name + extension);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing pose execution source");
    return file.readAll();
}
QByteArray fit(const CompiledModule &module, const char *symbol, int size) {
    const auto entry = module.entries.value(symbol, 0), padding = entry - module.address;
    if (entry < module.address || padding > 12 || padding % 4 ||
        module.bytes.left(padding) != QByteArray(padding, 0))
        throw Error("Pose function entry moved beyond its leading NOP alignment");
    return module.fitOwner(size);
}
} // namespace
quint32 poseHeightRuntimeAddress(const Rom &rom, const std::optional<ClassPlacement> &placement) {
    if (!placement) return 0;
    const auto function = rom.bytes().mid(heightOffset, heightSize);
    if (sha256(function.left(64)) != heightEntry ||
        function.mid(68) != acceptedRomBytes(heightOffset + 68, heightSize - 68)) return 0;
    const quint32 address = u32(function, 64);
    const auto &layout = placement->layout;
    if (address % 16 || address < layout.discovery + 32 + poseHeightHeaderSize || address >= layout.end)
        return 0;
    const auto at = placement->dataRomOffset + address - layout.indexBase - poseHeightHeaderSize;
    const auto header = rom.bytes().mid(at, poseHeightHeaderSize);
    if (!header.startsWith("LCHGHT01") || u32(header, 8) != address || !u32(header, 12) ||
        u32(header, 12) % 16 || quint64(address) + u32(header, 12) > layout.end)
        return 0;
    return address;
}
QByteArray buildPoseHeightRuntime(quint32 address, const Compiler &compiler, const QString &directory) {
    const auto module = compiler.compileModule(source("body-height"), directory, "body_height", address, gameHeaders({"common/types.h", "game/battle_roster_types.h"}),
                                               {{"lc_body_handle", 0x801be138},
                                                {"lc_pose_records", 0x801c1a50},
                                                {"lc_pose_widths", 0x801ceee0},
                                                {"lc_frame_bounds", 0x801c1ee8}});
    if (module.entries.value("lc_body_height") != address || module.bytes.isEmpty())
        throw Error("The compiled body-height function has an invalid entry");
    QByteArray header(poseHeightHeaderSize, 0);
    header.replace(0, 8, "LCHGHT01");
    put32(header, 8, address);
    const auto size = (module.bytes.size() + 15) & ~qsizetype(15);
    put32(header, 12, quint32(size));
    return header + module.fitOwner(size);
}
void installPoseHeightRuntime(QByteArray &image, const Rom &original, quint32 address,
                              const Compiler &compiler, const QString &directory) {
    const auto function = original.bytes().mid(heightOffset, heightSize);
    if (image.mid(heightOffset, heightSize) != function)
        throw Error("Another export owner changed the ROM body-height function");
    if (sha256(function) != heightOriginal) {
        const auto prior = ClassPlacement::read(original);
        const quint32 previous = poseHeightRuntimeAddress(original, prior);
        if (!previous) throw Error("The ROM body-height function has an unknown owner");
        const auto expected = buildPoseHeightRuntime(previous, compiler, directory);
        const auto at = prior->dataRomOffset + previous - prior->layout.indexBase - poseHeightHeaderSize;
        if (original.bytes().mid(at, expected.size()) != expected)
            throw Error("The prior ROM body-height helper differs from its compiled C owner");
    }
    if (address < 0x80000000U || address >= 0x80400000U || address % 16)
        throw Error("The compiled body-height function has an invalid game address");
    TuPatch patch{quint32(heightOffset)};
    patch.data["lc_height_entry"] = 0x801ca140;
    const auto entry = compiler.compileTuPatch(source("body-height-entry"), directory,
                                               "body_height_entry", patch).fitOwner(64);
    image.replace(heightOffset, entry.size(), entry);
    put32(image, heightOffset + 64, address);
    const auto placed = Rom::fromBytes(image);
    if (poseHeightRuntimeAddress(placed, ClassPlacement::read(placed)) != address)
        throw Error("The body-height entry does not reach its linked class allocation");
}
QByteArray rebuildPoseRuntime(const Rom &target, const Rom &original, const QByteArray &mappings,
                              bool wide, bool bodyPolicies, bool duration, bool shiftedPoseRuntime,
                              const Compiler &compiler, const QString &directory) {
    const auto header =
        original.bytes().mid(PoseRuntimeImage::descriptorOffset, PoseRuntimeImage::descriptorSize);
    const auto originalManifest = ShiftableManifest::read(original);
    const bool originalShiftedOvl10 =
        originalManifest && originalManifest->shiftedScopes.contains("ovl_10");
    bool fixed = false;
    for (int at = 0; at < mappings.size(); at += 8) {
        const auto source = u8(mappings, at);
        fixed |=
            source == 135 || source == 136 || source == 161 || qint16(u16(mappings, at + 4)) == -1;
    }
    if (shiftedPoseRuntime) {
        // ovl_10 (and cutscene pose playback if needed) is compiled cleanly by ShiftableComposer;
        // only clear any legacy LC05POSE descriptor header at 0x27c5000 without touching ovl_10.
        if (!header.startsWith("LC05POSE"))
            return target.bytes();
        auto image = target.bytes();
        image.replace(PoseRuntimeImage::descriptorOffset, PoseRuntimeImage::descriptorSize,
                      QByteArray(PoseRuntimeImage::descriptorSize, char(-1)));
        return image;
    }
    if (!fixed && !wide && !bodyPolicies && !duration && !header.startsWith("LC05POSE"))
        return target.bytes();
    const int before = PoseRuntimeImage::count(original);
    if (before < 0)
        throw Error("The pose interpreter, reader or width table has an unknown owner");
    for (const auto &[offset, size] :
         {QPair<int, int>{PoseRuntimeImage::poseOffset, PoseRuntimeImage::poseSize},
          {PoseRuntimeImage::descriptorOffset, PoseRuntimeImage::descriptorSize}})
        if (target.bytes().mid(offset, size) != original.bytes().mid(offset, size))
            throw Error("Another export owner changed pose execution code or data");
    for (const auto &[offset, size] :
         {QPair<int, int>{PoseRuntimeImage::readerOffset, PoseRuntimeImage::readerSize},
          {PoseRuntimeImage::battleTransferOffset, PoseRuntimeImage::battleTransferSize},
          {PoseRuntimeImage::battleDispatchOffset, PoseRuntimeImage::battleDispatchSize},
          {PoseRuntimeImage::battleDurationOffset, PoseRuntimeImage::battleDurationSize},
          {PoseRuntimeImage::battleDurationDispatchOffset, PoseRuntimeImage::battleDurationDispatchSize},
          {PoseRuntimeImage::widthsOffset, PoseRuntimeImage::widthsSize}}) {
        const QByteArray expected =
            originalShiftedOvl10 ? acceptedRomBytes(offset, size) : original.bytes().mid(offset, size);
        if (target.bytes().mid(offset, size) != expected)
            throw Error("Another export owner changed pose execution code or data");
    }
    const int battleMode = PoseRuntimeImage::battleTransferMode(target);
    if (battleMode < 0)
        throw Error("The battle pose player has an unknown transfer handler");
    const int durationMode = PoseRuntimeImage::battleDurationMode(target);
    if (durationMode < 0)
        throw Error("The battle pose duration handler has an unknown owner");
    const bool wantV5 = duration || wide;
    if (header.startsWith("LC05POSE") && !originalShiftedOvl10 &&
        (wantV5 ? u32(header, 8) == 5 : u32(header, 8) < 5) &&
        (!wide || u32(header, 8) >= 4) && (!bodyPolicies || u32(header, 8) >= 3) &&
        before * 8 == mappings.size() && u32(header, 16) == quint32(wide) &&
        u32(header, 24) == quint32(bodyPolicies) && battleMode == int(wide) &&
        durationMode == int(wantV5) &&
        header.mid(32, 32) == QByteArray::fromHex(sha256(mappings)))
        return target.bytes();
    if (mappings.size() % 8 || mappings.size() > 2048)
        throw Error("Invalid private pose mapping extent");
    const auto defines = QString("#define LC_PRIVATE_POSE_COUNT %1\n#define LC_WIDE_STATE "
                                 "%2\n#define LC_BODY_POLICY %3\n")
                             .arg(mappings.size() / 8)
                             .arg(int(wide))
                             .arg(int(bodyPolicies))
                             .toLatin1();
    auto headers = poseHeaders();
    headers["pose_operands.h"] = source("pose_operands", ".h");
    const auto reader = compiler.compileModule(defines + source("body-record"), directory,
                                               "body_record", PoseRuntimeImage::readerAddress,
                                               headers,
                                               {{"lc_body_handle", 0x801be138},
                                                {"lc_pose_program", 0x801c2ce4},
                                                {"lc_widths", 0x801ceee0},
                                                {"lc_class_handles", 0x801d0690}});
    const auto readerBytes = fit(reader, "lc_body_record", PoseRuntimeImage::readerSize);
    const auto query = reader.entries.value("lc_registered_pose", 0);
    if (!query)
        throw Error("Compiled pose registration query is missing");
    const auto pose =
        compiler.compileModule(defines + source("pose-advance"), directory, "pose_advance",
                               PoseRuntimeImage::poseAddress, headers,
                               {{"lc_registered_pose", query},
                                {"lc_visual_policy", BodyVisualPolicyImage::queryAddress},
                                {"lc_plain_record", 0x80233968},
                                {"lc_body_record", PoseRuntimeImage::readerAddress},
                                {"lc_fill", 0x8009c970},
                                {"lc_sounds", 0x801cf3f0},
                                {"lc_sound_pairs", 0x801cef10},
                                {"g_battle_scene_context", 0x801ce8bc},
                                {"lc_sound_match", 0x800eb240},
                                {"lc_sound_default", 0x800eb290},
                                {"lc_sound_origin", 0x80239240},
                                {"lc_project", 0x8022d534},
                                {"lc_sound", 0x801c5938},
                                {"lc_linked_sound", 0x8022e72c}});
    const auto poseBytes = fit(pose, "lc_advance_pose", PoseRuntimeImage::poseSize);
    auto widths = target.bytes().mid(PoseRuntimeImage::widthsOffset, PoseRuntimeImage::widthsSize);
    put8(widths, 22, wide ? 3 : 0);
    const auto compiledWidths = compiler.compileData(widths, directory, "pose_widths");
    if (compiledWidths != widths)
        throw Error("Compiled pose width data differ");
    auto image = target.bytes();
    image.replace(PoseRuntimeImage::poseOffset, poseBytes.size(), poseBytes);
    image.replace(PoseRuntimeImage::readerOffset, readerBytes.size(), readerBytes);
    image.replace(PoseRuntimeImage::widthsOffset, widths.size(), compiledWidths);
    using Pose = PoseRuntimeImage;
    if (battleMode != int(wide)) {
        TuPatch patch{quint32(Pose::battleTransferOffset)};
        patch.rebuildTables = true;
        QByteArray code = acceptedRomBytes(Pose::battleTransferOffset, Pose::battleTransferSize);
        QByteArray table = acceptedRomBytes(Pose::battleDispatchOffset, Pose::battleDispatchSize);
        if (wide) {
            const auto battle = compiler.compileTuPatch(battlePatch(Pose::battleTransferOffset),
                                                       directory, "battle_pose_advance", patch);
            code = battle.bytes;
            table = battle.tables.value(Pose::battleDispatchOffset);
        }
        if (table.size() != Pose::battleDispatchSize) throw Error("Invalid battle pose dispatch table");
        image.replace(Pose::battleTransferOffset, code.size(), code);
        image.replace(Pose::battleDispatchOffset, table.size(), table);
    }
    if ((wide || battleMode == 1) && Pose::battleTransferMode(Rom::fromBytes(image)) != int(wide))
        throw Error("Battle pose transfer installation differs from its checked instructions");
    if (durationMode != int(wantV5)) {
        TuPatch patch{quint32(Pose::battleDurationOffset)};
        patch.rebuildTables = true;
        QByteArray code = acceptedRomBytes(Pose::battleDurationOffset, Pose::battleDurationSize);
        QByteArray table = acceptedRomBytes(Pose::battleDurationDispatchOffset, Pose::battleDurationDispatchSize);
        if (wantV5) {
            const auto dur = compiler.compileTuPatch(battlePatch(Pose::battleDurationOffset),
                                                     directory, "battle_pose_duration", patch);
            code = dur.bytes;
            table = dur.tables.value(Pose::battleDurationDispatchOffset);
        }
        if (table.size() != Pose::battleDurationDispatchSize)
            throw Error("Invalid battle pose duration dispatch table");
        image.replace(Pose::battleDurationOffset, code.size(), code);
        image.replace(Pose::battleDurationDispatchOffset, table.size(), table);
    }
    if ((wantV5 || durationMode == 1) && Pose::battleDurationMode(Rom::fromBytes(image)) != int(wantV5))
        throw Error(QString("Battle pose duration installation differs from its checked instructions (code=%1 table=%2)")
                        .arg(sha256(image.mid(Pose::battleDurationOffset, Pose::battleDurationSize)),
                             sha256(image.mid(Pose::battleDurationDispatchOffset, Pose::battleDurationDispatchSize))));
    QByteArray next(Pose::descriptorSize, 0);
    next.replace(0, 8, "LC05POSE");
    put32(next, 8, wantV5 ? 5 : bodyPolicies ? 3 : 1);
    put32(next, 12, quint32(mappings.size() / 8));
    put32(next, 16, quint32(wide));
    put32(next, 20, query);
    put32(next, 24, quint32(bodyPolicies));
    next.replace(32, 32, QByteArray::fromHex(sha256(mappings)));
    next.replace(64, 32, QByteArray::fromHex(sha256(poseBytes)));
    next.replace(96, 32, QByteArray::fromHex(sha256(readerBytes)));
    next.replace(128, 32, QByteArray::fromHex(sha256(widths)));
    image.replace(Pose::descriptorOffset, next.size(), next);
    Pose::validate(Rom::fromBytes(image), mappings, wide, bodyPolicies, wantV5);
    return image;
}
} // namespace lordly
