#include "rebuild/class_menu_layout.h"
#include <QFile>
#include <QRegularExpression>

namespace lordly {
ClassMenuLayout ClassMenuLayout::buildLayout(int count, bool familyTabs) {
    if (count < 165 || count > ClassData::maximumCount)
        throw Error("Expanded class menu layout requires 165–255 classes");
    ClassMenuLayout result;
    result.count = count;
    result.capacity = count + 1;
    quint32 cursor = 0x2528;
    auto allocate = [&] {
        const auto offset = cursor;
        cursor = (cursor + result.capacity * 2 + 15) & ~15U;
        return offset;
    };
    result.list = allocate();
    result.categoryClasses = allocate();
    result.currentCounts = allocate();
    result.eligibleCounts = allocate();
    if (familyTabs) {
        result.categoryTabs = cursor;
        cursor += 256;
    }
    result.ownerBytes = cursor;
    // All these fields are encoded as signed 16-bit owner-relative operands.
    if (cursor > 0x7fff)
        throw Error("Class menu buffers exceed the Army owner addressing range");
    const QMap<QString, quint32> overrides = {
        {"LC_CLASS_COUNT", quint32(count)},
        {"LC_RECORD_COUNT", quint32(count)},
        {"LC_DISCOVERY_SCAN_COUNT", quint32(count)},
        {"LC_LIST_CAPACITY", quint32(result.capacity)},
        {"LC_DISABLED_FLAG", 0x8000},
        {"LC_FAMILY_OFFSET", quint32(count * 8)},
        {"LC_ARMY_BYTES", result.ownerBytes},
        {"LC_LIST_OFFSET", result.list},
        {"LC_MASK_RESOURCE_OFFSET", quint32(count * 12)},
        {"LC_FLAGS_RESOURCE_OFFSET", quint32(count * 13)},
        {"LC_CATEGORY_CLASSES_OFFSET", result.categoryClasses},
        {"LC_CATEGORY_CURRENT_OFFSET", result.currentCounts},
        {"LC_CATEGORY_ELIGIBLE_OFFSET", result.eligibleCounts},
        {"LC_CATEGORY_CAPACITY", quint32(result.capacity)},
        {"LC_FAMILY_TABS", familyTabs ? 1U : 0U},
        {"LC_CATEGORY_TABS_OFFSET", result.categoryTabs}};
    QFile file(":/game/promotion/class_menu_config.h");
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing class menu source configuration");
    auto header = QString::fromLatin1(file.readAll());
    header.replace("\r\n", "\n");
    for (auto it = overrides.begin(); it != overrides.end(); ++it) {
        const QRegularExpression pattern("^#define " + it.key() + " [^\\r\\n]+$",
                                         QRegularExpression::MultilineOption);
        if (header.count(pattern) != 1)
            throw Error("Class menu source configuration is missing or duplicates " + it.key());
        header.replace(pattern, "#define " + it.key() + " " + QString::number(it.value()) + "U");
    }
    result.cHeader = header.toLatin1();
    return result;
}

ClassMenuLayout ClassMenuLayout::build(const ClassDataLayout &classes,
                                       const PromotionData &promotion, bool familyTabs) {
    const auto count = classes.count;
    auto inRam = [](quint32 address, quint64 length) {
        return address >= 0x80000000U && address < 0x80800000U && length <= 0x80800000ULL - address;
    };
    if (count < 165 || count > ClassData::maximumCount || count != promotion.classCount || (classes.records & 3) ||
        quint64(classes.indexBase) + 72 != classes.records || !inRam(classes.indexBase, 72) ||
        !inRam(classes.records, count * 72) || !inRam(classes.aliases, count) ||
        !inRam(classes.discovery, 32) || classes.aliases < quint64(classes.records) + count * 72 ||
        classes.discovery < quint64(classes.aliases) + count ||
        promotion.familyOffset != count * 8 || promotion.maskOffset != count * 12 ||
        promotion.flagsOffset != count * 13 || promotion.catalogOffset != ((count * 14 + 3) & ~3) ||
        promotion.bytes.size() < promotion.catalogOffset + 8)
        throw Error("Class menu tables disagree on their count or 4 MB data layout");

    auto result = buildLayout(count, familyTabs);
    result.dataSymbols = {{"g_class_records", classes.records},
                          {"lc_named_class_map", classes.aliases},
                          {"lc_discovery_flags", classes.discovery}};
    return result;
}
} // namespace lordly
