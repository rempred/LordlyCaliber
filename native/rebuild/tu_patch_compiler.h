#pragma once
#include <QByteArray>
#include <QJsonArray>
#include <QMap>
#include <QStringList>
#include <QString>
#include <QtTypes>
#include <functional>
#include <optional>
#include <variant>

namespace lordly {
// Both forms select one authenticated physical member and its TU bindings.
QByteArray battlePatch(quint32 start);
QMap<QString, QByteArray> gameHeaders(const QStringList &names);
QByteArray acceptedTuHeadersDigest(const QString &tuIncludes);

struct VerifiedTuMember {
    QJsonArray tables;
    QString symbol;
    quint32 address = 0, size = 0;
    QMap<QString, quint32> bindings;
    quint32 start = 0;
    QByteArray digest;
};
VerifiedTuMember verifiedTuMember(const QString &symbol);

struct TuPatch {
    std::variant<QString, quint32> owner; // Canonical symbol or ROM start.
    struct Allocation {
        quint32 address;
        quint32 capacity;
    };
    // Without an allocation the patch replaces exactly the named retail member.
    std::optional<Allocation> expansion;
    QMap<QString, quint32> entries; // Named exports from a separately compiled module.
    QMap<QString, QByteArray> headers;
    QMap<QString, quint32> data; // Relocated data or additional named RAM objects.
    bool verifyTables = false;
    bool inlineTables = false;
    // Rebuild switch targets within the member's authenticated table allocation.
    bool rebuildTables = false;
    // Apply an allocation map to authenticated TU imports before linking.
    std::function<quint32(quint32)> relocate;
    QMap<QString, quint32> romData; // Cartridge offsets for linked DMA sources.
};
} // namespace lordly
