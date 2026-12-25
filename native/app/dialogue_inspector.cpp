#include "app/dialogue_inspector.h"
#include "app/bugfix_note.h"
#include "app/content_refresh.h"
#include "app/pending_edits.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
namespace lordly {
namespace {
QString display(const QByteArray &bytes) {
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
QByteArray parse(const QString &text) {
    QByteArray result;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const auto value = text[i].unicode();
        if (value < 32 || value > 126)
            throw Error("Use @n for a game line break, or a byte escape for non-ASCII data.");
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
bool isMacroAt(const QString &s, int i) {
    return i + 2 < s.size() && s[i] == '@' && s[i + 1] == '%' && s[i + 2] >= '0' && s[i + 2] <= '9';
}
class DialogueCommand final : public DomainUndoCommand {
  public:
    DialogueCommand(Project *project, QString label, QJsonObject before, QJsonObject after,
                    QString mergeKey = {})
        : DomainUndoCommand(label, Domain::Dialogue), project_(project), before_(std::move(before)),
          after_(std::move(after)), mergeKey_(std::move(mergeKey)),
          time_(QDateTime::currentMSecsSinceEpoch()) {}
    void undo() override {
        project_->setDialogues(before_);
    }
    void redo() override {
        project_->setDialogues(after_);
    }
    int id() const override {
        return mergeKey_.isEmpty() ? -1 : 0x4c4315;
    }
    bool mergeWith(const QUndoCommand *command) override {
        const auto other = dynamic_cast<const DialogueCommand *>(command);
        if (!other || other->project_ != project_ || other->mergeKey_ != mergeKey_ ||
            other->before_ != after_ || other->time_ - time_ > 1000)
            return false;
        after_ = other->after_;
        time_ = other->time_;
        return true;
    }

  private:
    Project *project_;
    QJsonObject before_, after_;
    QString mergeKey_;
    qint64 time_;
};

QString plainSummaryLine(const QByteArray &raw) {
    const auto sum = Dialogues::summarize(raw);
    QString body = sum.text;
    body.replace('\n', ' ');
    body = body.simplified();
    if (!sum.speaker.isEmpty() && !body.isEmpty())
        return QString("%1: %2").arg(sum.speaker, body);
    if (!body.isEmpty())
        return body;
    return display(raw);
}
} // namespace

DialogueInspector::DialogueInspector(Project *project, QUndoStack *undo,
                                     std::function<void()> changed, QWidget *parent)
    : DialogueInspector(project->rom(), false, parent) {
    project_ = project;
    undo_ = undo;
    changed_ = std::move(changed);
    project_->loadDialogues();
    buildArchiveCatalog();
    populateArchiveCombo();
    source_->setReadOnly(false);
    source_->setUndoRedoEnabled(false);
    plainSpeaker_->setReadOnly(false);
    plainPlayerSpeaker_->setEnabled(true);
    plainText_->setReadOnly(false);
    plainText_->setUndoRedoEnabled(false);
    if (autoWrap_)
        autoWrap_->show();
    if (tagBar_)
        tagBar_->show();
    add_->show();
    restore_->show();
    discard_->show();
    findChild<QLabel *>("dialogueNote")
        ->setText(
            "Edits enter the project as you type. Use blank lines for page breaks in Plain text "
            "mode, or enable Raw control codes for exact native Serifu tags.");
    auto edits = new PendingEdits(this);
    edits->entries = [this] {
        QVector<EditStatusEntry> issues;
        if (property("invalidEdits").toBool()) {
            const int archive = archives_->currentData().toInt();
            const int row = entries_->currentRow();
            QWidget *focusTarget =
                editorStack_ && editorStack_->currentIndex() == 0 ? static_cast<QWidget *>(plainText_)
                                                                  : static_cast<QWidget *>(source_);
            issues.append({QString("Dialogue %1 · entry %2").arg(archive).arg(row),
                           {"dialogue", archive | (int(table()) << 16), row},
                           EditStatusKind::Invalid, "Dialogue source", status_->text(), focusTarget});
        }
        return issues;
    };
    edits->discard = [this] { discard_->click(); };
    watchContentChanges(undo_, this, [this] {
        if (!editing_ && !property("invalidEdits").toBool())
            loadArchive(entries_->currentRow());
        if (bugfixNote_) {
            const bool avail = bugfixAvailable(project_);
            bugfixNote_->setVisible(avail);
            if (avail) {
                const bool fix411 = bugfixOn(project_, "dialogue_box_sizing_and_panel_case4");
                setBugfixNote(
                    bugfixNote_, fix411,
                    QString("%1 active: dialogue box sizing handles @& and @z control tags cleanly.")
                        .arg(bugfixLink("dialogue_box_sizing_and_panel_case4", "Bugfix 4.11")),
                    QString("Vanilla note: dialogue box sizing can mismeasure lines using @& or @z tags. "
                            "Enable Bugfix 4.11 in %1 to fix.")
                        .arg(bugfixLink("dialogue_box_sizing_and_panel_case4")));
            }
        }
        if (changed_)
            changed_();
    });
    connect(source_, &QPlainTextEdit::textChanged, this, &DialogueInspector::editSource);
    connect(plainSpeaker_, &QLineEdit::textChanged, this, &DialogueInspector::editPlain);
    connect(plainPlayerSpeaker_, &QCheckBox::toggled, this, [this](bool on) {
        plainSpeaker_->setEnabled(!on);
        editPlain();
    });
    connect(plainText_, &QPlainTextEdit::textChanged, this, &DialogueInspector::editPlain);
    connect(autoWrap_, &QPushButton::clicked, this, [this] {
        if (!project_ || !archive_ || entries_->currentRow() < 0)
            return;
        RichDialogueFields fields;
        fields.speaker = plainSpeaker_->text().trimmed();
        fields.playerSpeaker = plainPlayerSpeaker_->isChecked();
        fields.text = plainText_->toPlainText();
        const QString wrapped = Dialogues::autoWrapRichSpoken(rom_, fields);
        if (wrapped != plainText_->toPlainText())
            plainText_->setPlainText(wrapped);
    });
    connect(add_, &QPushButton::clicked, this, [this] {
        if (!archive_)
            return;
        try {
            auto next = *project_->dialogues();
            const QByteArray initial =
                rawMode_ && rawMode_->isChecked() ? QByteArray("@s@c")
                                                  : QByteArray("Townsperson@n\"New dialogue.\"@a@c");
            const auto row = next.appendEntry(table(), archives_->currentData().toInt(), initial);
            publish("Add dialogue entry", next);
            entries_->setCurrentRow(row);
        } catch (const std::exception &e) {
            status_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(restore_, &QPushButton::clicked, this, [this] {
        if (!archive_ || entries_->currentRow() < 0)
            return;
        auto next = *project_->dialogues();
        next.restoreEntry(table(), archives_->currentData().toInt(), entries_->currentRow());
        publish("Restore dialogue entry", next);
        showEntry();
    });
    connect(discard_, &QPushButton::clicked, this, [this] {
        showEntry();
        if (changed_)
            changed_();
    });
    loadArchive();
    if (bugfixNote_) {
        const bool avail = bugfixAvailable(project_);
        bugfixNote_->setVisible(avail);
        if (avail) {
            const bool fix411 = bugfixOn(project_, "dialogue_box_sizing_and_panel_case4");
            setBugfixNote(
                bugfixNote_, fix411,
                QString("%1 active: dialogue box sizing handles @& and @z control tags cleanly.")
                    .arg(bugfixLink("dialogue_box_sizing_and_panel_case4", "Bugfix 4.11")),
                QString("Vanilla note: dialogue box sizing can mismeasure lines using @& or @z tags. "
                        "Enable Bugfix 4.11 in %1 to fix.")
                    .arg(bugfixLink("dialogue_box_sizing_and_panel_case4")));
        }
    }
}

DialogueInspector::DialogueInspector(const Rom &rom, QWidget *parent)
    : DialogueInspector(rom, true, parent) {}

DialogueInspector::DialogueInspector(const Rom &rom, bool initialLoad, QWidget *parent)
    : QWidget(parent), rom_(rom) {
    auto layout = new QVBoxLayout(this);
    returnBar_ = new QWidget;
    returnBar_->setObjectName("dialogueReturnBar");
    auto returnLayout = new QHBoxLayout(returnBar_);
    returnLayout->setContentsMargins(0, 0, 0, 0);
    returnButton_ = new QPushButton("← Back to Cutscene");
    returnButton_->setObjectName("dialogueBackToScene");
    returnLayout->addWidget(returnButton_);
    returnLayout->addStretch();
    returnBar_->hide();
    layout->addWidget(returnBar_);
    connect(returnButton_, &QPushButton::clicked, this, [this] {
        if (returnCallback_)
            returnCallback_();
    });
    auto note = new QLabel(
        "Town, Witch's Den, Encounter, Tutorial, and System dialogue archives from the current ROM. "
        "Cutscene dialogue lives inside Story and Cutscenes → Cutscenes.");
    note->setObjectName("dialogueNote");
    note->setWordWrap(true);
    layout->addWidget(note);
    bugfixNote_ = new QLabel;
    bugfixNote_->setObjectName("dialogueBugfixNote");
    bugfixNote_->setWordWrap(true);
    bugfixNote_->hide();
    layout->addWidget(bugfixNote_);

    auto topBar = new QHBoxLayout;
    archives_ = new QComboBox;
    archives_->setObjectName("dialogueArchives");
    archives_->setAccessibleName("Dialogue archive");
    archives_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    topBar->addWidget(archives_, 1);
    showCutscenes_ = new QCheckBox("Show cutscene archives");
    showCutscenes_->setObjectName("dialogueShowCutscenes");
    showCutscenes_->setToolTip(
        "Include raw cutscene dialogue archives in this list (normally edited directly inside Cutscenes).");
    topBar->addWidget(showCutscenes_);
    rawMode_ = new QCheckBox("Raw control codes");
    rawMode_->setObjectName("dialogueRawMode");
    rawMode_->setToolTip(
        "Switch between plain-text editing and exact native Serifu control codes (@n, @p, @c, {T05}).");
    topBar->addWidget(rawMode_);
    layout->addLayout(topBar);

    auto buttons = new QHBoxLayout;
    add_ = new QPushButton("Add entry");
    add_->setObjectName("dialogueAdd");
    restore_ = new QPushButton("Restore original");
    restore_->setObjectName("dialogueRestore");
    discard_ = new QPushButton("Discard invalid input");
    discard_->setObjectName("dialogueDiscard");
    for (auto button : {add_, restore_, discard_}) {
        buttons->addWidget(button);
        button->hide();
    }
    buttons->addStretch();
    layout->addLayout(buttons);

    auto split = new QSplitter;
    auto catalog = new QWidget;
    auto column = new QVBoxLayout(catalog);
    column->setContentsMargins(0, 0, 0, 0);
    auto searchRow = new QHBoxLayout;
    search_ = new QLineEdit;
    search_->setObjectName("dialogueSearch");
    search_->setPlaceholderText("Search dialogue text or speaker…");
    search_->setClearButtonEnabled(true);
    searchRow->addWidget(search_, 1);
    searchAll_ = new QCheckBox("All archives");
    searchAll_->setObjectName("dialogueSearchAll");
    searchAll_->setToolTip("Search across all visible dialogue archives at once.");
    searchRow->addWidget(searchAll_);
    column->addLayout(searchRow);

    listStack_ = new QStackedWidget;
    entries_ = new QListWidget;
    entries_->setObjectName("dialogueEntries");
    entries_->setAccessibleName("Dialogue entries");
    listStack_->addWidget(entries_);
    globalResults_ = new QListWidget;
    globalResults_->setObjectName("dialogueGlobalResults");
    globalResults_->setAccessibleName("Global dialogue search results");
    listStack_->addWidget(globalResults_);
    column->addWidget(listStack_, 1);
    split->addWidget(catalog);

    editorStack_ = new QStackedWidget;
    editorStack_->setObjectName("dialogueEditorStack");

    // Page 0: Plain text editor (default)
    auto plainPage = new QWidget;
    plainPage->setObjectName("dialoguePlainPage");
    auto plainLayout = new QVBoxLayout(plainPage);
    plainLayout->setContentsMargins(4, 0, 0, 0);
    auto speakerRow = new QHBoxLayout;
    plainSpeaker_ = new QLineEdit;
    plainSpeaker_->setObjectName("dialoguePlainSpeaker");
    plainSpeaker_->setPlaceholderText("Speaker name (leave blank for narration)");
    plainSpeaker_->setReadOnly(true);
    plainPlayerSpeaker_ = new QCheckBox("Magnus (@%0)");
    plainPlayerSpeaker_->setObjectName("dialoguePlainPlayerSpeaker");
    plainPlayerSpeaker_->setEnabled(false);
    speakerRow->addWidget(new QLabel("Speaker:"));
    speakerRow->addWidget(plainSpeaker_, 1);
    speakerRow->addWidget(plainPlayerSpeaker_);
    plainLayout->addLayout(speakerRow);
    plainText_ = new QPlainTextEdit;
    plainText_->setObjectName("dialoguePlainText");
    plainText_->setAccessibleName("Plain dialogue text");
    plainText_->setPlaceholderText("Type dialogue text here. Use a blank line to start a new page.");
    plainText_->setReadOnly(true);
    plainLayout->addWidget(plainText_, 1);
    auto fitRow = new QHBoxLayout;
    fitStatus_ = new QLabel;
    fitStatus_->setObjectName("dialogueFitStatus");
    fitStatus_->setWordWrap(true);
    fitStatus_->setStyleSheet("color: #5c4a32;");
    fitRow->addWidget(fitStatus_, 1);
    autoWrap_ = new QPushButton("Auto-wrap lines");
    autoWrap_->setObjectName("dialogueAutoWrap");
    autoWrap_->setToolTip("Automatically wrap long lines to fit the OB64 dialogue box width.");
    autoWrap_->hide();
    fitRow->addWidget(autoWrap_);
    plainLayout->addLayout(fitRow);
    editorStack_->addWidget(plainPage);

    // Page 1: Raw Serifu control codes editor
    auto rawPage = new QWidget;
    rawPage->setObjectName("dialogueRawPage");
    auto rawLayout = new QVBoxLayout(rawPage);
    rawLayout->setContentsMargins(4, 0, 0, 0);
    rawLayout->setSpacing(4);
    rawFallbackNote_ = new QLabel(
        "This entry uses native control codes, so it is shown in Raw mode to preserve its formatting.");
    rawFallbackNote_->setObjectName("dialogueRawFallbackNote");
    rawFallbackNote_->setWordWrap(true);
    rawFallbackNote_->setStyleSheet("color: #6b553b;");
    rawFallbackNote_->hide();
    rawLayout->addWidget(rawFallbackNote_);
    source_ = new QPlainTextEdit;
    source_->setObjectName("dialogueSource");
    source_->setAccessibleName("Exact dialogue source");
    source_->setReadOnly(true);
    source_->setMinimumHeight(80);
    source_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    tagBar_ = new QWidget;
    tagBar_->setObjectName("dialogueTagBar");
    auto tagRow = new QHBoxLayout(tagBar_);
    tagRow->setContentsMargins(0, 0, 0, 0);
    tagRow->setSpacing(4);
    tagRow->addWidget(new QLabel("Insert:"));
    struct TagChip {
        const char *label;
        const char *objectName;
        const char *sequence;
        const char *tip;
    };
    const TagChip chips[] = {
        {"Line break (@n)", "dialogueInsertNewline", "@n", "Insert a game dialogue line break."},
        {"Pause (@p)", "dialogueInsertPause", "@p", "Wait for player input before continuing."},
        {"End page (@s@c)", "dialogueInsertEnd", "@s@c", "End and close the current dialogue page."},
        {"Speaker (@=)", "dialogueInsertSpeaker", "@-@x@l3@r@S0@A@n@n@=", "Insert standard speaker box header."},
        {"Player name (@%0)", "dialogueInsertPlayerName", "@%0", "Insert dynamic player name macro."},
        {"Shake (@k)", "dialogueInsertShake", "@k", "Shake dialogue window for emphasis."},
        {"Choice (@1/@2)", "dialogueInsertChoice", "@S0@1@w3001Option 1@n@2@w3255Option 2@#", "Insert two-option choice template."},
        {"Indent ({T05})", "dialogueInsertTab", "{T05}", "Insert horizontal tab stop / ellipsis."},
    };
    for (const auto &chip : chips) {
        auto btn = new QPushButton(QString::fromUtf8(chip.label));
        btn->setObjectName(QString::fromUtf8(chip.objectName));
        btn->setToolTip(QString::fromUtf8(chip.tip));
        tagRow->addWidget(btn);
        connect(btn, &QPushButton::clicked, this, [this, seq = QString::fromUtf8(chip.sequence)] {
            if (source_->isReadOnly())
                return;
            source_->insertPlainText(seq);
            source_->setFocus();
        });
    }
    tagRow->addStretch();
    tagBar_->hide();
    rawLayout->addWidget(tagBar_);
    rawLayout->addWidget(source_, 1);
    editorStack_->addWidget(rawPage);

    split->addWidget(editorStack_);
    split->setSizes({340, 660});
    layout->addWidget(split, 1);
    status_ = new QLabel;
    status_->setObjectName("dialogueStatus");
    status_->setWordWrap(true);
    layout->addWidget(status_);

    connect(search_, &QLineEdit::textChanged, this, [this] { applyFilterOrGlobalSearch(); });
    connect(searchAll_, &QCheckBox::toggled, this, [this] { applyFilterOrGlobalSearch(); });
    connect(globalResults_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        if (!item) return;
        const int sel = item->data(Qt::UserRole).toInt();
        const int tbl = item->data(Qt::UserRole + 1).toInt();
        const int idx = item->data(Qt::UserRole + 2).toInt();
        {
            const QSignalBlocker sb(searchAll_);
            searchAll_->setChecked(false);
            listStack_->setCurrentWidget(entries_);
        }
        selectEntry(sel, idx | (tbl ? 0x8000 : 0));
    });
    connect(globalResults_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (!item) return;
        const int sel = item->data(Qt::UserRole).toInt();
        const int tbl = item->data(Qt::UserRole + 1).toInt();
        const int idx = item->data(Qt::UserRole + 2).toInt();
        {
            const QSignalBlocker sb(searchAll_);
            searchAll_->setChecked(false);
            listStack_->setCurrentWidget(entries_);
        }
        selectEntry(sel, idx | (tbl ? 0x8000 : 0));
    });
    connect(showCutscenes_, &QCheckBox::toggled, this, [this] {
        const int curSel = archives_->currentIndex() >= 0 ? archives_->currentData().toInt() : -1;
        const int curTbl = archives_->currentIndex() >= 0 ? archives_->currentData(Qt::UserRole + 1).toInt() : -1;
        populateArchiveCombo(curSel, curTbl);
        loadArchive();
        if (searchAll_->isChecked() && !search_->text().trimmed().isEmpty())
            applyFilterOrGlobalSearch();
    });
    connect(rawMode_, &QCheckBox::toggled, this, [this] { updateEditorMode(); });
    connect(archives_, &QComboBox::currentIndexChanged, this, [this] {
        if (!searchAll_->isChecked())
            search_->clear();
        loadArchive();
    });
    connect(entries_, &QListWidget::currentRowChanged, this, [this] { showEntry(); });

    try {
        buildArchiveCatalog();
        populateArchiveCombo();
    } catch (const std::exception &e) {
        status_->setText(QString::fromUtf8(e.what()));
        archives_->setEnabled(false);
        return;
    }
    if (initialLoad)
        loadArchive();
}

void DialogueInspector::buildArchiveCatalog() {
    catalog_.clear();
    auto scenarioNameFor = [this](int key) -> QString {
        if (project_ && project_->scenarios() && project_->scenarios()->entries().contains(key))
            return project_->scenarios()->scenario(key).name;
        return QString("Scenario %1").arg(key, 2, 10, QChar('0'));
    };
    const QRegularExpression infoRe("^Serifu_info_(\\d+)\\.bin$", QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression afterRe("^Serifu_After_(\\d+)\\.bin$", QRegularExpression::CaseInsensitiveOption);
    for (const auto tbl : {DialogueArchive::Table::Primary, DialogueArchive::Table::Alternate}) {
        const auto keys = DialogueArchive::directory(rom_, tbl);
        const bool alt = tbl == DialogueArchive::Table::Alternate;
        for (int i = 0; i < keys.size(); ++i) {
            if (!keys[i])
                continue;
            QString member;
            try {
                member = DialogueArchive::memberName(rom_, i, tbl);
            } catch (const std::exception &) {
            }
            const QString lower = member.toLower();
            ArchiveCatalogEntry entry;
            entry.selector = i;
            entry.table = alt ? 1 : 0;
            entry.memberName = member;
            if (alt && i == 0) {
                entry.label = "System & Battle Messages";
                entry.isCutscene = false;
                entry.sortOrder = 0;
            } else if (lower == "serifu_m_den.bin") {
                entry.label = "Witch's Den";
                entry.isCutscene = false;
                entry.sortOrder = 1;
            } else if (lower == "serifu_encounter.bin") {
                entry.label = "Neutral Encounters";
                entry.isCutscene = false;
                entry.sortOrder = 2;
            } else if (lower == "serifu_present.bin") {
                entry.label = "Item Gifts";
                entry.isCutscene = false;
                entry.sortOrder = 3;
            } else if (lower == "serifu_reconfirm.bin") {
                entry.label = "Confirmation Prompts";
                entry.isCutscene = false;
                entry.sortOrder = 4;
            } else if (lower == "serifu_tuto_1.bin") {
                entry.label = "Tutorial · Main";
                entry.isCutscene = false;
                entry.sortOrder = 5;
            } else if (lower == "serifu_t_info1.bin") {
                entry.label = "Tutorial · Town Info";
                entry.isCutscene = false;
                entry.sortOrder = 6;
            } else if (const auto m = infoRe.match(member); m.hasMatch()) {
                const int key = m.captured(1).toInt();
                entry.label = QString("Town Info · %1").arg(scenarioNameFor(key));
                entry.isCutscene = false;
                entry.sortOrder = 100 + key;
            } else if (const auto m = afterRe.match(member); m.hasMatch()) {
                const int key = m.captured(1).toInt();
                entry.label = QString("Post-Liberation Town · %1").arg(scenarioNameFor(key));
                entry.isCutscene = false;
                entry.sortOrder = 200 + key;
            } else {
                QString stem = member;
                if (stem.endsWith(".bin", Qt::CaseInsensitive))
                    stem.chop(4);
                entry.label = alt ? QString("Alternate Archive %1%2").arg(i).arg(stem.isEmpty() ? QString() : " · " + stem)
                                  : QString("Cutscene Archive %1%2").arg(i).arg(stem.isEmpty() ? QString() : " · " + stem);
                entry.isCutscene = true;
                entry.sortOrder = 1000 + (alt ? 600 : 0) + i;
            }
            catalog_ << entry;
        }
    }
    std::stable_sort(catalog_.begin(), catalog_.end(), [](const auto &a, const auto &b) {
        if (a.sortOrder != b.sortOrder) return a.sortOrder < b.sortOrder;
        return a.selector < b.selector;
    });
}

void DialogueInspector::populateArchiveCombo(int keepSelector, int keepTable) {
    const QSignalBlocker block(archives_);
    archives_->clear();
    const bool includeCutscenes = showCutscenes_ && showCutscenes_->isChecked();
    int matchIndex = -1;
    for (const auto &c : catalog_) {
        if (c.isCutscene && !includeCutscenes)
            continue;
        archives_->addItem(c.label, c.selector);
        const int idx = archives_->count() - 1;
        archives_->setItemData(idx, c.table, Qt::UserRole + 1);
        archives_->setItemData(idx, c.memberName, Qt::UserRole + 2);
        if (c.selector == keepSelector && c.table == keepTable)
            matchIndex = idx;
    }
    if (matchIndex >= 0)
        archives_->setCurrentIndex(matchIndex);
    else if (archives_->count() > 0)
        archives_->setCurrentIndex(0);
}

QString DialogueInspector::formatEntryRow(int index, const QByteArray &raw) const {
    const QString summary = plainSummaryLine(raw);
    return QString("%1  ·  %2").arg(index).arg(summary.left(84));
}

void DialogueInspector::loadArchive(int row) {
    const QSignalBlocker sourceBlock(source_);
    const QSignalBlocker spkBlock(plainSpeaker_);
    const QSignalBlocker plyBlock(plainPlayerSpeaker_);
    const QSignalBlocker txtBlock(plainText_);
    archive_.reset();
    currentEnvelope_.reset();
    entries_->clear();
    source_->clear();
    plainSpeaker_->clear();
    plainText_->clear();
    setProperty("archiveSelector", -1);
    setProperty("archiveTable", -1);
    setProperty("entryIndex", -1);
    if (archives_->currentIndex() < 0) {
        status_->setText("No dialogue archives.");
        return;
    }
    try {
        const int selector = archives_->currentData().toInt();
        const bool alternate = archives_->currentData(Qt::UserRole + 1).toInt() == 1;
        auto archive = DialogueArchive::load(rom_, selector,
                                             alternate ? DialogueArchive::Table::Alternate
                                                       : DialogueArchive::Table::Primary);
        const QSignalBlocker block(entries_);
        archive_ = archive;
        for (int i = 0; i < count(); ++i) {
            const auto raw = bytes(i);
            const auto summary = plainSummaryLine(raw);
            const auto rawDisplay = display(raw);
            auto item = new QListWidgetItem(formatEntryRow(i, raw), entries_);
            item->setData(Qt::UserRole, summary);
            item->setData(Qt::UserRole + 1, rawDisplay);
            item->setToolTip(summary);
        }
        archive_ = std::move(archive);
        setProperty("archiveSelector", selector);
        setProperty("archiveTable", alternate ? 1 : 0);
        entries_->setCurrentRow(qBound(0, row, count() - 1));
    } catch (const std::exception &e) {
        status_->setText(QString::fromUtf8(e.what()));
        return;
    }
    showEntry();
}

namespace {
std::optional<QString> matchEnvelopeSuffix(const QString &source) {
    for (const char *cand : {"\"@a@s@c", "\"@a@c", "\"@s@c", "\"@p@c"})
        if (source.endsWith(QLatin1String(cand)))
            return QString::fromLatin1(cand);
    return {};
}
} // namespace

void DialogueInspector::showEntry() {
    syncingUi_ = true;
    const QSignalBlocker sourceBlock(source_);
    const QSignalBlocker spkBlock(plainSpeaker_);
    const QSignalBlocker plyBlock(plainPlayerSpeaker_);
    const QSignalBlocker txtBlock(plainText_);
    validity(true);
    restore_->setEnabled(archive_ && entries_->currentRow() >= 0 &&
                         entries_->currentRow() < archive_->entryCount());
    source_->clear();
    plainSpeaker_->clear();
    plainPlayerSpeaker_->setChecked(false);
    plainText_->clear();
    currentEnvelope_.reset();
    setProperty("entryIndex", -1);
    if (!archive_ || entries_->currentRow() < 0) {
        syncingUi_ = false;
        updateEditorMode();
        return;
    }
    const int entry = entries_->currentRow();
    const auto text = bytes(entry);
    source_->setPlainText(display(text));
    setProperty("entryIndex", entry);

    // Try parsing into a clean plain-text envelope preserving native prefix & suffix.
    auto parsePlain = [](const QByteArray &raw) -> std::optional<PlainEnvelope> {
        for (unsigned char ch : raw)
            if (ch < 32 || ch > 126)
                return {};
        QString s = QString::fromLatin1(raw);
        PlainEnvelope env;
        while (s.size() >= 2 && s[0] == '@' && QString("xku*").contains(s[1])) {
            env.prefix += s.left(2);
            s.remove(0, 2);
        }
        const auto suffix = matchEnvelopeSuffix(s);
        if (!suffix)
            return {};
        env.suffix = *suffix;
        s.chop(suffix->size());

        QString body;
        if (s.startsWith('"')) {
            env.hasSpeaker = false;
            body = s.mid(1);
        } else {
            const int split = s.indexOf("@n\"");
            if (split < 1)
                return {};
            const QString spk = s.left(split);
            if (spk == "@%0") {
                env.playerSpeaker = true;
                env.speaker = "Magnus";
            } else {
                if (spk.size() > 28)
                    return {};
                for (QChar ch : spk)
                    if (QString("@{}").contains(ch))
                        return {};
                env.speaker = spk;
            }
            env.hasSpeaker = true;
            body = s.mid(split + 3);
        }

        // Convert body tokens to clean plain text; bail out if any complex tag appears.
        QString plain;
        for (int i = 0; i < body.size();) {
            if (body.mid(i, 5) == "@p@c ") {
                env.spaceAfterBreak = true;
                plain += "\n\n";
                i += 5;
            } else if (body.mid(i, 4) == "@p@c") {
                plain += "\n\n";
                i += 4;
            } else if (body.mid(i, 3) == "@n ") {
                env.spaceAfterBreak = true;
                plain += '\n';
                i += 3;
            } else if (body.mid(i, 2) == "@n") {
                plain += '\n';
                i += 2;
            } else if (body.mid(i, 5) == "{T05}") {
                plain += "...";
                i += 5;
            } else if (isMacroAt(body, i)) {
                plain += body.mid(i, 3);
                i += 3;
            } else if (body[i] == '@' || body[i] == '{' || body[i] == '}') {
                return {};
            } else {
                plain += body[i];
                ++i;
            }
        }
        env.text = plain;
        return env;
    };

    currentEnvelope_ = parsePlain(text);
    if (currentEnvelope_) {
        plainPlayerSpeaker_->setChecked(currentEnvelope_->playerSpeaker);
        plainSpeaker_->setText(currentEnvelope_->playerSpeaker ? QString("Magnus")
                                                               : currentEnvelope_->speaker);
        plainSpeaker_->setEnabled(project_ != nullptr && !currentEnvelope_->playerSpeaker);
        plainText_->setPlainText(currentEnvelope_->text);
    }
    syncingUi_ = false;
    updateEditorMode();
    updateFitStatus();
    status_->setText(QString("%1 · %2 · entry %3 of %4 · %5 source bytes")
                         .arg(archives_->currentText())
                         .arg(archive_->name())
                         .arg(entry)
                         .arg(count())
                         .arg(text.size()));
}

void DialogueInspector::updateEditorMode() {
    if (!editorStack_) return;
    const bool forceRaw = rawMode_ && rawMode_->isChecked();
    const bool hasEntry = archive_.has_value() && entries_->currentRow() >= 0;
    const bool useRaw = forceRaw || (hasEntry && !currentEnvelope_.has_value());
    editorStack_->setCurrentIndex(useRaw ? 1 : 0);
    if (rawFallbackNote_)
        rawFallbackNote_->setVisible(!forceRaw && hasEntry && !currentEnvelope_.has_value());
}

void DialogueInspector::updateFitStatus() {
    if (!fitStatus_) return;
    if (!currentEnvelope_) {
        fitStatus_->clear();
        return;
    }
    RichDialogueFields fields;
    fields.playerSpeaker = plainPlayerSpeaker_->isChecked();
    fields.speaker = fields.playerSpeaker ? QString("Magnus") : plainSpeaker_->text().trimmed();
    fields.text = plainText_->toPlainText();
    if (fields.text.trimmed().isEmpty()) {
        fitStatus_->setText("Enter dialogue text.");
        return;
    }
    const auto rep = Dialogues::measureRichSpoken(rom_, fields);
    int maxPx = 0;
    for (const auto &line : rep.lines)
        maxPx = qMax(maxPx, line.pixelWidth);
    if (rep.exceedsMaxPages) {
        fitStatus_->setText(QString("Warning: %1 pages (maximum 8 pages per entry).").arg(rep.pageCount));
        fitStatus_->setStyleSheet("color: #9c2b23;");
    } else if (rep.hasWidthOverflow) {
        fitStatus_->setText(
            QString("%1 page%2 · longest line %3 / 196 px (exceeds dialogue box width; click Auto-wrap).")
                .arg(rep.pageCount)
                .arg(rep.pageCount == 1 ? "" : "s")
                .arg(maxPx));
        fitStatus_->setStyleSheet("color: #8f4f00;");
    } else {
        fitStatus_->setText(
            QString("%1 page%2 · longest line %3 / 196 px · Fits dialogue box")
                .arg(rep.pageCount)
                .arg(rep.pageCount == 1 ? "" : "s")
                .arg(maxPx));
        fitStatus_->setStyleSheet("color: #5c4a32;");
    }
}

void DialogueInspector::applyFilterOrGlobalSearch() {
    const QString query = search_->text().trimmed();
    if (!searchAll_->isChecked() || query.size() < 2) {
        listStack_->setCurrentWidget(entries_);
        for (int i = 0; i < entries_->count(); ++i) {
            auto item = entries_->item(i);
            const bool hit = query.isEmpty() ||
                             item->data(Qt::UserRole).toString().contains(query, Qt::CaseInsensitive) ||
                             item->data(Qt::UserRole + 1).toString().contains(query, Qt::CaseInsensitive) ||
                             QString::number(i).contains(query);
            item->setHidden(!hit);
        }
        return;
    }
    listStack_->setCurrentWidget(globalResults_);
    globalResults_->clear();
    int hits = 0;
    constexpr int maxHits = 250;
    for (int a = 0; a < archives_->count() && hits < maxHits; ++a) {
        const int sel = archives_->itemData(a).toInt();
        const int tblInt = archives_->itemData(a, Qt::UserRole + 1).toInt();
        const auto tbl = tblInt ? DialogueArchive::Table::Alternate : DialogueArchive::Table::Primary;
        const QString arcLabel = archives_->itemText(a);
        try {
            int n = 0;
            const DialogueArchive *cached = nullptr;
            if (project_) {
                n = project_->dialogues()->entryCount(tbl, sel);
            } else {
                const quint32 key = Dialogues::identity(tbl, sel);
                if (!readOnlyCache_.contains(key))
                    readOnlyCache_.insert(key, DialogueArchive::load(rom_, sel, tbl));
                cached = &readOnlyCache_[key];
                n = cached->entryCount();
            }
            for (int i = 0; i < n && hits < maxHits; ++i) {
                const QByteArray raw = project_ ? project_->dialogues()->entry(tbl, sel, i) : cached->entry(i);
                const QString summary = plainSummaryLine(raw);
                if (summary.contains(query, Qt::CaseInsensitive) ||
                    display(raw).contains(query, Qt::CaseInsensitive)) {
                    auto *item = new QListWidgetItem(
                        QString("[%1] #%2 · %3").arg(arcLabel).arg(i).arg(summary.left(76)),
                        globalResults_);
                    item->setData(Qt::UserRole, sel);
                    item->setData(Qt::UserRole + 1, tblInt);
                    item->setData(Qt::UserRole + 2, i);
                    item->setToolTip(QString("%1 · Entry %2\n%3").arg(arcLabel).arg(i).arg(summary));
                    ++hits;
                }
            }
        } catch (const std::exception &) {
        }
    }
    if (hits == 0) {
        auto *empty = new QListWidgetItem("No matching dialogue entries found.", globalResults_);
        empty->setFlags(Qt::NoItemFlags);
    }
}

void DialogueInspector::setReturnCallback(const QString &label, std::function<void()> callback) {
    returnCallback_ = std::move(callback);
    if (!returnBar_ || !returnButton_)
        return;
    if (!returnCallback_) {
        returnBar_->hide();
        return;
    }
    returnButton_->setText(label.isEmpty() ? QString("← Back to Cutscene") : label);
    returnBar_->show();
}

void DialogueInspector::selectEntry(int selector, int entry) {
    if (property("invalidEdits").toBool())
        return;
    const QSignalBlocker sourceBlock(source_);
    const int group = entry >= 0 && entry <= 0xffff ? entry & 0xc000 : -1;
    const bool supported = group == 0 || group == 0x8000;
    const int tableVal = group == 0x8000 ? 1 : 0;
    auto findInCombo = [&]() -> int {
        for (int i = 0; i < archives_->count(); ++i)
            if (archives_->itemData(i).toInt() == selector &&
                archives_->itemData(i, Qt::UserRole + 1).toInt() == tableVal)
                return i;
        return -1;
    };
    int index = -1;
    if (supported) {
        entry &= 0x3fff;
        index = findInCombo();
        if (index < 0 && showCutscenes_ && !showCutscenes_->isChecked()) {
            // Auto-enable cutscene archives when jumping to a cutscene entry from Cutscenes or Change Report.
            bool existsInCatalog = false;
            for (const auto &c : catalog_)
                if (c.selector == selector && c.table == tableVal) {
                    existsInCatalog = true;
                    break;
                }
            if (existsInCatalog) {
                const QSignalBlocker cbBlock(showCutscenes_);
                showCutscenes_->setChecked(true);
                populateArchiveCombo(selector, tableVal);
                index = findInCombo();
            }
        }
    }
    if (index < 0) {
        const QSignalBlocker block(archives_);
        archives_->setCurrentIndex(-1);
        archive_.reset();
        currentEnvelope_.reset();
        entries_->clear();
        source_->clear();
        plainSpeaker_->clear();
        plainText_->clear();
        setProperty("archiveSelector", -1);
        setProperty("archiveTable", -1);
        setProperty("entryIndex", -1);
        status_->setText(
            supported ? QString("Archive %1 is not present in the current ROM.").arg(selector)
                      : "This dialogue entry selects an unresolved archive table group.");
        return;
    }
    if (archives_->currentIndex() == index)
        loadArchive();
    else
        archives_->setCurrentIndex(index);
    if (!archive_)
        return;
    if (entry < 0 || entry >= count()) {
        entries_->setCurrentRow(-1);
        status_->setText(QString("Entry %1 is outside archive %2.").arg(entry).arg(selector));
        return;
    }
    if (search_) {
        const QSignalBlocker sb(searchAll_);
        searchAll_->setChecked(false);
        listStack_->setCurrentWidget(entries_);
        search_->clear();
    }
    entries_->setCurrentRow(entry);
    entries_->scrollToItem(entries_->currentItem());
}

DialogueArchive::Table DialogueInspector::table() const {
    return archives_->currentData(Qt::UserRole + 1).toInt() ? DialogueArchive::Table::Alternate
                                                            : DialogueArchive::Table::Primary;
}
int DialogueInspector::count() const {
    return project_ ? project_->dialogues()->entryCount(table(), archives_->currentData().toInt())
                    : archive_->entryCount();
}
QByteArray DialogueInspector::bytes(int index) const {
    return project_ ? project_->dialogues()->entry(table(), archives_->currentData().toInt(), index)
                    : archive_->entry(index);
}
void DialogueInspector::validity(bool valid) {
    setProperty("invalidEdits", !valid);
    archives_->setEnabled(valid);
    entries_->setEnabled(valid);
    if (showCutscenes_)
        showCutscenes_->setEnabled(valid);
    if (searchAll_)
        searchAll_->setEnabled(valid);
    add_->setEnabled(valid && archive_ && count() < 16384);
    discard_->setEnabled(!valid);
}
void DialogueInspector::publish(const QString &label, const Dialogues &next) {
    if (next.json() == project_->dialogues()->json())
        return;
    const auto key = editing_ ? QString("%1/%2/%3")
                                    .arg(int(table()))
                                    .arg(archives_->currentData().toInt())
                                    .arg(entries_->currentRow())
                              : QString();
    undo_->push(
        new DialogueCommand(project_, label, project_->dialogues()->json(), next.json(), key));
}

void DialogueInspector::editPlain() {
    if (syncingUi_ || !project_ || !archive_ || entries_->currentRow() < 0 || !currentEnvelope_)
        return;
    try {
        PlainEnvelope env = *currentEnvelope_;
        env.playerSpeaker = plainPlayerSpeaker_->isChecked();
        env.speaker = env.playerSpeaker ? QString("@%0") : plainSpeaker_->text().trimmed();
        env.hasSpeaker = env.playerSpeaker || !env.speaker.isEmpty();
        if (!env.playerSpeaker && env.hasSpeaker) {
            if (env.speaker.size() > 28)
                throw Error("Speaker name must be 28 characters or fewer.");
            for (QChar ch : env.speaker)
                if (ch.unicode() < 32 || ch.unicode() > 126 || QString("@{}").contains(ch))
                    throw Error("Speaker name must use printable ASCII without @ or braces.");
        }
        QString body = plainText_->toPlainText();
        body.replace("\r\n", "\n").replace('\r', '\n');
        if (body.trimmed().isEmpty() || body.size() > 4096)
            throw Error("Enter dialogue text of 1 to 4096 characters.");
        for (int i = 0; i < body.size(); ++i) {
            const QChar ch = body[i];
            if (ch == '\n') continue;
            if (isMacroAt(body, i)) { i += 2; continue; }
            if (ch.unicode() < 32 || ch.unicode() > 126 || QString("@{}").contains(ch))
                throw Error("Use printable ASCII (and optional @%0..@%9 tokens) without braces in Plain text mode.");
        }
        const auto paragraphs = body.split(QRegularExpression("\\n[ \\t]*\\n"), Qt::SkipEmptyParts);
        QStringList encodedPages;
        const QString lineSep = env.spaceAfterBreak ? QString("@n ") : QString("@n");
        const QString pageSep = env.spaceAfterBreak ? QString("@p@c ") : QString("@p@c");
        for (const auto &para : paragraphs) {
            QStringList lines = para.split('\n');
            for (QString &line : lines)
                line.replace("...", "{T05}");
            int cur = 0;
            while (cur < lines.size()) {
                const int cap = (encodedPages.isEmpty() && env.hasSpeaker) ? 2 : 3;
                encodedPages << lines.mid(cur, cap).join(lineSep);
                cur += cap;
            }
        }
        if (encodedPages.isEmpty())
            throw Error("Enter dialogue text.");
        if (encodedPages.size() > 8)
            throw Error("Dialogue exceeds 8 pages. Shorten it or switch to Raw control codes.");

        QString encoded = env.prefix;
        if (env.hasSpeaker)
            encoded += env.speaker + "@n\"";
        else
            encoded += "\"";
        encoded += encodedPages.join(pageSep);
        encoded += env.suffix;

        const QByteArray raw = encoded.toLatin1();
        auto next = *project_->dialogues();
        next.setEntry(table(), archives_->currentData().toInt(), entries_->currentRow(), raw);
        validity(true);
        editing_ = true;
        publish("Edit dialogue text", next);
        editing_ = false;
        currentEnvelope_->playerSpeaker = env.playerSpeaker;
        currentEnvelope_->speaker = env.playerSpeaker ? QString("Magnus") : env.speaker;
        currentEnvelope_->hasSpeaker = env.hasSpeaker;
        currentEnvelope_->text = body;
        {
            const QSignalBlocker sb(source_);
            source_->setPlainText(display(raw));
        }
        if (auto *item = entries_->currentItem()) {
            const auto summary = plainSummaryLine(raw);
            item->setText(formatEntryRow(entries_->currentRow(), raw));
            item->setData(Qt::UserRole, summary);
            item->setData(Qt::UserRole + 1, display(raw));
            item->setToolTip(summary);
        }
        updateFitStatus();
        status_->setText(QString("Entry %1 updated in project · %2 source bytes")
                             .arg(entries_->currentRow())
                             .arg(raw.size()));
    } catch (const std::exception &e) {
        editing_ = false;
        validity(false);
        status_->setText(QString("Invalid edit: %1 Save and export are blocked until corrected.")
                             .arg(QString::fromUtf8(e.what())));
    }
    if (changed_)
        changed_();
}

void DialogueInspector::editSource() {
    if (syncingUi_ || !project_ || !archive_ || entries_->currentRow() < 0)
        return;
    try {
        const auto text = parse(source_->toPlainText());
        auto next = *project_->dialogues();
        next.setEntry(table(), archives_->currentData().toInt(), entries_->currentRow(), text);
        validity(true);
        editing_ = true;
        publish("Edit dialogue text", next);
        editing_ = false;
        if (auto *item = entries_->currentItem()) {
            const auto summary = plainSummaryLine(text);
            item->setText(formatEntryRow(entries_->currentRow(), text));
            item->setData(Qt::UserRole, summary);
            item->setData(Qt::UserRole + 1, source_->toPlainText());
            item->setToolTip(summary);
        }
        status_->setText(QString("Entry %1 updated in project · %2 source bytes")
                             .arg(entries_->currentRow())
                             .arg(text.size()));
    } catch (const std::exception &e) {
        editing_ = false;
        validity(false);
        status_->setText(QString("Invalid edit: %1 Save and export are blocked until corrected.")
                             .arg(QString::fromUtf8(e.what())));
    }
    if (changed_)
        changed_();
}
} // namespace lordly
