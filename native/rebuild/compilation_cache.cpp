#include "rebuild/compilation_cache.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <QStandardPaths>
#include <atomic>
#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <cstdio>
#endif

namespace lordly {
namespace {
// Separate compiler instances can share the same on-disk cache.
QMutex cacheMutex;
QSet<QString> initialTrimmedDirs;
std::atomic<quint64> tempWriteSeq{0};
constexpr qint64 entryLimit = 64 * 1024 * 1024;
constexpr qint64 cacheLimit = 1024LL * 1024 * 1024;
constexpr qint64 trimBatchBytes = 64LL * 1024 * 1024;
// Keep "LCCACHE2" as the filename key-derivation prefix so all existing on-disk
// rom-compiler-v2 entries stay warm while new entries serialize in binary "LCCACHE3".
const QByteArray keyMagic = "LCCACHE2";
const QByteArray magicV2 = "LCCACHE2";
const QByteArray magicV3 = "LCCACHE3";

QByteArray digest(const QByteArray &bytes) {
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
}
void appendBe32(QByteArray &out, quint32 v) {
    out.append(char((v >> 24) & 0xFFU));
    out.append(char((v >> 16) & 0xFFU));
    out.append(char((v >> 8) & 0xFFU));
    out.append(char(v & 0xFFU));
}
bool readBe32(const QByteArray &in, qsizetype &pos, quint32 &out) {
    if (pos + 4 > in.size()) return false;
    const auto *p = reinterpret_cast<const unsigned char *>(in.constData() + pos);
    out = (quint32(p[0]) << 24) | (quint32(p[1]) << 16) | (quint32(p[2]) << 8) | quint32(p[3]);
    pos += 4;
    return true;
}
bool replaceFileAtomicNoFsync(const QString &tmpPath, const QString &dstPath) {
#ifdef Q_OS_WIN
    const std::wstring wTmp = tmpPath.toStdWString();
    const std::wstring wDst = dstPath.toStdWString();
    return MoveFileExW(wTmp.c_str(), wDst.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return std::rename(QFile::encodeName(tmpPath).constData(),
                       QFile::encodeName(dstPath).constData()) == 0;
#endif
}
} // namespace

CompilationCache::CompilationCache(const CompilationCache &other) { *this = other; }
CompilationCache &CompilationCache::operator=(const CompilationCache &other) {
    QMutexLocker lock(&cacheMutex);
    directory_ = other.directory_;
    toolchain_ = other.toolchain_;
    hits_ = other.hits();
    misses_ = other.misses();
    written_ = other.written_;
    return *this;
}
void CompilationCache::enable(const QByteArray &authenticatedToolchain) {
    QMutexLocker lock(&cacheMutex);
    directory_.clear();
    toolchain_.clear();
    if (qEnvironmentVariableIntValue("LORDLY_DISABLE_COMPILER_CACHE") != 0) return;
    auto root = qEnvironmentVariable("LORDLY_COMPILER_CACHE_DIR");
    if (root.isEmpty()) {
        const auto base = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
        if (base.isEmpty()) return;
        root = QDir(base).filePath("LordlyCaliber/rom-compiler-v2");
    }
    if (!QDir().mkpath(root)) return;
    directory_ = QDir(root).absolutePath();
    toolchain_ = authenticatedToolchain;
    if (!initialTrimmedDirs.contains(directory_)) {
        initialTrimmedDirs.insert(directory_);
        trim();
    }
}
QByteArray CompilationCache::key(const QByteArray &input, const QByteArray &recipe) const {
    QString dir;
    QByteArray tc;
    {
        QMutexLocker lock(&cacheMutex);
        dir = directory_;
        tc = toolchain_;
    }
    if (dir.isEmpty()) return {};
    return digest(keyMagic + digest(tc) + digest(input) + digest(recipe));
}
QMap<QString, QByteArray> CompilationCache::load(const QByteArray &key,
                                               const QStringList &files) const {
    QString dir;
    {
        QMutexLocker lock(&cacheMutex);
        dir = directory_;
    }
    ++misses_;
    if (key.isEmpty() || dir.isEmpty()) return {};
    const QString path = QDir(dir).filePath(QString::fromLatin1(key) + ".cache");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > entryLimit || file.size() < 136) return {};
    const auto bytes = file.readAll();
    if (bytes.size() != file.size() || bytes.size() < 136) return {};
    const auto hdrMagic = bytes.first(8);
    if (hdrMagic != magicV3 && hdrMagic != magicV2) return {};
    const auto body = bytes.sliced(136);
    if (bytes.mid(8, 64) != key || bytes.mid(72, 64) != digest(body)) return {};

    QMap<QString, QByteArray> result;
    if (hdrMagic == magicV3) {
        qsizetype pos = 0;
        quint32 count = 0;
        if (!readBe32(body, pos, count) || int(count) != files.size()) return {};
        QMap<QString, QByteArray> parsed;
        for (quint32 i = 0; i < count; ++i) {
            quint32 nameLen = 0, dataLen = 0;
            if (!readBe32(body, pos, nameLen) || pos + qsizetype(nameLen) > body.size()) return {};
            const QString name = QString::fromUtf8(body.constData() + pos, qsizetype(nameLen));
            pos += qsizetype(nameLen);
            if (!readBe32(body, pos, dataLen) || pos + qsizetype(dataLen) > body.size()) return {};
            parsed.insert(name, body.mid(pos, qsizetype(dataLen)));
            pos += qsizetype(dataLen);
        }
        if (pos != body.size() || parsed.size() != files.size()) return {};
        for (const auto &name : files) {
            auto it = parsed.constFind(name);
            if (it == parsed.cend()) return {};
            result.insert(name, it.value());
        }
    } else {
        QJsonParseError error;
        const auto document = QJsonDocument::fromJson(body, &error);
        if (error.error != QJsonParseError::NoError || !document.isObject()) return {};
        const auto object = document.object();
        if (object.size() != files.size()) return {};
        for (const auto &name : files) {
            if (!object.value(name).isString()) return {};
            const auto decoded = QByteArray::fromBase64Encoding(
                object[name].toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
            if (!decoded) return {};
            result[name] = decoded.decoded;
        }
    }
    // LRU maintenance is best effort; avoid NTFS metadata write storms on warm hits.
    const auto now = QDateTime::currentDateTimeUtc();
    const auto mtime = QFileInfo(file).lastModified();
    if (!mtime.isValid() || mtime.secsTo(now) > 3600) {
        file.setFileTime(now, QFileDevice::FileModificationTime);
    }
    --misses_;
    ++hits_;
    return result;
}
void CompilationCache::store(const QByteArray &key, const QMap<QString, QByteArray> &files) const {
    QString dir;
    {
        QMutexLocker lock(&cacheMutex);
        dir = directory_;
    }
    if (key.isEmpty() || dir.isEmpty()) return;

    qsizetype bodySize = 4;
    for (auto it = files.cbegin(); it != files.cend(); ++it)
        bodySize += 8 + it.key().toUtf8().size() + it.value().size();
    if (136 + bodySize > entryLimit) return;

    QByteArray body;
    body.reserve(bodySize);
    appendBe32(body, quint32(files.size()));
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        const QByteArray nameUtf8 = it.key().toUtf8();
        appendBe32(body, quint32(nameUtf8.size()));
        body.append(nameUtf8);
        appendBe32(body, quint32(it.value().size()));
        body.append(it.value());
    }
    QByteArray bytes;
    bytes.reserve(136 + body.size());
    bytes.append(magicV3);
    bytes.append(key);
    bytes.append(digest(body));
    bytes.append(body);
    if (bytes.size() > entryLimit) return;

    const QString dstPath = QDir(dir).filePath(QString::fromLatin1(key) + ".cache");
    const QString tmpPath =
        QDir(dir).filePath(QString::fromLatin1(key) + "." +
                           QString::number(QCoreApplication::applicationPid()) + "." +
                           QString::number(tempWriteSeq.fetch_add(1, std::memory_order_relaxed)) +
                           ".tmp");
    {
        QFile tmp(tmpPath);
        if (!tmp.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
            tmp.write(bytes) != bytes.size() || !tmp.flush()) {
            tmp.close();
            QFile::remove(tmpPath);
            return;
        }
        tmp.close();
    }
    if (!replaceFileAtomicNoFsync(tmpPath, dstPath)) {
        QFile::remove(tmpPath);
        return;
    }
    QMutexLocker lock(&cacheMutex);
    written_ += bytes.size();
    if (written_ >= trimBatchBytes) {
        trim();
        written_ = 0;
    }
}
void CompilationCache::trim() const {
    const auto entries = QDir(directory_).entryInfoList({"*.cache"}, QDir::Files, QDir::Time);
    qint64 total = 0;
    for (const auto &entry : entries) {
        total += entry.size();
        if (total > cacheLimit) QFile::remove(entry.absoluteFilePath());
    }
}
} // namespace lordly
