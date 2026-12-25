#pragma once
#include "engine/project.h"
#include <QMap>
#include <QVector>
#include <QWidget>
#include <functional>
#include <optional>
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QUndoStack;
namespace lordly {
class DialogueInspector : public QWidget {
    Q_OBJECT
  public:
    explicit DialogueInspector(const Rom &rom, QWidget *parent = nullptr);
    DialogueInspector(Project *, QUndoStack *, std::function<void()> changed,
                      QWidget *parent = nullptr);
    // entry includes the native archive-table bits in its upper two bits.
    void selectEntry(int selector, int entry);
    void setReturnCallback(const QString &label, std::function<void()> callback);

  private:
    struct ArchiveCatalogEntry {
        int selector = 0;
        int table = 0;
        QString memberName;
        QString label;
        bool isCutscene = false;
        int sortOrder = 0;
    };
    struct PlainEnvelope {
        QString prefix;
        QString suffix = "\"@a@c";
        bool hasSpeaker = true;
        bool playerSpeaker = false;
        QString speaker;
        QString text;
        bool spaceAfterBreak = false;
    };

    DialogueInspector(const Rom &rom, bool initialLoad, QWidget *parent);
    void buildArchiveCatalog();
    void populateArchiveCombo(int keepSelector = -1, int keepTable = -1);
    void loadArchive(int row = 0);
    void editSource();
    void editPlain();
    void updateEditorMode();
    void updateFitStatus();
    void applyFilterOrGlobalSearch();
    void validity(bool valid);
    void publish(const QString &label, const Dialogues &next);
    DialogueArchive::Table table() const;
    int count() const;
    QByteArray bytes(int index) const;
    QString formatEntryRow(int index, const QByteArray &raw) const;
    void showEntry();

    Rom rom_;
    Project *project_ = nullptr;
    QUndoStack *undo_ = nullptr;
    std::function<void()> changed_;
    std::function<void()> returnCallback_;
    bool editing_ = false;
    bool syncingUi_ = false;
    QVector<ArchiveCatalogEntry> catalog_;
    QMap<quint32, DialogueArchive> readOnlyCache_;
    std::optional<PlainEnvelope> currentEnvelope_;
    QWidget *returnBar_ = nullptr;
    QPushButton *returnButton_ = nullptr;
    QWidget *tagBar_ = nullptr;
    QPushButton *add_ = nullptr, *restore_ = nullptr, *discard_ = nullptr;
    QCheckBox *showCutscenes_ = nullptr;
    QCheckBox *rawMode_ = nullptr;
    QCheckBox *searchAll_ = nullptr;
    QLineEdit *search_ = nullptr;
    QStackedWidget *listStack_ = nullptr;
    QListWidget *entries_ = nullptr;
    QListWidget *globalResults_ = nullptr;
    QStackedWidget *editorStack_ = nullptr;
    QLineEdit *plainSpeaker_ = nullptr;
    QCheckBox *plainPlayerSpeaker_ = nullptr;
    QPlainTextEdit *plainText_ = nullptr;
    QLabel *fitStatus_ = nullptr;
    QPushButton *autoWrap_ = nullptr;
    QLabel *rawFallbackNote_ = nullptr;
    std::optional<DialogueArchive> archive_;
    QComboBox *archives_ = nullptr;
    QPlainTextEdit *source_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *bugfixNote_ = nullptr;
};
} // namespace lordly
