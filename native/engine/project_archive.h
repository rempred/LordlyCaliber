#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QString>

namespace lordly {

// Standard PKZIP 2.0 archive reader/writer backed by Qt6::ZlibPrivate.
// Entries are stored deterministically (sorted, neutral DOS timestamp) with
// CRC-32 verification and strict path/size bounds on read.
QByteArray writeZipArchive(const QMap<QString, QByteArray> &entries);
QMap<QString, QByteArray> readZipArchive(const QByteArray &bytes,
                                         qint64 maxTotalUncompressed = 512LL * 1024 * 1024);

// Pack a Project manifest into a standard ZIP archive containing project.json
// plus deduplicated binary files under media/<category>/<sha256>.<ext>.
QByteArray packProjectArchive(QJsonObject manifest);

// Unpack a ZIP .lcproject archive and rehydrate {"$media": "media/..."} links
// back into canonical Base64 strings for domain deserializers.
QJsonObject unpackProjectArchive(const QByteArray &zipBytes,
                                 qint64 maxTotalUncompressed = 512LL * 1024 * 1024);

bool isZipArchiveBytes(const QByteArray &bytes);

} // namespace lordly
