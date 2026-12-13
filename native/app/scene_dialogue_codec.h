#pragma once
#include "engine/dialogues.h"
#include "engine/director.h"

namespace lordly {
class Project;
struct SceneDialogueDraft {
    enum class Mode { Spoken, Raw, Choice };
    Mode mode = Mode::Spoken;
    RichDialogueFields spoken;
    QString raw, first, second;
    int actor = -2, portrait = -2, variant = 0, side = -1, pointer = -1;
    bool mirror = false;
    bool operator==(const SceneDialogueDraft &) const;
    QByteArray encode() const;
    QString diagnostic() const;
};

namespace SceneDialogueCodec {
QString printableText(QString, bool preview = false);
QString normalizeSmartPunctuation(QString);
bool hasNonAsciiOrSmartPunctuation(const QString &);
QString rawSerifuDisplay(const QByteArray &);
QByteArray parseRawSerifu(const QString &);
std::optional<QByteArray> commandDialogueBytes(Project &, const DirectorCommand &);
std::optional<QPair<QString, QString>> authoredWords(Project &, const DirectorCommand &,
                                                     bool choice);
} // namespace SceneDialogueCodec
} // namespace lordly
