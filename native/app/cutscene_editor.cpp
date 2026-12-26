#include "app/scene_selection_controller.h"
#include "app/scene_action_model.h"
#include "app/content_refresh.h"
#include "app/main_window.h"
#include "app/view_position.h"
#include "app/cutscene_editor.h"
#include "app/scene_action_editor.h"
#include "engine/event_context.h"
#include "engine/event_script.h"
#include <QUndoStack>
#include "app/actor_pose_editor.h"
#include "app/sprite_library_command.h"
#include "app/dialogue_inspector.h"
#include "app/scene_command_editor.h"
#include "app/scene_event_editor.h"
#include "app/scene_timeline.h"
#include "app/scene_key_picker.h"
#include "app/scene_preview.h"
#include "app/transform_preview.h"
#include "engine/scene_import.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSplitter>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QtConcurrent>
namespace lordly {
namespace {
QString hex(quint32 value) {
    return QString::number(value, 16).toUpper().rightJustified(8, '0');
}
class ImageView : public QGraphicsView {
  public:
    using QGraphicsView::QGraphicsView;

  protected:
    void wheelEvent(QWheelEvent *event) override {
        const double factor = event->angleDelta().y() > 0 ? 1.2 : 1 / 1.2;
        const auto next = transform().m11() * factor;
        if (next >= .03 && next <= 64)
            scale(factor, factor);
        event->accept();
    }
};
QPixmap pixmap(const RasterImage &r) {
    return QPixmap::fromImage(QImage(reinterpret_cast<const uchar *>(r.rgba.constData()), r.width,
                                     r.height, r.width * 4, QImage::Format_RGBA8888));
}
class StageScrollArea final : public QScrollArea {
  public:
    using QScrollArea::QScrollArea;

  protected:
    void resizeEvent(QResizeEvent *event) override {
        QScrollArea::resizeEvent(event);
        syncContentSize();
    }
    void showEvent(QShowEvent *event) override {
        QScrollArea::showEvent(event);
        syncContentSize();
    }

  private:
    void syncContentSize() {
        if (auto *w = widget()) {
            const auto v = viewport()->size();
            w->resize(qMax(v.width(), 560), qMax(v.height(), 460));
        }
    }
};
} // namespace
CutsceneEditor::CutsceneEditor(const Rom &rom, QWidget *parent, Project *project, QUndoStack *undo,
                               std::function<void()> changed)
    : QWidget(parent), rom_(rom), project_(project), undo_(undo), changed_(changed) {
    selection_ = new SceneSelectionController(this);
    selection_->setDraftGuard([this] { return invalidSceneInput(); });
    auto layout = new QVBoxLayout(this);
    mainSplit_ = new QSplitter;
    mainSplit_->setObjectName("cutsceneMainSplit");
    mainSplit_->setChildrenCollapsible(false);
    layout->addWidget(mainSplit_, 1);
    catalogTabs_ = new QTabWidget;
    catalogTabs_->setObjectName("cutsceneCatalogTabs");
    auto addList = [&](const QString &title, const QString &name) {
        auto panel = new QWidget;
        auto column = new QVBoxLayout(panel);
        auto searchRow = new QHBoxLayout;
        searchRow->setContentsMargins(0, 0, 0, 0);
        searchRow->setSpacing(4);
        auto search = new QLineEdit;
        search->setPlaceholderText("Search names, IDs and addresses…");
        search->setClearButtonEnabled(true);
        search->setObjectName(name + "Search");
        searchRow->addWidget(search, 1);
        auto list = new QListWidget;
        list->setObjectName(name);
        if (name == "cutsceneScenes" && project_) {
            modifiedOnly_ = new QPushButton("Modified / New");
            modifiedOnly_->setObjectName("cutsceneModifiedOnly");
            modifiedOnly_->setCheckable(true);
            modifiedOnly_->setToolTip("Show only project-authored and modified scenes.");
            searchRow->addWidget(modifiedOnly_);
            connect(modifiedOnly_, &QPushButton::toggled, this, &CutsceneEditor::filterScenes);
        }
        column->addLayout(searchRow);
        column->addWidget(list, 1);
        connect(search, &QLineEdit::textChanged, list, [this, list, name](const QString &text) {
            if (name == "cutsceneScenes" && project_) {
                filterScenes();
                return;
            }
            for (int i = 0; i < list->count(); ++i)
                list->item(i)->setHidden(
                    !list->item(i)->text().contains(text, Qt::CaseInsensitive));
        });
        catalogTabs_->addTab(panel, title);
        return list;
    };
    scenes_ = addList("Scenes", "cutsceneScenes");
    selection_->guard(scenes_);
    scenes_->setWordWrap(true);
    scenes_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scenes_->setTextElideMode(Qt::ElideNone);
    scenes_->setResizeMode(QListView::Adjust);
    if (project_) {
        auto buttons = new QHBoxLayout;
        newScene_ = new QPushButton("New scene");
        newScene_->setObjectName("sceneCreate");
        duplicateScene_ = new QPushButton("Duplicate");
        duplicateScene_->setObjectName("sceneDuplicate");
        buttons->addWidget(newScene_);
        auto options = new QPushButton("Scene options…");
        options->setObjectName("sceneOptions");
        options->setCheckable(true);
        buttons->addWidget(options);
        auto extra = new QWidget;
        auto extraLayout = new QVBoxLayout(extra);
        extraLayout->setContentsMargins(0, 0, 0, 0);
        extraLayout->addWidget(duplicateScene_);
        connect(options, &QPushButton::toggled, extra, &QWidget::setVisible);
        extra->hide();
        static_cast<QVBoxLayout *>(scenes_->parentWidget()->layout())->addLayout(buttons);
        auto actions = new QHBoxLayout;
        renameScene_ = new QPushButton("Rename");
        renameScene_->setObjectName("sceneRename");
        removeScene_ = new QPushButton("Remove authored scene");
        removeScene_->setObjectName("sceneRemove");
        actions->addWidget(renameScene_);
        actions->addWidget(removeScene_);
        extraLayout->addLayout(actions);
        templateScene_ = new QPushButton("Use as template");
        templateScene_->setObjectName("sceneUseTemplate");
        templateScene_->setToolTip("Name a replacement of this scene. It keeps the current actions and every existing game trigger; no new selector is allocated. The name is saved in the Project.");
        extraLayout->addWidget(templateScene_);
        wipeScene_ = new QPushButton("Clear scene content");
        wipeScene_->setObjectName("sceneWipe");
        extraLayout->addWidget(wipeScene_);
        static_cast<QVBoxLayout *>(scenes_->parentWidget()->layout())->addWidget(extra);
        for (auto button : {newScene_, duplicateScene_, renameScene_, removeScene_, wipeScene_, templateScene_})
            button->setEnabled(false);
        connect(newScene_, &QPushButton::clicked, this, [this] { createScene(true); });
        connect(duplicateScene_, &QPushButton::clicked, this, [this] { createScene(false); });
        connect(renameScene_, &QPushButton::clicked, this, &CutsceneEditor::renameScene);
        connect(templateScene_, &QPushButton::clicked, this, &CutsceneEditor::renameScene);
        connect(removeScene_, &QPushButton::clicked, this, &CutsceneEditor::removeScene);
        connect(wipeScene_, &QPushButton::clicked, this, &CutsceneEditor::wipeScene);
    }
    assets_ = addList("Images", "cutsceneAssets");
    mainSplit_->addWidget(catalogTabs_);
    auto details = new QWidget;
    auto detailLayout = new QVBoxLayout(details);
    auto controls = new QHBoxLayout;
    mode_ = new QComboBox;
    mode_->setObjectName("cutsceneMode");
    mode_->addItem("Resolve launch mode", -1);
    mode_->addItem("Preview mode 2", 2);
    mode_->addItem("Preview scene group", 0);
    requests_ = new QComboBox;
    requests_->setObjectName("cutsceneRequests");
    images_ = new QComboBox;
    images_->setObjectName("cutsceneImages");
    images_->setMinimumContentsLength(15);
    images_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    controls->addWidget(mode_);
    controls->addWidget(requests_, 1);
    controls->addWidget(images_, 1);
    detailLayout->addLayout(controls);
    sceneStatus_ = new QLabel("Reading the ROM's Director catalog…");
    sceneStatus_->setObjectName("cutsceneStatus");
    sceneStatus_->setWordWrap(true);
    detailLayout->addWidget(sceneStatus_);
    auto pages = new QTabWidget;
    pages->setObjectName("cutsceneDetailPages");
    detailPages_ = pages;
    auto preview = new QWidget;
    auto previewLayout = new QVBoxLayout(preview);
    previewLayout->addWidget(createBackgroundControls());
    auto imageTools = new QHBoxLayout;
    auto fit = new QPushButton("Fit image"), actual = new QPushButton("Actual pixels");
    frames_ = new QComboBox;
    frames_->setObjectName("cutsceneFrames");
    frames_->setMinimumWidth(165);
    frames_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    imageTools->addWidget(fit);
    imageTools->addWidget(actual);
    imageTools->addWidget(frames_);
    imageTools->addStretch();
    previewLayout->addLayout(imageTools);
    auto previewSplit = new QSplitter;
    canvas_ = new QGraphicsScene(this);
    view_ = new ImageView(canvas_);
    view_->setObjectName("cutsceneCanvas");
    view_->setDragMode(QGraphicsView::ScrollHandDrag);
    view_->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    QPixmap checker(24, 24);
    checker.fill(QColor("#252931"));
    {
        QPainter p(&checker);
        p.fillRect(0, 0, 12, 12, QColor("#2e333c"));
        p.fillRect(12, 12, 12, 12, QColor("#2e333c"));
    }
    view_->setBackgroundBrush(checker);
    previewSplit->addWidget(view_);
    layers_ = new QListWidget;
    layers_->setObjectName("cutsceneLayers");
    layers_->setMinimumWidth(150);
    previewSplit->addWidget(layers_);
    previewSplit->setSizes({750, 200});
    previewLayout->addWidget(previewSplit, 1);
    imageStatus_ = new QLabel;
    imageStatus_->setObjectName("cutsceneImageStatus");
    imageStatus_->setWordWrap(true);
    imageStatus_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    previewLayout->addWidget(imageStatus_);
    pages->addTab(preview, "Background preview");
    commands_ = new QTableWidget(0, 4);
    selection_->guard(commands_);
    commands_->setObjectName("cutsceneCommands");
    commands_->setHorizontalHeaderLabels({"Word", "Command", "Operands", "Meaning"});
    commands_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    commands_->setSelectionBehavior(QAbstractItemView::SelectRows);
    commands_->setAlternatingRowColors(true);
    commands_->verticalHeader()->hide();
    commands_->horizontalHeader()->setStretchLastSection(true);
    commands_->setColumnWidth(0, 60);
    commands_->setColumnWidth(1, 210);
    commands_->setColumnWidth(2, 270);
    if (project_) {
        auto programPage = new QSplitter(Qt::Vertical);
        programPage->addWidget(commands_);
        commandEditor_ = new SceneCommandEditor(project_, undo, changed);
        programPage->addWidget(commandEditor_);
        programPage->setSizes({350, 350});
        pages->addTab(programPage, "Commands");
        connect(commandEditor_, &SceneCommandEditor::programChanged, this, [this] {
            refreshSceneInputState();
        });
    } else
        pages->addTab(commands_, "Source commands");
    const auto initialAnimations = project_ ? project_->bodyAnimationData() : BodyAnimationData::Pointer{};
    auto actorInspector = new ActorPoseEditor(rom_, nullptr, initialAnimations);
    scenePreview_ = new ScenePreview(rom_);
    scenePreview_->setSelectionController(selection_);
    if (project_) {
        scenePreview_->setScenariosProvider([project]() -> const Scenarios * {
            try {
                project->loadScenarios();
                return project->scenarios() ? &*project->scenarios() : nullptr;
            } catch (const Error &) {
                return nullptr;
            }
        });
        scenePreview_->setCustomMusicProvider([project]() -> const CustomMusicLibrary * {
            try {
                project->loadCustomMusic();
                return project->customMusic() ? &*project->customMusic() : nullptr;
            } catch (const Error &) {
                return nullptr;
            }
        });
        scenePreview_->setPortraitProvider([project](int id, bool variant) {
            project->loadAvatarArtwork();
            return project->avatarArtwork()->dialogueWords(project->classData(), id, variant ? 1 : 0);
        });
        actorInspector->setSpriteLibrary([project, undo, changed](SpriteAsset asset) {
            auto library = project->sprites();
            library.replace(asset);
            undo->push(new SpriteLibraryCommand(project, "Copy actor pose to Art Library", std::move(library)));
            if (changed) changed();
        });
        auto artwork = [project] {
            return project->combatArtwork() ? project->combatArtwork()->previewEdits()
                                            : ActorArtworkEdits{};
        };
        project->loadIconArtwork();
        project->loadGraduationOath();
        scenePreview_->setItems(project->itemData(), *project->iconArtwork());
        scenePreview_->setGraduationOath(project->graduationOath());
        watchProjectChanges(undo_, this, Domain::Events, [this](const ProjectChangeSet &) {
            if (!project_) return;
            project_->loadGraduationOath();
            scenePreview_->setGraduationOath(project_->graduationOath());
            if (directors_) {
                const auto &sels = programs().original().selectors();
                if (GraduationOath::ceremonySceneSelector < sels.size() &&
                    selectedScene() == SceneId(sels[GraduationOath::ceremonySceneSelector]))
                    selectScene();
            }
        });
        scenePreview_->setBodyAnimations(initialAnimations);
        const auto initialArtwork = artwork();
        scenePreview_->setArtwork(initialArtwork);
        actorInspector->setArtwork(initialArtwork);
        auto signature = [project] {
            QJsonArray items;
            for (const auto &record : project->records(Table::Items)) if (!project->contentDeleted("items",record.id))
                items << QJsonArray{record.name, QString::fromLatin1(record.bytes.toHex())};
            QJsonArray classes;
            for (const auto &record : project->records(Table::Classes)) if (!project->contentDeleted("classes",record.id))
                classes << QJsonArray{record.name,QString::fromLatin1(record.bytes.toHex())};
            return QJsonObject{
                {"classes", classes},
                {"items", items},
                {"icons", project->iconArtwork()->json()},
                {"routes",
                 project->animationRoutes() ? project->animationRoutes()->json() : QJsonObject{}},
                {"overrides", project->animationOverrides() ? project->animationOverrides()->json()
                                                            : QJsonObject{}},
                {"sequences", project->animationSequences() ? project->animationSequences()->json()
                                                            : QJsonObject{}},
                {"art",
                 project->avatarArtwork() ? project->avatarArtwork()->json() : QJsonObject{}},
                {"combat",
                 project->combatArtwork() ? project->combatArtwork()->json() : QJsonObject{}}};
        };
        watchProjectChanges(undo_, this, Domain::Classes | Domain::Items | Domain::Artwork | Domain::Names,
                [this, signature, artwork, actorInspector, previous = signature()](const ProjectChangeSet &) mutable {
                    const auto next = signature();
                    if (next != previous) {
                        if (next["items"] != previous["items"] ||
                            next["icons"] != previous["icons"])
                            scenePreview_->setItems(project_->itemData(), *project_->iconArtwork());
                        if (next["items"] != previous["items"] ||
                            next["classes"] != previous["classes"] ||
                            next["routes"] != previous["routes"] ||
                            next["overrides"] != previous["overrides"] ||
                            next["sequences"] != previous["sequences"]) {
                            const auto animations = project_->bodyAnimationData();
                            scenePreview_->setBodyAnimations(animations);
                            actorInspector->setBodyAnimations(animations);
                            if (keyPicker_)
                                keyPicker_->setBodyAnimations(animations);
                        }
                        previous = next;
                        const auto edits = artwork();
                        scenePreview_->setArtwork(edits);
                        if(keyPicker_)keyPicker_->setArtwork(edits);
                        actorInspector->setArtwork(edits);
                    }
                });
    }
    pages->addTab(scenePreview_, "Scene playback");
    pages->addTab(actorInspector, "Pose inspector");
    transformPreview_ = new TransformPreview(rom_);
    pages->addTab(transformPreview_, "Transform preview");
    dialogue_ =
        project ? new DialogueInspector(project, undo, changed) : new DialogueInspector(rom_);
    pages->addTab(dialogue_, "Dialogue");
    connect(pages, &QTabWidget::currentChanged, this, [this, pages] {
        if (project_ && (pages->currentWidget() == scenePreview_ || pages->currentWidget() == workspace_))
            scenePreview_->setDialogues(project_->dialogues());
    });
    commands_->setToolTip(
        "Double-click an Actor creation, dialogue or transform command to preview it.");
    connect(commands_, &QTableWidget::cellDoubleClicked, this,
            [this, pages, actorInspector](int row, int) {
                if (!directors_ || !scenes_->currentItem())
                    return;
                const auto program = programs().program(selectedScene());
                if (row < 0 || row >= program.commands.size())
                    return;
                const auto &command = program.commands[row];
                if (command.opcode == 0x14) {
                    actorInspector->selectCommand(program, row);
                    pages->setCurrentWidget(actorInspector);
                    return;
                }
                if (command.opcode == 8) {
                    transformPreview_->selectCommand(program, row);
                    pages->setCurrentWidget(transformPreview_);
                    return;
                }
                if (command.opcode != 0xbf || command.operands.size() != 13)
                    return;
                dialogue_->selectEntry(quint16(command.operands[1]), quint16(command.operands[2]));
                revealDialogue();
            });
    if (project_) {
        pages->addTab(new SceneEventEditor(project_, undo_, changed), "Event launches");
        // The Stage and Commands pages share one program. Compare snapshots only
        // for relevant domains, including legacy commands that report all content.
        watchProjectChanges(undo_, this, Domain::Events | Domain::Scenes,
            [this, scenes = project_->scenePrograms()->json(),
             events = project_->sceneEvents()->json()](const ProjectChangeSet &changes) mutable {
                bool programChanged = false, eventsChanged = false;
                if (changes.domains & Domain::Scenes) {
                    const auto next = project_->scenePrograms()->json();
                    programChanged = next != scenes;
                    scenes = next;
                }
                if (changes.domains & Domain::Events) {
                    const auto next = project_->sceneEvents()->json();
                    eventsChanged = next != events;
                    events = next;
                }
                if (eventsChanged && selection_->canChange())
                    refreshEventRows();
                if (programChanged && !commandEditor_->editing())
                    refreshSceneInputState();
                else if (eventsChanged && !invalidSceneInput()) {
                    filterScenes();
                    selectScene();
                }
                if (programChanged && changed_)
                    changed_();
            });
    }
    if (project_) {
        actionEditor_ = new SceneActionEditor(project_, undo_, changed, nullptr, selection_);
        pages->addTab(actionEditor_, "Actions");
        scenePreview_->setObjectNavigationEnabled(true);
        auto findObject = [this, pages](int selector, SceneSelectionTarget object) {
            const int slot = object.slot;
            if (invalidSceneInput())
                return;
            SceneId target;
            for (const auto &id : programs().scenes())
                if (programs().resource(id).selectors.contains(selector)) {
                    target = id;
                    break;
                }
            if (!target) {
                sceneStatus_->setText("The playback script has no editable scene in this project.");
                return;
            }
            if (selectedScene() != target &&
                !openScene({"scene", int(target.nativeKey), -1, target.authoredId}))
                return;
            const bool actor = object.kind == SceneObjectKind::Actor;
            if (actor ? actionEditor_->selectActor(slot) : actionEditor_->selectSprite(slot)) {
                focusStepInspector();
                return;
            }
            if (!actor) {
                const auto program = programs().program(target);
                for (int i = 0; i < program.commands.size(); ++i) {
                    const auto &c = program.commands[i];
                    if (c.opcode == 0x63 && (c.operands[0] & 0xffffff00U) != 0x08880000U &&
                        quint8(c.operands[0]) == slot) {
                        commands_->setCurrentCell(i, 0);
                        commandEditor_->selectCommand(target, i);
                        pages->setCurrentWidget(commandEditor_->parentWidget());
                        return;
                    }
                }
            }
            sceneStatus_->setText(QString("%1 %2 has no directly editable action in this script; "
                                          "it may come from launch context.")
                                      .arg(actor ? "Actor" : "Sprite")
                                      .arg(slot));
        };
        connect(scenePreview_, &ScenePreview::findActorAction, this,
                [findObject](int selector, int slot) {
                    findObject(selector, {SceneObjectKind::Actor, slot});
                });
        connect(scenePreview_, &ScenePreview::findSpriteAction, this,
                [findObject](int selector, int slot) {
                    findObject(selector, {SceneObjectKind::Sprite, slot});
                });
        connect(actionEditor_, &SceneActionEditor::editDialogue, this,
                [this](int selector, int entry) {
                    if (!dialogue_) return;
                    dialogue_->selectEntry(selector, entry);
                    revealDialogue();
                });
        connect(selection_, &SceneSelectionController::commandChanged, this, [this](int command) {
            if (command >= 0 && !commands_->signalsBlocked() && commands_->currentRow() != command)
                commands_->setCurrentCell(command, 0);
        });
        connect(scenePreview_, &ScenePreview::timelineChanged, actionEditor_, &SceneActionEditor::updateTimeline);
        connect(scenePreview_, &ScenePreview::exitReached, actionEditor_, &SceneActionEditor::reportExit);
        connect(scenePreview_, &ScenePreview::actorPlacedAtPlayhead, actionEditor_, &SceneActionEditor::placeActorAtPlayhead);
        connect(actionEditor_, &SceneActionEditor::previewUpdateRequested, scenePreview_, &ScenePreview::seekToUpdate);
        connect(actionEditor_, &SceneActionEditor::actionActivated, this, [this](int command) {
            if (invalidSceneInput()) return;
            const auto program = programs().program(selectedScene());
            if (command >= 0 && command < program.commands.size())
                scenePreview_->seekToCommand(program.commands[command].word);
        });
        connect(actionEditor_, &SceneActionEditor::choosePosition, this,
                [this, pages](int command, int slot) {
                    if (invalidSceneInput()) return;
                    pages->setCurrentWidget(workspace_ ? workspace_ : scenePreview_);
                    scenePreview_->beginPositionPick(command, slot);
                });
        connect(scenePreview_, &ScenePreview::positionPicked, this,
                [this](int command, SceneVector position) {
                    if (invalidSceneInput()) return;
                    actionEditor_->applyPosition(command, position);
                    focusStepInspector();
                });
        connect(actionEditor_, &SceneActionEditor::validityChanged, this,
                &CutsceneEditor::refreshSceneInputState);
        connect(commands_->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
                [this](const QModelIndex &index) {
                    if (commands_->signalsBlocked() || !selectedScene() || !selection_->canChange())
                        return;
                    commandEditor_->selectCommand(selectedScene(), index.row());
                    actionEditor_->selectCommand(index.row());
                });
    }
    detailLayout->addWidget(pages, 1);
    auto stageScroll = new StageScrollArea;
    stageScroll->setWidgetResizable(false);
    stageScroll->setFrameShape(QFrame::NoFrame);
    stageScroll->setWidget(details);
    mainSplit_->addWidget(stageScroll);
    mainSplit_->setSizes({310, 1000});
    connect(fit, &QPushButton::clicked, this, [this] {
        if (image_)
            view_->fitInView(canvas_->sceneRect(), Qt::KeepAspectRatio);
    });
    connect(actual, &QPushButton::clicked, this, [this] { view_->resetTransform(); });
    connect(frames_, &QComboBox::currentIndexChanged, this, [this] { showImage(); });
    connect(layers_, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        const int row = layers_->row(item);
        if (row >= 0 && row < layerItems_.size())
            layerItems_[row]->setVisible(item->checkState() == Qt::Checked);
    });
    connect(layers_, &QListWidget::currentRowChanged, this, [this](int row) {
        canvas_->clearSelection();
        if (row >= 0 && row < layerItems_.size())
            layerItems_[row]->setSelected(true);
    });
    connect(scenes_, &QListWidget::currentRowChanged, this, [this] { selectScene(); });
    connect(mode_, &QComboBox::currentIndexChanged, this, [this] { selectScene(); });
    connect(requests_, &QComboBox::currentIndexChanged, this, [this] { selectRequest(); });
    connect(images_, &QComboBox::currentIndexChanged, this,
            [this] { selectImage(images_->currentData().toString()); });
    connect(assets_, &QListWidget::currentRowChanged, this, [this] {
        if (catalogTabs_->currentIndex() == 1 && assets_->currentItem())
            selectImage(assets_->currentItem()->data(Qt::UserRole).toString());
    });
    connect(catalogTabs_, &QTabWidget::currentChanged, this, [this, pages](int tab) {
        if(commandEditor_)pages->setTabEnabled(pages->indexOf(commandEditor_->parentWidget()), tab == 0);
        if (actionEditor_) {
            const int idx = pages->indexOf(actionEditor_);
            if (idx >= 0) pages->setTabEnabled(idx, tab == 0);
            actionEditor_->setEnabled(tab == 0 && (!commandEditor_ || !commandEditor_->property("invalidEdits").toBool()));
        }
        mode_->setEnabled(tab == 0);
        requests_->setEnabled(tab == 0);
        images_->setEnabled(tab == 0);
        if (tab) {
            backgroundChoice_->setEnabled(false);
            backgroundApply_->setEnabled(false);
            backgroundRestore_->setEnabled(false);
        }
        if (!tab)
            selectScene();
        else if (assets_->currentItem())
            selectImage(assets_->currentItem()->data(Qt::UserRole).toString());
        else
            assets_->setCurrentRow(0);
    });
    for (const auto &asset : SceneImages::catalog()) {
        auto item = new QListWidgetItem(asset.name + " · " + asset.id, assets_);
        item->setData(Qt::UserRole, asset.id);
        item->setToolTip(asset.container + " · resource " + hex(asset.key));
    }
    createWorkspace(pages);
    struct Result {
        std::optional<ScenePrograms> value;
        QString error;
    };
    auto watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher] {
        auto result = watcher->result();
        watcher->deleteLater();
        if (!result.value) {
            sceneStatus_->setText(result.error);
            return;
        }
        if (directors_)
            return;
        readOnlyPrograms_ = std::move(result.value);
        directors_ = readOnlyPrograms_->original();
        reloadScenes();
    });
    const auto snapshot = project_ ? project_->scenePrograms() : std::optional<ScenePrograms>{};
    watcher->setFuture(QtConcurrent::run([rom = rom_, snapshot] {
        try {
            return Result{snapshot ? *snapshot : ScenePrograms::load(rom), {}};
        } catch (const std::exception &e) {
            return Result{{}, QString::fromUtf8(e.what())};
        }
    }));
}
void CutsceneEditor::setSaveProvider(std::function<const SaveDocument *()> provider) {
    scenePreview_->setSaveProvider(std::move(provider));
}
DialogueInspector *CutsceneEditor::takeDialogueTab() {
    if (!dialogue_ || !detailPages_)
        return nullptr;
    const int idx = detailPages_->indexOf(dialogue_);
    if (idx >= 0)
        detailPages_->removeTab(idx);
    if (project_ && undo_) {
        watchProjectChanges(undo_, this, Domain::Dialogue, [this](const ProjectChangeSet &) {
            if (project_ && project_->dialogues() && detailPages_ &&
                (detailPages_->currentWidget() == scenePreview_ ||
                 detailPages_->currentWidget() == workspace_))
                scenePreview_->setDialogues(project_->dialogues());
        });
    }
    return dialogue_;
}
void CutsceneEditor::focusStepInspector() {
    if (!actionEditor_)
        return;
    if (stepInspectorToggle_ && !stepInspectorToggle_->isChecked())
        stepInspectorToggle_->setChecked(true);
    actionEditor_->show();
    if (detailPages_ && workspace_)
        detailPages_->setCurrentWidget(workspace_);
    actionEditor_->setFocus(Qt::OtherFocusReason);
}
void CutsceneEditor::setCatalogVisible(bool visible) {
    if (!catalogTabs_)
        return;
    if (!visible && catalogTabs_->isVisible() && catalogTabs_->width() > 80)
        savedCatalogWidth_ = catalogTabs_->width();
    catalogTabs_->setVisible(visible);
    if (visible && mainSplit_ && mainSplit_->count() >= 2) {
        const int total = qMax(800, width());
        const int restoreW = qBound(220, savedCatalogWidth_, total / 2);
        mainSplit_->setSizes({restoreW, qMax(400, total - restoreW)});
        if (scenes_ && scenes_->currentItem())
            scenes_->scrollToItem(scenes_->currentItem());
    }
    if (catalogToggle_) {
        const QSignalBlocker block(catalogToggle_);
        catalogToggle_->setChecked(visible);
        catalogToggle_->setText(visible ? tr("Hide scenes") : tr("Show scenes"));
    }
}
void CutsceneEditor::revealDialogue() {
    if (!dialogue_)
        return;
    const auto returnScene = selectedScene();
    dialogue_->setReturnCallback("← Back to Cutscene", [this, returnScene] {
        dialogue_->setReturnCallback({}, {});
        if (auto *mw = dynamic_cast<MainWindow *>(window())) {
            mw->navigateTo(!returnScene.authoredId.isEmpty()
                               ? EditLocation{"scene", -1, -1, returnScene.authoredId}
                               : EditLocation{"scene", int(returnScene.nativeKey)});
            return;
        }
        if (detailPages_ && workspace_)
            detailPages_->setCurrentWidget(workspace_);
    });
    for (auto parent = dialogue_->parentWidget(); parent; parent = parent->parentWidget()) {
        if (auto tabs = qobject_cast<QTabWidget *>(parent)) {
            for (int i = 0; i < tabs->count(); ++i)
                if (tabs->widget(i) == dialogue_ || tabs->widget(i)->isAncestorOf(dialogue_))
                    tabs->setCurrentIndex(i);
        }
    }
    dialogue_->setFocus(Qt::OtherFocusReason);
}

void CutsceneEditor::setReturnLocation(const EditLocation &loc, const QString &label) {
    if (!selection_->canChange())
        return;
    returnLocation_ = loc;
    if (backToEventButton_) {
        backToEventButton_->setText(label.isEmpty() ? QString("← Back to Event Row") : label);
        backToEventButton_->setVisible(!loc.editor.isEmpty());
    }
    refreshProvenance();
}

const SceneSelectionState &CutsceneEditor::selection() const {
    return selection_->current();
}

bool CutsceneEditor::canChangeSelection() const {
    return selection_->canChange();
}

bool CutsceneEditor::openScene(const EditLocation &location) {
    if (selection_->canChange())
        flushPendingProjectRefresh(this);
    if (!directors_ && project_ && project_->scenePrograms()) {
        directors_ = programs().original();
        reloadScenes();
    }
    if (!directors_)
        return false;
    if (!selection_->canChange()) {
        const auto &state = selection_->current();
        const auto &scene = state.sceneId;
        if ((!location.key.isEmpty() && location.key != scene.authoredId) ||
            (location.key.isEmpty() && location.id >= 0 && quint32(location.id) != scene.nativeKey &&
             !programs().resource(scene).selectors.contains(location.id)) ||
            (location.child >= 0 && location.child != state.commandWord))
            return false;
        if (actionEditor_ && actionEditor_->property("invalidEdits").toBool())
            focusStepInspector();
        else if (commandEditor_) {
            if (auto technical = findChild<QCheckBox *>("cutsceneRawToggle"))
                technical->setChecked(true);
            detailPages_->setCurrentWidget(commandEditor_->parentWidget());
        }
        return true;
    }
    catalogTabs_->setCurrentIndex(0);
    if (workspace_)
        detailPages_->setCurrentWidget(workspace_);
    if (location.id < 0 && location.key.isEmpty())
        return true;

    auto findScene = [this](const SceneId &id) -> QListWidgetItem * {
        for (int i = 0; i < scenes_->count(); ++i) {
            auto item = scenes_->item(i);
            if (item->data(Qt::UserRole).toUInt() == id.nativeKey &&
                item->data(Qt::UserRole + 1).toString() == id.authoredId)
                return item;
        }
        return nullptr;
    };
    auto item = findScene(location.key.isEmpty() ? SceneId(quint32(location.id))
                                                  : SceneId::authored(location.key));
    if (!item && location.key.isEmpty() && location.id >= 0) {
        for (const auto &scene : programs().authoredScenes())
            if (scene.selector == location.id) {
                item = findScene(SceneId::authored(scene.id));
                break;
            }
        const auto selectors = programs().runtimeDirectors().selectors();
        if (!item && location.id < selectors.size() && selectors[location.id])
            item = findScene(SceneId(selectors[location.id]));
    }
    if (!item)
        return false;

    auto search = findChild<QLineEdit *>("cutsceneScenesSearch");
    if (item->isHidden() || !search->text().isEmpty()) {
        const QSignalBlocker blockSearch(search), blockRows(eventRows_), blockModified(modifiedOnly_);
        search->clear();
        eventRows_->setCurrentIndex(0);
        modifiedOnly_->setChecked(false);
        const QSignalBlocker blockList(scenes_);
        filterScenes();
        scenes_->setCurrentItem(item);
        selectScene();
    } else {
        const bool sameItem = scenes_->currentItem() == item;
        scenes_->setCurrentItem(item);
        if (sameItem && project_ && location.id == GraduationOath::ceremonySceneSelector)
            selectScene();
    }
    scenes_->scrollToItem(item);
    selectCommandWord(location.child);
    return !item->isHidden();
}

void CutsceneEditor::selectCommandWord(int word) {
    if (word < 0 || invalidSceneInput())
        return;
    if (actionEditor_)
        actionEditor_->selectWord(word);
    else if (scenePreview_)
        scenePreview_->seekToCommand(word);
}

void CutsceneEditor::refreshProvenance() {
    if (!provenanceBar_ || !provenanceLabel_ || !openLaunchButton_)
        return;
    primaryLaunchLocation_ = {};
    QStringList launches;
    const auto key = selectedScene();
    if (project_ && key && (readOnlyPrograms_ || project_->scenePrograms())) {
        try {
            project_->loadSceneEvents();
            const auto &res = programs().resource(key);
            QSet<int> selectors(res.selectors.cbegin(), res.selectors.cend());
            for (const auto &ref : project_->sceneEvents()->sceneReferences()) {
                if (!selectors.contains(ref.selector))
                    continue;
                auto rowLabel = project_->sceneEvents()->missionName(ref.row);
                if (rowLabel.isEmpty())
                    rowLabel = EventContexts::programName(ref.row);
                auto name = ref.name;
                name.replace("Director resource", "Cutscene resource");
                const auto label = QString("Event Row %1 (%2) · %3").arg(ref.row).arg(rowLabel, name);
                if (!launches.contains(label))
                    launches << label;
                if (primaryLaunchLocation_.editor.isEmpty())
                    primaryLaunchLocation_ = {"story-event", ref.row, ref.offset, ref.ruleId};
            }
        } catch (const std::exception &) {
        }
    }
    const bool hasLaunches = !launches.isEmpty();
    const bool hasReturn = !returnLocation_.editor.isEmpty();
    bool isGraduationScene = false;
    if (project_ && project_->rom().revision() == 0 && key &&
        (readOnlyPrograms_ || project_->scenePrograms())) {
        try {
            const auto &sels = programs().resource(key).selectors;
            isGraduationScene = sels.contains(2) || sels.contains(541) || sels.contains(542);
        } catch (const std::exception &) {
        }
    }
    provenanceLabel_->setText(
        hasLaunches ? QString("Launched by: %1").arg(launches.mid(0, 2).join("  |  ")) +
                          (launches.size() > 2
                               ? QString("  (+%1 more)").arg(launches.size() - 2)
                               : QString{})
                    : QString{});
    provenanceLabel_->setVisible(hasLaunches);
    const bool redundantLaunchBtn =
        hasReturn && returnLocation_.id == primaryLaunchLocation_.id;
    openLaunchButton_->setVisible(!primaryLaunchLocation_.editor.isEmpty() && !redundantLaunchBtn);
    if (backToEventButton_)
        backToEventButton_->setVisible(hasReturn);
    if (graduationOathButton_)
        graduationOathButton_->setVisible(isGraduationScene);
    provenanceBar_->setVisible(hasLaunches || hasReturn || isGraduationScene);
}
SceneId CutsceneEditor::selectedScene() const {
    return selection_->current().sceneId;
}
SceneId CutsceneEditor::browserScene() const {
    const auto item = scenes_->currentItem();
    if (!item)
        return {};
    const auto authored = item->data(Qt::UserRole + 1).toString();
    return authored.isEmpty() ? SceneId(item->data(Qt::UserRole).toUInt())
                              : SceneId::authored(authored);
}
bool CutsceneEditor::invalidSceneInput() const {
    return (commandEditor_ && commandEditor_->property("invalidEdits").toBool()) ||
           (actionEditor_ && actionEditor_->property("invalidEdits").toBool());
}
void CutsceneEditor::refreshSceneInputState() {
    const bool valid = selection_->canChange();
    if (!valid)
        scenePreview_->pauseForEditing();
    scenePreview_->setEnabled(valid);
    if (timeline_)
        timeline_->setEnabled(valid);
    if (auto compose = findChild<QPushButton *>("sceneComposeStep"))
        compose->setEnabled(valid);
    commands_->setEnabled(valid);
    scenes_->setEnabled(valid);
    catalogTabs_->setEnabled(valid);
    if (eventRows_)
        eventRows_->setEnabled(valid);
    mode_->setEnabled(valid);
    if (commandEditor_)
        commandEditor_->setEnabled(!actionEditor_ || !actionEditor_->property("invalidEdits").toBool());
    if (actionEditor_)
        actionEditor_->setEnabled(!commandEditor_ || !commandEditor_->property("invalidEdits").toBool());
    if (valid) reloadScenes();
    else {
        backgroundChoice_->setEnabled(false);
        backgroundApply_->setEnabled(false);
        backgroundRestore_->setEnabled(false);
        for (auto button : {newScene_, duplicateScene_, renameScene_, removeScene_, wipeScene_, templateScene_})
            button->setEnabled(false);
    }
}
const ScenePrograms &CutsceneEditor::programs() const {
    return project_ ? *project_->scenePrograms() : *readOnlyPrograms_;
}
void CutsceneEditor::reloadScenes(SceneId preferred) {
    if (!selection_->canChange())
        return;
    const ViewPosition keepView(this);
    if (!readOnlyPrograms_ && (!project_ || !project_->scenePrograms()))
        return;
    if (!preferred)
        preferred = selectedScene();
    QJsonArray identities;
    for (const auto &scene : programs().authoredScenes())
        identities << QJsonObject{
            {"id", scene.id}, {"name", scene.name}, {"selector", scene.selector}};
    for (auto it = programs().replacementNames().cbegin(); it != programs().replacementNames().cend(); ++it)
        identities << QJsonObject{{"nativeKey", double(it.key())}, {"name", it.value()}};
    for (auto it = programs().plan().cbegin(); it != programs().plan().cend(); ++it)
        identities << QJsonObject{{"modifiedKey", double(it.key())}};
    const auto signature =
        QString::fromUtf8(QJsonDocument(identities).toJson(QJsonDocument::Compact));
    const QSignalBlocker block(scenes_);
    if (!scenes_->count() || sceneCatalogSignature_ != signature) {
        scenes_->clear();
        const auto search = findChild<QLineEdit *>("cutsceneScenesSearch");
        QVector<SceneId> authoredList, modifiedRetail, untouchedRetail;
        for (const auto &id : programs().scenes()) {
            if (!id.authoredId.isEmpty()) {
                authoredList.prepend(id);
            } else if (programs().plan().contains(id.nativeKey) ||
                       programs().replacementNames().contains(id.nativeKey)) {
                modifiedRetail.append(id);
            } else {
                untouchedRetail.append(id);
            }
        }
        const int pinnedCount = int(authoredList.size() + modifiedRetail.size());
        if (modifiedOnly_) {
            modifiedOnly_->setText(pinnedCount > 0
                                       ? QString("Modified / New (%1)").arg(pinnedCount)
                                       : QStringLiteral("Modified / New"));
        }
        QVector<SceneId> ordered = authoredList;
        ordered += modifiedRetail;
        ordered += untouchedRetail;
        for (const auto &id : ordered) {
            const auto &resource = programs().resource(id);
            QStringList selectors;
            for (const auto row : resource.selectors)
                selectors << QString::number(row);
            const auto name = programs().displayName(id);
            const bool isAuthored = !id.authoredId.isEmpty();
            const bool isModified =
                isAuthored || programs().plan().contains(id.nativeKey) ||
                programs().replacementNames().contains(id.nativeKey);
            auto item = new QListWidgetItem(name, scenes_);
            const QString prefix = isAuthored   ? QStringLiteral("Project-authored scene")
                                   : isModified ? QStringLiteral("Modified scene · ") + hex(resource.envelope + 4)
                                                : hex(resource.envelope + 4);
            item->setToolTip(prefix + " · selectors " + selectors.join(", "));
            item->setData(Qt::UserRole, id.nativeKey);
            item->setData(Qt::UserRole + 1, id.authoredId);
            item->setData(Qt::UserRole + 3, isModified);
            if (isModified) {
                auto f = item->font();
                f.setBold(true);
                item->setFont(f);
                markSceneItem(item, QColor(isAuthored ? "#236048" : "#854413"),
                              isAuthored ? "+" : "M");
            }
            item->setHidden(search && !item->text().contains(search->text(), Qt::CaseInsensitive));
        }
        sceneCatalogSignature_ = signature;
    }
    int selected = 0;
    for (int i = 0; i < scenes_->count(); ++i) {
        const auto item = scenes_->item(i);
        if (item->data(Qt::UserRole).toUInt() == preferred.nativeKey &&
            item->data(Qt::UserRole + 1).toString() == preferred.authoredId) {
            selected = i;
            break;
        }
    }
    scenes_->setCurrentRow(selected);
    filterScenes();
    selectScene();
}
std::optional<SceneId> CutsceneEditor::promptCreateScene(Project *project, QUndoStack *undo,
                                                         QWidget *parent,
                                                         SceneId preferredTemplate,
                                                         const QString &suggestedName,
                                                         bool *usedHold) {
    if (!project)
        return {};
    project->loadScenePrograms();
    const auto &progs = *project->scenePrograms();
    QDialog dialog(parent);
    dialog.setObjectName("sceneCreateDialog");
    dialog.setWindowTitle("New scene");
    dialog.resize(560, 340);
    auto outer = new QVBoxLayout(&dialog);
    auto topSplit = new QHBoxLayout;
    auto layout = new QFormLayout;
    auto name = new QLineEdit(suggestedName.trimmed().isEmpty() ? QStringLiteral("New scene")
                                                                : suggestedName.trimmed().left(120));
    name->setObjectName("newSceneName");
    name->setMaxLength(120);
    layout->addRow("Name", name);

    auto templates = new QComboBox;
    templates->setObjectName("newSceneTemplate");
    templates->setMinimumContentsLength(26);
    templates->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto showAll = new QCheckBox("Show all individual scene variants");
    showAll->setObjectName("newSceneShowAllTemplates");

    int totalBlankable = 0;
    for (const auto &id : progs.scenes())
        if (progs.canCreateBlank(id))
            ++totalBlankable;
    if (!totalBlankable)
        throw Error("This ROM has no supported room or environment setup for a blank scene");

    auto stageSignature = [&](SceneId id) -> QByteArray {
        const auto p = progs.program(id);
        if (p.resourceClass() == 5)
            return QByteArray("R:") + p.source.first(qMin<qsizetype>(72, p.source.size()));
        const quint32 env = (!p.commands.isEmpty() && !p.commands.first().operands.isEmpty())
                                ? p.commands.first().operands.first()
                                : 0U;
        return QByteArray("E:") + QByteArray::number(p.resourceClass()) + ":" +
               QByteArray::number(env);
    };

    auto populateTemplates = [&](bool allVariants, SceneId keepSelection) {
        const QSignalBlocker block(templates);
        templates->clear();
        QSet<QByteArray> seenStages;
        int selectedIdx = 0;
        for (const auto &id : progs.scenes()) {
            if (!progs.canCreateBlank(id))
                continue;
            const QByteArray sig = stageSignature(id);
            const bool isPreferred = (id == preferredTemplate) || (id == keepSelection);
            if (!allVariants && seenStages.contains(sig) && !isPreferred)
                continue;
            seenStages.insert(sig);
            const auto label = progs.displayName(id);
            const auto route = progs.program(id).resourceClass() == 5 ? "Room" : "Environment";
            templates->addItem(QString("%1 · %2").arg(route, label), id.nativeKey);
            templates->setItemData(templates->count() - 1, id.authoredId, Qt::UserRole + 1);
            if (id == keepSelection || (!keepSelection && id == preferredTemplate))
                selectedIdx = templates->count() - 1;
        }
        templates->setCurrentIndex(selectedIdx);
        showAll->setText(
            QString("Show all %1 individual scenes (instead of %2 unique stages)")
                .arg(totalBlankable)
                .arg(seenStages.size()));
    };
    populateTemplates(false, preferredTemplate);
    layout->addRow("Setup template", templates);
    layout->addRow(QString(), showAll);

    auto hold = new QSpinBox;
    hold->setObjectName("newSceneHold");
    hold->setRange(0, 1800);
    hold->setValue(90);
    hold->setSuffix(" updates");
    hold->setSpecialValueText("Exit immediately");
    layout->addRow("Hold before exit", hold);
    topSplit->addLayout(layout, 1);

    auto previewBox = new QVBoxLayout;
    auto stageThumb = new QLabel;
    stageThumb->setObjectName("newSceneStagePreview");
    stageThumb->setFixedSize(192, 144);
    stageThumb->setAlignment(Qt::AlignCenter);
    stageThumb->setStyleSheet(
        "QLabel { background: #181a20; border: 1px solid #3c4252; border-radius: 4px; color: #9aa5b1; }");
    auto stageCaption = new QLabel;
    stageCaption->setWordWrap(true);
    stageCaption->setFixedWidth(192);
    stageCaption->setAlignment(Qt::AlignCenter);
    previewBox->addWidget(stageThumb);
    previewBox->addWidget(stageCaption);
    previewBox->addStretch();
    topSplit->addLayout(previewBox);
    outer->addLayout(topSplit);

    auto updateStagePreview = [&] {
        if (templates->currentIndex() < 0)
            return;
        const auto uuid = templates->currentData(Qt::UserRole + 1).toString();
        const SceneId chosen =
            uuid.isEmpty() ? SceneId(templates->currentData().toUInt()) : SceneId::authored(uuid);
        try {
            const auto bg = SceneImages::backgrounds(project->rom(), progs.resource(chosen), -1);
            for (const auto &req : bg.requests) {
                if (req.images.isEmpty())
                    continue;
                const QString imgId = req.images.first();
                const auto decoded = SceneImages::decode(project->rom(), imgId);
                const RasterImage &ras =
                    decoded.composite.width > 0
                        ? decoded.composite
                        : (decoded.frames.isEmpty() ? RasterImage{} : decoded.frames.first());
                if (ras.width > 0 && ras.height > 0) {
                    const auto pm = pixmap(ras);
                    stageThumb->setPixmap(
                        pm.scaled(190, 142, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                    QString cap = SceneImages::catalog().value(imgId).name;
                    if (cap.startsWith("Mode-", Qt::CaseInsensitive))
                        cap = QString("Stage · %1").arg(progs.displayName(chosen));
                    stageCaption->setText(cap);
                    return;
                }
            }
        } catch (const std::exception &) {
        }
        stageThumb->setPixmap({});
        stageThumb->setText("Stage preview");
        const auto prog = progs.program(chosen);
        stageCaption->setText(prog.resourceClass() == 5
                                  ? QString("3D Room · %1").arg(progs.displayName(chosen))
                                  : QString("Backdrop · %1").arg(progs.displayName(chosen)));
    };
    QObject::connect(templates, &QComboBox::currentIndexChanged, &dialog, updateStagePreview);
    QObject::connect(showAll, &QCheckBox::toggled, &dialog, [&](bool all) {
        const auto uuid = templates->currentData(Qt::UserRole + 1).toString();
        const SceneId cur =
            uuid.isEmpty() ? SceneId(templates->currentData().toUInt()) : SceneId::authored(uuid);
        populateTemplates(all, cur);
        updateStagePreview();
    });
    updateStagePreview();

    auto *starterToggle = new QCheckBox("Start with a speaking actor && opening dialogue line");
    starterToggle->setObjectName("newSceneStarterToggle");
    outer->addWidget(starterToggle);
    auto *starterBox = new QWidget;
    starterBox->setObjectName("newSceneStarterBox");
    auto *starterForm = new QFormLayout(starterBox);
    starterForm->setContentsMargins(16, 4, 0, 4);
    auto *starterActor = new QComboBox;
    starterActor->setObjectName("newSceneStarterActor");
    starterActor->setEditable(true);
    starterActor->setInsertPolicy(QComboBox::NoInsert);
    if (starterActor->completer()) {
        starterActor->completer()->setFilterMode(Qt::MatchContains);
        starterActor->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    }
    const auto presets = SceneActions::characterPresets(project->rom());
    int defaultPresetIdx = 0;
    for (int i = 0; i < presets.size(); ++i) {
        const auto &pr = presets[i];
        QString label = pr.displayName;
        if (label.contains("Commoner", Qt::CaseInsensitive)) {
            label += " (Townsperson / Villager)";
            if (defaultPresetIdx == 0)
                defaultPresetIdx = i;
        }
        starterActor->addItem(label, i);
    }
    if (starterActor->count() > 0)
        starterActor->setCurrentIndex(defaultPresetIdx);
    auto *starterSpeaker = new QLineEdit("Townsperson");
    starterSpeaker->setObjectName("newSceneStarterSpeaker");
    starterSpeaker->setMaxLength(28);
    if (defaultPresetIdx >= 0 && defaultPresetIdx < presets.size() &&
        !presets[defaultPresetIdx].speakerName.isEmpty()) {
        starterSpeaker->setText(
            presets[defaultPresetIdx].displayName.contains("Commoner", Qt::CaseInsensitive)
                ? QStringLiteral("Townsperson")
                : presets[defaultPresetIdx].speakerName);
    }
    auto *starterText = new QLineEdit("Thank you for liberating our town!");
    starterText->setObjectName("newSceneStarterText");
    starterText->setMaxLength(240);
    starterForm->addRow("Actor", starterActor);
    starterForm->addRow("Speaker", starterSpeaker);
    starterForm->addRow("Opening line", starterText);
    starterBox->hide();
    outer->addWidget(starterBox);
    QObject::connect(starterToggle, &QCheckBox::toggled, &dialog, [starterBox, &dialog](bool on) {
        starterBox->setVisible(on);
        dialog.adjustSize();
    });
    QObject::connect(starterActor, &QComboBox::activated, &dialog, [&](int idx) {
        const int pi = starterActor->itemData(idx).toInt();
        if (pi >= 0 && pi < presets.size()) {
            starterSpeaker->setText(
                presets[pi].displayName.contains("Commoner", Qt::CaseInsensitive)
                    ? QStringLiteral("Townsperson")
                    : presets[pi].speakerName);
        }
    });

    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    outer->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return {};

    const auto uuid = templates->currentData(Qt::UserRole + 1).toString();
    const SceneId source =
        uuid.isEmpty() ? SceneId(templates->currentData().toUInt()) : SceneId::authored(uuid);
    const auto templateProg = progs.program(source);
    auto next = *project->scenePrograms();
    const auto created = next.createScene(name->text(), source, true);
    if (templateProg.resourceClass() == 5) {
        auto prog = next.program(created);
        auto exitIt = std::find_if(prog.commands.cbegin(), prog.commands.cend(),
                                   [](const auto &command) { return command.opcode == 0x7d; });
        if (exitIt != prog.commands.cend()) {
            int insertPos = int(exitIt - prog.commands.cbegin());
            for (const auto &tc : templateProg.commands) {
                if (tc.opcode == 0x80000000 || tc.opcode == 0x7d)
                    break;
                if ((tc.opcode == 0x1c || tc.opcode == 0x1d || tc.opcode == 0x48) &&
                    tc.operands.size() == 2 && tc.operands[0] == 0xffffffffU) {
                    prog.commands.insert(insertPos++, {0, tc.opcode, tc.operands});
                }
            }
            prog = DirectorProgram::decode(prog.encode());
            next.replace(created, prog.source);
        }
    }
    std::optional<Dialogues> nextDialogues;
    if (starterToggle->isChecked() && starterActor->count() > 0 &&
        !starterText->text().trimmed().isEmpty()) {
        project->loadDialogues();
        auto dialogues = *project->dialogues();
        auto normAscii = [](QString s) {
            s.replace(QChar(0x2014), '-').replace(QChar(0x2013), '-').replace(QChar(0x2015), '-');
            s.replace(QChar(0x2018), '\'').replace(QChar(0x2019), '\'');
            s.replace(QChar(0x201C), '"').replace(QChar(0x201D), '"');
            s.replace(QChar(0x2026), QStringLiteral("...")).replace(QChar(0x00A0), ' ');
            QString out;
            for (const QChar ch : s)
                if (ch == '\n' || ch == '\r' || (ch.unicode() >= 32 && ch.unicode() <= 126 && ch != '{' && ch != '}'))
                    out += ch;
            return out;
        };
        const int pi = qBound(0, starterActor->currentData().toInt(), int(presets.size()) - 1);
        const auto &pr = presets[pi];
        RichDialogueFields rich;
        rich.speaker = normAscii(starterSpeaker->text().trimmed());
        if (rich.speaker.isEmpty())
            rich.speaker = QStringLiteral("Townsperson");
        rich.text = normAscii(starterText->text().trimmed());
        rich.playerSpeaker = pr.playerSpeaker;
        rich.centered = true;
        rich.pauseBeforeClose = true;
        const QString wrapped = Dialogues::autoWrapRichSpoken(project->rom(), rich);
        if (!wrapped.isEmpty())
            rich.text = wrapped;
        const int entry = dialogues.appendEntry(Dialogues::Table::Primary, 5,
                                                Dialogues::encodeRichSpoken(rich));
        auto prog = next.program(created);
        auto exitIt = std::find_if(prog.commands.cbegin(), prog.commands.cend(),
                                   [](const auto &c) { return c.opcode == 0x7d; });
        if (exitIt != prog.commands.cend() && entry >= 0 && entry <= 0x3fff) {
            int atExit = int(exitIt - prog.commands.cbegin());
            const auto mark = SceneActions::suggestedActorPlacement(prog, atExit);
            const int slot = qMax(0, SceneActions::unusedObjectSlot(prog, false));
            prog = SceneActions::insert(prog, atExit, 0x14);
            auto &aArgs = prog.commands[atExit].operands;
            aArgs[0] = quint32(slot);
            aArgs[1] = quint32(qMax(1, pr.bank));
            aArgs[2] = 0;
            aArgs[3] = quint32(qBound(0, mark.facing, 3));
            aArgs[4] = quint32(qint32(std::round(mark.x * 1000)));
            aArgs[5] = quint32(qint32(std::round(mark.y * 1000)));
            aArgs[6] = quint32(qint32(std::round(mark.z * 1000)));
            aArgs[8] = quint32(qMax(0, pr.appearance));
            prog = DirectorProgram::decode(prog.encode());
            exitIt = std::find_if(prog.commands.cbegin(), prog.commands.cend(),
                                  [](const auto &c) { return c.opcode == 0x7d; });
            if (exitIt != prog.commands.cend()) {
                const int dAt = int(exitIt - prog.commands.cbegin());
                prog = SceneActions::insert(prog, dAt, 0xbf);
                auto &dArgs = prog.commands[dAt].operands;
                dArgs[1] = 5;
                dArgs[2] = quint32(entry);
                dArgs[3] = quint32(slot);
                dArgs[4] = 0;
                dArgs[5] = 1;
                dArgs[9] = 0;
                dArgs[10] = quint32(qMax(0, pr.portraitId));
                dArgs[11] = quint32(qMax(0, pr.portraitVariant));
                dArgs[12] = 0;
                prog = DirectorProgram::decode(prog.encode());
            }
            next.replace(created, prog.source);
            nextDialogues = std::move(dialogues);
        }
    }
    if (hold->value()) {
        const auto program = next.program(created);
        const auto exit = std::find_if(program.commands.cbegin(), program.commands.cend(),
                                       [](const auto &command) { return command.opcode == 0x7d; });
        if (exit == program.commands.cend())
            throw Error("The selected setup has no scene exit.");
        next.replace(created,
                     SceneActions::insert(program, int(exit - program.commands.cbegin()), 0xe,
                                          hold->value())
                         .source);
    }
    if (usedHold)
        *usedHold = hold->value() > 0;
    if (undo) {
        if (nextDialogues) {
            class CreateStarterSceneCommand final : public DomainUndoCommand {
                Project *p_;
                QJsonObject beforeScenes_, afterScenes_, beforeDlg_, afterDlg_;
              public:
                CreateStarterSceneCommand(Project *p, const ScenePrograms &sp, const Dialogues &dlg)
                    : DomainUndoCommand("Create scene", Domain::Scenes | Domain::Dialogue), p_(p),
                      beforeScenes_(p->scenePrograms()->json()), afterScenes_(sp.json()),
                      beforeDlg_(p->dialogues()->json()), afterDlg_(dlg.json()) {}
                void undo() override {
                    p_->setDialogues(beforeDlg_);
                    p_->setScenePrograms(beforeScenes_);
                }
                void redo() override {
                    p_->setDialogues(afterDlg_);
                    p_->setScenePrograms(afterScenes_);
                }
            };
            undo->push(new CreateStarterSceneCommand(project, next, *nextDialogues));
        } else {
            pushSceneProgramChange(project, undo, "Create scene", next);
        }
    } else {
        if (nextDialogues)
            project->setDialogues(nextDialogues->json());
        project->setScenePrograms(next.json());
    }
    return created;
}
void CutsceneEditor::createScene(bool blank) {
    if (!project_)
        return;
    try {
        if (blank) {
            bool usedHold = false;
            const auto created = promptCreateScene(project_, undo_, this, selectedScene(), {}, &usedHold);
            if (!created)
                return;
            findChild<QLineEdit *>("cutsceneScenesSearch")->clear();
            if (eventRows_)
                eventRows_->setCurrentIndex(0);
            reloadScenes(*created);
            if (usedHold)
                scenePreview_->seekToUpdate(1);
            scenes_->scrollToItem(scenes_->currentItem());
            return;
        }
        auto source = selectedScene();
        if (!source)
            return;
        QDialog dialog(this);
        dialog.setObjectName("sceneCreateDialog");
        dialog.setWindowTitle("Duplicate scene");
        auto layout = new QFormLayout(&dialog);
        auto name = new QLineEdit(("Copy of " + programs().displayName(source)).left(120));
        name->setObjectName("newSceneName");
        name->setMaxLength(120);
        layout->addRow("Name", name);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted)
            return;
        auto next = *project_->scenePrograms();
        const auto created = next.createScene(name->text(), source, false);
        pushSceneProgramChange(project_, undo_, "Duplicate scene", next);
        findChild<QLineEdit *>("cutsceneScenesSearch")->clear();
        if (eventRows_)
            eventRows_->setCurrentIndex(0);
        reloadScenes(created);
        scenes_->scrollToItem(scenes_->currentItem());
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Scene creation", QString::fromUtf8(e.what()));
    }
}
void CutsceneEditor::renameScene() {
    const auto id = selectedScene();
    if (!project_ || !id)
        return;
    bool accepted = false;
    const auto name =
        QInputDialog::getText(this, id.authoredId.isEmpty() ? "Name scene replacement" : "Rename scene", "Project name", QLineEdit::Normal,
                              programs().displayName(id), &accepted);
    if (!accepted)
        return;
    try {
        auto next = *project_->scenePrograms();
        next.renameScene(id, name);
        pushSceneProgramChange(project_, undo_, "Rename scene", next);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Scene name", QString::fromUtf8(e.what()));
    }
}
void CutsceneEditor::wipeScene() {
    if (!project_)
        return;
    try {
        auto next = *project_->scenePrograms();
        next.replace(selectedScene(), wipeSceneProgram(next.program(selectedScene())).source);
        pushSceneProgramChange(project_, undo_, "Clear scene content", next);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Scene content", QString::fromUtf8(e.what()));
    }
}
void CutsceneEditor::removeScene() {
    if (!project_)
        return;
    try {
        auto next = *project_->scenePrograms();
        const auto selectors = next.resource(selectedScene()).selectors;
        for (const auto &ref : project_->sceneEvents()->sceneReferences())
            if (selectors.contains(ref.selector))
                throw Error(tr("Event Row %1 (%2) still launches this scene.").arg(ref.row).arg(ref.name));
        next.removeScene(selectedScene());
        pushSceneProgramChange(project_, undo_, "Remove authored scene", next);
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "Scene removal", QString::fromUtf8(e.what()));
    }
}
void CutsceneEditor::selectScene() {
    if (invalidSceneInput())
        return;
    if (!directors_ || !scenes_->currentItem() || scenes_->currentItem()->isHidden() || catalogTabs_->currentIndex() != 0)
        return;
    const auto key = browserScene();
    if (!selection_->selectScene(key))
        return;
    transformPreview_->clear();
    if (auto title = findChild<QLabel *>("sceneStageTitle")) {
        title->setText(programs().displayName(key));
        title->setToolTip(title->text());
    }
    refreshProvenance();
    auto scene = programs().resource(key);
    scene.program = programs().program(key);
    if (project_) {
        const bool authored = !key.authoredId.isEmpty();
        newScene_->setEnabled(true);
        duplicateScene_->setEnabled(true);
        renameScene_->setEnabled(authored || programs().replacementNames().contains(key.nativeKey));
        templateScene_->setEnabled(!authored);
        removeScene_->setEnabled(authored);
        try {
            const auto wiped = wipeSceneProgram(scene.program);
            wipeScene_->setEnabled(wiped.source != scene.program.source);
            wipeScene_->setToolTip("Remove scene actions while retaining its background setup, "
                                   "initial cameras and exit. This can be undone.");
        } catch (const std::exception &e) {
            wipeScene_->setEnabled(false);
            wipeScene_->setToolTip(QString::fromUtf8(e.what()));
        }
    }
    const int selectedCommand = selection_->current().command;
    const QSignalBlocker commandsBlock(commands_);
    try {
        backgrounds_ = SceneImages::backgrounds(rom_, scene, mode_->currentData().toInt());
    } catch (const std::exception &e) {
        backgrounds_ = {};
        backgrounds_.modeEvidence =
            QString("Preview unavailable: %1").arg(QString::fromUtf8(e.what()));
    }
    if(timeline_)timeline_->setProgram(key,scene.program);
    const auto &sels = programs().original().selectors();
    const bool isCeremony542 =
        GraduationOath::ceremonySceneSelector < sels.size() &&
        key == SceneId(sels[GraduationOath::ceremonySceneSelector]);
    if (project_ && isCeremony542) {
        project_->loadGraduationOath();
        scenePreview_->setGraduationOath(project_->graduationOath());
    }
    if (project_ && isCeremony542 &&
        project_->graduationOath() && project_->graduationOath()->available() &&
        project_->graduationOath()->sceneOrDialogueModified()) {
        project_->loadDialogues();
        auto previewProgs = programs();
        auto previewDlgs = *project_->dialogues();
        try {
            GraduationOath::syncSceneAndDialogue(*project_->graduationOath(), previewDlgs, previewProgs);
        } catch (const Error &) {
        }
        scenePreview_->selectScene(previewProgs, key, backgrounds_.mode, std::move(previewDlgs),
                                   project_->sceneEvents());
    } else {
        scenePreview_->selectScene(programs(), key, backgrounds_.mode,
                                   project_ ? project_->dialogues() : std::optional<Dialogues>{},
                                   project_ ? project_->sceneEvents() : std::optional<SceneEvents>{});
    }
    commands_->setRowCount(scene.program.commands.size());
    for (int i = 0; i < scene.program.commands.size(); ++i) {
        const auto &cmd = scene.program.commands[i];
        const auto &def = Directors::grammar()[cmd.opcode];
        QStringList words, meanings;
        for (int j = 0; j < cmd.operands.size(); ++j) {
            words << hex(cmd.operands[j]);
            if (j < def.operands.size())
                meanings << def.operands[j] + " = " + QString::number(qint32(cmd.operands[j]));
        }
        commands_->setItem(i, 0, new QTableWidgetItem(QString::number(cmd.word)));
        commands_->setItem(i, 1, new QTableWidgetItem(def.name));
        commands_->setItem(i, 2, new QTableWidgetItem(words.join(" ")));
        auto meaning = new QTableWidgetItem(meanings.join("; "));
        meaning->setToolTip(def.description);
        commands_->setItem(i, 3, meaning);
    }
    commands_->setCurrentCell(qBound(0, selectedCommand, int(scene.program.commands.size()) - 1),
                              0);
    if (commandEditor_)
        commandEditor_->selectCommand(key, commands_->currentRow());
    if (actionEditor_) {
        actionEditor_->selectScene(key, commands_->currentRow());
        const int active = selection_->current().command;
        if (active >= 0 && active != commands_->currentRow()) {
            commands_->setCurrentCell(active, 0);
            commandEditor_->selectCommand(key, active);
        }
        if (timeline_)
            timeline_->selectCommand(active);
        actionEditor_->updateTimeline(key, scenePreview_->commandTimes(), scenePreview_->activeWord(), scenePreview_->property("sceneTick").toInt());
        scenePreview_->reportExit();
    }
    if (!key.authoredId.isEmpty() && scenePreview_->property("sceneTick").toInt() == 0) {
        int firstDialogueWord = -1;
        for (const auto &cmd : scene.program.commands) {
            if (cmd.opcode == 0xbf) {
                firstDialogueWord = int(cmd.word);
                break;
            }
        }
        if (firstDialogueWord >= 0)
            scenePreview_->seekToCommand(firstDialogueWord);
        else if (scene.program.commands.size() > 1)
            scenePreview_->seekToUpdate(1);
    }
    const QSignalBlocker block(requests_);
    requests_->clear();
    for (const auto &r : backgrounds_.requests)
        requests_->addItem(QString("Word %1 · selector %2").arg(r.word).arg(r.selector));
    selectRequest();
    refreshBackgroundEdit();
}
void CutsceneEditor::selectRequest() {
    const QSignalBlocker block(images_);
    images_->clear();
    QString status = backgrounds_.modeEvidence;
    const int index = requests_->currentIndex();
    if (index >= 0 && index < backgrounds_.requests.size()) {
        const auto &r = backgrounds_.requests[index];
        status += "\n" + r.status;
        for (const auto &id : r.images) {
            const auto &asset = SceneImages::catalog()[id];
            images_->addItem(asset.name + " · " + id, id);
        }
    } else
        status += "\nNo background request in this stream. Launch context may provide scenery.";
    sceneStatus_->setText(status);
    selectImage(images_->currentData().toString());
}
void CutsceneEditor::selectImage(const QString &id) {
    const auto generation = ++generation_;
    imageId_ = id;
    image_.reset();
    transformPreview_->setImage({});
    layerItems_.clear();
    canvas_->clear();
    layers_->clear();
    frames_->clear();
    imageStatus_->setText(id.isEmpty() ? "No image selected." : "Decoding " + id + "…");
    setProperty("displayedImage", QString());
    if (catalogTabs_->currentIndex() == 1)
        sceneStatus_->setText(
            "Image catalog. Layer visibility and frame selection affect the preview only.");
    // Keep at most one decoder active. Rapid selection replaces the pending request.
    if (id.isEmpty() || decoding_)
        return;
    decoding_ = true;
    struct Result {
        std::optional<DecodedImage> value;
        QString error;
    };
    auto watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher, generation, id] {
        auto result = watcher->result();
        watcher->deleteLater();
        decoding_ = false;
        if (generation != generation_) {
            selectImage(imageId_);
            return;
        }
        if (!result.value) {
            imageStatus_->setText(result.error);
            return;
        }
        image_ = std::move(result.value);
        transformPreview_->setImage(image_);
        {
            const QSignalBlocker block(frames_);
            frames_->addItem("Complete image", -1);
            if (image_->frames.size() > 1)
                for (int i = 0; i < image_->frames.size(); ++i)
                    frames_->addItem(QString("Frame / palette %1").arg(i + 1), i);
        }
        setProperty("displayedImage", id);
        showImage();
    });
    watcher->setFuture(QtConcurrent::run([rom = rom_, id] {
        try {
            return Result{SceneImages::decode(rom, id), {}};
        } catch (const std::exception &e) {
            return Result{{}, QString::fromUtf8(e.what())};
        }
    }));
}
void CutsceneEditor::showImage() {
    if (!image_)
        return;
    const QSignalBlocker block(layers_);
    layerItems_.clear();
    canvas_->clear();
    layers_->clear();
    const int frame = frames_->currentData().toInt();
    auto add = [this](const RasterImage &r, QPoint origin, const QString &label) {
        auto item = canvas_->addPixmap(pixmap(r));
        item->setPos(origin);
        item->setZValue(layerItems_.size());
        item->setFlag(QGraphicsItem::ItemIsSelectable);
        layerItems_ << item;
        auto row = new QListWidgetItem(label, layers_);
        row->setFlags(row->flags() | Qt::ItemIsUserCheckable);
        row->setCheckState(Qt::Checked);
    };
    if (frame >= 0 && frame < image_->frames.size())
        add(image_->frames[frame], {}, "Selected frame");
    else if (image_->layers.size() > 1)
        for (int i = 0; i < image_->layers.size(); ++i) {
            const auto &l = image_->layers[i];
            add(l.image, l.origin,
                QString("Layer %1 · %2, %3\n%4 × %5")
                    .arg(i + 1)
                    .arg(l.origin.x())
                    .arg(l.origin.y())
                    .arg(l.image.width)
                    .arg(l.image.height));
        }
    else
        add(image_->composite, image_->origin, "Complete image");
    const bool singleFrame = frame >= 0 && frame < image_->frames.size();
    const auto &raster = singleFrame ? image_->frames[frame] : image_->composite;
    canvas_->setSceneRect(
        QRectF(singleFrame ? QPoint() : image_->origin, QSize(raster.width, raster.height)));
    view_->fitInView(canvas_->sceneRect(), Qt::KeepAspectRatio);
    imageStatus_->setText(QString("%1 · %2 × %3 · origin %4, %5\n%6")
                              .arg(imageId_)
                              .arg(image_->composite.width)
                              .arg(image_->composite.height)
                              .arg(image_->origin.x())
                              .arg(image_->origin.y())
                              .arg(image_->limitations.join("\n")));
}
} // namespace lordly
