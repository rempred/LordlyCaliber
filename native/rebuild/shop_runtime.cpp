#include "rebuild/shop_runtime.h"
#include "engine/shop_runtime.h"

namespace lordly {
QByteArray rebuildShops(const Rom &rom, const Shops &shops, const Compiler &compiler,
                        const QString &directory) {
    const auto prior = ShopPlacement::read(rom);
    if (!prior) {
        if (rom.bytes().mid(ShopPlacement::descriptorOffset, ShopPlacement::descriptorSize) !=
            QByteArray(ShopPlacement::descriptorSize, char(-1)))
            throw Error("Shop descriptor allocation is occupied by another patch");
    }
    const auto offset = prior && shops.size() <= prior->count ? prior->offset : quint32((rom.bytes().size() + 15) & ~qsizetype(15));
    if (offset < 0x2800000 || quint64(offset) + (ShopPlacement::rowSize * shops.size()) > 0x4000000)
        throw Error("Shop data exceeds the cartridge address range");
    QByteArray rows((ShopPlacement::rowSize * shops.size()), 0);
    for (int id = 0; id < shops.size(); ++id) {
        auto at = id * ShopPlacement::rowSize;
        // Preserve the original consumer order: consumables, then equipment.
        for (auto item : shops.stock(id).consumables) {
            put16(rows, at, item);
            at += 2;
        }
        for (auto item : shops.stock(id).equipment) {
            put16(rows, at, item | 0x8000);
            at += 2;
        }
    }
    const auto data = compiler.compileData(rows, directory, "shop_rows");
    if (data != rows)
        throw Error("Compiled shop rows disagree with the authored inventory");
    auto image = rom.bytes();
    if (quint64(image.size()) < quint64(offset) + data.size())
        image.append(QByteArray(offset + data.size() - image.size(), char(-1)));
    image.replace(offset, data.size(), data);
    QByteArray descriptor(ShopPlacement::descriptorSize, 0);
    descriptor.replace(0, 8, "LC05SHOP");
    put32(descriptor, 8, 6); // Wave A: all 5 shop TUs linked natively in slab:scenario-loader-001977e0
    put32(descriptor, 12, offset);
    put32(descriptor, 16, (ShopPlacement::rowSize * shops.size()));
    put32(descriptor, 20, shops.size());
    put32(descriptor, 24, ShopPlacement::rowSize);
    put32(descriptor, 28, crc32(data));
    put32(descriptor, 32, 0);
    put32(descriptor, 60, crc32(descriptor.first(60)));
    image.replace(ShopPlacement::descriptorOffset, descriptor.size(), descriptor);
    if (!ShopPlacement::read(Rom::fromBytes(image)))
        throw Error("Shop rebuild readback failed");
    return image;
}
} // namespace lordly
