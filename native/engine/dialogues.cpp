#include "engine/dialogues.h"
#include "engine/dialogue_text.h"
#include "engine/scene_actions.h"
#include <QJsonArray>
#include <QRegularExpression>
namespace lordly {
namespace {
int serifuTokenWidth(char cmd) {
    switch (cmd) {
    case '<':
    case 'F':
    case 'T':
    case 'e':
    case 'f':
    case 't':
    case 'v':
    case 'y':
        return 5;
    case 'w':
        return 6;
    case '&':
        return 4;
    case '!':
    case '%':
    case ':':
    case 'S':
    case 'l':
    case 'z':
        return 3;
    default:
        return 2;
    }
}
int displayLengthWithMacros(const QString &s) {
    int cols = 0;
    for (int i = 0; i < s.size(); ++i) {
        if (i + 2 < s.size() && s[i] == '@' && s[i + 1] == '%' && s[i + 2] >= '0' && s[i + 2] <= '3') {
            cols += 8;
            i += 2;
        } else {
            ++cols;
        }
    }
    return cols;
}
int wrapCutWithMacros(const QString &s, int maxCols) {
    int cols = 0, lastSpace = -1, fallbackCut = 0;
    for (int i = 0; i < s.size(); ++i) {
        int stepCols = 1, stepChars = 1;
        if (i + 2 < s.size() && s[i] == '@' && s[i + 1] == '%' && s[i + 2] >= '0' && s[i + 2] <= '3') {
            stepCols = 8;
            stepChars = 3;
        }
        if (cols + stepCols > maxCols)
            break;
        if (s[i] == ' ')
            lastSpace = i;
        cols += stepCols;
        fallbackCut = i + stepChars;
        i += stepChars - 1;
    }
    return lastSpace >= 1 ? lastSpace : qMax(1, fallbackCut);
}
} // namespace
QByteArray Dialogues::spokenText(const QString &speaker, const QString &text) {
    if (speaker.trimmed().isEmpty() || speaker.size() > 28 || text.trimmed().isEmpty() ||
        text.size() > 4096)
        throw Error("Enter a speaker of 1 to 28 characters and dialogue of 1 to 4096 characters.");
    auto printable = [](const QString &value, bool multiline) {
        for (auto ch : value)
            if ((ch.unicode() < 32 || ch.unicode() > 126 || QString("@{}").contains(ch)) &&
                !(multiline && (ch == '\n' || ch == '\r')))
                throw Error("Use printable ASCII without @ or braces; line breaks are allowed in "
                            "dialogue.");
    };
    printable(speaker, false);
    printable(text, true);
    auto normalized = text;
    normalized.replace("\r\n", "\n").replace('\r', '\n');
    QStringList lines;
    for (auto rest : normalized.split('\n')) {
        rest = rest.trimmed();
        while (rest.size() > 30) {
            auto cut = rest.lastIndexOf(' ', 30);
            if (cut < 1)
                cut = 30;
            lines << rest.left(cut);
            rest = rest.mid(cut).trimmed();
        }
        lines << rest;
    }
    if (lines.size() > 24)
        throw Error("This dialogue exceeds eight pages. Split it into another dialogue action.");
    QStringList pages;
    for (int i = 0; i < lines.size(); i += 3)
        pages << lines.mid(i, 3).join("@n");
    return (speaker + "@n\"" + pages.join("@p@c") + "\"@a@s@c").toLatin1();
}
std::optional<QPair<QString, QString>> Dialogues::spokenFields(const QByteArray &bytes) {
    const auto words = bytes.startsWith("@x") ? bytes.sliced(2) : bytes;
    const auto source = QString::fromLatin1(words);
    const int split = source.indexOf("@n\"");
    const QString suffix = "\"@a@s@c";
    if (split < 1 || !source.endsWith(suffix))
        return {};
    const auto speaker = source.left(split);
    auto body = source.mid(split + 3, source.size() - split - 3 - suffix.size());
    body.replace("@p@c", "\n").replace("@n", "\n");
    try {
        if (spokenText(speaker, body) == words)
            return QPair{speaker, body};
    } catch (const Error &) {
    }
    return {};
}
DialogueSummary Dialogues::summarize(const QByteArray &bytes, const QStringList &contextNames) {
    DialogueSummary out;
    const auto macroName = [&](int d) {
        if (d >= 0 && d < contextNames.size() && !contextNames[d].trimmed().isEmpty())
            return contextNames[d].trimmed();
        switch (d) {
        case 0: return QStringLiteral("Magnus");
        case 1: return QStringLiteral("Speaker");
        case 2: return QStringLiteral("Order");
        case 7: return QStringLiteral("[chosen word]");
        default: return QStringLiteral("Leader");
        }
    };
    if (const auto opts = SceneActions::choiceOptions(bytes)) {
        out.isChoice = true;
        out.usesPlayerName = true;
        out.playerSpeaker = true;
        out.speaker = macroName(0);
        out.option1 = opts->first;
        out.option2 = opts->second;
        out.text = QString("%1 / %2").arg(out.option1, out.option2);
        return out;
    }
    QString rawText;
    bool sawFirstPrintable = false;
    bool leadingPlayerMacro = false;
    bool hasChoice1 = false, hasChoice2 = false;
    for (int i = 0; i < bytes.size();) {
        const unsigned char ch = static_cast<unsigned char>(bytes[i]);
        if (ch == 0)
            break;
        if (ch == '{') {
            const int close = int(bytes.indexOf('}', i + 1));
            if (close > i) {
                const auto tag = bytes.mid(i + 1, close - i - 1);
                if (tag == "T05") {
                    rawText += "...";
                    sawFirstPrintable = true;
                } else if (sawFirstPrintable && !rawText.endsWith('\n') && !rawText.endsWith(' ')) {
                    rawText += ' ';
                }
                i = close + 1;
                continue;
            }
        }
        if (ch == '@' && i + 1 < bytes.size()) {
            const char cmd = bytes[i + 1];
            if (cmd >= '1' && cmd <= '9') {
                if (cmd == '1') {
                    hasChoice1 = true;
                    hasChoice2 = bytes.indexOf("@2", i + 2) >= 0;
                }
                break;
            }
            if (cmd == 'k') {
                out.hasShake = true;
                i += 2;
                continue;
            }
            if (cmd == 'n' || cmd == 'p') {
                if (sawFirstPrintable && !rawText.endsWith('\n'))
                    rawText += '\n';
                i += 2;
                continue;
            }
            if (cmd == '%' && i + 2 < bytes.size() && bytes[i + 2] >= '0' && bytes[i + 2] <= '9') {
                const int d = bytes[i + 2] - '0';
                if (d == 0) {
                    out.usesPlayerName = true;
                    if (!sawFirstPrintable)
                        leadingPlayerMacro = true;
                }
                rawText += macroName(d);
                sawFirstPrintable = true;
                i += 3;
                continue;
            }
            i += qMin(serifuTokenWidth(cmd), int(bytes.size()) - i);
            continue;
        }
        if (ch >= 32 && ch <= 126) {
            rawText += QChar(ch);
            if (ch != ' ')
                sawFirstPrintable = true;
        }
        ++i;
    }
    while (rawText.startsWith('\n'))
        rawText.remove(0, 1);
    while (rawText.endsWith('\n') || rawText.endsWith(' '))
        rawText.chop(1);

    if (hasChoice1 && hasChoice2) {
        out.isChoice = true;
        const auto lines = rawText.split('\n', Qt::SkipEmptyParts);
        QStringList numbered;
        for (int idx = 0; idx < lines.size(); ++idx) {
            const auto trimmed = lines[idx].trimmed();
            const auto m = QRegularExpression("^[12]\\.\\s*(.+)$").match(trimmed);
            if (m.hasMatch())
                numbered << m.captured(1).trimmed();
            else if (idx == 0 && trimmed.size() <= 28 && out.speaker.isEmpty()) {
                out.speaker = trimmed;
                out.playerSpeaker = leadingPlayerMacro;
            }
        }
        if (numbered.size() >= 2) {
            out.option1 = numbered[0];
            out.option2 = numbered[1];
            out.text = QString("%1 / %2").arg(out.option1, out.option2);
        } else {
            out.text = rawText.simplified();
        }
        return out;
    }

    const int quoteSplit = rawText.indexOf("\n\"");
    QString body = rawText;
    if (quoteSplit > 0 && quoteSplit <= 32 && !rawText.left(quoteSplit).contains('\n')) {
        out.speaker = rawText.left(quoteSplit).trimmed();
        out.playerSpeaker = leadingPlayerMacro && out.speaker == macroName(0);
        body = rawText.mid(quoteSplit + 2);
        if (body.endsWith('"'))
            body.chop(1);
    } else if (body.startsWith('"') && body.endsWith('"') && body.size() >= 2) {
        body = body.mid(1, body.size() - 2);
    }
    QStringList cleanLines;
    for (const auto &line : body.split('\n')) {
        const auto s = line.simplified();
        if (!s.isEmpty())
            cleanLines << s;
    }
    out.text = cleanLines.join('\n');
    return out;
}
namespace {
constexpr int kMaxRichBubblePages = 8;
constexpr int kMaxBubbleLinePixels = 196;

QVector<QStringList> paginateRichParagraphs(const QString &rawText, int maxMacroCols = 30) {
    auto normalized = rawText;
    normalized.replace("\r\n", "\n").replace('\r', '\n');
    while (normalized.startsWith('\n'))
        normalized.remove(0, 1);
    while (normalized.endsWith('\n'))
        normalized.chop(1);

    const auto rawBlocks = normalized.split(QRegularExpression("\\n[ \\t]*\\n"), Qt::SkipEmptyParts);
    QVector<QStringList> pages;
    for (const auto &block : rawBlocks) {
        QStringList blockLines;
        for (auto rest : block.split('\n')) {
            rest = rest.trimmed();
            if (rest.isEmpty())
                continue;
            while (maxMacroCols > 0 && displayLengthWithMacros(rest) > maxMacroCols) {
                const int cut = wrapCutWithMacros(rest, maxMacroCols);
                blockLines << rest.left(cut).trimmed();
                rest = rest.mid(cut).trimmed();
            }
            if (!rest.isEmpty())
                blockLines << rest;
        }
        int cursor = 0;
        while (cursor < blockLines.size()) {
            // Retail style == 0 speech bubbles have 3 total rows (61px):
            // Page 0 Row 0 is Speaker@n, leaving at most 2 body lines on Page 0;
            // @p@c clears the full 3-row interior so Pages 1+ hold up to 3 body lines.
            const int capacity = pages.isEmpty() ? 2 : 3;
            pages.append(blockLines.mid(cursor, capacity));
            cursor += capacity;
        }
    }
    if (pages.isEmpty())
        pages.append({QString()});
    return pages;
}

DialogueFontMetrics loadBubbleMetrics(const Rom &rom) {
    DialogueFontMetrics m;
    constexpr quint32 at = 0x218c450 + 0x594280;
    if (quint64(at) + 4 <= quint64(rom.bytes().size())) {
        const auto size = u32(rom.bytes(), at);
        if (size > 0 && size <= 65536 && quint64(at) + 4 + size <= quint64(rom.bytes().size()))
            m.normal = rom.bytes().mid(at + 4, size);
    }
    return m;
}

int measureSpokenLinePixels(const QString &line, const DialogueFontMetrics &metrics,
                            bool hasLeadingQuote, bool hasTrailingQuote, bool hasPagePrompt) {
    auto charPx = [&](char ch) -> int {
        if (!metrics.normal.isEmpty()) {
            try {
                return int(metrics.glyphWidth(quint8(ch)));
            } catch (const std::exception &) {
            }
        }
        return ch == ' ' ? 4 : 7;
    };
    const int worstMacroPx = charPx('W') * 8;
    int px = 0;
    if (hasLeadingQuote)
        px += charPx('"');
    for (int i = 0; i < line.size(); ++i) {
        if (i + 2 < line.size() && line[i] == '@' && line[i + 1] == '%' && line[i + 2] >= '0' &&
            line[i + 2] <= '3') {
            px += worstMacroPx;
            i += 2;
        } else {
            const ushort u = line[i].unicode();
            px += (u >= 32 && u <= 126) ? charPx(char(u)) : 7;
        }
    }
    if (hasTrailingQuote)
        px += charPx('"');
    if (hasPagePrompt)
        px += 15;
    return px;
}
} // namespace

QByteArray Dialogues::encodeRichSpoken(const RichDialogueFields &fields) {
    const QString speakerToken = fields.playerSpeaker ? QStringLiteral("@%0") : fields.speaker.trimmed();
    if ((!fields.playerSpeaker && (speakerToken.isEmpty() || speakerToken.size() > 28)) ||
        fields.text.trimmed().isEmpty() || fields.text.size() > 4096)
        throw Error("Enter a speaker of 1 to 28 characters and dialogue of 1 to 4096 characters.");
    if (!fields.playerSpeaker) {
        for (const auto ch : speakerToken)
            if (ch.unicode() < 32 || ch.unicode() > 126 || QString("@{}").contains(ch))
                throw Error("Speaker name must use printable ASCII without @ or braces (or enable Player Name).");
    }
    for (int i = 0; i < fields.text.size(); ++i) {
        const auto ch = fields.text[i];
        if (ch == '\n' || ch == '\r')
            continue;
        if (ch == '@' && i + 2 < fields.text.size() && fields.text[i + 1] == '%' &&
            fields.text[i + 2] >= '0' && fields.text[i + 2] <= '3') {
            i += 2;
            continue;
        }
        if (ch.unicode() < 32 || ch.unicode() > 126 || QString("@{}").contains(ch))
            throw Error("Use printable ASCII (and optional @%0..@%3 name tokens) without braces.");
    }
    const auto pageGroups = paginateRichParagraphs(fields.text, 30);
    if (pageGroups.size() > kMaxRichBubblePages)
        throw Error("This dialogue exceeds eight pages. Split it into another dialogue action.");
    QStringList pages;
    for (const auto &group : pageGroups)
        pages << group.join("@n");
    QString prefix;
    if (fields.centered)
        prefix += "@x";
    if (fields.shake)
        prefix += "@k";
    const QString suffix = fields.pauseBeforeClose ? QStringLiteral("\"@a@s@c") : QStringLiteral("\"@a@c");
    return (prefix + speakerToken + "@n\"" + pages.join("@p@c") + suffix).toLatin1();
}
std::optional<RichDialogueFields> Dialogues::parseRichSpoken(const QByteArray &bytes) {
    RichDialogueFields out;
    QByteArray rest = bytes;
    for (;;) {
        if (rest.startsWith("@x") && !out.centered) {
            out.centered = true;
            rest = rest.sliced(2);
        } else if (rest.startsWith("@k") && !out.shake) {
            out.shake = true;
            rest = rest.sliced(2);
        } else {
            break;
        }
    }
    QString source = QString::fromLatin1(rest);
    QString suffix;
    if (source.endsWith("\"@a@s@c")) {
        out.pauseBeforeClose = true;
        suffix = "\"@a@s@c";
    } else if (source.endsWith("\"@a@c")) {
        out.pauseBeforeClose = false;
        suffix = "\"@a@c";
    } else {
        return {};
    }
    const int split = source.indexOf("@n\"");
    if (split < 1)
        return {};
    const auto speaker = source.left(split);
    if (speaker == "@%0") {
        out.playerSpeaker = true;
        out.speaker = "Magnus";
    } else {
        out.speaker = speaker;
    }
    out.text = source.mid(split + 3, source.size() - split - 3 - suffix.size());
    out.text.replace("@p@c", "\n\n").replace("@n", "\n");
    try {
        auto canonical = encodeRichSpoken(out);
        if (canonical == bytes)
            return out;
        // Accept @k@x ordering as equivalent to @x@k.
        if (out.centered && out.shake && bytes.startsWith("@k@x") &&
            canonical.sliced(4) == bytes.sliced(4))
            return out;
    } catch (const Error &) {
    }
    return {};
}
SpokenBubbleReport Dialogues::measureRichSpoken(const Rom &rom, const RichDialogueFields &fields) {
    SpokenBubbleReport report;
    const auto metrics = loadBubbleMetrics(rom);
    // Measure exact user-authored lines first (without silent 30-col re-splitting) so we can warn
    // when any typed line exceeds pixel or macro-column bounds before or after wrapping.
    const auto pageGroups = paginateRichParagraphs(fields.text, 0);
    report.pageCount = int(pageGroups.size());
    report.exceedsMaxPages = report.pageCount > kMaxRichBubblePages;
    for (int p = 0; p < pageGroups.size(); ++p) {
        const auto &group = pageGroups[p];
        report.encodedPages.append(group.join("@n"));
        const int cap = (p == 0) ? 2 : 3;
        for (int r = 0; r < group.size(); ++r) {
            const bool firstOverall = (p == 0 && r == 0);
            const bool lastOverall = (p == pageGroups.size() - 1 && r == group.size() - 1);
            const bool pagePrompt = (p < pageGroups.size() - 1 && r == cap - 1);
            const int px =
                measureSpokenLinePixels(group[r], metrics, firstOverall, lastOverall, pagePrompt);
            const bool over =
                px > kMaxBubbleLinePixels || displayLengthWithMacros(group[r]) > 30;
            report.hasWidthOverflow |= over;
            report.lines.append({group[r], p, r, px, kMaxBubbleLinePixels, over});
        }
    }
    return report;
}
QString Dialogues::autoWrapRichSpoken(const Rom &rom, const RichDialogueFields &fields) {
    const auto metrics = loadBubbleMetrics(rom);
    auto normalized = fields.text;
    normalized.replace("\r\n", "\n").replace('\r', '\n');
    const auto paragraphs =
        normalized.split(QRegularExpression("\\n[ \\t]*\\n"), Qt::SkipEmptyParts);
    QVector<QStringList> pages;
    for (const auto &para : paragraphs) {
        const QString flat = para.simplified();
        if (flat.isEmpty())
            continue;
        QStringList words = flat.split(' ', Qt::SkipEmptyParts);
        QStringList paraLines;
        QString current;
        auto fitsLine = [&](const QString &candidate, bool isVeryFirst) {
            if (displayLengthWithMacros(candidate) > 29)
                return false;
            const int px =
                measureSpokenLinePixels(candidate, metrics, isVeryFirst, true, false);
            return px <= kMaxBubbleLinePixels - 8;
        };
        for (const auto &word : words) {
            const bool veryFirst = pages.isEmpty() && paraLines.isEmpty();
            const QString next = current.isEmpty() ? word : (current + " " + word);
            if (!current.isEmpty() && !fitsLine(next, veryFirst)) {
                paraLines << current;
                current = word;
            } else {
                current = next;
            }
            while (displayLengthWithMacros(current) > 30) {
                const int cut = wrapCutWithMacros(current, 28);
                paraLines << current.left(cut).trimmed();
                current = current.mid(cut).trimmed();
            }
        }
        if (!current.isEmpty())
            paraLines << current;
        int cursor = 0;
        while (cursor < paraLines.size()) {
            const int cap = pages.isEmpty() ? 2 : 3;
            pages.append(paraLines.mid(cursor, cap));
            cursor += cap;
        }
    }
    QStringList formattedPages;
    for (const auto &p : pages)
        formattedPages << p.join("\n");
    return formattedPages.join("\n\n");
}
Dialogues Dialogues::load(Rom rom) {
    DialogueArchive::directory(rom);
    DialogueArchive::directory(rom, Table::Alternate);
    return Dialogues(std::move(rom));
}
quint32 Dialogues::identity(Table table, int archive) {
    if (archive < 0 || archive > 65535 || (table != Table::Primary && table != Table::Alternate))
        throw Error("Invalid dialogue archive identity");
    return quint32(archive) | (table == Table::Alternate ? 0x10000U : 0U);
}
const DialogueArchive &Dialogues::original(Table table, int archive) const {
    const auto key = identity(table, archive);
    if (!originals_.contains(key))
        originals_.insert(key, DialogueArchive::load(rom_, archive, table));
    return originals_.constFind(key).value();
}
int Dialogues::entryCount(Table table, int archive) const {
    return original(table, archive).entryCount() +
           int(changes_.value(identity(table, archive)).added.size());
}
bool Dialogues::entryEdited(Table table, int archive, int index) const {
    const auto change = changes_.constFind(identity(table, archive));
    return change != changes_.cend() && (change->edits.contains(index) || index >= original(table, archive).entryCount());
}
QByteArray Dialogues::entry(Table table, int archive, int index) const {
    const auto &source = original(table, archive);
    const auto changes = changes_.value(identity(table, archive));
    if (index < 0 || index >= source.entryCount() + changes.added.size())
        throw Error("Dialogue entry is outside its archive");
    if (index >= source.entryCount())
        return changes.added[index - source.entryCount()];
    return changes.edits.contains(index) ? changes.edits[index] : source.entry(index);
}
void Dialogues::setEntry(Table table, int archive, int index, const QByteArray &text) {
    const auto &source = original(table, archive);
    const auto key = identity(table, archive);
    auto changes = changes_.value(key);
    if (index < 0 || index >= source.entryCount() + changes.added.size())
        throw Error("Dialogue entry is outside its archive");
    if (index >= source.entryCount())
        changes.added[index - source.entryCount()] = text;
    else if (source.entry(index) == text)
        changes.edits.remove(index);
    else
        changes.edits[index] = text;
    source.rebuild(changes.edits, changes.added);
    if (changes.edits.isEmpty() && changes.added.isEmpty())
        changes_.remove(key);
    else
        changes_[key] = std::move(changes);
}
int Dialogues::appendEntry(Table table, int archive, const QByteArray &text) {
    const auto &source = original(table, archive);
    const auto key = identity(table, archive);
    auto changes = changes_.value(key);
    const int index = source.entryCount() + int(changes.added.size());
    changes.added << text;
    source.rebuild(changes.edits, changes.added);
    changes_[key] = std::move(changes);
    return index;
}
void Dialogues::restoreEntry(Table table, int archive, int index) {
    setEntry(table, archive, index, original(table, archive).entry(index));
}
int Dialogues::changedEntries() const {
    int count = 0;
    for (const auto &change : changes_)
        count += int(change.edits.size() + change.added.size());
    return count;
}
QMap<quint32, QByteArray> Dialogues::plan() const {
    QMap<quint32, QByteArray> result;
    for (auto it = changes_.cbegin(); it != changes_.cend(); ++it)
        result[it.key()] =
            original(it.key() & 0x10000 ? Table::Alternate : Table::Primary, int(it.key() & 65535))
                .rebuild(it->edits, it->added);
    return result;
}
QJsonObject Dialogues::json() const {
    QJsonObject archives;
    for (auto it = changes_.cbegin(); it != changes_.cend(); ++it) {
        QJsonObject edits;
        for (auto entry = it->edits.cbegin(); entry != it->edits.cend(); ++entry)
            edits[QString::number(entry.key())] = QString::fromLatin1(entry->toHex());
        QJsonArray added;
        for (const auto &text : it->added)
            added.append(QString::fromLatin1(text.toHex()));
        archives[QString::number(it.key())] = QJsonObject{{"entries", edits}, {"added", added}};
    }
    return {{"version", 1}, {"archives", archives}};
}
void Dialogues::apply(const QJsonObject &value) {
    if (value["version"].toInt() != 1 || !value["archives"].isObject())
        throw Error("Invalid saved dialogue model");
    auto next = load(rom_);
    auto index = [](const QString &text, int maximum) {
        bool valid = false;
        const int result = text.toInt(&valid);
        if (!valid || result < 0 || result > maximum || QString::number(result) != text)
            throw Error("Invalid saved dialogue index");
        return result;
    };
    auto bytes = [](const QJsonValue &value) {
        const auto hex = value.toString().toLatin1(), result = QByteArray::fromHex(hex);
        if (!value.isString() || result.toHex() != hex.toLower())
            throw Error("Invalid saved dialogue bytes");
        return result;
    };
    const auto archives = value["archives"].toObject();
    for (auto it = archives.begin(); it != archives.end(); ++it) {
        const auto key = index(it.key(), 0x1ffff);
        const auto table = key & 0x10000 ? Table::Alternate : Table::Primary;
        if (!it->isObject())
            throw Error("Invalid saved dialogue archive");
        const auto change = it->toObject();
        if (!change["entries"].isObject() || !change["added"].isArray())
            throw Error("Invalid saved dialogue edits");
        const auto &source = next.original(table, key & 65535);
        Changes parsed;
        for (const auto &text : change["added"].toArray())
            parsed.added << bytes(text);
        const auto edits = change["entries"].toObject();
        for (auto entry = edits.begin(); entry != edits.end(); ++entry) {
            const int id = index(entry.key(), 16383);
            const auto text = bytes(entry.value());
            if (source.entry(id) != text)
                parsed.edits[id] = text;
        }
        source.rebuild(parsed.edits, parsed.added);
        if (!parsed.edits.isEmpty() || !parsed.added.isEmpty())
            next.changes_[quint32(key)] = std::move(parsed);
    }
    *this = std::move(next);
}
} // namespace lordly
