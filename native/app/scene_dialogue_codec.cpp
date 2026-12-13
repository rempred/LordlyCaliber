#include "app/scene_dialogue_codec.h"
#include "engine/project.h"
#include "engine/scene_actions.h"
#include <tuple>

namespace lordly {
namespace SceneDialogueCodec {
QString normalizeSmartPunctuation(QString text) {
    text.replace(QChar(0x2014), '-');
    text.replace(QChar(0x2013), '-');
    text.replace(QChar(0x2015), '-');
    text.replace(QChar(0x2018), '\'');
    text.replace(QChar(0x2019), '\'');
    text.replace(QChar(0x201C), '"');
    text.replace(QChar(0x201D), '"');
    text.replace(QChar(0x2026), QStringLiteral("..."));
    text.replace(QChar(0x00A0), ' ');
    return text;
}

QString printableText(QString text, bool preview) {
    const auto normalized = normalizeSmartPunctuation(std::move(text));
    QString out;
    out.reserve(normalized.size());
    for (const QChar ch : normalized) {
        if (preview && (ch == '{' || ch == '}'))
            continue;
        if (ch == '\n' || ch == '\r' || (ch.unicode() >= 32 && ch.unicode() <= 126))
            out += ch;
    }
    return out;
}

bool hasNonAsciiOrSmartPunctuation(const QString &text) {
    for (const QChar ch : text) {
        if (ch == '\n' || ch == '\r')
            continue;
        if (ch.unicode() < 32 || ch.unicode() > 126)
            return true;
    }
    return false;
}

QString rawSerifuDisplay(const QByteArray &bytes) {
    QString result;
    for (const auto byte : bytes) {
        const auto value = quint8(byte);
        if (value == 92)
            result += QString(2, QChar(92));
        else if (value >= 32 && value <= 126)
            result += QChar(value);
        else
            result += QChar(92) + QString("x%1").arg(value, 2, 16, QChar('0'));
    }
    return result;
}

QByteArray parseRawSerifu(const QString &text) {
    QByteArray result;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const auto value = text[i].unicode();
        if (value < 32 || value > 126)
            throw Error("Use @n for a game line break, or \\xNN for non-ASCII bytes.");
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
            throw Error(
                "Complete the byte escape as backslash-x followed by two hexadecimal digits.");
        result += char(byte);
        i += 2;
    }
    return result;
}

std::optional<QByteArray> commandDialogueBytes(Project &project, const DirectorCommand &command) {
    if (command.opcode != 0xbf || command.operands.size() < 3)
        return {};
    const auto &a = command.operands;
    if (a[1] > 65535 || a[2] > 65535 || (a[2] & 0x4000))
        return {};
    try {
        project.loadDialogues();
        const auto table = a[2] & 0x8000 ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
        return project.dialogues()->entry(table, int(a[1]), int(a[2] & 0x3fff));
    } catch (const Error &) {
        return {};
    }
}

std::optional<QPair<QString, QString>> authoredWords(Project &project,
                                                     const DirectorCommand &command, bool choice) {
    const auto bytes = commandDialogueBytes(project, command);
    if (!bytes)
        return {};
    if (choice) {
        if (const auto opts = SceneActions::choiceOptions(*bytes))
            return opts;
        const auto sum = Dialogues::summarize(*bytes);
        if (sum.isChoice)
            return QPair<QString, QString>{sum.option1, sum.option2};
        return {};
    }
    if (const auto spoken = Dialogues::spokenFields(*bytes))
        return spoken;
    const auto sum = Dialogues::summarize(*bytes);
    if (!sum.text.isEmpty() || !sum.speaker.isEmpty())
        return QPair<QString, QString>{sum.speaker, sum.text};
    return {};
}

} // namespace SceneDialogueCodec

bool SceneDialogueDraft::operator==(const SceneDialogueDraft &other) const {
    auto values = [](const SceneDialogueDraft &v) {
        return std::tie(v.mode, v.spoken.speaker, v.spoken.text, v.spoken.shake,
                        v.spoken.playerSpeaker, v.spoken.centered, v.spoken.pauseBeforeClose, v.raw,
                        v.first, v.second, v.actor, v.portrait, v.variant, v.mirror, v.side,
                        v.pointer);
    };
    return values(*this) == values(other);
}
QByteArray SceneDialogueDraft::encode() const {
    switch (mode) {
    case Mode::Choice:
        return SceneActions::choiceText(first, second);
    case Mode::Raw:
        return SceneDialogueCodec::parseRawSerifu(raw);
    case Mode::Spoken:
        return Dialogues::encodeRichSpoken(spoken);
    }
    throw Error("Select a dialogue format.");
}
QString SceneDialogueDraft::diagnostic() const {
    try {
        encode();
        return {};
    } catch (const std::exception &error) {
        return QString::fromUtf8(error.what());
    }
}
} // namespace lordly
