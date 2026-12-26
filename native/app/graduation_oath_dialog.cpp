#include "app/graduation_oath_dialog.h"
#include "app/content_refresh.h"
#include "app/squad_members_editor.h"
#include "engine/scenario_resources.h"
#include "engine/squad_members.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QUndoStack>
#include <QVBoxLayout>
#include <cmath>

namespace lordly {
namespace {
class GraduationOathCommand final : public DomainUndoCommand {
  public:
    GraduationOathCommand(Project *project, QJsonObject before, QJsonObject after,
                          std::function<void()> changed)
        : DomainUndoCommand("Edit graduation oath & starting squads", Domain::Events),
          project_(project), before_(std::move(before)), after_(std::move(after)),
          changed_(std::move(changed)) {}
    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

  private:
    void apply(const QJsonObject &state) {
        project_->setGraduationOath(state);
        if (changed_) changed_();
    }
    Project *project_;
    QJsonObject before_, after_;
    std::function<void()> changed_;
};

QFrame *makeInfoCard(const QString &title, const QString &htmlBody, const QString &objectName) {
    auto *card = new QFrame;
    card->setObjectName(objectName);
    card->setStyleSheet(
        QString("QFrame#%1 { background: #f8efe0; border: 1px solid #cbb07a; "
                "border-left: 3px solid #982018; border-radius: 5px; }")
            .arg(objectName));
    auto *lay = new QVBoxLayout(card);
    lay->setContentsMargins(10, 8, 10, 8);
    lay->setSpacing(4);
    auto *head = new QLabel(title, card);
    head->setStyleSheet("QLabel { font-weight: 700; color: #3b2410; background: transparent; border: none; }");
    lay->addWidget(head);
    auto *body = new QLabel(htmlBody, card);
    body->setWordWrap(true);
    body->setTextFormat(Qt::RichText);
    body->setStyleSheet("QLabel { font-size: 11px; color: #4a3723; background: transparent; border: none; }");
    lay->addWidget(body);
    return card;
}

void clearLayout(QLayout *lay) {
    if (!lay) return;
    while (QLayoutItem *it = lay->takeAt(0)) {
        if (auto *w = it->widget()) {
            w->hide();
            w->deleteLater();
            delete it;
        } else if (auto *sub = it->layout()) {
            clearLayout(sub);
            delete sub; // QLayout inherits QLayoutItem, so sub == it.
        } else {
            delete it;
        }
    }
}

void addSectionHeaderItem(QListWidget *list, const QString &title) {
    auto *hdr = new QListWidgetItem(title);
    hdr->setFlags(Qt::NoItemFlags);
    hdr->setData(Qt::UserRole, QString{});
    auto f = hdr->font();
    f.setBold(true);
    hdr->setFont(f);
    hdr->setBackground(QColor("#e3cda1"));
    hdr->setForeground(QColor("#5a3b18"));
    list->addItem(hdr);
}

void addMutedHintItem(QListWidget *list, const QString &text) {
    auto *it = new QListWidgetItem("  " + text);
    it->setFlags(Qt::NoItemFlags);
    it->setData(Qt::UserRole, QString{});
    auto f = it->font();
    f.setItalic(true);
    it->setFont(f);
    it->setForeground(QColor("#7b6246"));
    list->addItem(it);
}

QString statHeaderTooltip(int stat) {
    static const QStringList tips = {
        "Max HP adjustment. Combined with a built-in bell-curved random roll of +5.0 to +9.95 (avg +7.5), capped at 999.",
        "Strength (STR) adjustment. Combined with a built-in bell-curved random roll of +3.5 to +6.96 (avg +5.25), capped at 999.",
        "Vitality (VIT) adjustment. Combined with a built-in bell-curved random roll of +3.5 to +6.96 (avg +5.25), capped at 999.",
        "Intelligence (INT) adjustment. Combined with a built-in bell-curved random roll of +3.5 to +6.96 (avg +5.25), capped at 999.",
        "Mentality (MEN) adjustment. Combined with a built-in bell-curved random roll of +3.5 to +6.96 (avg +5.25), capped at 999.",
        "Agility (AGI) adjustment. Combined with a built-in bell-curved random roll of +3.5 to +6.96 (avg +5.25), capped at 999.",
        "Dexterity (DEX) adjustment. Combined with a built-in bell-curved random roll of +3.5 to +6.96 (avg +5.25), capped at 999.",
        "Luck (LUCK) adjustment. Combined with a built-in bell-curved random roll of +5.0 to +9.95 (avg +7.5), clamped to 0..100.",
    };
    return (stat >= 0 && stat < tips.size()) ? tips[stat] : QString{};
}
} // namespace

GraduationOathDialog::GraduationOathDialog(Project *project, QWidget *parent,
                                           std::function<void()> openEventRow1)
    : QDialog(parent), project_(project), openEventRow1_(std::move(openEventRow1)) {
    setObjectName("graduationOathDialog");
    setWindowTitle("Graduation Oath, Gifts & Starting Squads");
    resize(1260, 760);
    setMinimumSize(1000, 640);
    project_->loadGraduationOath();
    working_ = *project_->graduationOath();
    try {
        baseEnemies_ = ScenarioResources::load(project_->rom()).enemyData();
    } catch (const Error &) {
    }

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(10, 10, 10, 10);
    outer->setSpacing(8);

    auto *headerRow = new QHBoxLayout;
    headerRow->setSpacing(8);
    auto *intro = new QLabel(
        "Configure the Graduation Ceremony quiz, Archbishop Odiron's gift equipment, Magnus's squad, "
        "quiz-chosen and extra starting squads, and starting stat adjustments.");
    intro->setWordWrap(true);
    intro->setStyleSheet("color: #4a3723;");
    headerRow->addWidget(intro, 1);
    if (openEventRow1_) {
        auto *openRow1 = new QPushButton("Opening Event (Row 1)…");
        openRow1->setObjectName("graduationOpenEventRow1");
        openRow1->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        openRow1->setToolTip(
            "Jump to Event Row 1 to edit starting Pedra flags (Flags 5..8), starting spare supplies, and the opening event flow.");
        connect(openRow1, &QPushButton::clicked, this, [this] {
            if (openEventRow1_) openEventRow1_();
            reject();
        });
        headerRow->addWidget(openRow1);
    }
    auto *restoreBtn = new QPushButton("Restore retail");
    restoreBtn->setObjectName("graduationRestoreRetail");
    restoreBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    restoreBtn->setToolTip(
        "Reset all four tabs in this dialog back to the unmodified retail ROM defaults. Changes take effect only when you click Apply.");
    connect(restoreBtn, &QPushButton::clicked, this, [this] {
        working_.restoreRetail();
        errorLabel_->clear();
        loadAllTabs();
    });
    headerRow->addWidget(restoreBtn);
    outer->addLayout(headerRow);

    tabs_ = new QTabWidget;
    tabs_->setObjectName("graduationOathTabs");
    outer->addWidget(tabs_, 1);

    // ---- Tab 1: Oath Questions ----
    {
        auto *tab = new QWidget;
        tab->setObjectName("graduationQuestionsTab");
        auto *lay = new QVBoxLayout(tab);
        lay->setContentsMargins(10, 10, 10, 10);
        lay->setSpacing(8);

        auto *top = new QHBoxLayout;
        top->setSpacing(6);
        top->addWidget(new QLabel("Question:"));
        questionCombo_ = new QComboBox;
        questionCombo_->setObjectName("graduationQuestionCombo");
        questionCombo_->setToolTip("Select which ceremony question to edit (supports 1 to 12 questions).");
        top->addWidget(questionCombo_, 1);

        addQuestionBtn_ = new QPushButton("+ Add question");
        addQuestionBtn_->setObjectName("graduationAddQuestion");
        addQuestionBtn_->setToolTip(
            "Append a new question to the Graduation Ceremony (up to 12). Cutscene 542 and Dialogue Archive 1 are synced automatically on ROM export.");
        top->addWidget(addQuestionBtn_);

        deleteQuestionBtn_ = new QPushButton("Delete question");
        deleteQuestionBtn_->setObjectName("graduationDeleteQuestion");
        deleteQuestionBtn_->setToolTip("Remove the currently selected question (at least 1 question is required).");
        top->addWidget(deleteQuestionBtn_);
        lay->addLayout(top);

        // Inline ceremony prompt & reply editor
        auto *dlgBox = new QGroupBox("Ceremony Dialogue (auto-synced to Cutscene 542 on export)");
        dlgBox->setObjectName("graduationDialogueBox");
        auto *dlgGrid = new QGridLayout(dlgBox);
        dlgGrid->setContentsMargins(8, 8, 8, 8);
        dlgGrid->setHorizontalSpacing(10);
        dlgGrid->setVerticalSpacing(6);

        auto *promptLbl = new QLabel("Odiron's prompt:");
        promptLbl->setToolTip("What Archbishop Odiron asks before showing the choice words. Press Enter for a line break.");
        promptEdit_ = new QPlainTextEdit;
        promptEdit_->setObjectName("graduationQuestionPromptEdit");
        promptEdit_->setFixedHeight(46);
        promptEdit_->setTabChangesFocus(true);
        promptEdit_->setToolTip(
            "Archbishop Odiron's spoken prompt for this question. New lines map to @n in-game; Dialogue Archive 1 and Cutscene 542 update automatically when exported.");

        auto *replyLbl = new QLabel("Magnus's reply:");
        replyLbl->setToolTip("Magnus's spoken oath after picking a choice. Use @%7 where the chosen word goes.");
        replyEdit_ = new QPlainTextEdit;
        replyEdit_->setObjectName("graduationQuestionReplyEdit");
        replyEdit_->setFixedHeight(46);
        replyEdit_->setTabChangesFocus(true);
        replyEdit_->setToolTip(
            "Magnus's oath response for this question. Put @%7 wherever the chosen word should be inserted (for example: I hold @%7 within my sword.).");

        dlgGrid->addWidget(promptLbl, 0, 0, Qt::AlignTop);
        dlgGrid->addWidget(promptEdit_, 0, 1);
        dlgGrid->addWidget(replyLbl, 0, 2, Qt::AlignTop);
        dlgGrid->addWidget(replyEdit_, 0, 3);
        dlgGrid->setColumnStretch(1, 1);
        dlgGrid->setColumnStretch(3, 1);
        lay->addWidget(dlgBox);

        auto *choiceHeaderRow = new QHBoxLayout;
        auto *choiceLbl = new QLabel(
            "Each choice word (1 to 35 printable ASCII characters) adds hidden points (0 to 255) to every archetype below.");
        choiceLbl->setWordWrap(true);
        choiceLbl->setStyleSheet("color: #4a3723; font-size: 11px;");
        choiceHeaderRow->addWidget(choiceLbl, 1);
        addChoiceBtn_ = new QPushButton("+ Add choice");
        addChoiceBtn_->setObjectName("graduationAddChoice");
        addChoiceBtn_->setToolTip(
            "Add another choice word to this question (2 to 8 choices; the in-game menu resizes automatically).");
        choiceHeaderRow->addWidget(addChoiceBtn_);
        lay->addLayout(choiceHeaderRow);

        optionsTable_ = new QTableWidget;
        optionsTable_->setObjectName("graduationOptionsTable");
        optionsTable_->verticalHeader()->hide();
        optionsTable_->setSelectionMode(QAbstractItemView::NoSelection);
        optionsTable_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        lay->addWidget(optionsTable_);

        auto *howCard = makeInfoCard(
            "How Quiz Placement Picks Your Rewards",
            "After the final question, the game totals every archetype's points and ranks them from "
            "<b>1st Place</b> (highest) to <b>4th Place</b>:<br/>"
            "&bull; <b>1st Place:</b> Grants its <b>1st-Place Main + Bonus Gifts</b>, <b>Starting Squad 1</b> (at Graduation), "
            "and selects the <b>Stat Bonuses</b> row applied to Magnus's squad and all 4 Oath starting squads.<br/>"
            "&bull; <b>2nd Place:</b> Grants its <b>2nd-Place Gifts</b> and <b>Starting Squad 2</b> (at Graduation).<br/>"
            "&bull; <b>3rd Place:</b> Grants its <b>3rd-Place Gifts</b> and <b>Starting Squad 3</b> (at Tenne Plains).<br/>"
            "&bull; <b>4th Place:</b> Grants <b>Starting Squad 4</b> (at Tenne Plains) plus any optional 4th-Place gifts.<br/>"
            "<i>Retail ranking rule:</i> After picking each rank, the game subtracts 32 points from that winner before picking the next rank, "
            "so an archetype leading by more than 32 points can win multiple ranks. Ties favor lower archetype numbers (Vanguard &gt; Arcane &gt; Agile &gt; Guardian).",
            "graduationHowRankingCard");
        lay->addWidget(howCard);
        lay->addStretch(1);

        connect(questionCombo_, &QComboBox::currentIndexChanged, this, [this](int idx) {
            if (!refreshing_ && idx >= 0) loadQuestion(idx);
        });
        connect(addQuestionBtn_, &QPushButton::clicked, this, [this] {
            try {
                const int newQ = working_.addQuestion({}, {});
                errorLabel_->clear();
                rebuildQuestionCombo(newQ);
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });
        connect(deleteQuestionBtn_, &QPushButton::clicked, this, [this] {
            const int q = questionCombo_->currentIndex();
            if (q < 0) return;
            try {
                working_.removeQuestion(q);
                errorLabel_->clear();
                rebuildQuestionCombo(qMin(q, working_.questionCount() - 1));
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });
        connect(promptEdit_, &QPlainTextEdit::textChanged, this, [this] {
            if (refreshing_) return;
            const int q = questionCombo_->currentIndex();
            if (q < 0 || q >= working_.questionCount()) return;
            try {
                working_.setQuestionPrompt(q, promptEdit_->toPlainText());
                const QSignalBlocker b(questionCombo_);
                questionCombo_->setItemText(q, working_.questionSummary(q));
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });
        connect(replyEdit_, &QPlainTextEdit::textChanged, this, [this] {
            if (refreshing_) return;
            const int q = questionCombo_->currentIndex();
            if (q < 0 || q >= working_.questionCount()) return;
            try {
                working_.setQuestionReply(q, replyEdit_->toPlainText());
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });
        connect(addChoiceBtn_, &QPushButton::clicked, this, [this] {
            const int q = questionCombo_->currentIndex();
            if (q < 0) return;
            try {
                working_.addChoice(q);
                errorLabel_->clear();
                loadQuestion(q);
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });
        tabs_->addTab(tab, "Oath Questions");
    }

    // ---- Tab 2: Gift Equipment ----
    {
        auto *tab = new QWidget;
        tab->setObjectName("graduationGiftsTab");
        auto *lay = new QVBoxLayout(tab);
        lay->setContentsMargins(10, 10, 10, 10);
        lay->setSpacing(8);

        auto *top = new QHBoxLayout;
        top->setSpacing(6);
        top->addWidget(new QLabel("Archetype:"));
        giftArchCombo_ = new QComboBox;
        giftArchCombo_->setObjectName("graduationGiftArchetypeCombo");
        giftArchCombo_->setToolTip("Choose which archetype's gift equipment lists to edit.");
        top->addWidget(giftArchCombo_, 1);

        giftAddArchBtn_ = new QPushButton("+ Add archetype…");
        giftAddArchBtn_->setObjectName("graduationAddArchetype");
        giftAddArchBtn_->setToolTip(
            "Add a new custom archetype (up to 16 total). Adds a score column to Oath Questions, gift sets here, 4 starting squad slots, and a Stat Bonuses row.");
        top->addWidget(giftAddArchBtn_);

        giftRenameArchBtn_ = new QPushButton("Rename…");
        giftRenameArchBtn_->setObjectName("graduationRenameArchetype");
        giftRenameArchBtn_->setToolTip("Rename the selected archetype's display label in the editor.");
        top->addWidget(giftRenameArchBtn_);

        giftDeleteArchBtn_ = new QPushButton("Delete");
        giftDeleteArchBtn_->setObjectName("graduationDeleteArchetype");
        giftDeleteArchBtn_->setToolTip("Delete a custom archetype (#5 and above). The 4 base retail archetypes cannot be deleted.");
        top->addWidget(giftDeleteArchBtn_);
        lay->addLayout(top);

        auto *giftCard = makeInfoCard(
            "How Odiron Combines Gift Equipment",
            "At the end of the quiz, Archbishop Odiron drops equipment straight into your army inventory by combining the matching lists "
            "from your <b>1st-Place (Main + Bonus)</b>, <b>2nd-Place</b>, <b>3rd-Place</b>, and optional <b>4th-Place</b> archetypes.<br/>"
            "<i>Example:</i> If Vanguard finishes 1st, Arcane 2nd, Agile 3rd, and Guardian 4th, you receive Vanguard's 1st-Place + Bonus items, "
            "Arcane's 2nd-Place items, Agile's 3rd-Place items, and any optional Guardian 4th-Place items.<br/>"
            "Add or remove items freely (up to 16 per list, 64 total awarded; supports all vanilla and custom equipment IDs 1 to 510). "
            "Duplicate items stack automatically (x2 to x99), and the in-game gift window scrolls cleanly past 4 rows.",
            "graduationGiftsExplainerCard");
        lay->addWidget(giftCard);

        giftTotalSummary_ = new QLabel;
        giftTotalSummary_->setObjectName("graduationGiftSummary");
        giftTotalSummary_->setStyleSheet("color: #5a4631; font-size: 11px; font-weight: 600;");
        lay->addWidget(giftTotalSummary_);

        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto *body = new QWidget;
        auto *bodyLay = new QVBoxLayout(body);
        bodyLay->setContentsMargins(0, 0, 4, 0);
        bodyLay->setSpacing(8);

        // Order: 1st Main, 1st Bonus, 2nd, 3rd, 4th (optional)
        auto makeTierBox = [&](const QString &objName, const QString &tip) -> QPair<QGroupBox *, QVBoxLayout *> {
            auto *box = new QGroupBox;
            box->setObjectName(objName);
            box->setToolTip(tip);
            auto *boxLay = new QVBoxLayout(box);
            boxLay->setContentsMargins(10, 8, 10, 8);
            boxLay->setSpacing(6);
            bodyLay->addWidget(box);
            return {box, boxLay};
        };

        auto [b0, l0] = makeTierBox(
            "graduationRankTierBox_0",
            "Awarded when this archetype finishes in 1st Place (highest score after the final question).");
        rankGiftBoxes_[0] = b0;
        rankGiftLayouts_[0] = l0;

        auto [bb, lb] = makeTierBox(
            "graduationBonusBox",
            "Extra bonus equipment awarded alongside 1st-Place Main Gifts whenever this archetype finishes in 1st Place.");
        bonusGiftBox_ = bb;
        bonusGiftLayout_ = lb;

        auto [b1, l1] = makeTierBox(
            "graduationRankTierBox_1",
            "Awarded when this archetype finishes in 2nd Place.");
        rankGiftBoxes_[1] = b1;
        rankGiftLayouts_[1] = l1;

        auto [b2, l2] = makeTierBox(
            "graduationRankTierBox_2",
            "Awarded when this archetype finishes in 3rd Place.");
        rankGiftBoxes_[2] = b2;
        rankGiftLayouts_[2] = l2;

        auto [b3, l3] = makeTierBox(
            "graduationRankTierBox_3",
            "Optional gift list awarded when this archetype finishes in 4th Place (empty in retail).");
        rankGiftBoxes_[3] = b3;
        rankGiftLayouts_[3] = l3;

        bodyLay->addStretch(1);
        scroll->setWidget(body);
        lay->addWidget(scroll, 1);

        connect(giftArchCombo_, &QComboBox::currentIndexChanged, this, [this](int idx) {
            if (!refreshing_ && idx >= 0) loadGifts(idx);
        });
        connect(giftAddArchBtn_, &QPushButton::clicked, this, &GraduationOathDialog::addArchetypeInteractive);
        connect(giftRenameArchBtn_, &QPushButton::clicked, this, [this] {
            renameArchetypeInteractive(giftArchCombo_->currentIndex());
        });
        connect(giftDeleteArchBtn_, &QPushButton::clicked, this, [this] {
            deleteArchetypeInteractive(giftArchCombo_->currentIndex());
        });
        tabs_->addTab(tab, "Gift Equipment");
    }

    // ---- Tab 3: Starting Squads & Custom Templates ----
    {
        auto *tab = new QWidget;
        tab->setObjectName("graduationSquadsTab");
        auto *split = new QSplitter(Qt::Horizontal, tab);
        split->setObjectName("graduationSquadsSplitter");
        split->setHandleWidth(6);
        split->setChildrenCollapsible(false);
        auto *tabLay = new QVBoxLayout(tab);
        tabLay->setContentsMargins(8, 8, 8, 8);
        tabLay->addWidget(split, 1);

        auto *leftPanel = new QWidget;
        leftPanel->setMinimumWidth(285);
        leftPanel->setMaximumWidth(350);
        auto *leftLay = new QVBoxLayout(leftPanel);
        leftLay->setContentsMargins(0, 0, 0, 0);
        leftLay->setSpacing(6);
        auto *leftTitle = new QLabel("Starting Squads & Templates");
        leftTitle->setStyleSheet("font-weight: bold;");
        leftLay->addWidget(leftTitle);

        squadList_ = new QListWidget;
        squadList_->setObjectName("graduationSquadList");
        squadList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        squadList_->setTextElideMode(Qt::ElideRight);
        squadList_->setToolTip("Select Magnus, an Extra Starting Squad, an Archetype Oath Squad, or a reusable Custom Template to edit.");
        leftLay->addWidget(squadList_, 1);

        auto *extraBtns = new QHBoxLayout;
        extraBtns->setSpacing(4);
        addExtraSquadBtn_ = new QPushButton("+ Add starting squad…");
        addExtraSquadBtn_->setObjectName("graduationAddExtraSquad");
        addExtraSquadBtn_->setToolTip(
            "Add an additional starting squad that joins at Graduation or Tenne Plains (Always or when a chosen archetype finishes in a chosen rank).");
        removeExtraSquadBtn_ = new QPushButton("Remove squad");
        removeExtraSquadBtn_->setObjectName("graduationRemoveExtraSquad");
        removeExtraSquadBtn_->setToolTip("Remove the selected Extra Starting Squad.");
        extraBtns->addWidget(addExtraSquadBtn_);
        extraBtns->addWidget(removeExtraSquadBtn_);
        leftLay->addLayout(extraBtns);

        auto *tplBtns1 = new QHBoxLayout;
        tplBtns1->setSpacing(4);
        newTplBtn_ = new QPushButton("New template…");
        newTplBtn_->setObjectName("graduationNewTemplate");
        newTplBtn_->setToolTip("Create a new reusable recruitment template (usable in starting squads and Story Event Recruit actions).");
        dupTplBtn_ = new QPushButton("Duplicate…");
        dupTplBtn_->setObjectName("graduationDuplicateTemplate");
        dupTplBtn_->setToolTip("Copy the currently displayed squad into a new reusable Custom Recruitment Template.");
        tplBtns1->addWidget(newTplBtn_);
        tplBtns1->addWidget(dupTplBtn_);
        leftLay->addLayout(tplBtns1);

        auto *tplBtns2 = new QHBoxLayout;
        tplBtns2->setSpacing(4);
        renameTplBtn_ = new QPushButton("Rename…");
        renameTplBtn_->setObjectName("graduationRenameTemplate");
        renameTplBtn_->setToolTip("Rename the selected Custom Recruitment Template.");
        deleteTplBtn_ = new QPushButton("Delete");
        deleteTplBtn_->setObjectName("graduationDeleteTemplate");
        deleteTplBtn_->setToolTip("Delete the selected Custom Recruitment Template.");
        tplBtns2->addWidget(renameTplBtn_);
        tplBtns2->addWidget(deleteTplBtn_);
        leftLay->addLayout(tplBtns2);
        split->addWidget(leftPanel);

        auto *rightScroll = new QScrollArea;
        rightScroll->setWidgetResizable(true);
        rightScroll->setFrameShape(QFrame::NoFrame);
        auto *rightPanel = new QWidget;
        auto *rightLay = new QVBoxLayout(rightPanel);
        rightLay->setContentsMargins(6, 0, 6, 0);
        rightLay->setSpacing(8);

        squadHeading_ = new QLabel;
        squadHeading_->setObjectName("graduationSquadHeading");
        auto hf = squadHeading_->font();
        hf.setBold(true);
        hf.setPointSize(hf.pointSize() + 1);
        squadHeading_->setFont(hf);
        rightLay->addWidget(squadHeading_);

        // Extra starting squad metadata panel (only shown when editing an Extra Starting Squad)
        extraMetaBox_ = new QGroupBox("Extra Starting Squad Rules");
        extraMetaBox_->setObjectName("graduationExtraSquadMeta");
        auto *metaGrid = new QGridLayout(extraMetaBox_);
        metaGrid->setContentsMargins(8, 8, 8, 8);
        metaGrid->setHorizontalSpacing(8);
        metaGrid->setVerticalSpacing(6);

        extraNameEdit_ = new QLineEdit;
        extraNameEdit_->setObjectName("graduationExtraSquadName");
        extraNameEdit_->setMaxLength(64);
        extraNameEdit_->setToolTip("Display name for this extra starting squad in the editor.");
        extraJoinCombo_ = new QComboBox;
        extraJoinCombo_->setObjectName("graduationExtraSquadJoin");
        extraJoinCombo_->addItem("Graduation (Event Row 1)", int(StartingJoinPoint::Graduation));
        extraJoinCombo_->addItem("Tenne Plains (Event Row 4)", int(StartingJoinPoint::TennePlains));
        extraJoinCombo_->setToolTip("Choose whether this squad joins immediately at Graduation or upon entering Tenne Plains.");

        extraCondArchCombo_ = new QComboBox;
        extraCondArchCombo_->setObjectName("graduationExtraSquadCondArch");
        extraCondArchCombo_->setToolTip("Choose 'Always' to grant this squad every playthrough, or tie it to a specific archetype finishing in a chosen rank.");
        extraCondRankLabel_ = new QLabel("finishes:");
        extraCondRankCombo_ = new QComboBox;
        extraCondRankCombo_->setObjectName("graduationExtraSquadCondRank");
        for (int r = 0; r < 4; ++r)
            extraCondRankCombo_->addItem(GraduationOath::rankOrdinal(r), r);
        extraCondRankCombo_->setToolTip("Which quiz placement triggers this squad.");

        extraBonusCheck_ = new QCheckBox("Apply 1st-place Stat Bonuses to non-Soldier members");
        extraBonusCheck_->setObjectName("graduationExtraSquadBonus");
        extraBonusCheck_->setToolTip(
            "When checked, every non-Soldier unit in this squad receives the 1st-place archetype's Stat Bonuses plus the built-in random starting roll.");

        metaGrid->addWidget(new QLabel("Name:"), 0, 0);
        metaGrid->addWidget(extraNameEdit_, 0, 1);
        metaGrid->addWidget(new QLabel("Joins at:"), 0, 2);
        metaGrid->addWidget(extraJoinCombo_, 0, 3);
        metaGrid->addWidget(new QLabel("When:"), 1, 0);
        metaGrid->addWidget(extraCondArchCombo_, 1, 1);
        metaGrid->addWidget(extraCondRankLabel_, 1, 2);
        metaGrid->addWidget(extraCondRankCombo_, 1, 3);
        metaGrid->addWidget(extraBonusCheck_, 2, 0, 1, 4);
        metaGrid->setColumnStretch(1, 1);
        metaGrid->setColumnStretch(3, 1);
        extraMetaBox_->hide();
        rightLay->addWidget(extraMetaBox_);

        sourceRowWidget_ = new QWidget;
        auto *sourceRow = new QHBoxLayout(sourceRowWidget_);
        sourceRow->setContentsMargins(0, 0, 0, 0);
        sourceRow->setSpacing(6);
        sourceRow->addWidget(new QLabel("Template source:"));
        slotSourceCombo_ = new QComboBox;
        slotSourceCombo_->setObjectName("graduationSlotTemplateCombo");
        slotSourceCombo_->setMinimumContentsLength(18);
        slotSourceCombo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        slotSourceCombo_->setToolTip(
            "Choose whether this slot uses its unmodified retail roster, a custom inline roster for this slot only, or a shared Custom Recruitment Template.");
        sourceRow->addWidget(slotSourceCombo_, 1);
        resetSlotBtn_ = new QPushButton("Restore retail");
        resetSlotBtn_->setObjectName("graduationResetSlot");
        resetSlotBtn_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        resetSlotBtn_->setToolTip("Restore only this starting squad slot back to its retail roster.");
        sourceRow->addWidget(resetSlotBtn_);
        rightLay->addWidget(sourceRowWidget_);

        slotHintLabel_ = new QLabel;
        slotHintLabel_->setObjectName("graduationSlotHint");
        slotHintLabel_->setWordWrap(true);
        slotHintLabel_->setStyleSheet("color: #4a3723; font-size: 11px;");
        rightLay->addWidget(slotHintLabel_);

        membersEditor_ = new SquadMembersEditor(project_, "graduation", 1, 1, this, /*playerFormation=*/true);
        membersEditor_->setBoardScale(3);
        membersEditor_->setBaseLevel(1);
        rightLay->addWidget(membersEditor_, 1);

        squadErrorLabel_ = new QLabel;
        squadErrorLabel_->setObjectName("graduationSquadError");
        squadErrorLabel_->setWordWrap(true);
        squadErrorLabel_->setStyleSheet("color: #9e2a2b;");
        rightLay->addWidget(squadErrorLabel_);

        rightScroll->setWidget(rightPanel);
        split->addWidget(rightScroll);
        split->setStretchFactor(0, 0);
        split->setStretchFactor(1, 1);
        split->setSizes({295, 930});

        connect(squadList_, &QListWidget::currentRowChanged, this, [this](int) {
            if (!refreshing_) showSelectedSquad();
        });
        connect(membersEditor_, &SquadMembersEditor::edited, this,
                &GraduationOathDialog::applySquadEditorChange);
        connect(membersEditor_, &SquadMembersEditor::validationError, this,
                [this](const QString &msg) { squadErrorLabel_->setText(msg); });

        connect(extraNameEdit_, &QLineEdit::editingFinished, this,
                &GraduationOathDialog::applyExtraSquadMetadataChange);
        connect(extraJoinCombo_, &QComboBox::currentIndexChanged, this, [this](int) {
            if (!refreshing_) applyExtraSquadMetadataChange();
        });
        connect(extraCondArchCombo_, &QComboBox::currentIndexChanged, this, [this](int) {
            if (!refreshing_) applyExtraSquadMetadataChange();
        });
        connect(extraCondRankCombo_, &QComboBox::currentIndexChanged, this, [this](int) {
            if (!refreshing_) applyExtraSquadMetadataChange();
        });
        connect(extraBonusCheck_, &QCheckBox::toggled, this, [this](bool) {
            if (!refreshing_) applyExtraSquadMetadataChange();
        });

        connect(addExtraSquadBtn_, &QPushButton::clicked, this, [this] {
            bool ok = false;
            const QString name = QInputDialog::getText(
                this, "Add Extra Starting Squad",
                "Squad name (joins at Graduation or Tenne Plains alongside your core starting squads):",
                QLineEdit::Normal,
                QString("Extra Squad %1").arg(working_.extraStartingSquads().size() + 1), &ok);
            if (!ok || name.trimmed().isEmpty()) return;
            try {
                ExtraStartingSquad extra;
                extra.name = name.trimmed();
                extra.joinPoint = StartingJoinPoint::Graduation;
                extra.conditionArchetype = -1;
                extra.conditionRank = 0;
                extra.applyStatBonus = true;
                extra.slot.editedRecord = GraduationOath::makeStarterRecord(5);
                const QString id = working_.addExtraStartingSquad(std::move(extra));
                rebuildSquadList("extra:" + id);
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        connect(removeExtraSquadBtn_, &QPushButton::clicked, this, [this] {
            const QString key = currentListKey();
            if (!key.startsWith("extra:")) return;
            try {
                working_.removeExtraStartingSquad(key.mid(6));
                rebuildSquadList("magnus");
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        connect(slotSourceCombo_, &QComboBox::activated, this, [this](int idx) {
            if (refreshing_ || idx < 0) return;
            const QString key = currentListKey();
            const QString mode = slotSourceCombo_->itemData(idx).toString();
            auto applyToSlot = [&](StartingSquadSlot &slot, int defaultRetailId) {
                if (mode == "retail") {
                    slot = StartingSquadSlot{};
                    slot.retailTemplateId = defaultRetailId;
                } else if (mode == "inline") {
                    const QByteArray rec = working_.effectiveSlotRecord(slot, baseEnemies_);
                    slot.customTemplateId.clear();
                    slot.retailTemplateId = defaultRetailId;
                    slot.editedRecord = rec.isEmpty() ? GraduationOath::makeStarterRecord(5) : rec;
                } else if (mode.startsWith("custom:")) {
                    slot.customTemplateId = mode.mid(7);
                    slot.editedRecord.clear();
                } else if (mode.startsWith("ref:")) {
                    slot.customTemplateId.clear();
                    slot.retailTemplateId = mode.mid(4).toInt();
                    slot.editedRecord.clear();
                }
            };
            if (key == "magnus") {
                auto s = working_.magnusSlot();
                applyToSlot(s, GraduationOath::retailMagnusTemplate);
                working_.setMagnusSlot(s);
            } else if (key.startsWith("oath:")) {
                const auto parts = key.split(':');
                const int slotIdx = parts[1].toInt();
                const int archIdx = parts[2].toInt();
                auto s = working_.oathSlot(slotIdx, archIdx);
                const int defId = archIdx < GraduationOath::retailArchetypeCount
                                      ? GraduationOath::retailOathTemplateId(slotIdx, archIdx)
                                      : GraduationOath::retailOathTemplateId(slotIdx, 0);
                applyToSlot(s, defId);
                working_.setOathSlot(slotIdx, archIdx, s);
            } else if (key.startsWith("extra:")) {
                const QString id = key.mid(6);
                if (const auto *existing = working_.findExtraStartingSquad(id)) {
                    auto copy = *existing;
                    applyToSlot(copy.slot, -1);
                    working_.updateExtraStartingSquad(id, copy);
                }
            }
            rebuildSquadList(key);
        });

        connect(resetSlotBtn_, &QPushButton::clicked, this, [this] {
            const QString key = currentListKey();
            if (key == "magnus") {
                StartingSquadSlot s;
                s.retailTemplateId = GraduationOath::retailMagnusTemplate;
                working_.setMagnusSlot(s);
            } else if (key.startsWith("oath:")) {
                const auto parts = key.split(':');
                const int slotIdx = parts[1].toInt();
                const int archIdx = parts[2].toInt();
                StartingSquadSlot s;
                s.retailTemplateId = GraduationOath::retailOathTemplateId(slotIdx, archIdx);
                working_.setOathSlot(slotIdx, archIdx, s);
            }
            rebuildSquadList(key);
        });

        connect(newTplBtn_, &QPushButton::clicked, this, [this] {
            bool ok = false;
            const QString name = QInputDialog::getText(
                this, "New recruitment template",
                "Template name (reusable in starting squads and Story Event Recruit actions):",
                QLineEdit::Normal,
                QString("Custom Squad %1").arg(working_.customTemplates().size() + 1), &ok);
            if (!ok || name.trimmed().isEmpty()) return;
            try {
                const QString id = working_.addCustomTemplate(name, GraduationOath::makeStarterRecord(5));
                rebuildSquadList("custom:" + id);
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        connect(dupTplBtn_, &QPushButton::clicked, this, [this] {
            const QString key = currentListKey();
            QByteArray rec = GraduationOath::makeStarterRecord(5);
            QString baseName = "Copied Squad";
            if (key == "magnus") {
                rec = working_.effectiveSlotRecord(working_.magnusSlot(), baseEnemies_);
                baseName = "Magnus Squad Copy";
            } else if (key.startsWith("oath:")) {
                const auto parts = key.split(':');
                const int s = parts[1].toInt(), a = parts[2].toInt();
                rec = working_.effectiveSlotRecord(working_.oathSlot(s, a), baseEnemies_);
                baseName = QString("%1 Copy").arg(GraduationOath::oathSlotName(s));
            } else if (key.startsWith("extra:")) {
                if (const auto *extra = working_.findExtraStartingSquad(key.mid(6))) {
                    rec = working_.effectiveSlotRecord(extra->slot, baseEnemies_);
                    baseName = extra->name + " Copy";
                }
            } else if (key.startsWith("custom:")) {
                if (const auto *tpl = working_.findCustomTemplate(key.mid(7))) {
                    rec = tpl->record;
                    baseName = tpl->name + " Copy";
                }
            }
            if (rec.isEmpty()) rec = GraduationOath::makeStarterRecord(5);
            bool ok = false;
            const QString name = QInputDialog::getText(
                this, "Duplicate recruitment template", "New template name:",
                QLineEdit::Normal, baseName, &ok);
            if (!ok || name.trimmed().isEmpty()) return;
            try {
                const QString id = working_.addCustomTemplate(name, rec);
                rebuildSquadList("custom:" + id);
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        connect(renameTplBtn_, &QPushButton::clicked, this, [this] {
            const QString key = currentListKey();
            if (!key.startsWith("custom:")) return;
            const QString id = key.mid(7);
            const auto *tpl = working_.findCustomTemplate(id);
            if (!tpl) return;
            bool ok = false;
            const QString name = QInputDialog::getText(
                this, "Rename recruitment template", "Template name:",
                QLineEdit::Normal, tpl->name, &ok);
            if (!ok || name.trimmed().isEmpty()) return;
            try {
                working_.renameCustomTemplate(id, name);
                rebuildSquadList(key);
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        connect(deleteTplBtn_, &QPushButton::clicked, this, [this] {
            const QString key = currentListKey();
            if (!key.startsWith("custom:")) return;
            const QString id = key.mid(7);
            try {
                working_.removeCustomTemplate(id);
                rebuildSquadList("magnus");
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        tabs_->addTab(tab, "Starting Squads && Templates");
    }

    // ---- Tab 4: Stat Bonuses ----
    {
        auto *tab = new QWidget;
        tab->setObjectName("graduationStatsTab");
        auto *lay = new QVBoxLayout(tab);
        lay->setContentsMargins(10, 10, 10, 10);
        lay->setSpacing(8);

        auto *top = new QHBoxLayout;
        top->setSpacing(6);
        auto *note = new QLabel(
            "Signed stat offsets (-128 to +127) for each archetype. Hover any cell to see the exact net gain after the game's built-in random roll.");
        note->setWordWrap(true);
        note->setStyleSheet("color: #4a3723;");
        top->addWidget(note, 1);

        statsAddArchBtn_ = new QPushButton("+ Add archetype…");
        statsAddArchBtn_->setObjectName("graduationStatsAddArchetype");
        statsAddArchBtn_->setToolTip("Add a new custom archetype (up to 16 total) across all four tabs.");
        statsRenameArchBtn_ = new QPushButton("Rename selected…");
        statsRenameArchBtn_->setObjectName("graduationStatsRenameArchetype");
        statsRenameArchBtn_->setToolTip("Rename the archetype row currently selected in the table.");
        statsDeleteArchBtn_ = new QPushButton("Delete selected");
        statsDeleteArchBtn_->setObjectName("graduationStatsDeleteArchetype");
        statsDeleteArchBtn_->setToolTip("Delete a custom archetype (#5 and above).");
        top->addWidget(statsAddArchBtn_);
        top->addWidget(statsRenameArchBtn_);
        top->addWidget(statsDeleteArchBtn_);
        lay->addLayout(top);

        statsTable_ = new QTableWidget;
        statsTable_->setObjectName("graduationStatsTable");
        statsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
        statsTable_->setSelectionMode(QAbstractItemView::SingleSelection);
        statsTable_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        lay->addWidget(statsTable_);

        auto *whoCard = makeInfoCard(
            "Who Gets These Bonuses & How They Work",
            "&bull; <b>Which row is used:</b> Only your <b>1st-Place archetype's</b> row (highest score after the final question) is applied.<br/>"
            "&bull; <b>Who receives it:</b> Every individual (non-Soldier) unit in <b>Magnus's Starting Squad</b> (Magnus + his 4 squadmates), "
            "<b>all 4 Oath Starting Squads</b> (Squads 1 &amp; 2 at Graduation; Squads 3 &amp; 4 at Tenne Plains), and any <b>Extra Starting Squad</b> "
            "with <i>Apply 1st-place Stat Bonuses</i> checked.<br/>"
            "&bull; <b>Not affected:</b> Generic <b>Soldiers</b> (shared Soldier Pool), <b>Dio</b> (skipped by engine and recruited without this flag), "
            "and all later story recruits (Leia, Troi, Zenobians, etc.).<br/>"
            "&bull; <b>Why retail uses negative numbers (e.g. -5 LUCK or -5 HP):</b> Before adding the table offset, the game always adds a "
            "bell-curved random roll above class base stats: <b>+5 to +10</b> (avg +7.5) for <b>HP &amp; LUCK</b>, and <b>+3.5 to +7</b> (avg +5.25) "
            "for <b>STR, VIT, INT, MEN, AGI, and DEX</b>. So -5 roughly cancels the bonus roll (+0 to +4 net) rather than dropping 5 below base. "
            "HP and core stats cap at 999; LUCK clamps to 0..100.",
            "graduationStatsExplainerCard");
        lay->addWidget(whoCard);
        lay->addStretch(1);

        connect(statsAddArchBtn_, &QPushButton::clicked, this, &GraduationOathDialog::addArchetypeInteractive);
        connect(statsRenameArchBtn_, &QPushButton::clicked, this, [this] {
            const int r = qMax(0, statsTable_->currentRow());
            renameArchetypeInteractive(r);
        });
        connect(statsDeleteArchBtn_, &QPushButton::clicked, this, [this] {
            const int r = statsTable_->currentRow();
            if (r >= GraduationOath::retailArchetypeCount)
                deleteArchetypeInteractive(r);
        });
        connect(statsTable_, &QTableWidget::currentCellChanged, this, [this](int row, int, int, int) {
            if (statsDeleteArchBtn_)
                statsDeleteArchBtn_->setEnabled(row >= GraduationOath::retailArchetypeCount);
        });
        tabs_->addTab(tab, "Stat Bonuses");
    }

    errorLabel_ = new QLabel;
    errorLabel_->setObjectName("graduationOathError");
    errorLabel_->setWordWrap(true);
    errorLabel_->setStyleSheet("color: #9e2a2b;");
    outer->addWidget(errorLabel_);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Apply");
    connect(buttons, &QDialogButtonBox::accepted, this, &GraduationOathDialog::acceptIfValid);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    outer->addWidget(buttons);

    loadAllTabs();
}

void GraduationOathDialog::populateEquipmentCombo(QComboBox *combo, quint16 selected) const {
    const QSignalBlocker b(combo);
    combo->clear();
    const auto &items = project_->records(Table::Items);
    for (int id = 1; id < items.size(); ++id) {
        if (project_->contentDeleted("items", id)) continue;
        combo->addItem(QString("%1 [%2]").arg(items[id].name.simplified()).arg(id), id);
    }
    int pos = combo->findData(int(selected));
    if (pos < 0 && selected != GraduationOath::emptyGift && selected != 0) {
        combo->addItem(QString("Equipment ID %1").arg(selected), int(selected));
        pos = combo->count() - 1;
    }
    combo->setCurrentIndex(qMax(0, pos));
}

void GraduationOathDialog::loadAllTabs() {
    const int curQ = qBound(0, questionCombo_->currentIndex(), working_.questionCount() - 1);
    const int curArch = qBound(0, giftArchCombo_->currentIndex(), working_.archetypeCount() - 1);
    rebuildQuestionCombo(curQ);
    rebuildArchetypeCombos(curArch);
    loadGifts(curArch);
    loadStats();
    rebuildSquadList(currentListKey().isEmpty() ? QStringLiteral("magnus") : currentListKey());
}

void GraduationOathDialog::rebuildQuestionCombo(int selectQ) {
    refreshing_ = true;
    const QSignalBlocker b(questionCombo_);
    questionCombo_->clear();
    for (int q = 0; q < working_.questionCount(); ++q)
        questionCombo_->addItem(working_.questionSummary(q), q);
    const int clamped = qBound(0, selectQ, working_.questionCount() - 1);
    questionCombo_->setCurrentIndex(clamped);
    addQuestionBtn_->setEnabled(working_.questionCount() < GraduationOath::maxQuestions);
    deleteQuestionBtn_->setEnabled(working_.questionCount() > GraduationOath::minQuestions);
    refreshing_ = false;
    loadQuestion(clamped);
}

void GraduationOathDialog::loadQuestion(int qIndex) {
    if (qIndex < 0 || qIndex >= working_.questionCount()) return;
    refreshing_ = true;
    const auto &qu = working_.question(qIndex);
    {
        const QSignalBlocker b1(promptEdit_), b2(replyEdit_);
        promptEdit_->setPlainText(qu.promptText);
        replyEdit_->setPlainText(qu.replyText);
    }
    addChoiceBtn_->setEnabled(qu.options.size() < GraduationOath::maxChoicesPerQuestion);

    const int N = working_.archetypeCount();
    const int C = int(qu.options.size());
    optionsTable_->clear();
    optionsTable_->setRowCount(C);
    optionsTable_->setColumnCount(3 + N);

    QStringList headers{"#", "Choice Word"};
    for (int a = 0; a < N; ++a)
        headers << QString("A%1: %2").arg(a + 1).arg(working_.archetype(a).name.section('(', 0, 0).trimmed());
    headers << "";
    optionsTable_->setHorizontalHeaderLabels(headers);
    if (auto *h0 = optionsTable_->horizontalHeaderItem(0))
        h0->setToolTip("Choice row order in the ceremony menu.");
    if (auto *h1 = optionsTable_->horizontalHeaderItem(1))
        h1->setToolTip("Exact word shown in the ceremony choice menu (1 to 35 printable ASCII characters).");
    for (int a = 0; a < N; ++a) {
        if (auto *ha = optionsTable_->horizontalHeaderItem(2 + a))
            ha->setToolTip(QString("%1\nPoints (0 to 255) added to this archetype's hidden total when this word is chosen.")
                               .arg(working_.archetypeDisplayName(a)));
    }
    if (auto *hr = optionsTable_->horizontalHeaderItem(2 + N))
        hr->setToolTip("Remove this choice word (2 to 8 choices per question).");

    optionsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    optionsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    for (int a = 0; a < N; ++a)
        optionsTable_->horizontalHeader()->setSectionResizeMode(2 + a, QHeaderView::ResizeToContents);
    optionsTable_->horizontalHeader()->setSectionResizeMode(2 + N, QHeaderView::ResizeToContents);

    for (int row = 0; row < C; ++row) {
        optionsTable_->setRowHeight(row, 32);
        auto *numItem = new QTableWidgetItem(QString::number(row + 1));
        numItem->setFlags(Qt::ItemIsEnabled);
        numItem->setTextAlignment(Qt::AlignCenter);
        optionsTable_->setItem(row, 0, numItem);

        auto *edit = new QLineEdit;
        edit->setObjectName(QString("graduationOptionText_%1").arg(row));
        edit->setMaxLength(35);
        edit->setText(qu.options[row].text);
        edit->setToolTip("Choice word shown in Odiron's ceremony (1 to 35 printable ASCII characters).");
        optionsTable_->setCellWidget(row, 1, edit);
        connect(edit, &QLineEdit::editingFinished, this, [this, qIndex, row, edit] {
            if (refreshing_ || qIndex >= working_.questionCount() ||
                row >= working_.question(qIndex).options.size())
                return;
            auto opt = working_.question(qIndex).options[row];
            opt.text = edit->text();
            try {
                working_.setChoice(qIndex, row, opt);
                errorLabel_->clear();
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });

        for (int a = 0; a < N; ++a) {
            auto *spin = new QSpinBox;
            spin->setObjectName(QString("graduationOptionScore_%1_%2").arg(row).arg(a));
            spin->setRange(0, 255);
            spin->setMinimumWidth(64);
            spin->setKeyboardTracking(false);
            spin->setValue(a < qu.options[row].scores.size() ? int(qu.options[row].scores[a]) : 0);
            spin->setToolTip(QString("Points added to %1 when the player picks \"%2\".")
                                 .arg(working_.archetypeDisplayName(a), qu.options[row].text));
            optionsTable_->setCellWidget(row, 2 + a, spin);
            connect(spin, &QSpinBox::valueChanged, this, [this, qIndex, row, a](int v) {
                if (refreshing_ || qIndex >= working_.questionCount() ||
                    row >= working_.question(qIndex).options.size())
                    return;
                auto opt = working_.question(qIndex).options[row];
                if (a < opt.scores.size()) opt.scores[a] = quint8(v);
                try {
                    working_.setChoice(qIndex, row, opt);
                    errorLabel_->clear();
                } catch (const Error &e) {
                    errorLabel_->setText(QString::fromUtf8(e.what()));
                }
            });
        }

        auto *rmBtn = new QPushButton("×");
        rmBtn->setObjectName(QString("graduationRemoveChoice_%1").arg(row));
        rmBtn->setFixedWidth(28);
        rmBtn->setEnabled(C > GraduationOath::minChoicesPerQuestion);
        rmBtn->setToolTip(C > GraduationOath::minChoicesPerQuestion
                              ? "Remove this choice word."
                              : "Each question must keep at least 2 choices.");
        optionsTable_->setCellWidget(row, 2 + N, rmBtn);
        connect(rmBtn, &QPushButton::clicked, this, [this, qIndex, row] {
            try {
                working_.removeChoice(qIndex, row);
                errorLabel_->clear();
                QTimer::singleShot(0, this, [this, qIndex] { loadQuestion(qIndex); });
            } catch (const Error &e) {
                errorLabel_->setText(QString::fromUtf8(e.what()));
            }
        });
    }

    const int headerH = qMax(28, optionsTable_->horizontalHeader()->sizeHint().height());
    const int fitH = headerH + C * 32 + 2 * optionsTable_->frameWidth() + 4;
    optionsTable_->setMinimumHeight(qMin(fitH, 290));
    optionsTable_->setMaximumHeight(qMax(fitH, 120));
    refreshing_ = false;
}

void GraduationOathDialog::rebuildArchetypeCombos(int selectArch) {
    const QSignalBlocker b1(giftArchCombo_), b2(extraCondArchCombo_);
    giftArchCombo_->clear();
    for (int a = 0; a < working_.archetypeCount(); ++a)
        giftArchCombo_->addItem(working_.archetypeDisplayName(a), a);
    const int clamped = qBound(0, selectArch, working_.archetypeCount() - 1);
    giftArchCombo_->setCurrentIndex(clamped);
    giftAddArchBtn_->setEnabled(working_.archetypeCount() < GraduationOath::maxArchetypes);
    giftDeleteArchBtn_->setEnabled(clamped >= GraduationOath::retailArchetypeCount);
    if (statsAddArchBtn_)
        statsAddArchBtn_->setEnabled(working_.archetypeCount() < GraduationOath::maxArchetypes);

    const int prevCond = extraCondArchCombo_->currentData().toInt();
    extraCondArchCombo_->clear();
    extraCondArchCombo_->addItem("Always (every playthrough)", -1);
    for (int a = 0; a < working_.archetypeCount(); ++a)
        extraCondArchCombo_->addItem("When " + working_.archetypeDisplayName(a), a);
    const int idx = extraCondArchCombo_->findData(prevCond);
    extraCondArchCombo_->setCurrentIndex(idx >= 0 ? idx : 0);
}

void GraduationOathDialog::rebuildGiftGroup(QGroupBox *box, QVBoxLayout *lay,
                                            const QString &titleBase, const QString &slotTooltip,
                                            const QVector<quint16> &items,
                                            const QString &comboPrefix, bool isBonus, int tier) {
    box->setTitle(QString("%1 (%2 %3)")
                      .arg(titleBase)
                      .arg(items.size())
                      .arg(items.size() == 1 ? "item" : "items"));
    clearLayout(lay);

    const int arch = giftArchCombo_->currentIndex();
    if (items.isEmpty()) {
        auto *empty = new QLabel("No items configured for this tier.");
        empty->setStyleSheet("color: #7b6246; font-style: italic; font-size: 11px;");
        lay->addWidget(empty);
    } else {
        auto *grid = new QGridLayout;
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setHorizontalSpacing(8);
        grid->setVerticalSpacing(5);
        for (int i = 0; i < items.size(); ++i) {
            const int row = i / 2;
            const int colBase = (i % 2) * 3;
            auto *lbl = new QLabel(QString(isBonus ? "Bonus %1" : "Gift %1").arg(i + 1));
            auto *combo = new QComboBox;
            combo->setObjectName(comboPrefix + QString::number(i));
            combo->setEditable(true);
            combo->setInsertPolicy(QComboBox::NoInsert);
            combo->setMinimumContentsLength(16);
            combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            combo->completer()->setFilterMode(Qt::MatchContains);
            combo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
            combo->setToolTip(slotTooltip + "\nType to search any vanilla or custom equipment item (IDs 1 to 510).");
            populateEquipmentCombo(combo, items[i]);

            auto *rm = new QPushButton("×");
            rm->setObjectName(comboPrefix + QString("Remove_%1").arg(i));
            rm->setFixedWidth(26);
            rm->setToolTip("Remove this gift item from the list.");

            grid->addWidget(lbl, row, colBase);
            grid->addWidget(combo, row, colBase + 1);
            grid->addWidget(rm, row, colBase + 2);

            connect(combo, &QComboBox::activated, this, [this, arch, isBonus, tier, i, combo](int idx) {
                if (refreshing_ || idx < 0) return;
                const quint16 itemId = quint16(combo->itemData(idx).toInt());
                try {
                    if (isBonus) working_.setBonusGift(arch, i, itemId);
                    else working_.setRankGift(arch, tier, i, itemId);
                    errorLabel_->clear();
                } catch (const Error &e) {
                    errorLabel_->setText(QString::fromUtf8(e.what()));
                }
            });
            connect(rm, &QPushButton::clicked, this, [this, arch, isBonus, tier, i] {
                try {
                    if (isBonus) working_.removeBonusGift(arch, i);
                    else working_.removeRankGift(arch, tier, i);
                    errorLabel_->clear();
                    loadGifts(arch);
                } catch (const Error &e) {
                    errorLabel_->setText(QString::fromUtf8(e.what()));
                }
            });
        }
        grid->setColumnStretch(1, 1);
        grid->setColumnStretch(4, 1);
        lay->addLayout(grid);
    }

    auto *addRow = new QHBoxLayout;
    auto *addBtn = new QPushButton(isBonus ? "+ Add bonus gift" : "+ Add gift");
    addBtn->setObjectName(isBonus ? QStringLiteral("graduationAddBonusGift")
                                  : QString("graduationAddRankGift_%1").arg(tier));
    addBtn->setEnabled(items.size() < GraduationOath::maxGiftsPerList);
    addBtn->setToolTip(QString("Append another equipment gift to this list (up to %1 items per list, %2 total awarded).")
                           .arg(GraduationOath::maxGiftsPerList)
                           .arg(GraduationOath::maxTotalAwardedGifts));
    connect(addBtn, &QPushButton::clicked, this, [this, arch, isBonus, tier] {
        // Default new gift to first non-deleted item ID (e.g. 1 or 2)
        quint16 defaultItem = 1;
        const auto &recs = project_->records(Table::Items);
        for (int id = 1; id < recs.size(); ++id) {
            if (!project_->contentDeleted("items", id)) {
                defaultItem = quint16(id);
                break;
            }
        }
        try {
            if (isBonus) working_.addBonusGift(arch, defaultItem);
            else working_.addRankGift(arch, tier, defaultItem);
            errorLabel_->clear();
            loadGifts(arch);
        } catch (const Error &e) {
            errorLabel_->setText(QString::fromUtf8(e.what()));
        }
    });
    addRow->addWidget(addBtn);
    addRow->addStretch(1);
    lay->addLayout(addRow);
}

void GraduationOathDialog::loadGifts(int arch) {
    if (arch < 0 || arch >= working_.archetypeCount()) return;
    refreshing_ = true;
    giftDeleteArchBtn_->setEnabled(arch >= GraduationOath::retailArchetypeCount);

    rebuildGiftGroup(
        rankGiftBoxes_[0], rankGiftLayouts_[0],
        "When This Archetype Finishes 1st: Main Gifts",
        "Awarded when this archetype finishes in 1st Place.",
        working_.rankGifts(arch, 0), "graduationRankGift_0_", false, 0);
    rebuildGiftGroup(
        bonusGiftBox_, bonusGiftLayout_,
        "When This Archetype Finishes 1st: Bonus Gifts",
        "Extra bonus gift awarded alongside 1st-Place Main Gifts when this archetype finishes 1st.",
        working_.bonusGifts(arch), "graduationBonusGift_", true, -1);
    rebuildGiftGroup(
        rankGiftBoxes_[1], rankGiftLayouts_[1],
        "When This Archetype Finishes 2nd: Gifts",
        "Awarded when this archetype finishes in 2nd Place.",
        working_.rankGifts(arch, 1), "graduationRankGift_1_", false, 1);
    rebuildGiftGroup(
        rankGiftBoxes_[2], rankGiftLayouts_[2],
        "When This Archetype Finishes 3rd: Gifts",
        "Awarded when this archetype finishes in 3rd Place.",
        working_.rankGifts(arch, 2), "graduationRankGift_2_", false, 2);
    rebuildGiftGroup(
        rankGiftBoxes_[3], rankGiftLayouts_[3],
        "When This Archetype Finishes 4th: Gifts (optional)",
        "Optional equipment awarded if this archetype finishes 4th (empty in retail).",
        working_.rankGifts(arch, 3), "graduationRankGift_3_", false, 3);

    int worstCase = 0;
    for (int t = 0; t < GraduationOath::rankTierCount; ++t) {
        int mx = 0;
        for (int a = 0; a < working_.archetypeCount(); ++a)
            mx = qMax(mx, int(working_.rankGifts(a, t).size()));
        worstCase += mx;
    }
    int mxBonus = 0;
    for (int a = 0; a < working_.archetypeCount(); ++a)
        mxBonus = qMax(mxBonus, int(working_.bonusGifts(a).size()));
    worstCase += mxBonus;
    giftTotalSummary_->setText(
        QString("Showing %1 · Worst-case combined award across all ranks: %2 of %3 max items")
            .arg(working_.archetypeDisplayName(arch))
            .arg(worstCase)
            .arg(GraduationOath::maxTotalAwardedGifts));
    refreshing_ = false;
}

void GraduationOathDialog::updateStatSpinAppearance(QSpinBox *spin, int arch, int stat, int value) {
    if (!spin) return;
    const QSignalBlocker b(spin);
    spin->setPrefix(value > 0 ? "+" : "");
    const bool isHpOrLuck = (stat == 0 || stat == 7);
    const double baseMin = isHpOrLuck ? 5.0 : 3.5;
    const double baseMax = isHpOrLuck ? 9.95 : 6.96;
    const double baseAvg = isHpOrLuck ? 7.5 : 5.25;
    const int netMin = int(std::floor(baseMin + value));
    const int netMax = int(std::floor(baseMax + value));
    const int netAvg = int(std::round(baseAvg + value));
    auto fmt = [](int n) { return n >= 0 ? QString("+%1").arg(n) : QString::number(n); };
    const QString clampNote = (stat == 7) ? "clamped 0..100" : "capped at 999";
    spin->setToolTip(
        QString("%1 · %2 offset: %3\n"
                "With the built-in random roll (+%4 to +%5), affected units gain %6 to %7 net %2 "
                "above class base (avg %8, %9).")
            .arg(working_.archetypeDisplayName(arch),
                 GraduationOath::statName(stat),
                 fmt(value))
            .arg(baseMin, 0, 'f', isHpOrLuck ? 0 : 1)
            .arg(isHpOrLuck ? 10.0 : 7.0, 0, 'f', 0)
            .arg(fmt(netMin), fmt(netMax), fmt(netAvg), clampNote));
}

void GraduationOathDialog::loadStats() {
    refreshing_ = true;
    const int N = working_.archetypeCount();
    const int prevRow = qBound(0, statsTable_->currentRow(), N - 1);
    statsTable_->clear();
    statsTable_->setRowCount(N);
    statsTable_->setColumnCount(GraduationOath::statCount);

    QStringList colHeaders;
    for (int s = 0; s < GraduationOath::statCount; ++s)
        colHeaders << GraduationOath::statName(s);
    statsTable_->setHorizontalHeaderLabels(colHeaders);
    for (int s = 0; s < GraduationOath::statCount; ++s)
        if (auto *h = statsTable_->horizontalHeaderItem(s))
            h->setToolTip(statHeaderTooltip(s));

    QStringList rowHeaders;
    for (int a = 0; a < N; ++a)
        rowHeaders << working_.archetypeDisplayName(a);
    statsTable_->setVerticalHeaderLabels(rowHeaders);
    for (int a = 0; a < N; ++a)
        if (auto *vh = statsTable_->verticalHeaderItem(a))
            vh->setToolTip(QString("Applied when %1 finishes in 1st Place.").arg(working_.archetypeDisplayName(a)));

    statsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    statsTable_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    statsTable_->verticalHeader()->setDefaultSectionSize(34);

    for (int a = 0; a < N; ++a) {
        for (int s = 0; s < GraduationOath::statCount; ++s) {
            auto *spin = new QSpinBox;
            spin->setObjectName(QString("graduationStat_%1_%2").arg(a).arg(s));
            spin->setRange(-128, 127);
            spin->setKeyboardTracking(false);
            const int v = int(working_.statOffset(a, s));
            spin->setValue(v);
            updateStatSpinAppearance(spin, a, s, v);
            statsTable_->setCellWidget(a, s, spin);
            connect(spin, &QSpinBox::valueChanged, this, [this, spin, a, s](int val) {
                if (refreshing_) return;
                working_.setStatOffset(a, s, qint8(val));
                updateStatSpinAppearance(spin, a, s, val);
            });
        }
    }

    const int headerH = qMax(28, statsTable_->horizontalHeader()->sizeHint().height());
    const int fitH = headerH + N * 34 + 2 * statsTable_->frameWidth() + 4;
    statsTable_->setMinimumHeight(qMin(fitH, 320));
    statsTable_->setMaximumHeight(qMax(fitH, 160));
    statsTable_->setCurrentCell(prevRow, 0);
    if (statsDeleteArchBtn_)
        statsDeleteArchBtn_->setEnabled(prevRow >= GraduationOath::retailArchetypeCount);
    refreshing_ = false;
}

void GraduationOathDialog::addArchetypeInteractive() {
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, "Add Graduation Archetype",
        "New archetype name (adds quiz weights, gift lists, 4 starting squads, and stat bonuses):",
        QLineEdit::Normal, QString("Custom Archetype %1").arg(working_.archetypeCount() + 1), &ok);
    if (!ok || name.trimmed().isEmpty()) return;
    try {
        const int newArch = working_.addArchetype(name);
        errorLabel_->clear();
        rebuildArchetypeCombos(newArch);
        loadQuestion(qMax(0, questionCombo_->currentIndex()));
        loadGifts(newArch);
        loadStats();
        rebuildSquadList(currentListKey().isEmpty() ? QStringLiteral("magnus") : currentListKey());
    } catch (const Error &e) {
        errorLabel_->setText(QString::fromUtf8(e.what()));
    }
}

void GraduationOathDialog::renameArchetypeInteractive(int arch) {
    if (arch < 0 || arch >= working_.archetypeCount()) return;
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, "Rename Archetype", "Archetype label:",
        QLineEdit::Normal, working_.archetype(arch).name, &ok);
    if (!ok || name.trimmed().isEmpty()) return;
    try {
        working_.renameArchetype(arch, name);
        errorLabel_->clear();
        rebuildArchetypeCombos(arch);
        loadQuestion(qMax(0, questionCombo_->currentIndex()));
        loadGifts(arch);
        loadStats();
        rebuildSquadList(currentListKey().isEmpty() ? QStringLiteral("magnus") : currentListKey());
    } catch (const Error &e) {
        errorLabel_->setText(QString::fromUtf8(e.what()));
    }
}

void GraduationOathDialog::deleteArchetypeInteractive(int arch) {
    if (arch < GraduationOath::retailArchetypeCount || arch >= working_.archetypeCount()) return;
    try {
        working_.removeArchetype(arch);
        errorLabel_->clear();
        const int nextArch = qMin(arch, working_.archetypeCount() - 1);
        rebuildArchetypeCombos(nextArch);
        loadQuestion(qMax(0, questionCombo_->currentIndex()));
        loadGifts(nextArch);
        loadStats();
        rebuildSquadList("magnus");
    } catch (const Error &e) {
        errorLabel_->setText(QString::fromUtf8(e.what()));
    }
}

QString GraduationOathDialog::currentListKey() const {
    if (!squadList_ || !squadList_->currentItem()) return lastValidSquadKey_;
    const QString k = squadList_->currentItem()->data(Qt::UserRole).toString();
    return k.isEmpty() ? lastValidSquadKey_ : k;
}

void GraduationOathDialog::rebuildSquadList(const QString &selectKey) {
    refreshing_ = true;
    squadList_->clear();
    auto addItem = [&](const QString &label, const QString &key, const QString &tip = {}) {
        auto *it = new QListWidgetItem("  " + label);
        it->setData(Qt::UserRole, key);
        if (!tip.isEmpty()) it->setToolTip(tip);
        squadList_->addItem(it);
    };
    auto slotBadge = [&](const StartingSquadSlot &s, int defId) -> QString {
        if (!s.customTemplateId.isEmpty()) {
            const auto *tpl = working_.findCustomTemplate(s.customTemplateId);
            return QString(" [%1]").arg(tpl ? tpl->name : s.customTemplateId);
        }
        if (!s.editedRecord.isEmpty()) return " *";
        if (defId >= 0 && s.retailTemplateId >= 0 && s.retailTemplateId != defId)
            return QString(" [Tpl %1]").arg(s.retailTemplateId);
        return {};
    };

    // Group 1: Magnus
    addSectionHeaderItem(squadList_, "Magnus");
    addItem("Magnus's Starting Squad (Graduation)" +
                slotBadge(working_.magnusSlot(), GraduationOath::retailMagnusTemplate),
            "magnus",
            "Always joins at Graduation. Magnus's chosen name and element stay on the Leader slot.");

    // Group 2: Extra Starting Squads
    addSectionHeaderItem(squadList_, "Extra Starting Squads");
    if (working_.extraStartingSquads().isEmpty()) {
        addMutedHintItem(squadList_, "None yet (click + Add starting squad…)");
    } else {
        for (const auto &extra : working_.extraStartingSquads()) {
            const QString when = extra.joinPoint == StartingJoinPoint::TennePlains ? "Tenne Plains" : "Graduation";
            addItem(QString("%1 (%2)%3")
                        .arg(extra.name, when, slotBadge(extra.slot, -1)),
                    "extra:" + extra.id,
                    extra.conditionArchetype < 0
                        ? QString("Always joins at %1.").arg(when)
                        : QString("Joins at %1 when %2 finishes %3.")
                              .arg(when, working_.archetypeDisplayName(extra.conditionArchetype),
                                   GraduationOath::rankOrdinal(extra.conditionRank)));
        }
    }

    // Group 3..N+2: Archetype Oath Squads
    for (int a = 0; a < working_.archetypeCount(); ++a) {
        addSectionHeaderItem(squadList_, working_.archetypeDisplayName(a));
        for (int s = 0; s < GraduationOath::oathSquadSlots; ++s) {
            const int defId = a < GraduationOath::retailArchetypeCount
                                  ? GraduationOath::retailOathTemplateId(s, a)
                                  : -1;
            const auto label = GraduationOath::oathSlotName(s) + slotBadge(working_.oathSlot(s, a), defId);
            addItem(label, QString("oath:%1:%2").arg(s).arg(a),
                    QString("Joins at %1 if %2 finishes %3.")
                        .arg(s < 2 ? "Graduation" : "Tenne Plains",
                             working_.archetypeDisplayName(a),
                             GraduationOath::rankOrdinal(s)));
        }
    }

    // Final group: Custom Recruitment Templates
    addSectionHeaderItem(squadList_, "Custom Recruitment Templates");
    const auto resolved = baseEnemies_.isEmpty() ? ResolvedGraduationTemplates{}
                                                 : working_.resolveTemplates(baseEnemies_);
    if (working_.customTemplates().isEmpty()) {
        addMutedHintItem(squadList_, "None yet (click New template…)");
    } else {
        for (const auto &tpl : working_.customTemplates()) {
            const int tid = resolved.customTemplateIds.value(tpl.id, -1);
            const QString idTag = tid >= 0 ? QString(" [Template %1]").arg(tid) : QString{};
            addItem(QString("%1%2").arg(tpl.name, idTag), "custom:" + tpl.id,
                    "Reusable squad template assignable to starting squads or Story Event Recruit actions.");
        }
    }

    int selectRow = -1;
    int firstSelectable = -1;
    for (int i = 0; i < squadList_->count(); ++i) {
        const QString k = squadList_->item(i)->data(Qt::UserRole).toString();
        if (k.isEmpty()) continue;
        if (firstSelectable < 0) firstSelectable = i;
        if (k == selectKey) {
            selectRow = i;
            break;
        }
    }
    if (selectRow < 0) selectRow = firstSelectable;
    if (selectRow >= 0) {
        squadList_->setCurrentRow(selectRow);
        lastValidSquadKey_ = squadList_->item(selectRow)->data(Qt::UserRole).toString();
    }
    refreshing_ = false;
    showSelectedSquad();
}

void GraduationOathDialog::showSelectedSquad() {
    if (refreshing_) return;
    if (squadList_->currentItem() && squadList_->currentItem()->data(Qt::UserRole).toString().isEmpty()) {
        // Skip non-selectable section header if reached via keyboard
        for (int i = squadList_->currentRow() + 1; i < squadList_->count(); ++i) {
            if (!squadList_->item(i)->data(Qt::UserRole).toString().isEmpty()) {
                squadList_->setCurrentRow(i);
                return;
            }
        }
        return;
    }
    const QString key = currentListKey();
    if (key.isEmpty()) return;
    lastValidSquadKey_ = key;
    refreshing_ = true;
    squadErrorLabel_->clear();

    const bool isCustom = key.startsWith("custom:");
    const bool isExtra = key.startsWith("extra:");
    removeExtraSquadBtn_->setEnabled(isExtra);
    renameTplBtn_->setEnabled(isCustom);
    deleteTplBtn_->setEnabled(isCustom);
    extraMetaBox_->setVisible(isExtra);
    sourceRowWidget_->setVisible(!isCustom);

    QByteArray rec;
    if (isCustom) {
        const QString id = key.mid(7);
        const auto *tpl = working_.findCustomTemplate(id);
        if (tpl) {
            rec = tpl->record;
            const auto resolved = baseEnemies_.isEmpty() ? ResolvedGraduationTemplates{}
                                                         : working_.resolveTemplates(baseEnemies_);
            const int tid = resolved.customTemplateIds.value(id, -1);
            squadHeading_->setText(QString("Custom Template: %1").arg(tpl->name));
            squadHeading_->setToolTip(tid >= 0 ? QString("Exported at enemy template index %1.").arg(tid) : QString{});
            slotHintLabel_->setText(
                tid >= 0 ? QString("Reusable template (exported as Template %1). Assign it to Magnus, any Oath or Extra "
                                   "starting squad, or any Story Event Recruit action.")
                               .arg(tid)
                         : QString("Reusable recruitment template."));
        }
    } else if (isExtra) {
        const QString id = key.mid(6);
        if (const auto *extra = working_.findExtraStartingSquad(id)) {
            squadHeading_->setText(QString("Extra Starting Squad: %1").arg(extra->name));
            squadHeading_->setToolTip("Additional starting squad recruited via shiftable C without replacing retail slots.");
            {
                const QSignalBlocker b1(extraNameEdit_), b2(extraJoinCombo_),
                    b3(extraCondArchCombo_), b4(extraCondRankCombo_), b5(extraBonusCheck_);
                extraNameEdit_->setText(extra->name);
                extraJoinCombo_->setCurrentIndex(extraJoinCombo_->findData(int(extra->joinPoint)));
                const int archIdx = extraCondArchCombo_->findData(extra->conditionArchetype);
                extraCondArchCombo_->setCurrentIndex(archIdx >= 0 ? archIdx : 0);
                extraCondRankCombo_->setCurrentIndex(qBound(0, extra->conditionRank, 3));
                const bool hasCond = extra->conditionArchetype >= 0;
                extraCondRankLabel_->setVisible(hasCond);
                extraCondRankCombo_->setVisible(hasCond);
                extraBonusCheck_->setChecked(extra->applyStatBonus);
            }
            rec = working_.effectiveSlotRecord(extra->slot, baseEnemies_);
            if (rec.isEmpty()) rec = GraduationOath::makeStarterRecord(5);

            const QSignalBlocker cb(slotSourceCombo_);
            slotSourceCombo_->clear();
            slotSourceCombo_->addItem("Custom inline squad for this entry", "inline");
            for (const auto &tpl : working_.customTemplates())
                slotSourceCombo_->addItem("Custom template: " + tpl.name, "custom:" + tpl.id);
            resetSlotBtn_->setVisible(false);
            if (!extra->slot.customTemplateId.isEmpty()) {
                const int idx = slotSourceCombo_->findData("custom:" + extra->slot.customTemplateId);
                slotSourceCombo_->setCurrentIndex(qMax(0, idx));
            } else {
                slotSourceCombo_->setCurrentIndex(0);
            }
            const QString joinText = extra->joinPoint == StartingJoinPoint::TennePlains ? "Tenne Plains" : "Graduation";
            const QString condText = extra->conditionArchetype < 0
                                         ? "Always joins"
                                         : QString("Joins when %1 finishes %2")
                                               .arg(working_.archetypeDisplayName(extra->conditionArchetype),
                                                    GraduationOath::rankOrdinal(extra->conditionRank));
            slotHintLabel_->setText(
                QString("%1 at %2. %3")
                    .arg(condText, joinText,
                         extra->applyStatBonus
                             ? "Non-Soldier members receive your 1st-place archetype's Stat Bonuses."
                             : "Members use standard class stats without Oath Stat Bonuses."));
        }
    } else {
        StartingSquadSlot slot;
        int defId = GraduationOath::retailMagnusTemplate;
        bool hasRetailDefault = true;
        QString contextNote;
        if (key == "magnus") {
            slot = working_.magnusSlot();
            squadHeading_->setText("Magnus's Starting Squad");
            squadHeading_->setToolTip("Retail Template 400 (Event Row 1).");
            contextNote = "Always joins at Graduation. Magnus's chosen name and element are preserved on the Leader slot. "
                          "Every non-Soldier unit here receives your 1st-place archetype's Stat Bonuses.";
        } else {
            const auto parts = key.split(':');
            const int s = parts[1].toInt(), a = parts[2].toInt();
            slot = working_.oathSlot(s, a);
            hasRetailDefault = (a < GraduationOath::retailArchetypeCount);
            defId = hasRetailDefault ? GraduationOath::retailOathTemplateId(s, a)
                                     : GraduationOath::retailOathTemplateId(s, 0);
            squadHeading_->setText(QString("%1 · %2")
                                       .arg(working_.archetypeDisplayName(a),
                                            GraduationOath::oathSlotName(s)));
            squadHeading_->setToolTip(hasRetailDefault
                                          ? QString("Retail Template %1.").arg(defId)
                                          : QString("Custom archetype slot (allocated automatically in the shiftable enemy table)."));
            contextNote = QString("Joins at %1 when %2 finishes %3. Every non-Soldier unit here receives your 1st-place archetype's Stat Bonuses.")
                              .arg(s < 2 ? "Graduation" : "Tenne Plains",
                                   working_.archetypeDisplayName(a),
                                   GraduationOath::rankOrdinal(s));
        }
        rec = working_.effectiveSlotRecord(slot, baseEnemies_);
        if (rec.isEmpty()) rec = GraduationOath::makeStarterRecord(5);

        const QSignalBlocker cb(slotSourceCombo_);
        slotSourceCombo_->clear();
        if (hasRetailDefault)
            slotSourceCombo_->addItem(QString("Retail default (Template %1)").arg(defId), "retail");
        slotSourceCombo_->addItem("Custom inline edit for this slot", "inline");
        for (const auto &tpl : working_.customTemplates())
            slotSourceCombo_->addItem("Custom template: " + tpl.name, "custom:" + tpl.id);
        resetSlotBtn_->setVisible(hasRetailDefault);

        if (!slot.customTemplateId.isEmpty()) {
            const int idx = slotSourceCombo_->findData("custom:" + slot.customTemplateId);
            slotSourceCombo_->setCurrentIndex(qMax(0, idx));
            const auto *tpl = working_.findCustomTemplate(slot.customTemplateId);
            slotHintLabel_->setText(
                contextNote + QString(" Linked to shared template '%1'.").arg(tpl ? tpl->name : slot.customTemplateId));
        } else if (!slot.editedRecord.isEmpty() || !hasRetailDefault) {
            const int idx = slotSourceCombo_->findData("inline");
            slotSourceCombo_->setCurrentIndex(qMax(0, idx));
            slotHintLabel_->setText(contextNote);
        } else {
            slotSourceCombo_->setCurrentIndex(0);
            slotHintLabel_->setText(contextNote);
        }
    }

    if (!rec.isEmpty()) {
        try {
            membersEditor_->setMembers(squadMembers(rec));
        } catch (const Error &e) {
            squadErrorLabel_->setText(QString::fromUtf8(e.what()));
        }
    }
    refreshing_ = false;
}

void GraduationOathDialog::applyExtraSquadMetadataChange() {
    if (refreshing_) return;
    const QString key = currentListKey();
    if (!key.startsWith("extra:")) return;
    const QString id = key.mid(6);
    const auto *existing = working_.findExtraStartingSquad(id);
    if (!existing) return;
    auto updated = *existing;
    updated.name = extraNameEdit_->text().trimmed();
    if (updated.name.isEmpty()) updated.name = existing->name;
    updated.joinPoint = StartingJoinPoint(extraJoinCombo_->currentData().toInt());
    updated.conditionArchetype = extraCondArchCombo_->currentData().toInt();
    updated.conditionRank = extraCondRankCombo_->currentData().toInt();
    updated.applyStatBonus = extraBonusCheck_->isChecked();
    try {
        working_.updateExtraStartingSquad(id, updated);
        errorLabel_->clear();
        rebuildSquadList(key);
    } catch (const Error &e) {
        errorLabel_->setText(QString::fromUtf8(e.what()));
    }
}

void GraduationOathDialog::applySquadEditorChange() {
    if (refreshing_) return;
    const QString key = currentListKey();
    if (key.isEmpty()) return;
    try {
        const auto members = membersEditor_->members();
        validateSquadFormation(members, project_->classData());
        if (key.startsWith("custom:")) {
            const QString id = key.mid(7);
            const auto *tpl = working_.findCustomTemplate(id);
            if (!tpl) return;
            working_.updateCustomTemplate(id, editSquadMembers(tpl->record, members));
        } else if (key.startsWith("extra:")) {
            const QString id = key.mid(6);
            const auto *extra = working_.findExtraStartingSquad(id);
            if (!extra) return;
            auto copy = *extra;
            if (!copy.slot.customTemplateId.isEmpty()) {
                if (const auto *tpl = working_.findCustomTemplate(copy.slot.customTemplateId))
                    working_.updateCustomTemplate(tpl->id, editSquadMembers(tpl->record, members));
            } else {
                const auto base = working_.effectiveSlotRecord(copy.slot, baseEnemies_);
                copy.slot.editedRecord =
                    editSquadMembers(base.isEmpty() ? GraduationOath::makeStarterRecord(5) : base, members);
                working_.updateExtraStartingSquad(id, copy);
            }
        } else if (key == "magnus") {
            auto slot = working_.magnusSlot();
            if (!slot.customTemplateId.isEmpty()) {
                if (const auto *tpl = working_.findCustomTemplate(slot.customTemplateId))
                    working_.updateCustomTemplate(tpl->id, editSquadMembers(tpl->record, members));
            } else {
                const auto base = working_.effectiveSlotRecord(slot, baseEnemies_);
                slot.editedRecord =
                    editSquadMembers(base.isEmpty() ? GraduationOath::makeStarterRecord(5) : base, members);
                working_.setMagnusSlot(slot);
            }
        } else if (key.startsWith("oath:")) {
            const auto parts = key.split(':');
            const int s = parts[1].toInt(), a = parts[2].toInt();
            auto slot = working_.oathSlot(s, a);
            if (!slot.customTemplateId.isEmpty()) {
                if (const auto *tpl = working_.findCustomTemplate(slot.customTemplateId))
                    working_.updateCustomTemplate(tpl->id, editSquadMembers(tpl->record, members));
            } else {
                const auto base = working_.effectiveSlotRecord(slot, baseEnemies_);
                slot.editedRecord =
                    editSquadMembers(base.isEmpty() ? GraduationOath::makeStarterRecord(5) : base, members);
                working_.setOathSlot(s, a, slot);
            }
        }
        squadErrorLabel_->clear();
        errorLabel_->clear();
        refreshing_ = true;
        if (auto *item = squadList_->currentItem()) {
            if (key == "magnus" && !item->text().endsWith('*') &&
                working_.magnusSlot().customTemplateId.isEmpty() &&
                !working_.magnusSlot().editedRecord.isEmpty()) {
                item->setText("  Magnus's Starting Squad (Graduation) *");
                const int idx = slotSourceCombo_->findData("inline");
                if (idx >= 0) slotSourceCombo_->setCurrentIndex(idx);
            } else if (key.startsWith("oath:")) {
                const auto parts = key.split(':');
                const int s = parts[1].toInt(), a = parts[2].toInt();
                const auto &sl = working_.oathSlot(s, a);
                if (sl.customTemplateId.isEmpty() && !sl.editedRecord.isEmpty()) {
                    item->setText("  " + GraduationOath::oathSlotName(s) + " *");
                    const int idx = slotSourceCombo_->findData("inline");
                    if (idx >= 0) slotSourceCombo_->setCurrentIndex(idx);
                }
            }
        }
        refreshing_ = false;
    } catch (const Error &e) {
        squadErrorLabel_->setText(QString::fromUtf8(e.what()));
    }
}

void GraduationOathDialog::acceptIfValid() {
    try {
        QSet<int> deletedClasses, deletedItems;
        for (const auto &r : project_->records(Table::Classes))
            if (project_->contentDeleted("classes", r.id)) deletedClasses.insert(r.id);
        for (const auto &r : project_->records(Table::Items))
            if (project_->contentDeleted("items", r.id)) deletedItems.insert(r.id);
        working_.validate(project_->classData(), int(project_->records(Table::Items).size()),
                          deletedClasses, deletedItems);
        errorLabel_->clear();
        accept();
    } catch (const Error &e) {
        errorLabel_->setText(QString::fromUtf8(e.what()));
    }
}

bool editGraduationOath(Project *project, QUndoStack *undo, QWidget *parent,
                        std::function<void()> changed,
                        std::function<void()> openEventRow1) {
    project->loadGraduationOath();
    if (!project->graduationOath() || !project->graduationOath()->available()) {
        QMessageBox::information(parent, "Graduation Oath",
                                 "Editing the Graduation Oath, gift equipment, and starting squads "
                                 "requires a US Revision 0 source ROM.");
        return false;
    }
    const QJsonObject before = project->graduationOath()->json();
    GraduationOathDialog dlg(project, parent, std::move(openEventRow1));
    if (dlg.exec() != QDialog::Accepted)
        return false;
    const QJsonObject after = dlg.result().json();
    if (after == before)
        return false;
    if (undo) {
        undo->push(new GraduationOathCommand(project, before, after, std::move(changed)));
    } else {
        project->setGraduationOath(after);
        if (changed) changed();
    }
    return true;
}

} // namespace lordly
