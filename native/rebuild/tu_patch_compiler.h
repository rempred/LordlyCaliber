#pragma once
#include <QMap>
#include <QString>
#include <QtTypes>
#include <optional>
#include <variant>

namespace lordly {
// Both forms select one authenticated physical member and its TU bindings.
struct TuPatch {
    std::variant<QString, quint32> owner; // Canonical symbol or ROM start.
    struct Allocation {
        quint32 address;
        quint32 capacity;
    };
    // Without an allocation the patch replaces exactly the named retail member.
    std::optional<Allocation> expansion;
    QMap<QString, quint32> entries; // Named exports from a separately compiled module.
};
} // namespace lordly
