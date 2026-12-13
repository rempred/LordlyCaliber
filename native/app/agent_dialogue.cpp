#include "app/agent_dialogue.h"
#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"
#include "engine/scene_actions.h"

namespace lordly {
Dialogues::Table parseDialogueTable(const QJsonObject &o) {
    const QString t = o.contains("table") ? o["table"].toString() : "primary";
    if (t == "primary")
        return Dialogues::Table::Primary;
    if (t == "alternate")
        return Dialogues::Table::Alternate;
    throw Error("dialogue table must be primary or alternate");
}

namespace {
QString formatDialogueSource(const QByteArray &bytes) {
    QString result;
    result.reserve(bytes.size());
    for (const auto byte : bytes) {
        const auto value = quint8(byte);
        if (value == 92)
            result += QStringLiteral("\\\\");
        else if (value >= 32 && value <= 126)
            result += QChar(value);
        else
            result += QStringLiteral("\\x") + QString("%1").arg(value, 2, 16, QChar('0'));
    }
    return result;
}

QByteArray parseDialogueSource(const QString &text) {
    QByteArray result;
    result.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        const auto value = text[i].unicode();
        if (value < 32 || value > 126)
            throw Error("Use @n for a game line break, or \\xNN for non-ASCII dialogue bytes.");
        if (value != 92) {
            result += char(value);
            continue;
        }
        if (++i < text.size() && text[i] == QChar(92)) {
            result += char(92);
            continue;
        }
        bool valid = false;
        const auto hex = text.mid(i + 1, 2);
        const auto byte = hex.toUInt(&valid, 16);
        if (i >= text.size() || text[i] != 'x' || hex.size() != 2 || !valid ||
            QString("%1").arg(byte, 2, 16, QChar('0')) != hex.toLower())
            throw Error("Complete the byte escape as \\x followed by two hexadecimal digits.");
        result += char(byte);
        i += 2;
    }
    return result;
}
} // namespace

bool hasDialoguePayload(const QJsonObject &obj) {
    return obj.contains("source") || obj.contains("rawHex") || obj.contains("option1") ||
           obj.contains("option2") || obj.contains("speaker") || obj.contains("text");
}

QByteArray encodeDialoguePayload(const QJsonObject &obj, const Dialogues &dlg, Dialogues::Table tbl,
                                 int arc, int existingEntry) {
    const int modes = int(obj.contains("source")) + int(obj.contains("rawHex")) +
                      int(obj.contains("option1") || obj.contains("option2")) +
                      int(obj.contains("speaker") || obj.contains("text"));
    if (modes > 1)
        throw Error("Choose one dialogue format: source, rawHex, choices or spoken text");
    if (obj.contains("source"))
        return parseDialogueSource(agentReqStr(obj, "source"));
    if (obj.contains("rawHex")) {
        const QString hexStr = agentReqStr(obj, "rawHex").trimmed();
        if ((hexStr.size() % 2) != 0)
            throw Error("rawHex must have an even number of hexadecimal digits");
        const QByteArray raw = QByteArray::fromHex(hexStr.toLatin1());
        if (raw.size() != hexStr.size() / 2)
            throw Error("rawHex contains non-hexadecimal characters");
        return raw;
    }
    if (obj.contains("option1") || obj.contains("option2"))
        return SceneActions::choiceText(agentReqStr(obj, "option1"), agentReqStr(obj, "option2"));

    QString speaker = obj["speaker"].toString();
    if (!obj.contains("speaker") && existingEntry >= 0) {
        if (const auto cur = Dialogues::spokenFields(dlg.entry(tbl, arc, existingEntry)))
            speaker = cur->first;
    }
    if (speaker.trimmed().isEmpty()) {
        throw Error(existingEntry >= 0
                        ? "dialogue.set requires a speaker (1 to 28 characters) when editing plain "
                          "text on an entry without an existing speaker header (or pass source for "
                          "Serifu control tags / option1+option2 for a 2-way choice)"
                        : "dialogue.set append requires speaker + text, option1 + option2, source, "
                          "or rawHex");
    }
    return Dialogues::spokenText(speaker, agentReqStr(obj, "text"));
}

namespace {
QJsonObject serializeDialogueEntry(const Dialogues &dlg, Dialogues::Table tbl, int archive,
                                   int index) {
    const auto raw = dlg.entry(tbl, archive, index);
    const auto spoken = Dialogues::spokenFields(raw);
    const auto choice = SceneActions::choiceOptions(raw);
    QJsonObject row{{"index", index},
                    {"edited", dlg.entryEdited(tbl, archive, index)},
                    {"structured", spoken.has_value()},
                    {"isChoice", choice.has_value()},
                    {"source", formatDialogueSource(raw)},
                    {"rawHex", QString::fromLatin1(raw.toHex())}};
    if (spoken) {
        row["speaker"] = spoken->first;
        row["text"] = spoken->second;
    }
    if (choice) {
        row["option1"] = choice->first;
        row["option2"] = choice->second;
    }
    return row;
}

QJsonValue dialogue(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const QString op = o["op"].toString();
    if (op == "dialogues") {
        agentRequireRev0(p, op);
        p.loadDialogues();
        const auto &dlg = *p.dialogues();
        const auto tbl = parseDialogueTable(o);
        const QString query = o["query"].toString().trimmed();
        const bool modifiedOnly = o["modifiedOnly"].toBool(false);
        const auto keys = DialogueArchive::directory(p.runtimeRom(), tbl);
        QJsonArray rows;
        for (int arc = 0; arc < keys.size(); ++arc) {
            if (!keys[arc])
                continue;
            const int count = dlg.entryCount(tbl, arc);
            int editedCount = 0;
            QJsonArray matches;
            for (int i = 0; i < count; ++i) {
                const bool isEd = dlg.entryEdited(tbl, arc, i);
                if (isEd)
                    ++editedCount;
                if (!query.isEmpty()) {
                    const auto raw = dlg.entry(tbl, arc, i);
                    const auto spoken = Dialogues::spokenFields(raw);
                    const auto choice = SceneActions::choiceOptions(raw);
                    const QString src = formatDialogueSource(raw);
                    const bool hit =
                        (spoken && (spoken->first.contains(query, Qt::CaseInsensitive) ||
                                    spoken->second.contains(query, Qt::CaseInsensitive))) ||
                        (choice && (choice->first.contains(query, Qt::CaseInsensitive) ||
                                    choice->second.contains(query, Qt::CaseInsensitive))) ||
                        src.contains(query, Qt::CaseInsensitive);
                    if (hit && matches.size() < 25) {
                        QJsonObject m{{"entry", i}, {"source", src}};
                        if (spoken) {
                            m["speaker"] = spoken->first;
                            m["text"] = spoken->second;
                        }
                        if (choice) {
                            m["option1"] = choice->first;
                            m["option2"] = choice->second;
                        }
                        matches.append(m);
                    }
                }
            }
            if (modifiedOnly && editedCount == 0)
                continue;
            if (!query.isEmpty() && matches.isEmpty())
                continue;
            QJsonObject item{{"archive", arc},
                             {"name", dlg.original(tbl, arc).name()},
                             {"entryCount", count},
                             {"editedCount", editedCount}};
            if (!query.isEmpty())
                item["matches"] = matches;
            rows.append(item);
        }
        return rows;
    }

    if (op == "dialogue") {
        agentRequireRev0(p, op);
        p.loadDialogues();
        const auto &dlg = *p.dialogues();
        const auto tbl = parseDialogueTable(o);
        const auto keys = DialogueArchive::directory(p.runtimeRom(), tbl);
        const int arc = agentBoundedInt(o["archive"], "archive", 0, int(keys.size()) - 1);
        if (!keys[arc])
            throw Error(QString("Dialogue archive %1 has no resource in this table").arg(arc));
        const int count = dlg.entryCount(tbl, arc);
        if (o.contains("entry")) {
            const int idx = agentBoundedInt(o["entry"], "entry", 0, count - 1);
            return serializeDialogueEntry(dlg, tbl, arc, idx);
        }
        QJsonArray entries;
        for (int i = 0; i < count; ++i)
            entries.append(serializeDialogueEntry(dlg, tbl, arc, i));
        return QJsonObject{{"archive", arc},
                           {"table", tbl == Dialogues::Table::Primary ? "primary" : "alternate"},
                           {"name", dlg.original(tbl, arc).name()},
                           {"entryCount", count},
                           {"entries", entries}};
    }

    if (op == "dialogue.set") {
        if (int(o.contains("restoreEntry")) + int(o.contains("append")) +
                int(o.contains("entry") || hasDialoguePayload(o)) !=
            1)
            throw Error(
                "dialogue.set requires exactly one mode: restoreEntry, append or replace an entry");
        agentRequireRev0(p, op);
        p.loadDialogues();
        auto dlg = *p.dialogues();
        const auto tbl = parseDialogueTable(o);
        const auto keys = DialogueArchive::directory(p.runtimeRom(), tbl);
        const int arc = agentBoundedInt(o["archive"], "archive", 0, int(keys.size()) - 1);
        if (!keys[arc])
            throw Error(QString("Dialogue archive %1 has no resource in this table").arg(arc));
        int resultEntry = -1;
        if (o.contains("restoreEntry")) {
            resultEntry =
                agentBoundedInt(o["restoreEntry"], "restoreEntry", 0, dlg.entryCount(tbl, arc) - 1);
            dlg.restoreEntry(tbl, arc, resultEntry);
        } else if (o.contains("append")) {
            if (!o["append"].isObject())
                throw Error("dialogue.set append must be an object");
            const QByteArray encoded =
                encodeDialoguePayload(o["append"].toObject(), dlg, tbl, arc, -1);
            resultEntry = dlg.appendEntry(tbl, arc, encoded);
        } else {
            resultEntry = agentBoundedInt(o["entry"], "entry", 0, dlg.entryCount(tbl, arc) - 1);
            const QByteArray encoded = encodeDialoguePayload(o, dlg, tbl, arc, resultEntry);
            dlg.setEntry(tbl, arc, resultEntry, encoded);
        }
        p.setDialogues(dlg.json());
        edited = true;
        return serializeDialogueEntry(*p.dialogues(), tbl, arc, resultEntry);
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerDialogueOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add(
        "dialogues", dialogue, readOnly, arrayPage,
        "list or search spoken dialogue archives across retail and edited messages",
        {{"table", options({"primary", "alternate"})},
         {"query", text()},
         {"modifiedOnly", type("boolean")}},
        {}, list(object()), {{"query", "I challenge you"}},
        "Searches or lists active dialogue archives across retail ROM and edited entries (matches "
        "spoken text, 2-option choices, and raw Serifu control tags).");
    registry.add(
        "dialogue", dialogue, readOnly, noPage,
        "read decoded speaker and spoken text entries in a dialogue archive",
        {{"archive", intOrHex()},
         {"table", options({"primary", "alternate"})},
         {"entry", intOrHex()}},
        {"archive"}, object(), {{"archive", 5}, {"entry", 0}},
        "Returns spoken speaker/text, choice option1/option2, exact Serifu source (with @%0, @k, "
        "{T05}, \\xNN escapes), and rawHex.");
    const auto dialoguePayloadProps =
        QJsonObject{{"speaker", text()}, {"text", text()},   {"option1", text()},
                    {"option2", text()}, {"source", text()}, {"rawHex", text()}};
    registry.add(
        "dialogue.set", dialogue, writesProject, noPage,
        "edit, append or restore spoken dialogue messages in an archive",
        {{"archive", intOrHex()},
         {"table", options({"primary", "alternate"})},
         {"entry", intOrHex()},
         {"speaker", text()},
         {"text", text()},
         {"option1", text()},
         {"option2", text()},
         {"source", text()},
         {"rawHex", text()},
         {"append", strictShape(dialoguePayloadProps)},
         {"restoreEntry", intOrHex()}},
        {"archive"}, object(),
        {{"archive", 5}, {"entry", 0}, {"speaker", "Magnus"}, {"text", "Forward, Southern Cross!"}},
        "Edit, append, or restore dialogue entries using plain speaker+text, 2-way choice "
        "option1+option2, exact Serifu source (@%0, @k, @1@w3001..., {T05}, \\xNN), or rawHex.");
}
} // namespace lordly
