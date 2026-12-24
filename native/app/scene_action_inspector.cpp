#include "app/scene_action_inspector.h"
#include "app/event_flag_links.h"
#include "app/main_window.h"
#include "app/pending_edits.h"
#include "app/scene_action_edit_service.h"
#include "app/scene_dialogue_codec.h"
#include "app/scene_pose_dialog.h"
#include "engine/project.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QFormLayout>
#include <QGroupBox>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QTimer>
#include <QVBoxLayout>

namespace lordly {
using namespace SceneDialogueCodec;
SceneActionInspector::SceneActionInspector(Project *project, QUndoStack *undo,
                                           SceneActionEditService &service,
                                           std::function<void()> changed, QWidget *parent)
    : QWidget(parent), project_(project), undo_(undo), service_(service),
      changed_(std::move(changed)) {
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    fields_ = new QFormLayout(this);
    fields_->setContentsMargins(6, 6, 6, 6);
}

void SceneActionInspector::clear() {
    while (fields_->rowCount())
        fields_->removeRow(0);
    action_ = {};
    invalid_ = false;
}

void SceneActionInspector::inspect(SceneId key, const SceneAction &action, bool simple,
                                   int eventRow, const QVector<SceneCastMember> &castList) {
    key_ = key;
    action_ = action;
    const auto program = project_->scenePrograms()->program(key_);
    const auto &positionCommand = program.commands[action.command];
    const quint32 opcode = positionCommand.opcode;
    const bool hasPoseCard = opcode == 3 || opcode == 0x14 || opcode == 0x2a || opcode == 0x46 ||
                             opcode == 0x64 || action.kind == SceneActionKind::CreateClassActor;
    if (hasPoseCard) {
        const bool isBody = action.kind == SceneActionKind::CreateClassActor || opcode == 0x2a;
        const bool isSprite = opcode == 0x46 || opcode == 0x64;
        const auto states = SceneActions::objectStatesBefore(program, action.command);
        const int slot = isSprite ? int(quint8(positionCommand.operands[0]))
                                  : qint32(positionCommand.operands[0]);
        SceneObjectState prior;
        for (const auto &s : states)
            if (s.sprite == isSprite && s.slot == slot)
                prior = s;
        int effBankOrClass = prior.bank;
        int effVarOrFlags = prior.variant;
        int effKeyOrPose = prior.animation;
        int effFacing = prior.facing;
        if (action.kind == SceneActionKind::CreateClassActor) {
            const auto &b = program.commands[action.command + 1];
            if ((b.operands[1] & 0xffffff00U) != 0x08880000U && qint32(b.operands[1]) > 0)
                effBankOrClass = qint32(b.operands[1]);
            effKeyOrPose = qint32(b.operands[2]);
            effVarOrFlags = (b.operands[3] ? 1 : 0) | (b.operands[4] ? 2 : 0);
        } else if (opcode == 0x2a) {
            if ((positionCommand.operands[1] & 0xffffff00U) != 0x08880000U &&
                qint32(positionCommand.operands[1]) > 0)
                effBankOrClass = qint32(positionCommand.operands[1]);
            if (qint32(positionCommand.operands[2]) >= 0)
                effKeyOrPose = qint32(positionCommand.operands[2]);
            effVarOrFlags =
                (positionCommand.operands[3] ? 1 : 0) | (positionCommand.operands[4] ? 2 : 0);
        } else if (opcode == 0x64) {
            if (qint32(positionCommand.operands[1]) > 0)
                effBankOrClass = qint32(positionCommand.operands[1]);
            if (qint32(positionCommand.operands[2]) >= 0)
                effKeyOrPose = qint32(positionCommand.operands[2]);
            effVarOrFlags = int(positionCommand.operands[3]);
            effFacing = 0;
        } else {
            if (qint32(positionCommand.operands[1]) > 0)
                effBankOrClass = qint32(positionCommand.operands[1]);
            if (qint32(positionCommand.operands[2]) >= 0)
                effKeyOrPose = qint32(positionCommand.operands[2]);
            if (qint32(positionCommand.operands[3]) >= 0)
                effFacing = qint32(positionCommand.operands[3]);
            const int varOp = (opcode == 3) ? 7 : 8;
            if (varOp < positionCommand.operands.size() &&
                qint32(positionCommand.operands[varOp]) >= 0)
                effVarOrFlags = qint32(positionCommand.operands[varOp]);
        }

        auto *card = new QGroupBox("Animation / Pose");
        card->setObjectName("sceneInlinePoseCard");
        auto *cardLayout = new QHBoxLayout(card);
        cardLayout->setContentsMargins(6, 6, 6, 6);
        auto *thumb = new QLabel;
        thumb->setFixedSize(64, 64);
        thumb->setAlignment(Qt::AlignCenter);
        int frameCount = 0;
        bool loops = false;
        const auto img =
            renderPoseThumbnail(project_, isSprite, isBody, effBankOrClass, effVarOrFlags,
                                effKeyOrPose, effFacing, &frameCount, &loops);
        if (!img.isNull())
            thumb->setPixmap(QPixmap::fromImage(
                img.scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation)));
        else
            thumb->setText("No\npreview");
        cardLayout->addWidget(thumb);

        auto *rightCol = new QVBoxLayout;
        const auto castWho =
            (!isBody && !isSprite && effBankOrClass > 0)
                ? SceneActions::bankCharacterSummary(project_->rom(), effBankOrClass)
                : QString{};
        QString summary =
            isBody ? QString("Class %1 · Pose %2").arg(effBankOrClass).arg(effKeyOrPose)
                   : QString("%1 · Key %2%3")
                         .arg(castWho.isEmpty() ? QString("Bank %1").arg(effBankOrClass) : castWho)
                         .arg(effKeyOrPose)
                         .arg(opcode == 0x64 ? QString{} : QString(" · Facing %1").arg(effFacing));
        if (frameCount > 0)
            summary += QString(" · %1 (%2 frame%3)")
                           .arg(loops ? "Looping" : "One-shot")
                           .arg(frameCount)
                           .arg(frameCount == 1 ? "" : "s");
        auto *sumLabel = new QLabel(summary);
        sumLabel->setWordWrap(true);
        rightCol->addWidget(sumLabel);

        auto *chooseBtn = new QPushButton("Change animation key…");
        chooseBtn->setObjectName("sceneActionChoosePose");
        connect(chooseBtn, &QPushButton::clicked, this, [this] { emit poseRequested(); });
        rightCol->addWidget(chooseBtn);
        cardLayout->addLayout(rightCol, 1);
        if (opcode == 3 || opcode == 0x14 || opcode == 0x46) {
            auto *outerCard = new QGroupBox(card->title());
            outerCard->setObjectName("sceneInlinePoseCard");
            card->setObjectName(QString{});
            card->setFlat(true);
            card->setTitle(QString{});
            card->layout()->setContentsMargins(0, 0, 0, 0);
            auto *outerBox = new QVBoxLayout(outerCard);
            outerBox->setContentsMargins(8, 8, 8, 8);
            outerBox->setSpacing(6);
            outerBox->addWidget(card);
            auto *btnRow = new QHBoxLayout;
            btnRow->setSpacing(4);
            auto *dirLbl = new QLabel("Direction:");
            btnRow->addWidget(dirLbl);
            for (int f = 0; f <= 3; ++f) {
                auto *fBtn = new QPushButton(compassFacingShort(f));
                fBtn->setObjectName(QString("scenePoseFacing%1").arg(f));
                fBtn->setToolTip(QString("Set facing to %1").arg(compassFacingLong(f)));
                fBtn->setMinimumWidth(56);
                fBtn->setCheckable(true);
                fBtn->setChecked(effFacing == f);
                connect(fBtn, &QPushButton::clicked, this, [this, f] {
                    if (auto *facingEdit = findChild<QLineEdit *>("sceneActionField3")) {
                        if (!facingEdit->isReadOnly())
                            facingEdit->setText(QString::number(f));
                    }
                });
                btnRow->addWidget(fBtn);
            }
            btnRow->addStretch();
            outerBox->addLayout(btnRow);
            fields_->addRow(outerCard);
        } else {
            fields_->addRow(card);
        }
    }

    QFormLayout *targetForm = fields_;
    if (opcode == 0xbf) {
        const bool isChoice = (action.kind == SceneActionKind::Choice);
        auto *dCard = new QGroupBox(isChoice ? "Player Choice" : "Spoken Dialogue");
        dCard->setObjectName("sceneInlineDialogueCard");
        auto *cardOuter = new QVBoxLayout(dCard);
        cardOuter->setContentsMargins(8, 8, 8, 8);
        cardOuter->setSpacing(6);
        auto *topRow = new QHBoxLayout;
        topRow->setSpacing(8);

        int resolvedPortrait =
            positionCommand.operands.size() > 10 ? qint32(positionCommand.operands[10]) : 0;
        int resolvedVariant =
            positionCommand.operands.size() > 11 ? qint32(positionCommand.operands[11]) : 0;
        const bool mirrored =
            positionCommand.operands.size() > 8 && positionCommand.operands[8] != 0;
        const int ownerSlot =
            (positionCommand.operands.size() > 3 && positionCommand.operands[3] < 28 &&
             positionCommand.operands.value(12, 0) == 0)
                ? int(positionCommand.operands[3])
                : -1;

        QString ownerLabel;
        for (const auto &m : castList) {
            if (m.slot == ownerSlot) {
                ownerLabel = m.displayName;
                if (resolvedPortrait <= 0 && m.portraitId > 0) {
                    resolvedPortrait = m.portraitId;
                    resolvedVariant = m.defaultVariant;
                }
                break;
            }
        }
        if (resolvedPortrait > 0) {
            try {
                project_->loadAvatarArtwork();
                auto px = project_->avatarArtwork()->dialogueWords(
                    project_->classData(), resolvedPortrait, resolvedVariant ? 1 : 0);
                if (px.isEmpty())
                    px = project_->avatarArtwork()->dialogueWords(project_->classData(),
                                                                  resolvedPortrait, 0);
                if (!px.isEmpty()) {
                    QImage faceImg = AvatarArtwork::render(px);
                    if (mirrored)
                        faceImg = faceImg.flipped(Qt::Horizontal);
                    auto *faceLbl = new QLabel;
                    faceLbl->setFixedSize(48, 56);
                    faceLbl->setAlignment(Qt::AlignCenter);
                    faceLbl->setPixmap(QPixmap::fromImage(
                        faceImg.scaled(48, 56, Qt::KeepAspectRatio, Qt::FastTransformation)));
                    topRow->addWidget(faceLbl, 0, Qt::AlignTop);
                }
            } catch (const std::exception &) {
            }
        }

        auto *textCol = new QVBoxLayout;
        textCol->setSpacing(3);
        QString headerLine =
            isChoice ? QStringLiteral("Binary Prompt") : QStringLiteral("Dialogue");
        QString bodyPreview;
        QStringList badges;
        if (ownerSlot >= 0)
            badges << (ownerLabel.isEmpty() ? QString("Actor %1").arg(ownerSlot) : ownerLabel);
        else
            badges << QStringLiteral("Fixed window");
        if (const auto bytes = commandDialogueBytes(*project_, positionCommand)) {
            const auto sum = Dialogues::summarize(*bytes);
            const int pageBreaks = int(bytes->count("@p@c"));
            if (pageBreaks > 0)
                badges << QString("%1 pages").arg(pageBreaks + 1);
            if (sum.hasShake)
                badges << QStringLiteral("Shake");
            if (sum.usesPlayerName)
                badges << QStringLiteral("Uses @%0");
            if (isChoice) {
                const auto opts = authoredWords(*project_, positionCommand, true)
                                      .value_or(qMakePair(sum.option1, sum.option2));
                bodyPreview = QString("1. %1\n2. %2").arg(opts.first, opts.second);
            } else {
                headerLine = sum.speaker.isEmpty() ? QStringLiteral("Narration") : sum.speaker;
                if (const auto richParsed = Dialogues::parseRichSpoken(*bytes))
                    bodyPreview = richParsed->text;
                else
                    bodyPreview = sum.text;
            }
        }
        auto *speakerLbl =
            new QLabel(badges.isEmpty() ? headerLine
                                        : QString("%1  ·  %2").arg(headerLine, badges.join(" · ")));
        auto sf = speakerLbl->font();
        sf.setBold(true);
        speakerLbl->setFont(sf);
        speakerLbl->setWordWrap(true);
        textCol->addWidget(speakerLbl);

        auto *bodyLbl = new QLabel(bodyPreview);
        bodyLbl->setWordWrap(true);
        bodyLbl->setStyleSheet("QLabel { background: #fdf8eb; color: #2b1d0e; border: 1px solid "
                               "#c6ab70; border-radius: 4px; padding: 6px; }");
        textCol->addWidget(bodyLbl);
        topRow->addLayout(textCol, 1);
        cardOuter->addLayout(topRow);

        auto *editBtn = new QPushButton(isChoice ? "Edit Choice Options…" : "Edit Dialogue…");
        editBtn->setObjectName("sceneInlineEditDialogue");
        editBtn->setToolTip(
            "Open the rich composer (or double-click this step in the list above).");
        connect(editBtn, &QPushButton::clicked, this, [this, isChoice] {
            if (!key_ || invalid_)
                return;
            emit dialogueRequested(isChoice);
        });
        cardOuter->addWidget(editBtn);
        fields_->addRow(dCard);

        if (simple) {
            auto *advToggle =
                new QPushButton(dialogueAdvancedExpanded_ ? "Hide advanced window settings"
                                                          : "Show advanced window settings");
            advToggle->setObjectName("sceneToggleDialogueAdvanced");
            advToggle->setCheckable(true);
            advToggle->setChecked(dialogueAdvancedExpanded_);
            auto *advBox = new QWidget(this);
            advBox->setObjectName("sceneAdvancedDialogueFields");
            auto *advForm = new QFormLayout(advBox);
            advForm->setContentsMargins(0, 4, 0, 0);
            connect(advToggle, &QPushButton::toggled, this, [this, advToggle, advBox](bool open) {
                dialogueAdvancedExpanded_ = open;
                advToggle->setText(open ? "Hide advanced window settings"
                                        : "Show advanced window settings");
                advBox->setVisible(open);
            });
            fields_->addRow(advToggle);
            fields_->addRow(advBox);
            advBox->setVisible(dialogueAdvancedExpanded_);
            targetForm = advForm;
        }
    }

    int storyFlagValue = -1;
    for (int i = 0; i < action.fields.size(); ++i) {
        const auto &f = action.fields[i];
        const auto word = program.commands[action.command + f.commandOffset].operands[f.operand];
        auto input = new QLineEdit(f.text(word));
        input->setObjectName(QString("sceneActionField%1").arg(i));
        input->setAccessibleName(f.name);
        input->setProperty("actionField", i);
        input->setReadOnly(!f.canonical(word));
        input->setToolTip(
            !f.canonical(word) ? "This value uses a native encoding; edit it in Raw commands."
            : f.scale == 1000
                ? "Game units with up to three decimal places."
                : QString("Whole numbers from %1 to %2.").arg(f.minimum).arg(f.maximum));
        if ((action.kind == SceneActionKind::SetStoryFlag ||
             action.kind == SceneActionKind::WaitForStoryFlag) &&
            i == 0) {
            storyFlagValue = f.text(word).toInt();
            auto field = new QWidget;
            auto layout = new QHBoxLayout(field);
            layout->setContentsMargins(0, 0, 0, 0);
            input->setParent(field);
            input->hide();
            auto combo = new QComboBox;
            combo->setObjectName("sceneStoryFlag");
            combo->setEditable(true);
            combo->setInsertPolicy(QComboBox::NoInsert);
            const auto names = project_->sceneEvents()->flagChoices(eventRow);
            for (auto [id, label] : names.asKeyValueRange())
                combo->addItem(label, id);
            combo->setCurrentIndex(combo->findData(storyFlagValue));
            layout->addWidget(combo, 1);
            auto create = new QPushButton("Create flag…");
            create->setObjectName("sceneCreateFlag");
            layout->addWidget(create);
            fields_->addRow("Flag", field);
            connect(combo, &QComboBox::currentIndexChanged, this, [this, combo, input] {
                if (combo->currentIndex() < 0)
                    return;
                input->setText(QString::number(combo->currentData().toInt()));
                publishFields();
                QTimer::singleShot(0, this, [this] { emit redisplayRequested(); });
            });
            connect(create, &QPushButton::clicked, this, [this, command = action.command, i] {
                bool ok = false;
                const auto name =
                    QInputDialog::getText(this, "Create flag", "Name", QLineEdit::Normal, {}, &ok);
                if (!ok)
                    return;
                try {
                    {
                        QScopedValueRollback editing(editing_, true);
                        service_.createFlag(key_, command, i, name);
                    }
                    emit refreshRequested(command);
                    if (changed_)
                        changed_();
                } catch (const std::exception &e) {
                    editing_ = false;
                    emit notice(QString::fromUtf8(e.what()));
                }
            });
            continue;
        }
        if ((action.kind == SceneActionKind::SetStoryFlag ||
             action.kind == SceneActionKind::WaitForStoryFlag) &&
            i == 1) {
            auto field = new QWidget;
            auto layout = new QHBoxLayout(field);
            layout->setContentsMargins(0, 0, 0, 0);
            input->setParent(field);
            input->hide();
            auto combo = new QComboBox;
            combo->setObjectName("sceneStoryFlagState");
            combo->addItem("OFF", 0);
            combo->addItem("ON", 1);
            if (f.maximum == 2)
                combo->addItem("Toggle", 2);
            combo->setCurrentIndex(combo->findData(f.text(word).toInt()));
            layout->addWidget(combo);
            fields_->addRow("State", field);
            connect(combo, &QComboBox::currentIndexChanged, this, [this, combo, input] {
                input->setText(QString::number(combo->currentData().toInt()));
                publishFields();
            });
            continue;
        }
        if (action.kind == SceneActionKind::MoveActor && f.canonical(word)) {
            if (i == 1 || i == 2)
                input->setToolTip(
                    "Set both start coordinates to -1 to use the Actor's current position.");
            if (i == 5 || i == 6)
                input->setToolTip("Duration 1 moves immediately. Otherwise, a nonzero speed "
                                  "determines the travel time; speed 0 uses the duration.");
        }
        if (!f.choices.isEmpty() && f.canonical(word)) {
            QStringList labels;
            for (auto choice : f.choices)
                labels << QString::number(choice);
            input->setToolTip("Choose " + labels.join(" or ") +
                              ". Change the sign to turn the other way.");
        }
        if (action.kind == SceneActionKind::SetActorPose && i > 0)
            input->setToolTip(i >= 4 && i <= 6 ? "X and Y both -1 keep all coordinates. Otherwise "
                                                 "X, Y and Z replace the position together."
                                               : "Use -1 to keep the Actor's current value.");
        if ((word & 0xffffff00U) == 0x08880000U) {
            input->setText(QString("Launch value %1").arg(word & 255));
            input->setToolTip(
                "The launch event supplies this value. Its symbolic source remains unchanged.");
        } else if (action.kind == SceneActionKind::SetActorClassPose ||
                   action.kind == SceneActionKind::CreateClassActor) {
            if (f.canonical(word) && action.kind == SceneActionKind::SetActorClassPose) {
                input->setToolTip(
                    "World scenes apply this to an existing Actor. -1 retains the current "
                    "value (or skips the command for the slot). Positions are retained; "
                    "these fields preserve the command's body flags.");
            }
        }
        if (action.kind == SceneActionKind::RoomActorChannel)
            input->setToolTip("Room scenes use drawing channels for transforms and layer order. An "
                              "active automatic divider can reassign the channel.");
        if (action.kind == SceneActionKind::TurnActor && i == 4)
            input->setToolTip("The game rounds this budget to its turning steps. Start and target "
                              "facings must differ; very short budgets can wrap the native timer.");
        if ((action.kind == SceneActionKind::CreateRotatedSceneSprite ||
             action.kind == SceneActionKind::RotateSceneSprite) &&
            f.operand == 6 && f.canonical(word))
            input->setToolTip("Native rotation: 180 is unrotated; 270 turns a quarter turn. "
                              "Reusing a sprite retains its position, pose, scale and channel.");
        if ((action.kind == SceneActionKind::CreatePathSprite ||
             action.kind == SceneActionKind::OrientSprite) &&
            f.operand >= 7 && f.canonical(word))
            input->setToolTip("A nonnegative group selects a resource path in the current ROM. "
                              "Group -1 selects a currently active path slot, from 0 through 19. "
                              "The sprite copies that path's starting heading.");
        if (action.kind == SceneActionKind::SetPathRibbonEndpoint && i > 0 && f.canonical(word))
            input->setToolTip("A point other than -1 writes only the stored milestone. Otherwise "
                              "the percentage is updated. This never clears an earlier milestone, "
                              "rewinds revealed geometry or restarts the activity flag.");
        if (action.kind == SceneActionKind::ConstructSceneImage && f.canonical(word)) {
            if (i == 0)
                input->setToolTip("Image drawing channel 1 through 19. Channel 0 uses a separate "
                                  "game drawing owner and remains available in Raw commands.");
            else if (i == 3 || i == 4)
                input->setToolTip(
                    "Signed percentage. Negative values mirror this axis; zero "
                    "collapses it. The transform must fit native fixed-point limits.");
            else if (i == 5)
                input->setToolTip("Maximum alpha for the half-resolution vignette. The original "
                                  "image pixels remain intact.");
            else if (i == 6)
                input->setToolTip(
                    "0 applies the native -90-degree Y / +5-degree Z preset; "
                    "8 uses 0-degree Y / -5-degree Z. Other encoded flag words are preserved.");
        }
        if (action.kind == SceneActionKind::ImageTransition && f.canonical(word)) {
            if (i == 0)
                input->setToolTip(
                    "Forward moves from the constructed image transform to the settled "
                    "view. Reverse captures the current pan/zoom and returns to the "
                    "constructed transform.");
            else if (i == 1)
                input->setToolTip("1 through 255 native updates before the echo drain phase.");
            else
                input->setToolTip("0 disables echo sampling. Otherwise the three-slot echo buffer "
                                  "drains against a tail budget of this value times five. Native "
                                  "drain updates can advance the counter twice.");
        }
        if (action.kind == SceneActionKind::PanImage && f.canonical(word)) {
            if (i < 2)
                input->setToolTip("Set both start coordinates to -1 to use the current position. "
                                  "These values calculate movement rates; they do not reposition "
                                  "the image immediately.");
            else if (i == 4)
                input->setToolTip(
                    "After the initial image transition completes, normal requests scale 1.0 "
                    "and reduced requests 0.7. An in-progress zoom retains the game's reversal "
                    "timing.");
            else if (i == 5)
                input->setToolTip("Positive update count. Movement ends after this many updates; "
                                  "the job releases on the following update.");
        }
        const bool classField = (action.kind == SceneActionKind::SetActorClassPose ||
                                 action.kind == SceneActionKind::CreateClassActor) &&
                                (i == 1 || i == 2);
        if (classField && !input->isReadOnly()) {
            auto classRow = new QWidget;
            auto layout = new QHBoxLayout(classRow);
            layout->setContentsMargins(0, 0, 0, 0);
            input->setMaximumWidth(100);
            layout->addWidget(input);
            auto choice = new QComboBox;
            choice->setObjectName(QString("sceneActionClassChoice%1").arg(i));
            choice->setProperty("actionField", i);
            choice->setProperty("minimumClass", f.minimum);
            choice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            choice->setMinimumContentsLength(18);
            choice->setToolTip("Choose a class from the current project. The adjacent field keeps "
                               "its numeric ID.");
            layout->addWidget(choice, 1);
            targetForm->addRow(f.name, classRow);
            connect(choice, &QComboBox::activated, input, [choice, input] {
                if (choice->currentIndex() >= 0)
                    input->setText(QString::number(choice->currentData().toInt()));
            });
        } else
            targetForm->addRow(f.name, input);
        connect(input, &QLineEdit::textChanged, this, [this] { publishFields(); });
        if (classField)
            connect(input, &QLineEdit::textChanged, this, [this] { refreshClassChoices(); });
    }

    if (storyFlagValue >= 0) {
        const int rowCtx = eventRow;
        fields_->addRow(eventFlagLinks(
            project_, rowCtx, storyFlagValue,
            [this](const EditLocation &loc) {
                if (auto *mw = dynamic_cast<MainWindow *>(window()))
                    mw->navigateTo(loc);
            },
            this));
        auto *handoffRow = new QWidget;
        auto *handoffLayout = new QVBoxLayout(handoffRow);
        handoffLayout->setContentsMargins(0, 2, 0, 2);
        handoffLayout->setSpacing(4);
        auto *useInEvent = new QPushButton("Use flag in Event Row / Branch…");
        useInEvent->setObjectName("sceneUseFlagInEvent");
        connect(useInEvent, &QPushButton::clicked, this, [this, storyFlagValue] {
            promptUseFlagInEventRow(
                project_, undo_, storyFlagValue, this,
                [this](const EditLocation &loc) {
                    if (auto *mw = dynamic_cast<MainWindow *>(window()))
                        mw->navigateTo(loc);
                },
                changed_);
        });
        handoffLayout->addWidget(useInEvent);
        auto *openHub = new QPushButton("Open in Story Flags Hub…");
        openHub->setObjectName("sceneOpenFlagHub");
        connect(openHub, &QPushButton::clicked, this, [this, storyFlagValue] {
            if (auto *mw = dynamic_cast<MainWindow *>(window()))
                mw->navigateTo({"story-flag", storyFlagValue});
        });
        handoffLayout->addWidget(openHub);
        fields_->addRow(handoffRow);
    }

    if (opcode == 3 || opcode == 7 || opcode == 0x1b || opcode == 0x2c) {
        auto wait = new QCheckBox("Wait until this action finishes");
        wait->setObjectName("sceneActionWait");
        wait->setChecked(action.waitsForCompletion);
        QString reason;
        try {
            SceneActions::setCompletion(program, action.command, !action.waitsForCompletion);
        } catch (const std::exception &e) {
            reason = QString::fromUtf8(e.what());
        }
        wait->setProperty("allowed", reason.isEmpty());
        wait->setEnabled(reason.isEmpty());
        wait->setToolTip(reason.isEmpty() ? "When unchecked, the next action starts immediately. "
                                            "The scene exit stops unfinished actions."
                                          : reason);
        fields_->addRow(wait);
        connect(wait, &QCheckBox::clicked, this, [this, command = action.command](bool enabled) {
            if (invalid_)
                return;
            try {
                {
                    QScopedValueRollback editing(editing_, true);
                    service_.commit(
                        key_,
                        SceneActions::setCompletion(project_->scenePrograms()->program(key_),
                                                    command, enabled),
                        enabled ? "Wait for scene action" : "Run scene actions together");
                }
                emit refreshRequested(command);
                if (changed_)
                    changed_();
            } catch (const std::exception &e) {
                editing_ = false;
                emit refreshRequested(command);
                emit notice(QString::fromUtf8(e.what()));
            }
        });
    }
    refreshClassChoices();
    emit notice(
        action.kind == SceneActionKind::StartBriefingActors
            ? "Uses the first eligible actor row from the launch. The anchor starts at the initial "
              "pose. "
              "The second and third components add 50 and 100. Both use slot 0, or the first "
              "vacant slot for paired actors."
        : action.kind == SceneActionKind::PanCamera
            ? "Pans and scales the world scene's projection. Scale 1 is normal. Layered scenes use "
              "their camera and transform commands instead."
        : action.kind == SceneActionKind::WaitForImageTransition
            ? "Continues only when the image transition and its echo tail have both finished. "
              "Uses the native completion query and leaves the timed-wait counter unchanged."
        : action.kind == SceneActionKind::ConstructSceneImage
            ? "Builds the vignette and starting transform from the launch image once. Keep this "
              "before Image transition. Removing it may leave later transitions without an image."
        : action.kind == SceneActionKind::ImageTransition
            ? "Runs on the scene's constructed image. Echoes drain after the duration; this action "
              "does not wait for them. Add Wait for image transition before later pan/zoom."
        : action.kind == SceneActionKind::PanImage
            ? "Pans the scene's image and requests its zoom state. Start -1/-1 uses the current "
              "position; differences of one unit or less do not pan. Zoom becomes available after "
              "the initial image transition. Add a Wait to delay later actions."
        : action.kind == SceneActionKind::SetPathRibbonEndpoint
            ? "Changes the reveal limit. A stored point takes precedence over later percentage "
              "changes; this action does not rewind or restart the ribbon."
        : action.kind == SceneActionKind::CreatePathRibbon
            ? "Creates or replaces one path in the scene's image presentation. A point overrides "
              "the percentage; point -1 and percentage -1 reveal the full path."
        : action.kind == SceneActionKind::ReleasePathRibbon
            ? "Fade releases the path after its native fade updates. Immediate release removes it "
              "at this command. Slot -1 applies to all paths."
        : action.kind == SceneActionKind::CreatePathSprite ||
                action.kind == SceneActionKind::OrientSprite
            ? "Copies the path's starting heading. Group -1 needs an active path when this action "
              "runs. Creation uses facing 0, channel 1 and scale 100%; reuse retains the sprite's "
              "other "
              "state."
        : action.kind == SceneActionKind::CreateRotatedSceneSprite
            ? "Creates with facing 0, drawing channel 1 and scale 100%. "
              "Complete values enter the project immediately and share Undo with Raw commands."
        : action.kind == SceneActionKind::RotateSceneSprite
            ? "Reuses an existing sprite and changes only its rotation. "
              "Complete values enter the project immediately and share Undo with Raw commands."
            : "Complete values enter the project immediately and share Undo with Raw commands.");
}

void SceneActionInspector::refreshClassChoices() {
    const auto &classes = project_->records(Table::Classes);
    for (auto choice : findChildren<QComboBox *>()) {
        if (!choice->objectName().startsWith("sceneActionClassChoice"))
            continue;
        const auto input = findChild<QLineEdit *>(
            QString("sceneActionField%1").arg(choice->property("actionField").toInt()));
        if (!input)
            continue;
        QStringList labels;
        QVector<int> ids;
        const int minimum = choice->property("minimumClass").toInt();
        if (minimum < 0) {
            labels << "Keep current class";
            ids << -1;
        }
        for (int i = qMax(0, minimum); i < classes.size(); ++i) {
            labels << QString("%1 · %2").arg(i).arg(classes[i].name);
            ids << i;
        }
        bool changed = choice->count() != labels.size();
        for (int i = 0; !changed && i < labels.size(); ++i)
            changed = choice->itemText(i) != labels[i] || choice->itemData(i).toInt() != ids[i];
        const QSignalBlocker block(choice);
        if (changed) {
            choice->clear();
            for (int i = 0; i < labels.size(); ++i)
                choice->addItem(labels[i], ids[i]);
        }
        bool valid = false;
        const auto text = input->text().trimmed();
        const int value = text.toInt(&valid, text.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
        const int index = valid ? choice->findData(value) : -1;
        if (choice->currentIndex() != index)
            choice->setCurrentIndex(index);
    }
}

void SceneActionInspector::publishFields() {
    if (editing_ || !key_)
        return;
    QScopedValueRollback editing(editing_, true);
    auto problem = qobject_cast<QLineEdit *>(sender());
    const auto action = action_;
    const int word = int(project_->scenePrograms()->program(key_).commands[action.command].word);
    QVector<SceneFieldEdit> edits;
    QMap<int, QLineEdit *> inputs;
    for (auto input : findChildren<QLineEdit *>()) {
        if (!input->objectName().startsWith("sceneActionField") || input->isReadOnly())
            continue;
        const int index = input->property("actionField").toInt();
        edits << SceneFieldEdit{index, input->text()};
        inputs.insert(index, input);
    }
    int badField = -1;
    try {
        service_.editFields(key_, action, edits, &badField);
        invalid_ = false;
        emit validity(true);
        emit notice("Action updated in the project.");
    } catch (const std::exception &e) {
        problem = inputs.value(badField, problem);
        QWidget *field = problem;
        if (problem && problem->isHidden()) {
            if (auto choice = problem->parentWidget()->findChild<QComboBox *>())
                field = choice;
        }
        const EditStatusEntry issue{
            QString("Scene %1 · %2 at word %3").arg(key_.label(), action.name).arg(word),
            {"scene", key_.authoredId.isEmpty() ? int(key_.nativeKey) : -1, word, key_.authoredId},
            EditStatusKind::Invalid,
            problem ? problem->accessibleName() : action.name,
            QString::fromUtf8(e.what()),
            field};
        invalid_ = true;
        emit invalidInput(issue);
        emit validity(false);
        emit notice(QString::fromUtf8(e.what()) +
                    " Complete or discard this input before changing scenes, saving or exporting.");
    }
    if (changed_)
        changed_();
}
} // namespace lordly
