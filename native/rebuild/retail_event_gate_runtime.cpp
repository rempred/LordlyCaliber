#include "rebuild/retail_event_gate_runtime.h"
#include "engine/promotion.h"
#include "engine/rom.h"
#include <QByteArray>
namespace lordly {
namespace {
constexpr int vmStart = 0x46854, vmBytes = 4672, tableStart = 0x66638, tableBytes = 1308;
constexpr int metadata = vmStart + vmBytes - 24;
const QByteArray marker("LCEVTVM1", 8);
} // namespace

// Legacy v0.7/v0.8 LCEVTVM1 detector used solely to restore retail VM bytes before Wave A upgrade.
quint32 eventVmFeatures(const QByteArray &image) {
    if (image.mid(metadata, 8) != marker) return 0;
    const auto flags = u32(image, metadata + 8);
    if (!flags || flags > 3 || u32(image, metadata + 12) != crc32(image.mid(vmStart, metadata - vmStart)) ||
        u32(image, metadata + 16) != crc32(image.mid(tableStart, tableBytes)))
        throw Error("Damaged event interpreter allocation");
    return flags;
}
} // namespace lordly
