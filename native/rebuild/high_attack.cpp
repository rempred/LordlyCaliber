#include "rebuild/high_attack.h"
#include "rebuild/accepted_rom.h"
#include <QJsonArray>

namespace lordly {

void rebuildHighAttack(const Project &project, const Compiler &, const QString &,
                       BuildResult &result, quint32, bool remove) {
    if (!remove)
        return; // High Attack is compiled exclusively via Wave A ShiftableComposer.
    const auto rom = Rom::fromBytes(result.image);
    const auto before = HighAttack::load(rom);
    if (!before.isLegacyV23())
        return;
    const auto attacks = AttackPlacement::read(rom);
    for (const auto &value : HighAttack::definition()["sites"].toArray()) {
        const auto site = value.toObject();
        const auto name = site["name"].toString();
        const int at = site["rom"].toInt(), size = site["size"].toInt();
        QByteArray bytes;
        if (name == "insert") {
            bytes = acceptedRomBytes(at, size);
        } else if (name == "module") {
            bytes = QByteArray(size, char(-1));
        } else if (name == "loader" || name == "continuation") {
            bytes = QByteArray(size, 0);
        } else {
            if (name == "playback" && attacks && !attacks->waveA)
                continue;
            const bool shared = name == "interrupt" || name == "playback";
            bytes = acceptedRomBytes(at, shared ? HighAttack::entrySize : size);
        }
        result.image.replace(at, bytes.size(), bytes);
    }
    const auto after = HighAttack::load(Rom::fromBytes(result.image));
    if (!after.available() || after.isLegacyV23())
        throw Error("High Attack legacy removal readback failed: " + after.unavailableReason());
    if (project.tools() && !project.tools()->highAttack().enabled())
        result.report << "Restored retail battle stream owners";
}
} // namespace lordly
