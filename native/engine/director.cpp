#include "engine/director.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtConcurrent>
#include <exception>
#include <mutex>
#include <vector>

namespace lordly {
namespace {
const QJsonObject &catalog() {
    static const QJsonObject value = [] {
        QFile file(":/game/director/grammar.json");
        if (!file.open(QIODevice::ReadOnly))
            throw Error("Missing Director grammar");
        const auto result = QJsonDocument::fromJson(file.readAll()).object();
        if (result.isEmpty())
            throw Error("Invalid Director grammar");
        return result;
    }();
    return value;
}
const QMap<int, QString> &researchedSceneNames() {
    static const auto names = [] {
        QFile file(":/game/director/event-semantics.json");
        if (!file.open(QIODevice::ReadOnly)) throw Error("Missing event descriptions");
        QMap<int, QString> result;
        for (const auto &value : QJsonDocument::fromJson(file.readAll()).object()["names"].toArray()) {
            const auto entry = value.toArray();
            if (entry[0] == "scene" && entry[1] == "global")
                result[entry[2].toInt()] = entry[3].toString();
        }
        // The world-map Report command launches selector 0. A report capture
        // identifies the screen more precisely than the older army-menu label.
        result[0] = "Hugo's Report";
        return result;
    }();
    return names;
}
} // namespace
const QMap<quint32, DirectorOpcode> &Directors::grammar() {
    static const QMap<quint32, DirectorOpcode> result = [] {
        QMap<quint32, DirectorOpcode> rows;
        for (const auto &value : catalog()["rows"].toArray()) {
            const auto row = value.toObject();
            DirectorOpcode entry;
            entry.opcode = quint32(row["opcode"].toInteger());
            entry.words = row["words"].toInt();
            entry.name = row["name"].toString();
            entry.description = row["description"].toString();
            const auto query = row["query"].toString();
            entry.queryWords = query == "Q3" ? 3 : query == "Q4" ? 4 : 0;
            entry.requiredMode = row["mode"].toInt(-1);
            for (const auto &v : row["operands"].toArray())
                entry.operands << v.toString();
            if (entry.words < 1 || entry.words > 32 || entry.operands.size() != entry.words - 1 ||
                rows.contains(entry.opcode))
                throw Error("Invalid Director command width");
            rows.insert(entry.opcode, entry);
        }
        if (rows.size() != 154)
            throw Error("Incomplete Director grammar");
        return rows;
    }();
    return result;
}
const QSet<int> &Directors::reservedSelectors() {
    static const QSet<int> result = [] {
        QSet<int> rows;
        for (const auto value : catalog()["claimedSelectors"].toArray())
            rows.insert(value.toInt());
        return rows;
    }();
    return result;
}
DirectorProgram DirectorProgram::decode(const QByteArray &bytes) {
    if (bytes.isEmpty() || bytes.size() % 4 || bytes.size() > 0x1000000)
        throw Error("Director stream must contain bounded, complete words");
    DirectorProgram result;
    result.source = bytes;
    const auto &grammar = Directors::grammar();
    for (int at = 0; at < bytes.size();) {
        const auto opcode = u32(bytes, at);
        const auto definition = grammar.constFind(opcode);
        if (definition == grammar.end())
            throw Error(QString("Unknown Director opcode %1 at word %2")
                            .arg(opcode, 8, 16, QChar('0'))
                            .arg(at / 4));
        // Continuation programs can terminate without a resource-class trailer.
        const int width = opcode == 0x80000001 && at + 4 == bytes.size() ? 1 : definition->words;
        if (at + width * 4 > bytes.size())
            throw Error("Truncated Director operands");
        DirectorCommand command{at / 4, opcode, {}};
        for (int i = 1; i < width; ++i)
            command.operands << u32(bytes, at + i * 4);
        result.commands << command;
        at += width * 4;
    }
    return result;
}
QByteArray DirectorProgram::encode() const {
    QByteArray result;
    for (const auto &command : commands) {
        const auto at = result.size();
        result.resize(at + 4 + command.operands.size() * 4);
        put32(result, at, command.opcode);
        for (int i = 0; i < command.operands.size(); ++i)
            put32(result, at + 4 + i * 4, command.operands[i]);
    }
    const auto checked = decode(result);
    if (checked.commands.size() != commands.size())
        throw Error("Director edit changed command framing");
    for (int i = 0; i < commands.size(); ++i)
        if (checked.commands[i].opcode != commands[i].opcode ||
            checked.commands[i].operands != commands[i].operands)
            throw Error("Director edit changed operand framing");
    return result;
}
int DirectorProgram::resourceClass() const {
    if (commands.isEmpty())
        return -1;
    const auto &last = commands.last();
    if (last.opcode != 0x80000001 || last.operands.size() != 1 ||
        (last.operands[0] & 0xffffff00u) != 0xff000000u)
        return -1;
    return int(last.operands[0] & 255);
}
Directors Directors::load(const Rom &rom) {
    rom.requireSupported();
    if (rom.revision() != 0)
        throw Error("Director resources currently require US revision 0");
    const auto &bytes = rom.bytes();
    constexpr quint32 table = 0x1f3ca84, base = 0x594280;
    const auto size = u32(bytes, table);
    if (!size || size % 4 || size > 65536 * 4 || quint64(table) + 4 + size > quint64(bytes.size()))
        throw Error("Invalid Director selector directory");
    const auto names = catalog()["names"].toObject();
    const auto selectorNames = catalog()["selectorNames"].toObject();
    // Ensure grammar is initialized once before worker threads read it.
    (void)Directors::grammar();
    Directors result;
    qsizetype retained = 0;
    struct PendingResource {
        quint32 key = 0, entry = 0, stored = 0, decoded = 0;
        int firstSelector = 0;
        DirectorResource resource;
    };
    std::vector<PendingResource> pending;
    QHash<quint32, qsizetype> pendingIndex;
    for (int i = 0; i < int(size / 4); ++i) {
        const auto key = u32(bytes, table + 4 + i * 4);
        result.selectors_ << key;
        if (!key)
            continue;
        if (!pendingIndex.contains(key)) {
            if (key >= 0x10000000 || key % 2)
                throw Error("Invalid Director resource key");
            const quint32 entry = key + base, stored = u32(bytes, entry),
                          decoded = u32(bytes, entry + 4);
            if (stored < 4 || stored > 0x1000000 || !decoded || decoded > 0x1000000 ||
                quint64(entry) + 4 + stored > quint64(bytes.size()) ||
                (retained += decoded) > 128 * 1024 * 1024)
                throw Error("Director resource exceeds its envelope or memory budget");
            pendingIndex.insert(key, qsizetype(pending.size()));
            pending.push_back({key, entry, stored, decoded, i, {}});
        }
        pending[size_t(pendingIndex.value(key))].resource.selectors << i;
    }
    std::exception_ptr workerError;
    std::mutex errorMutex;
    QtConcurrent::blockingMap(pending, [&](PendingResource &item) {
        try {
            item.resource.key = item.key;
            item.resource.envelope = item.entry;
            item.resource.program = DirectorProgram::decode(
                decodeLzssSlice(bytes, qsizetype(item.entry + 8), qsizetype(item.stored - 4),
                                qsizetype(item.decoded)));
            if (item.resource.program.resourceClass() < 0)
                throw Error("Directory-selected Director stream has no terminal resource class");
        } catch (...) {
            std::lock_guard<std::mutex> lock(errorMutex);
            if (!workerError)
                workerError = std::current_exception();
        }
    });
    if (workerError)
        std::rethrow_exception(workerError);
    for (auto &item : pending) {
        const auto name = names[QString::number(item.key)].toObject();
        // A modified stream keeps its selector identity, but not a claimed
        // match to the recorded content. No saved payload is substituted.
        item.resource.name = name["name"].toString(
            selectorNames[QString::number(item.firstSelector)].toString(
                QString("Director %1").arg(item.firstSelector)));
        result.resources_.insert(item.key, std::move(item.resource));
    }
    // These are default names for retail selector identities. Explicit project
    // names and authored scenes take precedence in ScenePrograms::displayName.
    // Keep all distinct names when several selectors share one physical scene.
    const auto &research = researchedSceneNames();
    for (auto &resource : result.resources_) {
        QStringList titles;
        for (int selector : resource.selectors) {
            const auto title = research.value(selector);
            if (!title.isEmpty() && !titles.contains(title)) titles << title;
        }
        if (!titles.isEmpty()) resource.name = titles.join(" / ");
    }
    constexpr quint32 continuationTable = base + 0x0189099e;
    const auto continuationSize = u32(bytes, continuationTable);
    if (!continuationSize || continuationSize % 4 || continuationSize > 254 * 4 ||
        quint64(continuationTable) + 4 + continuationSize > quint64(bytes.size()))
        throw Error("Invalid Director continuation directory");
    std::vector<PendingResource> pendingCont;
    QHash<quint32, qsizetype> pendingContIndex;
    for (int i = 0; i < int(continuationSize / 4); ++i) {
        const auto key = u32(bytes, continuationTable + 4 + i * 4);
        result.continuationSelectors_ << key;
        if (!key)
            continue;
        if (!pendingContIndex.contains(key)) {
            if (key >= 0x10000000 || key % 2)
                throw Error("Invalid continuation resource key");
            const auto at = base + key, stored = u32(bytes, at), decoded = u32(bytes, at + 4);
            if (stored < 4 || stored > 0x1000000 || !decoded || decoded > 0x1000000 ||
                quint64(at) + 4 + stored > quint64(bytes.size()) ||
                (retained += decoded) > 128 * 1024 * 1024)
                throw Error("Continuation exceeds its resource envelope or memory budget");
            pendingContIndex.insert(key, qsizetype(pendingCont.size()));
            pendingCont.push_back({key, at, stored, decoded, i, {}});
        }
        pendingCont[size_t(pendingContIndex.value(key))].resource.selectors << i;
    }
    QtConcurrent::blockingMap(pendingCont, [&](PendingResource &item) {
        try {
            item.resource.key = item.key;
            item.resource.envelope = item.entry;
            item.resource.name = QString("Continuation %1").arg(item.firstSelector);
            item.resource.program = DirectorProgram::decode(
                decodeLzssSlice(bytes, qsizetype(item.entry + 8), qsizetype(item.stored - 4),
                                qsizetype(item.decoded)));
            if (item.resource.program.commands.last().opcode != 0x80000001)
                throw Error("Continuation lacks a terminal command");
        } catch (...) {
            std::lock_guard<std::mutex> lock(errorMutex);
            if (!workerError)
                workerError = std::current_exception();
        }
    });
    if (workerError)
        std::rethrow_exception(workerError);
    for (auto &item : pendingCont)
        result.continuations_.insert(item.key, std::move(item.resource));
    return result;
}
} // namespace lordly
