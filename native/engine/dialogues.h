#pragma once
#include "engine/dialogue_archive.h"
#include <QJsonObject>
#include <QStringList>
#include <optional>
namespace lordly {
struct DialogueSummary {
    QString speaker;
    QString text;
    bool isChoice = false;
    QString option1, option2;
    bool hasShake = false;
    bool usesPlayerName = false;
    bool playerSpeaker = false;
};
struct RichDialogueFields {
    QString speaker;
    QString text;
    bool playerSpeaker = false;
    bool shake = false;
    bool centered = false;
    bool pauseBeforeClose = true;
};
struct SpokenLineMetric {
    QString text;
    int pageIndex = 0;
    int rowInPage = 0;
    int pixelWidth = 0;
    int maxPixelWidth = 196;
    bool overflowsWidth = false;
};
struct SpokenBubbleReport {
    QVector<SpokenLineMetric> lines;
    QStringList encodedPages;
    int pageCount = 1;
    bool hasWidthOverflow = false;
    bool exceedsMaxPages = false;
};
class Dialogues {
  public:
    using Table = DialogueArchive::Table;
    static Dialogues load(Rom);
    static QByteArray spokenText(const QString &speaker, const QString &text);
    static std::optional<QPair<QString, QString>> spokenFields(const QByteArray &);
    static DialogueSummary summarize(const QByteArray &, const QStringList &contextNames = {});
    static QByteArray encodeRichSpoken(const RichDialogueFields &);
    static std::optional<RichDialogueFields> parseRichSpoken(const QByteArray &);
    static SpokenBubbleReport measureRichSpoken(const Rom &, const RichDialogueFields &);
    static QString autoWrapRichSpoken(const Rom &, const RichDialogueFields &);
    const DialogueArchive &original(Table, int archive) const;
    int entryCount(Table, int archive) const;
    QByteArray entry(Table, int archive, int index) const;
    bool entryEdited(Table, int archive, int index) const;
    void setEntry(Table, int archive, int index, const QByteArray &);
    int appendEntry(Table, int archive, const QByteArray &);
    void restoreEntry(Table, int archive, int index);
    QJsonObject json() const;
    void apply(const QJsonObject &);
    void importBrowser(const QJsonObject &cutscenes);
    int changedEntries() const;
    bool modified() const {
        return !changes_.isEmpty();
    }
    // Keys encode table in bit16 and archive selector in the lower sixteen bits.
    QMap<quint32, QByteArray> plan() const;
    static quint32 identity(Table, int archive);

  private:
    struct Changes {
        QMap<int, QByteArray> edits;
        QVector<QByteArray> added;
    };
    explicit Dialogues(Rom rom) : rom_(std::move(rom)) {}
    Rom rom_;
    mutable QMap<quint32, DialogueArchive> originals_;
    QMap<quint32, Changes> changes_;
};
} // namespace lordly
