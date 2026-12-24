#include "app/scene_dialogue_dialog.h"
#include "app/dialogue_preview.h"
#include "app/scene_dialogue_codec.h"
#include "engine/project.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

namespace lordly {
using namespace SceneDialogueCodec;
SceneDialogueResult SceneDialogueDialog::run(Project *project_, const DirectorProgram &program,
                                             int at, bool create, bool choice,
                                             const QVector<SceneCastMember> &castList) {
    auto &dialog = *this;
    project_->loadDialogues();
    int archive = 5, entry = -1;
    QByteArray originalText;
    auto table = Dialogues::Table::Primary;
    RichDialogueFields rich;
    rich.speaker = "Speaker";
    rich.text = "New dialogue.";
    rich.pauseBeforeClose = true;
    QPair<QString, QString> choiceOpts{"Yes", "No"};
    bool startInInlineRaw = false;

    if (!create) {
        const auto &c = program.commands[at];
        archive = quint16(c.operands[1]);
        entry = quint16(c.operands[2]);
        if ((entry & 0xc000) != 0 && (entry & 0xc000) != 0x8000) {
            return {true, archive, entry};
        }
        table = entry & 0x8000 ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
        entry &= 0x3fff;
        originalText = project_->dialogues()->entry(table, archive, entry);
        if (choice) {
            const auto parsed = SceneActions::choiceOptions(originalText);
            if (!parsed) {
                return {true, archive, int(quint16(c.operands[2]))};
            }
            choiceOpts = *parsed;
        } else {
            if (const auto parsedRich = Dialogues::parseRichSpoken(originalText)) {
                rich = *parsedRich;
            } else {
                const auto sum = Dialogues::summarize(originalText);
                rich.speaker = sum.speaker;
                rich.text = sum.text;
                rich.shake = sum.hasShake;
                rich.playerSpeaker = sum.playerSpeaker;
                startInInlineRaw = true;
            }
        }
    } else {
        rich.centered = true;
    }

    dialog.setObjectName(choice ? "sceneChoiceDialog" : "sceneDialogueDialog");
    dialog.setWindowTitle(choice ? (create ? "Add choice" : "Edit choice options")
                                 : (create ? "Add dialogue" : "Edit dialogue"));
    dialog.resize(700, choice ? 540 : 710);
    auto layout = new QVBoxLayout(&dialog);
    auto help = new QLabel(
        choice ? "Choose who asks or answers (optional), then write two options of up to 24 "
                 "characters each."
               : "Click a scene cast member (or customize below). Speech bubbles fit 2 body "
                 "lines on Page 1 and 3 lines on Pages 2+; leave a blank line for a manual "
                 "page break.");
    help->setWordWrap(true);
    layout->addWidget(help);
    QPushButton *copy = nullptr;
    if (!create) {
        auto shared = new QLabel(
            QString("Archive %1, entry %2. Changes also affect other windows using this text.")
                .arg(archive)
                .arg(entry));
        shared->setWordWrap(true);
        auto sharing = new QHBoxLayout;
        sharing->addWidget(shared, 1);
        copy = new QPushButton(tr("Make independent copy"));
        copy->setObjectName("sceneDialogueMakeIndependent");
        copy->setToolTip(tr("Save this draft in a new entry and redirect only this window."));
        sharing->addWidget(copy);
        layout->addLayout(sharing);
    }

    auto form = new QFormLayout;
    auto *castPreset = new QComboBox;
    castPreset->setObjectName("sceneDialogueCastPreset");
    castPreset->addItem("Custom / keep below", -1);
    for (int ci = 0; ci < castList.size(); ++ci) {
        const auto &m = castList[ci];
        const auto label = m.slot >= 0
                               ? m.displayName
                               : QString("%1 (Portrait %2)").arg(m.displayName).arg(m.portraitId);
        castPreset->addItem(label, ci);
    }
    if (!castList.isEmpty() && !choice) {
        auto *chipBar = new QWidget;
        auto *chipLayout = new QHBoxLayout(chipBar);
        chipLayout->setContentsMargins(0, 0, 0, 0);
        chipLayout->setSpacing(5);
        for (int ci = 0; ci < qMin<qsizetype>(6, castList.size()); ++ci) {
            const auto &m = castList[ci];
            const QString shortLabel = m.speakerName.isEmpty() ? m.displayName : m.speakerName;
            auto *chip = new QPushButton(shortLabel);
            chip->setObjectName(QString("sceneDialogueCastChip%1").arg(ci));
            chip->setIconSize({22, 26});
            if (m.portraitId > 0) {
                try {
                    project_->loadAvatarArtwork();
                    auto px = project_->avatarArtwork()->dialogueWords(
                        project_->classData(), m.portraitId, m.defaultVariant ? 1 : 0);
                    if (px.isEmpty())
                        px = project_->avatarArtwork()->dialogueWords(project_->classData(),
                                                                      m.portraitId, 0);
                    if (!px.isEmpty())
                        chip->setIcon(QPixmap::fromImage(AvatarArtwork::render(px)));
                } catch (const std::exception &) {
                }
            }
            connect(chip, &QPushButton::clicked, &dialog, [castPreset, ci] {
                const int idxInCombo = castPreset->findData(ci);
                if (idxInCombo >= 0) {
                    castPreset->setCurrentIndex(idxInCombo);
                    QMetaObject::invokeMethod(castPreset, "activated", Q_ARG(int, idxInCombo));
                }
            });
            chipLayout->addWidget(chip);
        }
        chipLayout->addStretch();
        form->addRow("Quick speaker", chipBar);
    }
    form->addRow("Cast preset", castPreset);

    QLineEdit *first = new QLineEdit(choice ? choiceOpts.first : rich.speaker);
    first->setObjectName(choice ? "sceneChoiceOption1" : "sceneDialogueSpeaker");
    first->setMaxLength(choice ? 24 : 28);
    QCheckBox *playerSpeaker = nullptr;
    if (choice) {
        form->addRow("Option 1", first);
    } else {
        auto *speakerRow = new QWidget;
        auto *speakerLayout = new QHBoxLayout(speakerRow);
        speakerLayout->setContentsMargins(0, 0, 0, 0);
        speakerLayout->addWidget(first, 1);
        playerSpeaker = new QCheckBox("Player name (@%0)");
        playerSpeaker->setObjectName("sceneDialoguePlayerSpeaker");
        playerSpeaker->setChecked(rich.playerSpeaker);
        first->setEnabled(!rich.playerSpeaker);
        speakerLayout->addWidget(playerSpeaker);
        form->addRow("Speaker", speakerRow);
        connect(playerSpeaker, &QCheckBox::toggled, &dialog, [first](bool on) {
            first->setEnabled(!on);
            if (on && first->text().trimmed().isEmpty())
                first->setText("Magnus");
        });
    }

    auto *speakerActor = new QComboBox;
    speakerActor->setObjectName("sceneDialogueCast");
    if (!create || choice)
        speakerActor->addItem("Keep current window settings", -2);
    speakerActor->addItem("Fixed window", -1);
    QSet<int> castSlots;
    for (const auto &c : program.commands)
        if ((c.opcode == 0x14 || c.opcode == 0x2a || c.opcode == 3) && !c.operands.isEmpty() &&
            c.operands[0] < 28)
            castSlots.insert(int(c.operands[0]));
    if (!create && program.commands[at].operands[3] < 28)
        castSlots.insert(int(program.commands[at].operands[3]));
    for (int slot = 0; slot < 28; ++slot)
        if (castSlots.contains(slot)) {
            QString who;
            for (const auto &m : castList)
                if (m.slot == slot) {
                    who = m.speakerName.isEmpty() ? m.displayName : m.speakerName;
                    break;
                }
            speakerActor->addItem(who.isEmpty() ? tr("Follow Actor %1").arg(slot)
                                                : tr("Follow Actor %1 (%2)").arg(slot).arg(who),
                                  slot);
        }
    form->addRow("Speech window", speakerActor);

    auto *portrait = new QComboBox;
    portrait->setObjectName("sceneDialoguePortrait");
    if (!create || choice)
        portrait->addItem("Keep current portrait", -2);
    portrait->addItem("Use the text's portrait (if any)", 0);
    portrait->addItem("Use the window owner's game portrait", -1);
    portrait->setIconSize({30, 36});
    try {
        project_->loadAvatarArtwork();
        const auto classes = project_->classData();
        const auto &names = project_->records(Table::Classes);
        const auto addPortrait = [&](int id, const QString &label) {
            auto pixels = project_->avatarArtwork()->dialogueWords(classes, id, 0);
            if (pixels.isEmpty())
                pixels = project_->avatarArtwork()->dialogueWords(classes, id, 1);
            if (pixels.isEmpty())
                return;
            const auto icon = QPixmap::fromImage(AvatarArtwork::render(pixels));
            portrait->addItem(QIcon(icon), label, id);
        };
        for (int id = 1; id <= 185; ++id) {
            if (id < 165)
                addPortrait(id, tr("%1 · Class %2").arg(names[id].name).arg(id));
            else if (classes.dialoguePortraitToken(id, 0) || classes.dialoguePortraitToken(id, 1))
                addPortrait(id, tr("Story portrait · %1").arg(id));
        }
        for (int cls = 165; cls < names.size(); ++cls)
            if (!project_->contentDeleted("classes", cls))
                addPortrait(256 + cls, tr("%1 · Class %2").arg(names[cls].name).arg(cls));
    } catch (const Error &e) {
        portrait->setToolTip(
            tr("Some portrait artwork could not be loaded. %1").arg(QString::fromUtf8(e.what())));
    }
    form->addRow("Portrait", portrait);

    auto *exprRow = new QWidget;
    auto *exprLayout = new QHBoxLayout(exprRow);
    exprLayout->setContentsMargins(0, 0, 0, 0);
    auto *portraitVariant = new QComboBox;
    portraitVariant->setObjectName("sceneDialoguePortraitVariant");
    portraitVariant->setIconSize({28, 34});
    const int initialVariant = !create ? int(program.commands[at].operands[11]) : 0;
    const bool initialMirror = !create ? (program.commands[at].operands[8] != 0) : false;
    auto *mirrorPortrait = new QCheckBox("Mirror portrait");
    mirrorPortrait->setObjectName("sceneDialogueMirror");
    mirrorPortrait->setChecked(initialMirror);
    bool windowAppearanceTouched = false;
    auto refreshExpressionChoices = [&](int keepVariant) {
        const QSignalBlocker block(portraitVariant);
        portraitVariant->clear();
        int pid = portrait->currentData().toInt();
        if (pid == -2 && !create)
            pid = qint32(program.commands[at].operands[10]);
        QIcon icon0, icon1;
        bool hasAlt = false;
        if (pid > 0) {
            try {
                project_->loadAvatarArtwork();
                const auto classes = project_->classData();
                const auto p0 = project_->avatarArtwork()->dialogueWords(classes, pid, 0);
                const auto p1 = project_->avatarArtwork()->dialogueWords(classes, pid, 1);
                if (!p0.isEmpty())
                    icon0 = QPixmap::fromImage(AvatarArtwork::render(p0));
                if (!p1.isEmpty()) {
                    icon1 = QPixmap::fromImage(AvatarArtwork::render(p1));
                    hasAlt = p1 != p0;
                }
            } catch (const std::exception &) {
            }
        }
        portraitVariant->addItem(icon0, "Normal (0)", 0);
        portraitVariant->addItem(icon1, hasAlt ? "Alternate / Expression (1)" : "Variant 1", 1);
        const int found = portraitVariant->findData(keepVariant);
        portraitVariant->setCurrentIndex(qMax(0, found));
    };
    refreshExpressionChoices(initialVariant);
    exprLayout->addWidget(portraitVariant, 1);
    exprLayout->addWidget(mirrorPortrait);
    form->addRow("Expression", exprRow);

    connect(portrait, &QComboBox::currentIndexChanged, &dialog, [&] {
        windowAppearanceTouched = true;
        refreshExpressionChoices(portraitVariant->currentData().toInt());
    });
    connect(portraitVariant, &QComboBox::currentIndexChanged, &dialog,
            [&] { windowAppearanceTouched = true; });
    connect(mirrorPortrait, &QCheckBox::toggled, &dialog, [&] { windowAppearanceTouched = true; });
    connect(speakerActor, &QComboBox::currentIndexChanged, &dialog,
            [&] { windowAppearanceTouched = true; });

    QLineEdit *second = nullptr;
    QPlainTextEdit *body = nullptr;
    QCheckBox *shakeBox = nullptr;
    QCheckBox *inlineRawToggle = nullptr;
    QPlainTextEdit *inlineRawEdit = nullptr;
    QPushButton *autoWrapBtn = nullptr;
    QLabel *widthMeterLabel = nullptr;
    int presetWindowSide = -1;
    int presetPointerEdge = -1;
    int previewPageIndex = 0;
    int previewPageCount = 1;

    if (choice) {
        second = new QLineEdit(choiceOpts.second);
        second->setObjectName("sceneChoiceOption2");
        second->setMaxLength(24);
        form->addRow("Option 2", second);
    } else {
        auto *toolsBar = new QWidget;
        auto *toolsLayout = new QHBoxLayout(toolsBar);
        toolsLayout->setContentsMargins(0, 0, 0, 0);
        shakeBox = new QCheckBox("Shake window (@k)");
        shakeBox->setObjectName("sceneDialogueShake");
        shakeBox->setChecked(rich.shake);
        toolsLayout->addWidget(shakeBox);
        auto *insertPlayer = new QPushButton("Insert Player Name (@%0)");
        insertPlayer->setObjectName("sceneDialogueInsertPlayerName");
        toolsLayout->addWidget(insertPlayer);
        autoWrapBtn = new QPushButton("Auto-wrap && Paginate");
        autoWrapBtn->setObjectName("sceneDialogueAutoWrap");
        autoWrapBtn->setToolTip(
            "Normalize smart quotes/dashes to ASCII, wrap lines to N64 speech-bubble pixel width "
            "(including 8-char @%0 player name), and split pages cleanly.");
        toolsLayout->addWidget(autoWrapBtn);
        auto *sanitizeAsciiBtn = new QPushButton("Convert punctuation to ASCII");
        sanitizeAsciiBtn->setObjectName("sceneDialogueSanitizeAscii");
        sanitizeAsciiBtn->setToolTip("Convert curly quotes, em/en dashes, and ellipses into "
                                     "N64-compatible ASCII characters.");
        sanitizeAsciiBtn->hide();
        toolsLayout->addWidget(sanitizeAsciiBtn);
        inlineRawToggle = new QCheckBox("Raw Serifu source");
        inlineRawToggle->setObjectName("sceneDialogueInlineRaw");
        inlineRawToggle->setChecked(startInInlineRaw);
        toolsLayout->addWidget(inlineRawToggle);
        toolsLayout->addStretch();
        form->addRow("Effects", toolsBar);

        auto *textContainer = new QWidget;
        auto *textBox = new QVBoxLayout(textContainer);
        textBox->setContentsMargins(0, 0, 0, 0);
        textBox->setSpacing(6);
        body = new QPlainTextEdit(rich.text);
        body->setObjectName("sceneDialogueText");
        body->setMinimumSize(420, 106);
        textBox->addWidget(body);

        widthMeterLabel = new QLabel;
        widthMeterLabel->setObjectName("sceneDialogueWidthStatus");
        widthMeterLabel->setWordWrap(true);
        widthMeterLabel->setMinimumHeight(34);
        widthMeterLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        textBox->addWidget(widthMeterLabel);
        form->addRow("Text", textContainer);

        inlineRawEdit = new QPlainTextEdit(rawSerifuDisplay(originalText));
        inlineRawEdit->setObjectName("sceneDialogueInlineRawEdit");
        inlineRawEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        inlineRawEdit->setMinimumSize(420, 95);
        form->addRow("Raw source", inlineRawEdit);
        inlineRawEdit->setVisible(startInInlineRaw);

        auto syncRawMode = [&, textContainer, sanitizeAsciiBtn](bool rawMode) {
            textContainer->setVisible(!rawMode);
            body->setVisible(!rawMode);
            if (widthMeterLabel)
                widthMeterLabel->setVisible(!rawMode);
            if (rawMode && sanitizeAsciiBtn)
                sanitizeAsciiBtn->hide();
            shakeBox->setEnabled(!rawMode);
            insertPlayer->setEnabled(!rawMode);
            if (autoWrapBtn)
                autoWrapBtn->setEnabled(!rawMode);
            if (playerSpeaker)
                playerSpeaker->setEnabled(!rawMode);
            first->setEnabled(!rawMode && (!playerSpeaker || !playerSpeaker->isChecked()));
            inlineRawEdit->setVisible(rawMode);
            if (auto *lbl = form->labelForField(inlineRawEdit))
                lbl->setVisible(rawMode);
            if (auto *lbl = form->labelForField(textContainer))
                lbl->setVisible(!rawMode);
        };
        syncRawMode(startInInlineRaw);

        connect(insertPlayer, &QPushButton::clicked, &dialog, [body] {
            body->insertPlainText("@%0");
            body->setFocus();
        });
        connect(sanitizeAsciiBtn, &QPushButton::clicked, &dialog, [first, body] {
            const QString normSpeaker = printableText(first->text());
            if (normSpeaker != first->text())
                first->setText(normSpeaker);
            const QString normBody = printableText(body->toPlainText());
            if (normBody != body->toPlainText())
                body->setPlainText(normBody);
            body->setFocus();
        });
        connect(autoWrapBtn, &QPushButton::clicked, &dialog, [&] {
            const QString normSpeaker = normalizeSmartPunctuation(first->text());
            if (normSpeaker != first->text())
                first->setText(normSpeaker);
            const QString normBody = normalizeSmartPunctuation(body->toPlainText());
            if (normBody != body->toPlainText())
                body->setPlainText(normBody);
            RichDialogueFields cur;
            cur.speaker = first->text();
            cur.text = body->toPlainText();
            cur.playerSpeaker = playerSpeaker && playerSpeaker->isChecked();
            cur.shake = shakeBox && shakeBox->isChecked();
            const QString wrapped = Dialogues::autoWrapRichSpoken(project_->rom(), cur);
            if (!wrapped.isEmpty() && wrapped != body->toPlainText())
                body->setPlainText(wrapped);
            body->setFocus();
        });
        connect(inlineRawToggle, &QCheckBox::toggled, &dialog, [&](bool rawMode) {
            if (rawMode && inlineRawEdit->toPlainText().trimmed().isEmpty()) {
                try {
                    RichDialogueFields cur;
                    cur.speaker = first->text();
                    cur.text = body->toPlainText();
                    cur.playerSpeaker = playerSpeaker && playerSpeaker->isChecked();
                    cur.shake = shakeBox && shakeBox->isChecked();
                    cur.centered =
                        create ? speakerActor->currentData().toInt() >= 0 : rich.centered;
                    cur.pauseBeforeClose = create ? true : rich.pauseBeforeClose;
                    inlineRawEdit->setPlainText(rawSerifuDisplay(Dialogues::encodeRichSpoken(cur)));
                } catch (const std::exception &) {
                }
            }
            syncRawMode(rawMode);
        });
    }

    connect(castPreset, &QComboBox::activated, &dialog, [&](int comboIdx) {
        const int ci = castPreset->itemData(comboIdx).toInt();
        if (ci < 0 || ci >= castList.size())
            return;
        const auto &m = castList[ci];
        if (!choice) {
            if (playerSpeaker)
                playerSpeaker->setChecked(m.isProtagonist);
            if (!m.isProtagonist && !m.speakerName.isEmpty())
                first->setText(m.speakerName);
        }
        if (m.slot >= 0) {
            const int actorIdx = speakerActor->findData(m.slot);
            if (actorIdx >= 0)
                speakerActor->setCurrentIndex(actorIdx);
        }
        if (m.portraitId > 0) {
            const int pIdx = portrait->findData(m.portraitId);
            if (pIdx >= 0)
                portrait->setCurrentIndex(pIdx);
        }
        const int vIdx = portraitVariant->findData(m.defaultVariant);
        if (vIdx >= 0)
            portraitVariant->setCurrentIndex(vIdx);
        mirrorPortrait->setChecked(m.defaultMirror != 0);
        presetWindowSide = m.defaultSide;
        presetPointerEdge = m.defaultPointerEdge;
        windowAppearanceTouched = true;
    });

    layout->addLayout(form);

    auto *previewNavBar = new QHBoxLayout;
    previewNavBar->setContentsMargins(0, 0, 0, 0);
    previewNavBar->addWidget(new QLabel("Live N64 Speech-Bubble Preview:"));
    previewNavBar->addStretch();
    auto *prevPageBtn = new QPushButton("< Prev page");
    prevPageBtn->setObjectName("sceneDialoguePrevPage");
    prevPageBtn->setEnabled(false);
    auto *pageStepLbl = new QLabel("Page 1 / 1");
    pageStepLbl->setObjectName("sceneDialoguePageLabel");
    auto *nextPageBtn = new QPushButton("Next page >");
    nextPageBtn->setObjectName("sceneDialogueNextPage");
    nextPageBtn->setEnabled(false);
    previewNavBar->addWidget(prevPageBtn);
    previewNavBar->addWidget(pageStepLbl);
    previewNavBar->addWidget(nextPageBtn);
    if (choice) {
        prevPageBtn->hide();
        pageStepLbl->hide();
        nextPageBtn->hide();
    }
    layout->addLayout(previewNavBar);

    auto *livePreview = new QLabel(&dialog);
    livePreview->setObjectName("sceneDialogueLivePreview");
    livePreview->setAlignment(Qt::AlignCenter);
    livePreview->setMinimumSize(480, 175);
    livePreview->setStyleSheet("background: #182027; border: 1px solid #44505a;");
    layout->addWidget(livePreview);

    auto draft = [&] {
        SceneDialogueDraft value;
        if (choice) {
            value.mode = SceneDialogueDraft::Mode::Choice;
            value.first = first->text();
            value.second = second->text();
        } else {
            if (inlineRawToggle && inlineRawToggle->isChecked())
                value.mode = SceneDialogueDraft::Mode::Raw;
            if (inlineRawEdit)
                value.raw = inlineRawEdit->toPlainText();
            value.spoken = {first->text(),
                            body->toPlainText(),
                            playerSpeaker && playerSpeaker->isChecked(),
                            shakeBox && shakeBox->isChecked(),
                            create ? speakerActor->currentData().toInt() >= 0 : rich.centered,
                            create || rich.pauseBeforeClose};
        }
        value.actor = speakerActor->currentData().toInt();
        value.portrait = portrait->currentData().toInt();
        value.variant = portraitVariant->currentData().toInt();
        value.mirror = mirrorPortrait->isChecked();
        value.side = presetWindowSide;
        value.pointer = presetPointerEdge;
        return value;
    };
    const auto initial = draft();
    auto encoded = [&]() -> QByteArray {
        const auto current = draft();
        if (!create && current == initial)
            return originalText;
        return current.encode();
    };
    auto *previewTimer = new QTimer(&dialog);
    previewTimer->setSingleShot(true);
    previewTimer->setInterval(80);
    auto syncPageNavButtons = [&] {
        previewPageIndex = qBound(0, previewPageIndex, qMax(0, previewPageCount - 1));
        pageStepLbl->setText(
            QString("Page %1 / %2").arg(previewPageIndex + 1).arg(previewPageCount));
        prevPageBtn->setEnabled(previewPageIndex > 0);
        nextPageBtn->setEnabled(previewPageIndex + 1 < previewPageCount);
    };
    connect(prevPageBtn, &QPushButton::clicked, &dialog, [&] {
        if (previewPageIndex > 0) {
            --previewPageIndex;
            syncPageNavButtons();
            previewTimer->start(0);
        }
    });
    connect(nextPageBtn, &QPushButton::clicked, &dialog, [&] {
        if (previewPageIndex + 1 < previewPageCount) {
            ++previewPageIndex;
            syncPageNavButtons();
            previewTimer->start(0);
        }
    });
    connect(previewTimer, &QTimer::timeout, &dialog, [&] {
        try {
            QByteArray bytes;
            try {
                bytes = encoded();
            } catch (const std::exception &) {
                if (choice || (inlineRawToggle && inlineRawToggle->isChecked()))
                    throw;
                RichDialogueFields fallback;
                fallback.speaker = printableText(first->text(), true);
                if (fallback.speaker.trimmed().isEmpty())
                    fallback.speaker = QStringLiteral("Speaker");
                fallback.text = printableText(body->toPlainText(), true);
                if (fallback.text.trimmed().isEmpty())
                    throw;
                fallback.playerSpeaker = playerSpeaker && playerSpeaker->isChecked();
                fallback.shake = shakeBox && shakeBox->isChecked();
                fallback.centered =
                    create ? speakerActor->currentData().toInt() >= 0 : rich.centered;
                fallback.pauseBeforeClose = create ? true : rich.pauseBeforeClose;
                bytes = Dialogues::encodeRichSpoken(fallback);
            }
            const int previewArchive = archive >= 0 ? archive : 5;
            auto temp = *project_->dialogues();
            int pEntry = entry;
            if (create || archive < 0 || pEntry < 0)
                pEntry = temp.appendEntry(table, previewArchive, bytes);
            else
                temp.setEntry(table, previewArchive, pEntry, bytes);
            if (pEntry < 0 || pEntry > 0x3fff) {
                livePreview->setPixmap({});
                livePreview->setText("Speech-bubble preview unavailable for this entry.");
                return;
            }
            const quint16 rawEntry =
                quint16(pEntry | (table == Dialogues::Table::Alternate ? 0x8000 : 0));
            int effPortrait = portrait && portrait->currentData().toInt() != -2
                                  ? portrait->currentData().toInt()
                                  : (!create ? qint32(program.commands[at].operands[10]) : 0);
            if (effPortrait <= 0) {
                const int slot = speakerActor && speakerActor->currentData().toInt() >= 0
                                     ? speakerActor->currentData().toInt()
                                     : (!create ? qint32(program.commands[at].operands[3]) : -1);
                for (const auto &m : castList)
                    if (m.slot == slot && m.portraitId > 0) {
                        effPortrait = m.portraitId;
                        break;
                    }
            }
            const int effVar = portraitVariant ? portraitVariant->currentData().toInt() : 0;
            const bool effMirror = mirrorPortrait && mirrorPortrait->isChecked();
            quint32 face = effPortrait > 0 ? quint32(effPortrait) : 0U;
            if (effVar == 1 && face > 0)
                face = 0U - face;
            auto env = DialoguePlayback::environment(project_->rom());
            env.substitutions[48] = QByteArrayLiteral("Magnus") + char(0);
            env.substitutions[49] = QByteArrayLiteral("Speaker") + char(0);
            env.substitutions[50] = QByteArrayLiteral("Blue") + char(0);
            env.substitutions[51] = QByteArrayLiteral("Xenobia") + char(0);
            SceneResources resources{{1, -1, 0xffff}};
            SceneDialogue windows{0};
            DialoguePlayback playback(project_->rom(), temp);
            const int slot = resources.registerWindow(0x80198be8, 0, 0, 0, 0);
            auto record = resources.record(slot);
            put16(record, 0x88, rawEntry);
            put16(record, 0x96, quint16(previewArchive));
            quint8 wflags = 0x40;
            if (presetWindowSide == 1 ||
                (presetWindowSide < 0 && !create && program.commands[at].operands[7] != 0))
                wflags |= 4;
            if (effMirror)
                wflags |= 0x20;
            if (presetPointerEdge == 1 ||
                (presetPointerEdge < 0 && !create && program.commands[at].operands[9] != 0))
                wflags |= 8;
            put8(record, 0x8a, wflags);
            put16(record, 0x8c, 160);
            put16(record, 0x94, 148);
            put16(record, 0x92, quint16(face));
            resources.supplyRecord(slot, record);
            auto advanceUntilSettled = [&] {
                for (int step = 0; step < 300; ++step) {
                    playback.advance(resources, windows, env, {512, 0, 0, 0});
                    const int st = playback.focusedState(resources);
                    if (st == 3 || st == 6 || st == 7 || st < 0)
                        break;
                }
            };
            advanceUntilSettled();
            for (int pg = 0; pg < previewPageIndex; ++pg) {
                if (playback.focusedState(resources) == 6) {
                    playback.advance(resources, windows, env, {512, 0x8000, 0x8000, 0});
                    advanceUntilSettled();
                }
            }
            DialogueDrawing drawing(project_->rom());
            drawing.setPortraitProvider([project = project_](int id, bool variant) {
                project->loadAvatarArtwork();
                return project->avatarArtwork()->dialogueWords(project->classData(), id,
                                                               variant ? 1 : 0);
            });
            const auto img = playback.image(resources, drawing);
            const QImage pixels(reinterpret_cast<const uchar *>(img.rgba.constData()), 320, 240,
                                QImage::Format_RGBA8888);
            const QImage cropped = pixels.copy(0, 72, 320, 156);
            const QSize avail = livePreview->width() > 64 && livePreview->height() > 64
                                    ? livePreview->size() - QSize(8, 8)
                                    : QSize(472, 167);
            const QSize targetSize = cropped.size().scaled(avail, Qt::KeepAspectRatio);
            livePreview->setText({});
            livePreview->setPixmap(QPixmap::fromImage(cropped).scaled(
                targetSize, Qt::KeepAspectRatio, Qt::FastTransformation));
        } catch (const std::exception &) {
            livePreview->setPixmap({});
            livePreview->setText("Enter dialogue text above to preview the N64 speech bubble.");
        }
    });

    auto status = new QLabel;
    status->setWordWrap(true);
    layout->addWidget(status);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    auto validate = [&] {
        if (widthMeterLabel && body && !(inlineRawToggle && inlineRawToggle->isChecked())) {
            RichDialogueFields cur;
            cur.speaker = first->text();
            cur.text = body->toPlainText();
            cur.playerSpeaker = playerSpeaker && playerSpeaker->isChecked();
            cur.shake = shakeBox && shakeBox->isChecked();
            const auto rep = Dialogues::measureRichSpoken(project_->rom(), cur);
            previewPageCount = qMax(1, rep.pageCount);
            syncPageNavButtons();
            int widestPx = 0, overflowLineNum = -1, overflowPx = 0;
            for (int li = 0; li < rep.lines.size(); ++li) {
                widestPx = qMax(widestPx, rep.lines[li].pixelWidth);
                if (rep.lines[li].overflowsWidth && overflowLineNum < 0) {
                    overflowLineNum = li + 1;
                    overflowPx = rep.lines[li].pixelWidth;
                }
            }
            if (rep.exceedsMaxPages) {
                widthMeterLabel->setStyleSheet("color: #9e1b1b; font-weight: bold;");
                widthMeterLabel->setText(QString("Exceeds 8-page bubble limit (%1 pages). Split "
                                                 "into a second Dialogue step.")
                                             .arg(rep.pageCount));
            } else if (overflowLineNum > 0) {
                widthMeterLabel->setStyleSheet("color: #8a4b08; font-weight: bold;");
                widthMeterLabel->setText(
                    QString("Line %1 measures %2 / 196 px (incl. 8-char @%0 name) · click "
                            "Auto-wrap & Paginate for clean N64 margins.")
                        .arg(overflowLineNum)
                        .arg(overflowPx));
            } else if (rep.pageCount > 1) {
                widthMeterLabel->setStyleSheet("color: #1f5f3b;");
                widthMeterLabel->setText(
                    QString("%1 pages (@p@c): Page 1 uses up to 2 lines below speaker; Pages 2+ "
                            "use up to 3 lines · widest %2 / 196 px.")
                        .arg(rep.pageCount)
                        .arg(widestPx));
            } else {
                widthMeterLabel->setStyleSheet("color: #1f5f3b;");
                widthMeterLabel->setText(
                    QString("Fits single speech bubble (%1 / 2 body lines · widest %2 / 196 px).")
                        .arg(rep.lines.size())
                        .arg(widestPx));
            }
        } else if (!choice) {
            const auto rawCount = inlineRawEdit ? inlineRawEdit->toPlainText().count("@p@c") : 0;
            previewPageCount = rawCount + 1;
            syncPageNavButtons();
        }
        if (auto *sanBtn = dialog.findChild<QPushButton *>("sceneDialogueSanitizeAscii")) {
            const bool showSanitize =
                !choice && !(inlineRawToggle && inlineRawToggle->isChecked()) &&
                (hasNonAsciiOrSmartPunctuation(first->text()) ||
                 (body && hasNonAsciiOrSmartPunctuation(body->toPlainText())));
            sanBtn->setVisible(showSanitize);
        }
        const auto current = draft();
        const auto error = !create && current == initial ? QString{} : current.diagnostic();
        status->setText(error);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(error.isEmpty());
        if (copy)
            copy->setEnabled(error.isEmpty());
        previewTimer->start();
    };
    connect(first, &QLineEdit::textChanged, &dialog, validate);
    if (playerSpeaker)
        connect(playerSpeaker, &QCheckBox::toggled, &dialog, validate);
    if (second)
        connect(second, &QLineEdit::textChanged, &dialog, validate);
    if (body)
        connect(body, &QPlainTextEdit::textChanged, &dialog, validate);
    if (shakeBox)
        connect(shakeBox, &QCheckBox::toggled, &dialog, validate);
    if (inlineRawToggle)
        connect(inlineRawToggle, &QCheckBox::toggled, &dialog, validate);
    if (inlineRawEdit)
        connect(inlineRawEdit, &QPlainTextEdit::textChanged, &dialog, validate);
    if (portrait)
        connect(portrait, &QComboBox::currentIndexChanged, &dialog, validate);
    if (portraitVariant)
        connect(portraitVariant, &QComboBox::currentIndexChanged, &dialog, validate);
    if (mirrorPortrait)
        connect(mirrorPortrait, &QCheckBox::toggled, &dialog, validate);
    if (speakerActor)
        connect(speakerActor, &QComboBox::currentIndexChanged, &dialog, validate);
    validate();

    bool openDialogueTab = false, fork = false;
    if (!create) {
        connect(copy, &QPushButton::clicked, &dialog, [&] {
            fork = true;
            dialog.accept();
        });
        auto open = buttons->addButton(tr("Open in Dialogue tab"), QDialogButtonBox::ActionRole);
        open->setObjectName("sceneDialogueRaw");
        connect(open, &QPushButton::clicked, &dialog, [&] {
            if (draft() != initial) {
                QMessageBox prompt(
                    QMessageBox::Question, tr("Unsaved dialogue"),
                    tr("What should happen to your changes before opening Dialogue?"),
                    QMessageBox::NoButton, &dialog);
                prompt.setObjectName("sceneDialogueOpenPrompt");
                auto apply =
                    prompt.addButton(tr("Apply and open Dialogue"), QMessageBox::AcceptRole);
                auto discard =
                    prompt.addButton(tr("Discard and open Dialogue"), QMessageBox::DestructiveRole);
                auto cancel = prompt.addButton(QMessageBox::Cancel);
                prompt.setDefaultButton(cancel);
                prompt.setEscapeButton(cancel);
                apply->setEnabled(buttons->button(QDialogButtonBox::Ok)->isEnabled());
                prompt.exec();
                if (prompt.clickedButton() == apply) {
                    openDialogueTab = true;
                    dialog.accept();
                    return;
                }
                if (prompt.clickedButton() != discard)
                    return;
            }
            openDialogueTab = true;
            dialog.reject();
        });
    }
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    const bool accepted = dialog.exec() == QDialog::Accepted;
    SceneDialogueResult result{openDialogueTab, archive,
                               entry | (table == Dialogues::Table::Alternate ? 0x8000 : 0)};
    if (accepted && (create || fork || draft() != initial)) {
        result.draft = draft();
        result.text = encoded();
        result.independent = fork;
        result.appearanceChanged = windowAppearanceTouched;
    }
    return result;
}
} // namespace lordly
