#include "app/agent_common.h"
#include "engine/project.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace lordly {
QByteArray agentFileBytes(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read " + path);
    return f.readAll();
}

QString agentPackageFile(const QDir &root, const QString &name) {
    if (!name.startsWith("game/") && !name.startsWith("reference/"))
        throw Error("Select a path returned by files");
    QString mapped = name;
    if (name.startsWith("reference/") && !QFileInfo::exists(root.filePath("reference")) &&
        QFileInfo::exists(root.filePath("docs")))
        mapped = "docs/" + name.mid(10);
    auto absolute = QFileInfo(root.filePath(mapped)).canonicalFilePath();
    if (absolute.isEmpty() || !absolute.startsWith(root.canonicalPath() + '/', Qt::CaseInsensitive))
        throw Error("Missing package file: " + name);
    return absolute;
}

std::optional<qint64> agentParseInt(const QJsonValue &v) {
    if (v.isDouble()) {
        const double d = v.toDouble();
        if (std::isfinite(d) && std::floor(d) == d && d >= -2147483648.0 && d <= 4294967295.0)
            return v.toInteger();
    } else if (v.isString()) {
        const QString s = v.toString().trimmed();
        const bool negative = s.startsWith('-');
        const auto digits = negative ? s.mid(1) : s;
        bool ok = false;
        const auto n =
            digits.toULongLong(&ok, digits.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
        if (ok && n <= (negative ? 2147483648ULL : 4294967295ULL))
            return negative ? -qint64(n) : qint64(n);
    }
    return std::nullopt;
}

std::optional<quint32> agentBindingAddress(const QJsonValue &value) {
    const auto address = agentParseInt(value);
    if (!address || *address < 0x80000000LL || *address >= 0x80800000LL)
        return std::nullopt;
    return quint32(*address);
}

qint64 agentInt(const QJsonValue &v, const QString &key) {
    if (const auto n = agentParseInt(v))
        return *n;
    throw Error("Invalid integer for " + key);
}

quint32 agentUInt32(const QJsonValue &value, const QString &key) {
    const qint64 n = agentInt(value, key);
    if (n < 0)
        throw Error(key + " must be a uint32 number or decimal/0x string");
    return quint32(n);
}

bool agentOptBool(const QJsonObject &object, const QString &key, bool fallback) {
    const auto value = object.value(key);
    if (value.isUndefined())
        return fallback;
    if (!value.isBool())
        throw Error(key + " must be a boolean");
    return value.toBool();
}

int agentBoundedInt(const QJsonValue &v, const QString &key, int low, int high) {
    const qint64 n = agentInt(v, key);
    if (n < qint64(low) || n > qint64(high))
        throw Error(QString("%1 out of range (%2..%3): %4").arg(key).arg(low).arg(high).arg(n));
    return int(n);
}

QString agentReqStr(const QJsonObject &o, const QString &key) {
    if (!o[key].isString() || o[key].toString().isEmpty())
        throw Error("Expected nonempty string for " + key);
    return o[key].toString();
}

QJsonObject agentBinaryJson(const QByteArray &bytes) {
    return {{"size", bytes.size()},
            {"sha256", QString::fromLatin1(sha256(bytes))},
            {"base64", QString::fromLatin1(bytes.toBase64())}};
}

QString agentPathKey(const QString &path) {
    if (path.isEmpty())
        return {};
    const QFileInfo file(path);
    auto key = file.canonicalFilePath();
    if (key.isEmpty()) {
        const auto parent = file.absoluteDir().canonicalPath();
        key = parent.isEmpty() ? file.absoluteFilePath() : QDir(parent).filePath(file.fileName());
    }
    key = QDir::cleanPath(key);
#ifdef Q_OS_WIN
    key = key.toCaseFolded();
#endif
    return key;
}

void checkAgentDestination(const QString &path, const QStringList &inputs) {
    const auto key = agentPathKey(path);
    for (const auto &input : inputs)
        if (!input.isEmpty() && key == agentPathKey(input))
            throw Error("Choose a file destination separate from protected inputs: " + path);
}

AgentStagedWrites::AgentStagedWrites(QStringList inputs) : inputs_(std::move(inputs)) {}

QByteArray AgentStagedWrites::read(const QString &path) const {
    const auto it = pending_.constFind(agentPathKey(path));
    if (it != pending_.cend())
        return it->second;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read file " + path + ": " + f.errorString());
    return f.readAll();
}

QString AgentStagedWrites::stage(const QString &path, const QByteArray &bytes) {
    checkAgentDestination(path, inputs_);
    const auto key = agentPathKey(path);
    if (pending_.contains(key))
        throw Error("Duplicate command output: " + path);
    const auto absolute = QFileInfo(path).absoluteFilePath();
    pending_.insert(key, {absolute, bytes});
    return absolute;
}

void AgentStagedWrites::commit() {
    // Prepare every temporary file before publishing any destination.
    std::vector<std::unique_ptr<QSaveFile>> writes;
    for (const auto &[path, bytes] : std::as_const(pending_)) {
        checkAgentDestination(path, inputs_);
        if (!QDir().mkpath(QFileInfo(path).absolutePath()))
            throw Error("Cannot create output directory for " + path);
        auto &file = writes.emplace_back(std::make_unique<QSaveFile>(path));
        if (!file->open(QIODevice::WriteOnly) || file->write(bytes) != bytes.size() ||
            !file->flush())
            throw Error("Cannot save " + path + ": " + file->errorString());
    }
    for (auto &file : writes)
        if (!file->commit())
            throw Error("Cannot save " + file->fileName() + ": " + file->errorString());
}

QJsonObject AgentStagedWrites::png(const QImage &image, const QString &savePath) {
    QByteArray bytes;
    QBuffer out(&bytes);
    out.open(QIODevice::WriteOnly);
    if (image.isNull() || !image.save(&out, "PNG"))
        throw Error("Cannot encode PNG image");
    auto obj = agentBinaryJson(bytes);
    obj["mime"] = "image/png";
    obj["width"] = image.width();
    obj["height"] = image.height();
    if (!savePath.isEmpty())
        obj["file"] = stage(savePath, bytes);
    return obj;
}

QJsonObject agentPngJson(const QImage &image) {
    return AgentStagedWrites({}).png(image, {});
}

QImage AgentStagedWrites::loadPng(const QJsonObject &o) const {
    QImage img;
    if (o.contains("file") && !o["file"].toString().isEmpty()) {
        const QString path = o["file"].toString();
        if (!img.loadFromData(read(path)))
            throw Error("Cannot read image file: " + path);
        return img;
    }
    if (o.contains("base64") && !o["base64"].toString().isEmpty()) {
        const auto bytes = QByteArray::fromBase64(o["base64"].toString().toLatin1(),
                                                  QByteArray::AbortOnBase64DecodingErrors);
        if (bytes.isEmpty() || !img.loadFromData(bytes))
            throw Error("Cannot decode base64 image");
        return img;
    }
    throw Error("Supply file (PNG path) or base64 image data");
}

void agentRequireRev0(const Project &p, const QString &op) {
    if (p.runtimeRom().revision() != 0)
        throw Error(op + " requires a US Rev 0 ROM");
}

QString agentToolchainDirectory(const QString &requested) {
    if (!requested.isEmpty())
        return requested;
    const QDir appDir(QCoreApplication::applicationDirPath());
    const auto bundled = appDir.filePath("n64-toolchain");
    if (QFileInfo::exists(bundled))
        return bundled;
    if (!qEnvironmentVariableIsEmpty("LORDLY_N64_TOOLCHAIN"))
        return qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
    for (const char *rel : {"../.local/n64-toolchain", "../../.local/n64-toolchain"}) {
        const QFileInfo candidate(appDir.filePath(rel));
        if (candidate.exists())
            return candidate.absoluteFilePath();
    }
    return bundled;
}

namespace {
QVector<AgentOwnedSpan> collectOwnedSpans() {
    QVector<AgentOwnedSpan> out;
    auto loadRes = [&](const QString &resPath, const QString &kindLabel) {
        QFile f(resPath);
        if (!f.open(QIODevice::ReadOnly))
            return;
        const auto doc = QJsonDocument::fromJson(f.readAll()).object();
        for (const auto &sv : doc["spans"].toArray()) {
            const auto sp = sv.toObject();
            const qint64 s = sp["start"].toInteger();
            out.append({s, s + sp["size"].toInteger(), kindLabel, {}, sp["name"].toString()});
        }
        for (const auto &cv : doc["claims"].toArray()) {
            const auto cl = cv.toObject();
            out.append({cl["start"].toInteger(), cl["end"].toInteger(), kindLabel,
                        cl["group"].toString(), cl["name"].toString()});
        }
    };
    loadRes(":/game/scenarios/world-owners.json", "authenticatedReader");
    loadRes(":/game/scenarios/resource-owners.json", "authenticatedReader");
    loadRes(":/generated/export-owners.json", "exportOwner");
    return out;
}

} // namespace

const QVector<AgentOwnedSpan> &agentOwnedSpans() {
    static const auto spans = collectOwnedSpans();
    return spans;
}

QJsonArray agentProtectedConflicts(qint64 offset, qint64 capacity) {
    QJsonArray conflicts;
    for (const auto &span : agentOwnedSpans()) {
        if (offset >= span.end || span.start >= offset + capacity)
            continue;
        QJsonObject conflict{{"kind", span.kind},
                             {"name", span.name},
                             {"start", span.start},
                             {"end", span.end},
                             {"startHex", QString("0x%1").arg(span.start, 0, 16)},
                             {"endHex", QString("0x%1").arg(span.end, 0, 16)}};
        if (!span.group.isNull())
            conflict["group"] = span.group;
        conflicts.append(conflict);
    }
    return conflicts;
}
} // namespace lordly
