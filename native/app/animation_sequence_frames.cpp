#include "app/actor_pose_editor.h"
#include "app/animation_sequence_editor.h"
#include "app/combat_animation_replace.h"
#include "app/view_drop.h"
#include "engine/sprite_sources.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDrag>
#include <QDropEvent>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QTimer>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
namespace {
int frameToken(const PoseRecord &r) {
    return u8(r.operands, 0) + (r.opcode == 21 ? 256 * u8(r.operands, 1) : 0);
}
bool visibleFrame(const PoseRecord &r) {
    return r.opcode == 1 || r.opcode == 21;
}
class FrameDelegate final : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    std::function<void(int, int, int)> durationChanged;
    bool eventFilter(QObject *object, QEvent *event) override {
        auto spin = qobject_cast<QSpinBox *>(object);
        if (spin && event->type() == QEvent::KeyPress) {
            const auto key = static_cast<QKeyEvent *>(event)->key();
            if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                spin->interpretText();
                spin->setProperty("pendingTicks", false);
                for (auto timer : spin->findChildren<QTimer *>()) timer->stop();
                emit commitData(spin);
                return true; // Persistent controls stay open; no queued close/commit.
            }
        }
        return QStyledItemDelegate::eventFilter(object, event);
    }
    void paint(QPainter *p, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        auto card = option;
        card.rect.adjust(0, 0, 0, -30);
        QStyledItemDelegate::paint(p, card, index);
        if (index.data(Qt::UserRole + 1).toBool()) {
            p->save();
            p->setPen(QPen(QColor("#62bd91"), 3));
            p->drawRoundedRect(option.rect.adjusted(2, 2, -2, -2), 4, 4);
            p->restore();
        }
    }
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
                          const QModelIndex &) const override {
        auto spin = new QSpinBox(parent);
        spin->setObjectName("sequenceFrameTicks");
        spin->setRange(0, 255);
        spin->setSuffix(" ticks");
        spin->setAlignment(Qt::AlignCenter);
        spin->setKeyboardTracking(false);
        spin->setToolTip("This frame's duration. Type a value and press Enter, or use the arrows.");
        auto timer = new QTimer(spin);
        timer->setSingleShot(true);
        timer->setInterval(250);
        const auto commit = [this, spin, timer] {
            if (!spin->property("pendingTicks").toBool()) return;
            timer->stop();
            spin->setProperty("pendingTicks", false);
            emit const_cast<FrameDelegate *>(this)->commitData(spin);
        };
        connect(spin, &QSpinBox::valueChanged, spin, [spin, timer] {
            spin->setProperty("pendingTicks", true);
            timer->start();
        });
        connect(timer, &QTimer::timeout, spin, commit);
        connect(spin, &QSpinBox::editingFinished, spin, commit);
        return spin;
    }
    void setEditorData(QWidget *editor, const QModelIndex &index) const override {
        auto spin = qobject_cast<QSpinBox *>(editor);
        if (spin->property("pendingTicks").toBool()) return;
        const QSignalBlocker block(spin);
        spin->setProperty("frameRecord", index.data(Qt::UserRole));
        spin->setValue(index.data(Qt::UserRole + 3).toInt());
        if (!spin->hasFocus()) spin->findChild<QLineEdit *>()->deselect();
    }
    void destroyEditor(QWidget *editor, const QModelIndex &index) const override {
        editor->setProperty("pendingTicks", false);
        editor->removeEventFilter(const_cast<FrameDelegate *>(this));
        for (auto timer : editor->findChildren<QTimer *>()) timer->stop();
        QStyledItemDelegate::destroyEditor(editor, index);
    }
    void setModelData(QWidget *editor, QAbstractItemModel *, const QModelIndex &index) const override {
        if (durationChanged)
            durationChanged(index.data(Qt::UserRole + 4).toInt(), index.data(Qt::UserRole).toInt(),
                            qobject_cast<QSpinBox *>(editor)->value());
    }
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &) const override {
        editor->setGeometry(option.rect.adjusted(4, option.rect.height() - 29, -4, -2));
    }
};
class FrameBoard final : public DroppableView<QListWidget> {
  public:
    using DroppableView<QListWidget>::DroppableView;
    std::function<void(int, int)> move;

  protected:
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override {
        auto mime = QListWidget::mimeData(items);
        if (mime && items.size() == 1)
            mime->setProperty("frameIndex", QVariant::fromValue(QPersistentModelIndex(
                                                indexFromItem(items.first()))));
        return mime;
    }
    bool acceptsFrame(const QDropEvent *event) const {
        const auto source =
            event->mimeData()->property("frameIndex").value<QPersistentModelIndex>();
        return source.isValid() && source.model() == model() &&
               (event->possibleActions() & Qt::MoveAction);
    }
    void dragEnterEvent(QDragEnterEvent *event) override {
        if (!acceptsFrame(event)) {
            event->ignore();
            return;
        }
        QListWidget::dragEnterEvent(event);
        event->setDropAction(Qt::MoveAction);
        event->accept();
    }
    void dragMoveEvent(QDragMoveEvent *event) override {
        if (!acceptsFrame(event)) {
            event->ignore();
            return;
        }
        QListWidget::dragMoveEvent(event);
        event->setDropAction(Qt::MoveAction);
        event->accept();
    }
    void startDrag(Qt::DropActions) override {
        if (selectedItems().size() != 1)
            return;
        QDrag drag(this);
        drag.setMimeData(model()->mimeData(selectedIndexes()));
        drag.setPixmap(selectedItems().first()->icon().pixmap(iconSize()));
        // The project command owns the move. The base implementation can remove
        // source items after exec(), which would desynchronize the rebuilt board.
        drag.exec(Qt::MoveAction);
    }
    void dropEvent(QDropEvent *event) override {
        if (!acceptsFrame(event)) {
            event->ignore();
            return;
        }
        const int from =
            event->mimeData()->property("frameIndex").value<QPersistentModelIndex>().row();
        auto target = itemAt(event->position().toPoint());
        int insertion = target ? row(target) : count();
        if (target && event->position().x() > visualItemRect(target).center().x())
            ++insertion;
        const int to = std::clamp(insertion - int(from < insertion), 0, count() - 1);
        event->setDropAction(Qt::MoveAction);
        event->accept();
        // Do not let Qt reorder its model independently of the undoable game edit.
        if (move && from != to)
            move(from, to);
    }
};
} // namespace
void AnimationSequenceEditor::buildFrameWorkspace() {
    frameWorkspace_ = new QWidget;
    frameWorkspace_->setObjectName("sequenceFrameWorkspace");
    qobject_cast<QVBoxLayout *>(layout())->addWidget(frameWorkspace_, 1);
    auto rootLayout = new QVBoxLayout(frameWorkspace_);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(4);

    auto split = new QSplitter(Qt::Vertical);
    split->setObjectName("sequenceFrameSplit");
    split->setChildrenCollapsible(false);
    rootLayout->addWidget(split, 1);

    stageSplit_ = new QSplitter(Qt::Horizontal);
    stageSplit_->setObjectName("sequenceStageSplit");
    stageSplit_->setChildrenCollapsible(false);

    auto stagePane = framePreviewHost_ = new QWidget;
    stagePane->setMinimumWidth(300);
    auto previewLayout = new QVBoxLayout(stagePane);
    previewLayout->setContentsMargins(0, 0, 0, 0);
    previewLayout->setSpacing(4);
    stageHeaderHost_ = new QWidget;
    stageHeaderHost_->setObjectName("sequenceStageHeader");
    auto stageHeaderLayout = new QHBoxLayout(stageHeaderHost_);
    stageHeaderLayout->setContentsMargins(0, 0, 0, 0);
    stageHeaderLayout->setSpacing(4);
    previewLayout->addWidget(stageHeaderHost_);

    emptyPreview_ = new QLabel(
        "<b>No frames in this slot</b><br><br>"
        "This class does not use this motion in the base game.<br>"
        "Click <b>Create animation…</b> on the right (or <b>+ Add frames…</b> below) to add artwork.");
    emptyPreview_->setObjectName("sequenceEmptyPreview");
    emptyPreview_->setWordWrap(true);
    emptyPreview_->setAlignment(Qt::AlignCenter);
    previewLayout->addWidget(emptyPreview_, 1);
    previewLayout->addWidget(preview_, 1);

    auto options = new QHBoxLayout;
    options->setObjectName("sequenceStageFooter");
    options->setContentsMargins(0, 0, 0, 0);
    options->setSpacing(6);
    onion_ = new QCheckBox("Onion skin");
    onion_->setObjectName("sequenceOnionSkin");
    onion_->setToolTip(
        "Show the preceding frame faintly behind the selected artwork to compare its position.");
    options->addWidget(onion_);
    options->addStretch(1);
    auto speed = new QComboBox;
    speed->setObjectName("sequencePlaybackSpeed");
    for (double rate : {.25, .5, 1., 2.})
        speed->addItem(QString("%1× speed").arg(rate), rate);
    speed->setCurrentIndex(2);
    options->addWidget(speed);
    connect(speed, &QComboBox::currentIndexChanged, this,
            [this, speed] { preview_->setPlaybackRate(speed->currentData().toDouble()); });
    connect(onion_, &QCheckBox::toggled, this, [this] { updateFrameTools(); });
    previewLayout->addLayout(options);

    stageSplit_->addWidget(stagePane);
    split->addWidget(stageSplit_);

    auto timelinePane = new QWidget;
    timelinePane->setObjectName("sequenceTimelinePane");
    timelinePane->setMinimumHeight(236);
    auto column = new QVBoxLayout(timelinePane);
    column->setContentsMargins(0, 2, 0, 0);
    column->setSpacing(3);

    auto exportButton = exportButton_ = new QPushButton("Export…");
    exportButton->setObjectName("sequenceExport");
    auto exportMenu = new QMenu(exportButton);
    auto png = exportMenu->addAction("Selected frame — PNG…");
    png->setObjectName("sequenceExportPng");
    png->setToolTip("Save the selected frame, including equipment and project edits, on a transparent background.");
    const auto addAnimation = [&](const QString &label, const char *name, AnimationExport format) {
        auto action = exportMenu->addAction(label);
        action->setObjectName(name);
        action->setToolTip(format == AnimationExport::Webm
            ? "Preview playback with transparency. Requires FFmpeg; video colors can differ slightly."
            : "Preview playback with exact rendered colors and transparency. No extra software needed.");
        connect(action, &QAction::triggered, this, [this, format] {
            guarded([this, format] { chooseAnimationExport(format); });
        });
    };
    addAnimation("Animation — Animated PNG…", "sequenceExportApng", AnimationExport::AnimatedPng);
    addAnimation("Frame sequence — ZIP…", "sequenceExportZip", AnimationExport::FramesZip);
    addAnimation("Video — WebM…", "sequenceExportWebm", AnimationExport::Webm);
    exportMenu->addSeparator();
    for (bool selected : {true, false}) {
        auto action = exportMenu->addAction(selected ? "Selected frame → Art Library"
                                                     : "Animation playback → Art Library");
        action->setToolTip(selected ? "Save this frame as reusable artwork."
                                    : "Save one cycle exactly as previewed, including movement and "
                                      "timing at the selected speed.");
        action->setObjectName(selected ? "sequenceLibrarySelected" : "sequenceLibraryAll");
        connect(action, &QAction::triggered, this,
                [this, selected] { guarded([this, selected] { copyToLibrary(selected); }); });
    }
    exportButton->setMenu(exportMenu);
    connect(png, &QAction::triggered, this, [this] { guarded([this] { chooseFrameExport(); }); });

    auto tools = new QPushButton("More…");
    tools->setObjectName("sequenceAnimationTools");
    auto menu = new QMenu(tools);
    const auto legacyAction = [&](const QString &label, const char *name) {
        auto action = menu->addAction(label);
        connect(action, &QAction::triggered, this, [this, name] {
            if (auto button = findChild<QPushButton *>(name))
                button->click();
        });
        return action;
    };
    layersButton_ = menu->addAction("Edit selected frame layers…");
    layersButton_->setObjectName("sequenceLayers");
    connect(layersButton_, &QAction::triggered, this,
            [this] { guarded([this] { editLayers(); }); });
    legacyAction("Compare with another animation…", "sequenceCompare");
    menu->addSeparator();
    auto restore = menu->addAction("Restore all animations for this side and artwork…");
    connect(restore, &QAction::triggered, this, [this] {
        if (QMessageBox::question(
                this, "Restore animation set",
                "Restore every animation for this class, battle side and artwork variant?\n\n"
                "This includes animations other than the one currently selected. You can Undo this "
                "change.",
                QMessageBox::RestoreDefaults | QMessageBox::Cancel,
                QMessageBox::Cancel) == QMessageBox::RestoreDefaults)
            remove_->click();
    });
    connect(menu, &QMenu::aboutToShow, this,
            [this, restore] { restore->setEnabled(remove_->isEnabled()); });
    tools->setMenu(menu);

    auto add = new QPushButton("+ Add frames…");
    add->setObjectName("sequenceAdd");
    add->setToolTip(
        "Insert frames after the selected frame, from another animation, Art Library or files.");
    connect(add, &QPushButton::clicked, this,
            [this] { guarded([this] { chooseFrameSource(false); }); });

    auto headerRow = new QHBoxLayout;
    headerRow->setContentsMargins(0, 0, 0, 0);
    headerRow->setSpacing(6);
    frameHeading_ = new QLabel("Frames");
    frameHeading_->setObjectName("sequenceFrameHeading");
    frameHeading_->setStyleSheet("font-weight: 600;");
    headerRow->addWidget(frameHeading_);
    frameSelection_ = new QLabel;
    frameSelection_->setObjectName("sequenceFrameSelection");
    frameSelection_->setStyleSheet("color: #6a5233;");
    headerRow->addWidget(frameSelection_);
    headerRow->addStretch(1);
    headerRow->addWidget(tools);
    headerRow->addWidget(exportButton);
    for (bool redo : {false, true}) {
        auto undoBtn = new QPushButton(redo ? "Redo" : "Undo");
        undoBtn->setObjectName(redo ? "sequenceRedo" : "sequenceUndo");
        undoBtn->setEnabled(redo ? undo_->canRedo() : undo_->canUndo());
        connect(undoBtn, &QPushButton::clicked, undo_, redo ? &QUndoStack::redo : &QUndoStack::undo);
        if (redo)
            connect(undo_, &QUndoStack::canRedoChanged, undoBtn, &QPushButton::setEnabled);
        else
            connect(undo_, &QUndoStack::canUndoChanged, undoBtn, &QPushButton::setEnabled);
        headerRow->addWidget(undoBtn);
    }
    column->addLayout(headerRow);

    frameTools_ = new QWidget;
    auto bar = new QHBoxLayout(frameTools_);
    bar->setContentsMargins(0, 0, 0, 0);
    bar->setSpacing(5);
    auto imports = new QHBoxLayout;
    imports->setObjectName("sequenceFrameImportActions");
    imports->setContentsMargins(0, 0, 0, 0);
    imports->setSpacing(5);
    imports->addWidget(add);
    bar->addLayout(imports);

    const auto button = [&](const QString &label, const char *name,
                            const std::function<void()> &action) {
        auto b = new QPushButton(label);
        b->setObjectName(name);
        bar->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, action] { guarded(action); });
        return b;
    };
    paint_ = button("Paint pixels…", "sequencePaint", [this] { editSprite(); });
    paint_->setToolTip("Open the pixel editor to draw or recolor the selected frame.");
    auto replace =
        button("Replace image…", "sequenceCopyArtwork", [this] { chooseFrameSource(true); });
    replace->setToolTip("Replace one frame's artwork from another animation, Art Library or files. "
                        "Keeps its duration.");
    button("Duplicate", "sequenceDuplicate", [this] { duplicateVisibleFrames(); });
    button("Delete", "sequenceDelete", [this] { removeVisibleFrames(); });
    bar->addStretch(1);
    column->addWidget(frameTools_);

    auto board = new FrameBoard;
    frames_ = board;
    frames_->setObjectName("sequenceFrames");
    frames_->setViewMode(QListView::IconMode);
    frames_->setFlow(QListView::LeftToRight);
    frames_->setWrapping(false);
    frames_->setResizeMode(QListView::Adjust);
    frames_->setMovement(QListView::Static);
    frames_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    frames_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    frames_->setSpacing(5);
    frames_->setIconSize({96, 88});
    frames_->setGridSize({118, 148});
    frames_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    frames_->setUniformItemSizes(true);
    frames_->setWordWrap(false);
    frames_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    frames_->setDragDropMode(QAbstractItemView::InternalMove);
    frames_->setDefaultDropAction(Qt::MoveAction);
    frames_->setDropIndicatorShown(true);
    auto delegate = new FrameDelegate(frames_);
    delegate->durationChanged = [this](int state, int record, int ticks) {
        if (!refreshing_) guarded([&] { changeFrameDuration(state, record, ticks); });
    };
    frames_->setItemDelegate(delegate);
    frames_->setMinimumHeight(176);
    board->move = [this](int from, int to) { guarded([&] { moveVisibleFrame(from, to); }); };
    connect(frames_, &QListWidget::currentRowChanged, this, [this] { selectVisibleFrames(); });
    connect(frames_, &QListWidget::itemSelectionChanged, this, [this] { selectVisibleFrames(); });
    connect(frames_, &QListWidget::itemDoubleClicked, this,
            [this] { guarded([this] { editSprite(); }); });
    column->addWidget(frames_, 1);

    auto frameMenu = new QMenu(frames_);
    frameMenu->setObjectName("sequenceFrameMenu");
    for (const auto &entry :
         {qMakePair("Edit sprite…", "sequencePaint"),
          qMakePair("Replace frame…", "sequenceCopyArtwork"),
          qMakePair("Duplicate", "sequenceDuplicate"), qMakePair("Delete", "sequenceDelete")}) {
        auto action = frameMenu->addAction(entry.first);
        auto control = frameTools_->findChild<QPushButton *>(entry.second);
        connect(action, &QAction::triggered, control, &QPushButton::click);
        connect(frameMenu, &QMenu::aboutToShow, action,
                [action, control] { action->setEnabled(control->isEnabled()); });
    }
    frameMenu->addSeparator();
    earlier_ = frameMenu->addAction("Move earlier");
    later_ = frameMenu->addAction("Move later");
    connect(earlier_, &QAction::triggered, this, [this] {
        guarded([this] { moveVisibleFrame(frames_->currentRow(), frames_->currentRow() - 1); });
    });
    connect(later_, &QAction::triggered, this, [this] {
        guarded([this] { moveVisibleFrame(frames_->currentRow(), frames_->currentRow() + 1); });
    });
    frames_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(frames_, &QListWidget::customContextMenuRequested, this, [this, frameMenu](QPoint at) {
        if (auto item = frames_->itemAt(at)) {
            if (!item->isSelected())
                frames_->setCurrentItem(item, QItemSelectionModel::ClearAndSelect);
            frameMenu->exec(frames_->viewport()->mapToGlobal(at));
        }
    });
    for (const auto &entry : {qMakePair(QKeySequence(Qt::Key_Delete), "sequenceDelete"),
                              qMakePair(QKeySequence(Qt::CTRL | Qt::Key_D), "sequenceDuplicate")}) {
        auto shortcut = new QShortcut(entry.first, frames_);
        shortcut->setContext(Qt::WidgetShortcut);
        connect(shortcut, &QShortcut::activated, this,
                [this, name = entry.second] { findChild<QPushButton *>(name)->click(); });
    }
    connect(preview_, &ActorPoseEditor::frameArtworkMoved, this,
            [this](QPoint offset, int layer) { guarded([&] { moveFrameArtwork(offset, layer); }); });
    frameStatus_ = new QLabel;
    frameStatus_->setWordWrap(true);
    frameStatus_->setObjectName("sequenceFrameStatus");
    frameStatus_->setStyleSheet("color: #6a5233;");
    column->addWidget(frameStatus_);

    split->addWidget(timelinePane);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 0);
    split->setSizes({490, 232});

    connect(preview_, &ActorPoseEditor::framePresented, this,
            [this](int state, int record, int token, bool playback) {
                if (!frames_ || !guided_)
                    return;
                for (int i = 0; i < frames_->count(); ++i) {
                    auto item = frames_->item(i);
                    const bool active = playback && item->data(Qt::UserRole + 4).toInt() == state &&
                                        item->data(Qt::UserRole).toInt() == record &&
                                        item->data(Qt::UserRole + 2).toInt() == token;
                    if (item->data(Qt::UserRole + 1).toBool() != active)
                        item->setData(Qt::UserRole + 1, active);
                }
            });
}
QSet<int> AnimationSequenceEditor::selectedFrameRecords() const {
    QSet<int> result;
    const int entryState = poses_ ? poses_->currentData().toInt() : -1;
    if (frames_)
        for (auto item : frames_->selectedItems())
            if (item->data(Qt::UserRole + 4).toInt() == entryState)
                result.insert(item->data(Qt::UserRole).toInt());
    return result;
}
QVector<QPair<int, int>> AnimationSequenceEditor::selectedFrameLocations() const {
    QVector<QPair<int, int>> result;
    if (frames_)
        for (auto item : frames_->selectedItems())
            result.append({item->data(Qt::UserRole + 4).toInt(), item->data(Qt::UserRole).toInt()});
    return result;
}
QPair<int, int> AnimationSequenceEditor::currentFrameLocation() const {
    if (guided_ && frames_ && frames_->currentItem())
        return {frames_->currentItem()->data(Qt::UserRole + 4).toInt(),
                frames_->currentItem()->data(Qt::UserRole).toInt()};
    return {poses_ ? poses_->currentData().toInt() : -1, records_ ? records_->currentRow() : -1};
}
void AnimationSequenceEditor::refreshFrames() {
    if (!frames_)
        return;
    const int entryState = poses_->currentData().toInt();
    const QString context = QString("%1:%2:%3")
                                .arg(selectedClass())
                                .arg(routes_->currentIndex())
                                .arg(entryState);
    QSet<QPair<int, int>> selection;
    if (context == frameContext_ && pendingRecord_ < 0)
        for (const auto &loc : selectedFrameLocations())
            selection.insert(loc);
    const int desiredState =
        pendingState_ >= 0
            ? pendingState_
            : (context == frameContext_ && frames_->currentItem()
                   ? frames_->currentItem()->data(Qt::UserRole + 4).toInt()
                   : entryState);
    const int desired =
        pendingRecord_ >= 0
            ? pendingRecord_
            : (context == frameContext_ && frames_->currentItem()
                   ? frames_->currentItem()->data(Qt::UserRole).toInt()
                   : (context == frameContext_ ? records_->currentRow() : -1));
    const bool timingOnly = durationEdit_ && frameContext_ == context;
    frameContext_ = context;
    pendingRecord_ = -1;
    pendingState_ = -1;
    const QSignalBlocker blocker(frames_);
    const auto snapshot = descriptor();
    const auto bank = snapshot.poses();
    const auto reachable = bank.reachableStates(entryState);
    const auto chain = bank.chainFrames(entryState);
    int total = 0, controls = 0;
    for (const int st : reachable)
        for (const auto &rec : bank.effective(st).records)
            if (!visibleFrame(rec))
                ++controls;
    if (timingOnly) {
        // Keep the spinbox receiving input alive. Timing edits do not change
        // artwork, so there is no reason to decode every thumbnail again.
        for (int i = 0; i < frames_->count() && i < chain.size(); ++i) {
            auto item = frames_->item(i);
            const auto &cf = chain[i];
            item->setData(Qt::UserRole, cf.record);
            item->setData(Qt::UserRole + 4, cf.state);
            item->setData(Qt::UserRole + 3, cf.ticks);
            item->setToolTip(QString("Frame %1 · %2 ticks\nDouble-click artwork to paint.").arg(i + 1).arg(cf.ticks));
            total += cf.ticks;
        }
        frameHeading_->setText(QString("%1 frames · %2 ticks").arg(frames_->count()).arg(total));
        updateFrameTools();
        return;
    }
    frames_->clear();
    // A common origin and scale make relative motion visible across all cards.
    std::optional<SpriteAsset> asset;
    QString thumbnailError;
    try {
        asset = preview_->poseAsset();
    } catch (const std::exception &e) {
        thumbnailError = QString::fromUtf8(e.what());
    }
    int current = -1;
    for (int idx = 0; idx < chain.size(); ++idx) {
        const auto &cf = chain[idx];
        const int ticks = cf.ticks, index = frames_->count();
        total += ticks;
        QPixmap thumb(96, 88);
        thumb.fill(QColor("#292e36"));
        if (asset && index < asset->frames.size()) {
            QPainter painter(&thumb);
            auto image =
                asset->composite(index).scaled(90, 82, Qt::KeepAspectRatio, Qt::FastTransformation);
            painter.drawImage(QPoint((96 - image.width()) / 2, (88 - image.height()) / 2), image);
        }
        QIcon icon(thumb);
        icon.addPixmap(thumb, QIcon::Selected); // Selection must not recolor the artwork.
        auto item = new QListWidgetItem(
            icon, QString("Frame %1").arg(index + 1), frames_);
        item->setSizeHint({114, 144});
        item->setTextAlignment(Qt::AlignHCenter);
        item->setData(Qt::UserRole, cf.record);
        item->setData(Qt::UserRole + 2, cf.token);
        item->setData(Qt::UserRole + 3, ticks);
        item->setData(Qt::UserRole + 4, cf.state);
        item->setToolTip(QString("Frame %1 · %2 ticks\nDouble-click to paint.%3")
                             .arg(index + 1)
                             .arg(ticks)
                             .arg(thumbnailError.isEmpty()
                                      ? QString{}
                                      : "\nPreview unavailable: " + thumbnailError));
        if (cf.state == desiredState && cf.record == desired)
            current = index;
        item->setSelected(selection.contains({cf.state, cf.record}));
        frames_->openPersistentEditor(item);
        if (auto spin = qobject_cast<QSpinBox *>(frames_->itemWidget(item)))
            spin->findChild<QLineEdit *>()->deselect();
    }
    if (frames_->count()) {
        if (current < 0)
            current = 0;
        frames_->setCurrentRow(current, QItemSelectionModel::NoUpdate);
        if (frames_->selectedItems().isEmpty())
            frames_->item(current)->setSelected(true);
        const QSignalBlocker tableBlock(records_);
        if (frames_->item(current)->data(Qt::UserRole + 4).toInt() == entryState)
            records_->setCurrentCell(frames_->item(current)->data(Qt::UserRole).toInt(), 0);
    }
    frameHeading_->setText(QString("%1 frames · %2 ticks").arg(frames_->count()).arg(total));
    frameStatus_->setText(
        thumbnailError.isEmpty()
            ? "Edits stay with this class. Undo is available; save your project to keep changes."
            : "Some frame previews could not be drawn: " + thumbnailError);
    frameStatus_->setToolTip(
        QString("%1 movement, timing and other control instructions are preserved automatically.")
            .arg(controls));
    preview_->setVisible(frames_->count() > 0);
    emptyPreview_->setVisible(frames_->count() == 0);
    preview_->setFrameEditing(true);
    preview_->setFrameBounds(asset ? QRectF(-asset->anchor, asset->size) : QRectF{});
    updateFrameTools();
}
void AnimationSequenceEditor::selectVisibleFrames() {
    if (refreshing_ || !frames_ || !frames_->currentItem())
        return;
    guarded([this] {
        // Ctrl-click can deselect the current item while other cards remain
        // selected. Painting must follow an actually selected frame.
        if (!frames_->currentItem()->isSelected() && !frames_->selectedItems().isEmpty()) {
            const QSignalBlocker block(frames_);
            frames_->setCurrentItem(frames_->selectedItems().first(), QItemSelectionModel::NoUpdate);
        }
        const int entryState = poses_->currentData().toInt();
        const QSignalBlocker block(records_);
        records_->clearSelection();
        if (frames_->currentItem()->data(Qt::UserRole + 4).toInt() == entryState)
            records_->setCurrentCell(frames_->currentItem()->data(Qt::UserRole).toInt(), 0,
                                     QItemSelectionModel::NoUpdate);
        for (int row : selectedFrameRecords())
            records_->selectionModel()->select(records_->model()->index(row, 0),
                                               QItemSelectionModel::Select |
                                                   QItemSelectionModel::Rows);
        selectRecord();
    });
}
void AnimationSequenceEditor::updateFrameTools() {
    if (!frames_ || !guided_)
        return;
    const auto selected = selectedFrameLocations();
    const int index = frames_->currentRow();
    exportButton_->findChild<QAction *>("sequenceExportPng")->setEnabled(selected.size() == 1);
    exportButton_->findChild<QAction *>("sequenceLibrarySelected")
        ->setEnabled(selected.size() == 1);
    exportButton_->setEnabled(frames_->count() > 0);
    findChild<QPushButton *>("sequenceDuplicate")->setEnabled(!selected.isEmpty());
    findChild<QPushButton *>("sequenceDelete")->setEnabled(!selected.isEmpty());
    paint_->setEnabled(selected.size() == 1);
    layersButton_->setEnabled(selected.size() == 1);
    findChild<QPushButton *>("sequenceCopyArtwork")->setEnabled(selected.size() == 1);
    earlier_->setEnabled(selected.size() == 1 && index > 0);
    later_->setEnabled(selected.size() == 1 && index + 1 < frames_->count());
    frameSelection_->setText(selected.size() == 1
                                 ? QString("Frame %1 selected").arg(index + 1)
                                 : QString("%1 frames selected").arg(selected.size()));
    preview_->setPreviousFrame(
        onion_->isChecked() && index > 0
            ? std::optional<int>(frames_->item(index - 1)->data(Qt::UserRole + 2).toInt())
            : std::nullopt);
    const int currentTicks = (selected.size() == 1 && index >= 0 && frames_->item(index))
                                 ? frames_->item(index)->data(Qt::UserRole + 3).toInt()
                                 : 0;
    emit frameStateChanged(frames_->count(), int(selected.size()), currentTicks);
}
void AnimationSequenceEditor::setSelectedFrameTicks(int ticks) {
    if (!frames_ || selectedFrameLocations().size() != 1 || !frames_->currentItem())
        return;
    const int state = frames_->currentItem()->data(Qt::UserRole + 4).toInt();
    const int record = frames_->currentItem()->data(Qt::UserRole).toInt();
    guarded([&] { changeFrameDuration(state, record, ticks); });
}
void AnimationSequenceEditor::chooseFrameSource(bool replace) {
    const auto before = project_->animationSequences()->json();
    const auto overrides = project_->animationOverrides()->json();
    const auto selected = selectedFrameLocations();
    const int entryState = poses_->currentData().toInt();
    const int targetState = frames_->currentItem() && !selected.isEmpty()
                                ? frames_->currentItem()->data(Qt::UserRole + 4).toInt()
                                : entryState;
    const int row = frames_->currentItem() && !selected.isEmpty()
                        ? frames_->currentItem()->data(Qt::UserRole).toInt()
                        : -1;
    if (replace && selected.size() != 1)
        throw Error("Select one frame to replace");
    const auto next = chooseCombatAnimationFrames(*project_, selectedClass(), routes_->currentIndex(),
                                                  targetState, row, replace, this, entryState);
    if (!next)
        return;
    if (project_->animationSequences()->json() != before ||
        project_->animationOverrides()->json() != overrides)
        throw Error("Animations changed while the import dialog was open. Reopen it to use the "
                    "latest version.");
    if (!replace) {
        pendingState_ = targetState;
        pendingRecord_ = row >= 0 ? row + 1 : 0;
    }
    publish(*next, replace ? "Replace animation frame" : "Add animation frames");
}
void AnimationSequenceEditor::changeFrameDuration(int targetState, int row, int ticks) {
    // Avoid detaching untouched artwork when a spinbox commits an unchanged value.
    const auto records = descriptor().poses().effective(targetState).records;
    if (row < 0 || row >= records.size() || !visibleFrame(records[row]) ||
        u8(records[row].operands, records[row].operands.size() - 1) == ticks)
        return;
    const QScopedValueRollback timing(durationEdit_, true);
    edit("Change frame duration", [&](PoseBank &bank, int entryState, int) {
        const int ownState = bank.detachContinuation(entryState, targetState);
        bank.setFrame(ownState, row, frameToken(records[row]), ticks);
    });
}
void AnimationSequenceEditor::duplicateVisibleFrames() {
    auto selected = selectedFrameLocations();
    if (selected.isEmpty())
        return;
    QMap<int, QVector<int>> byState;
    for (const auto &[st, rec] : selected)
        byState[st].append(rec);
    for (auto &rows : byState)
        std::sort(rows.begin(), rows.end());
    pendingState_ = selected.first().first;
    pendingRecord_ = byState.value(pendingState_).first() + 1;
    try {
        edit("Duplicate animation frames", [&](PoseBank &bank, int entryState, int) {
            for (auto it = byState.cbegin(); it != byState.cend(); ++it) {
                const int ownState = bank.detachContinuation(entryState, it.key());
                if (it.key() == pendingState_)
                    pendingState_ = ownState;
                const auto before = bank.effective(ownState).records;
                int added = 0;
                for (int row : it.value()) {
                    bank.insertFrame(ownState, row + 1 + added++, frameToken(before[row]),
                                     u8(before[row].operands, before[row].operands.size() - 1));
                }
            }
        });
    } catch (...) {
        pendingState_ = -1;
        pendingRecord_ = -1;
        throw;
    }
}
void AnimationSequenceEditor::removeVisibleFrames() {
    auto selected = selectedFrameLocations();
    if (selected.isEmpty())
        return;
    if (selected.size() == frames_->count())
        throw Error("Keep at least one frame in the animation.");
    QMap<int, QVector<int>> byState;
    for (const auto &[st, rec] : selected)
        byState[st].append(rec);
    for (auto &rows : byState)
        std::sort(rows.begin(), rows.end(), std::greater<int>());
    pendingState_ = selected.first().first;
    pendingRecord_ = std::max(0, byState.value(pendingState_).last() - 1);
    try {
        edit("Delete animation frames", [&](PoseBank &bank, int entryState, int) {
            for (auto it = byState.cbegin(); it != byState.cend(); ++it) {
                const int ownState = bank.detachContinuation(entryState, it.key());
                if (it.key() == pendingState_)
                    pendingState_ = ownState;
                for (int row : it.value())
                    bank.removeFrame(ownState, row);
            }
        });
    } catch (...) {
        pendingState_ = -1;
        pendingRecord_ = -1;
        throw;
    }
}
void AnimationSequenceEditor::moveVisibleFrame(int from, int to) {
    if (!frames_ || from < 0 || to < 0 || from >= frames_->count() || to >= frames_->count() ||
        from == to)
        return;
    const int fromState = frames_->item(from)->data(Qt::UserRole + 4).toInt(),
              source = frames_->item(from)->data(Qt::UserRole).toInt(),
              toState = frames_->item(to)->data(Qt::UserRole + 4).toInt(),
              target = frames_->item(to)->data(Qt::UserRole).toInt();
    pendingState_ = toState;
    pendingRecord_ = target;
    try {
        edit("Reorder animation frame", [&](PoseBank &bank, int entryState, int) {
            if (fromState == toState) {
                const int ownState = bank.detachContinuation(entryState, fromState);
                pendingState_ = ownState;
                bank.moveFrame(ownState, source, target);
            } else {
                const int ownFrom = bank.detachContinuation(entryState, fromState);
                const int ownTo = bank.detachContinuation(entryState, toState);
                const auto rec = bank.effective(ownFrom).records[source];
                const int tok = frameToken(rec);
                const int ticks = u8(rec.operands, rec.operands.size() - 1);
                const int insertAt = std::clamp(target + int(from < to), 0,
                                                int(bank.effective(ownTo).records.size()));
                bank.insertFrame(ownTo, insertAt, tok, ticks);
                bank.removeFrame(ownFrom, source);
                pendingState_ = ownTo;
                pendingRecord_ = insertAt;
            }
        });
    } catch (...) {
        pendingState_ = -1;
        pendingRecord_ = -1;
        throw;
    }
}
void AnimationSequenceEditor::moveFrameArtwork(QPoint offset, int layer) {
    const auto selected = selectedFrameLocations();
    if (selected.isEmpty())
        return;
    QMap<int, QSet<int>> byState;
    for (const auto &[st, rec] : selected)
        byState[st].insert(rec);
    translateFrames(byState, offset, layer, true);
}
} // namespace lordly
