#pragma once
#include "engine/rom.h"
#include <QByteArray>
#include <QMap>
#include <QString>
#include <optional>

namespace lordly {

struct UserExtensionPlacement {
    static constexpr int descriptorOffset = 0x27c5b00, descriptorSize = 96;
    static constexpr quint32 ramBase = 0x80500000U;
    static constexpr quint32 ramEnd = 0x807e0000U;
    static constexpr quint32 ramCapacity = ramEnd - ramBase;

    quint32 romOffset = 0;
    quint32 ramAddress = ramBase;
    quint32 loadBytes = 0;
    quint32 bssBytes = 0;
    quint32 moduleCount = 0;
    QByteArray payload;

    quint32 totalRamBytes() const { return loadBytes + bssBytes; }

    static std::optional<UserExtensionPlacement> read(const Rom &rom);
    static QByteArray remove(const Rom &rom);
    QByteArray descriptor() const;
};

} // namespace lordly
