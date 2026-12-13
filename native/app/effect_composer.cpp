#include "app/effect_composer.h"
#include "app/attack_controls.h"
#include "app/effect_alignment_controller.h"
#include "app/effect_canvas.h"
#include "app/effect_piece_importer.h"
#include "app/effect_piece_inspector.h"
#include "app/effect_piece_list.h"
#include "app/recovery_draft.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>
namespace lordly {
using namespace attack_controls;
EffectComposer::EffectComposer(Project *project, EffectComposition model, QWidget *parent,
                               bool allowAssign)
    : QDialog(parent), project_(project), session_(std::move(model)), model_(session_.current()) {
    setObjectName("effectComposer");
    setWindowTitle("Create / edit effect");
    resize(1180, 680);
    auto root = new QVBoxLayout(this);
    auto heading = new QHBoxLayout;
    root->addLayout(heading);
    heading->addWidget(new QLabel("Effect name"));
    name_ = new QLineEdit;
    name_->setObjectName("compositionName");
    name_->setMaxLength(120);
    heading->addWidget(name_, 1);
    undo_ = new QPushButton("Undo");
    redo_ = new QPushButton("Redo");
    undo_->setObjectName("compositionUndo");
    redo_->setObjectName("compositionRedo");
    heading->addWidget(undo_);
    heading->addWidget(redo_);
    connect(undo_, &QPushButton::clicked, this, [this] { history(-1); });
    connect(redo_, &QPushButton::clicked, this, [this] { history(1); });
    connect(name_, &QLineEdit::editingFinished, this, [this] {
        guarded([this] {
            auto m = model_;
            m.name = name_->text().trimmed();
            record(m);
        });
    });

    budget_ = new QLabel;
    budget_->setObjectName("compositionBudget");
    budget_->setAlignment(Qt::AlignCenter);
    budget_->setWordWrap(true);
    root->addWidget(budget_);
    auto split = new QSplitter;
    root->addWidget(split, 1);
    auto left = new QWidget;
    auto listLayout = new QVBoxLayout(left);
    listLayout->setContentsMargins(0, 0, 0, 0);
    split->addWidget(left);
    auto add = new QPushButton("Add piece…");
    add->setObjectName("compositionAddPiece");
    auto addRow = new QHBoxLayout;
    listLayout->addLayout(addRow);
    addRow->addWidget(add);
    auto replace = new QPushButton("Replace piece…");
    replace->setObjectName("compositionReplacePiece");
    addRow->addWidget(replace);
    for (auto button : {add, replace}) {
        auto menu = new QMenu(button);
        button->setMenu(menu);
        auto action = [this, menu, button, replace](const QString &text,
                                                    void (EffectComposer::*choose)()) {
            menu->addAction(text, this, [this, choose, replacing = button == replace] {
                QScopedValueRollback guard(replacing_, replacing);
                guarded([this, choose] { (this->*choose)(); });
            });
        };
        action("From game effects…", &EffectComposer::chooseEffect);
        action("From Art Library…", &EffectComposer::chooseLibrary);
        action("From files…", &EffectComposer::chooseFile);
    }
    note("Pieces · timing", listLayout);

    pieces_ = new EffectPieceList;
    listLayout->addWidget(pieces_, 1);
    auto actions = new QHBoxLayout;
    listLayout->addLayout(actions);
    auto copy = new QPushButton("Copy"), remove = new QPushButton("Remove");
    copy->setObjectName("compositionCopy");
    remove->setObjectName("compositionRemove");
    actions->addWidget(copy);
    actions->addWidget(remove);
    connect(copy, &QPushButton::clicked, this, [this] {
        guarded([this] {
            const int at = pieces_->selectedIndex(model_);
            if (at < 0)
                return;
            auto m = model_;
            auto p = m.pieces[at];
            p.id = SpriteLibrary::newId();
            p.name = (p.name.left(110) + " copy");
            m.pieces << p;
            record(m);
            pieces_->selectId(p.id);
        });
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        if (!pieces_->currentItem())
            return;
        auto m = model_;
        m.pieces.removeAt(pieces_->selectedIndex(model_));
        record(m);
    });
    auto order = new QHBoxLayout;
    listLayout->addLayout(order);
    for (int delta : {1, -1}) {
        auto b = new QPushButton(delta > 0 ? "Bring forward" : "Send back");
        order->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, delta] {
            if (!pieces_->currentItem())
                return;
            const int at = pieces_->selectedIndex(model_);
            const int to = at + delta;
            if (to < 0 || to >= model_.pieces.size())
                return;
            auto m = model_;
            m.pieces.move(at, to);
            record(m);
        });
    }
    auto middle = new QWidget;
    auto preview = new QVBoxLayout(middle);
    preview->setContentsMargins(0, 0, 0, 0);
    split->addWidget(middle);
    canvas_ = new EffectCanvas;
    canvas_->setObjectName("compositionCanvas");
    preview->addWidget(canvas_, 1);
    auto positions = new QHBoxLayout;
    preview->addLayout(positions);
    auto endpoints = new QButtonGroup(this);
    for (int end = 0; end < 2; ++end) {
        auto b = new QPushButton(end ? "Place end" : "Place start");
        b->setObjectName(end ? "compositionPlaceEnd" : "compositionPlaceStart");
        b->setCheckable(true);
        b->setChecked(!end);
        endpoints->addButton(b, end);
        positions->addWidget(b, 1);
        if (end)
            placeEndBtn_ = b;
        else
            placeStartBtn_ = b;
    }
    alignBtn_ = new QPushButton("Align to…");
    alignBtn_->setObjectName("compositionAlignPiece");
    alignBtn_->setToolTip("Snap or copy Start / End coordinates from another piece or the centre.");
    auto alignMenu = new QMenu(alignBtn_);
    alignBtn_->setMenu(alignMenu);
    connect(alignMenu, &QMenu::aboutToShow, this, [this, alignMenu] {
        EffectAlignmentController::populate(alignMenu, model_, pieces_->selectedIndex(model_),
                                            [this](PieceEdit edit) { editPiece(edit); });
    });
    positions->addWidget(alignBtn_);
    showOtherPieces_ = new QCheckBox("Show other pieces");
    showOtherPieces_->setObjectName("compositionShowOtherPieces");
    showOtherPieces_->setChecked(true);
    showOtherPieces_->setToolTip(
        "Show translucent reference ghosts and Start / End pins for other pieces while paused "
        "(hold Shift while dragging to bypass magnetic snap).");
    positions->addWidget(showOtherPieces_);
    connect(showOtherPieces_, &QCheckBox::toggled, this, [this] { updatePreview(); });
    connect(endpoints, &QButtonGroup::idClicked, this, [this](int end) {
        editEnd_ = end;
        playing_ = false;
        play_->setText("Play");
        if (pieces_->currentItem()) {
            const auto &p = model_.pieces[pieces_->selectedIndex(model_)];
            time_->setValue(end ? p.start + p.duration - 1 : p.start);
        }
        updatePreview();
    });
    canvas_->startDrag = [this] {
        playing_ = false;
        play_->setText("Play");
        if (pieces_->currentItem()) {
            const auto &p = model_.pieces[pieces_->selectedIndex(model_)];
            const int targetTick = editEnd_ ? p.start + p.duration - 1 : p.start;
            if (time_->value() != targetTick) {
                const QSignalBlocker block(time_);
                time_->setValue(targetTick);
                canvas_->tick = targetTick;
                pieces_->setProperty("tick", targetTick);
                pieces_->viewport()->update();
            }
        }
    };
    canvas_->draggingEndpoints = [this](QPoint from, QPoint to) {
        if (placeStartBtn_)
            placeStartBtn_->setText(QString("Place start (%1, %2)").arg(from.x()).arg(from.y()));
        if (placeEndBtn_)
            placeEndBtn_->setText(QString("Place end (%1, %2)").arg(to.x()).arg(to.y()));
    };
    canvas_->moved = [this](QPoint p) {
        editPiece([this, p](EffectPiece &piece) {
            if (editEnd_)
                piece.to = p;
            else {
                if (piece.to == piece.from)
                    piece.to = p;
                piece.from = p;
            }
        });
    };
    auto playback = new QHBoxLayout;
    preview->addLayout(playback);
    play_ = new QPushButton("Play");
    play_->setObjectName("compositionPlay");
    auto step = new QPushButton("Step");
    playbackLoop_ = new QCheckBox("Loop");
    playbackLoop_->setObjectName("compositionPlaybackLoop");
    playback->addWidget(play_);
    playback->addWidget(step);
    playback->addWidget(playbackLoop_);
    timeLabel_ = new QLabel;
    playback->addWidget(timeLabel_, 1);
    time_ = new QSlider(Qt::Horizontal);
    time_->setObjectName("compositionTime");
    preview->addWidget(time_);
    connect(time_, &QSlider::sliderPressed, this, [this] {
        playing_ = false;
        play_->setText("Play");
    });
    connect(time_, &QSlider::valueChanged, this, [this] {
        playing_ = false;
        play_->setText("Play");
        updatePreview();
    });
    connect(play_, &QPushButton::clicked, this, [this] {
        if (!playing_ && time_->value() >= model_.duration - 1) {
            const QSignalBlocker block(time_);
            time_->setValue(0);
            updatePreview();
        }
        playing_ = !playing_;
        play_->setText(playing_ ? "Pause" : "Play");
        playFrom_ = time_->value();
        clock_.restart();
        updatePreview();
    });
    connect(step, &QPushButton::clicked, this, [this] {
        playing_ = false;
        play_->setText("Play");
        time_->setValue(playbackLoop_->isChecked() ? (time_->value() + 1) % model_.duration
                                                   : qMin(time_->value() + 1, model_.duration - 1));
    });

    auto timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        if (playing_) {
            QSignalBlocker blocker(time_);
            const auto tick = playFrom_ + clock_.elapsed() * 30 / 1000;
            time_->setValue(playbackLoop_->isChecked()
                                ? int(tick % model_.duration)
                                : int(qMin<qint64>(tick, model_.duration - 1)));
            if (!playbackLoop_->isChecked() && tick >= model_.duration) {
                playing_ = false;
                play_->setText("Play");
            }
            updatePreview();
        }
    });
    timer->start(33);
    auto setup = new QFormLayout;
    preview->addLayout(setup);
    width_ = spin("compositionWidth", 1, 256);
    height_ = spin("compositionHeight", 1, 240);
    length_ = spin("compositionDuration", 1, 300, " ticks");
    auto dimensions = new QHBoxLayout;
    dimensions->addWidget(width_);
    dimensions->addWidget(new QLabel("×"));
    dimensions->addWidget(height_);
    setup->addRow("Canvas", dimensions);
    setup->addRow("Effect length", length_);
    placement_ = new QComboBox;
    placement_->setObjectName("compositionPlacement");
    placement_->addItem("Each target", 1);
    placement_->addItem("Caster", 2);
    placement_->addItem("Target side · once over the squad", 3);
    placement_->addItem("Screen centre", 0);
    setup->addRow("Place effect at", placement_);
    connect(placement_, &QComboBox::currentIndexChanged, this, [this] {
        if (!refreshing_) {
            auto m = model_;
            m.placement = placement_->currentData().toInt();
            record(m);
        }
    });
    auto changeSetup = [this] {
        if (refreshing_)
            return;
        guarded([this] {
            auto m = model_;
            m.size = {width_->value(), height_->value()};
            m.duration = length_->value();
            record(m);
        });
    };
    connect(width_, &QSpinBox::valueChanged, this, changeSetup);
    connect(height_, &QSpinBox::valueChanged, this, changeSetup);
    connect(length_, &QSpinBox::valueChanged, this, changeSetup);

    auto hint = note(
        "Drag to place endpoints. The dashed canvas clips artwork. 30 ticks = 1 second.", preview);
    hint->setToolTip(
        "Each target repeats the effect for each unit. Target side plays once over the squad. "
        "Movement is relative to the chosen position. Artwork keeps its orientation.");
    inspector_ = new EffectPieceInspector([this](PieceEdit edit) { editPiece(edit); });
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(inspector_);
    scroll->setMinimumWidth(300);
    split->addWidget(scroll);
    split->setSizes({220, 560, 340});
    connect(pieces_, &QListWidget::currentRowChanged, this, [this] {
        if (refreshing_)
            return;
        if (!playing_ && pieces_->currentItem()) {
            const int idx = pieces_->selectedIndex(model_);
            if (idx >= 0 && idx < model_.pieces.size()) {
                const auto &p = model_.pieces[idx];
                const QSignalBlocker block(time_);
                time_->setMaximum(std::max(0, model_.duration - 1));
                time_->setValue(editEnd_ && p.duration > 1 ? p.start + p.duration - 1 : p.start);
            }
        }
        refresh();
    });
    notice_ = note({}, root);
    notice_->setObjectName("compositionNotice");
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    root->addWidget(buttons);
    buttons->button(QDialogButtonBox::Save)->setText("Save effect");
    buttons->button(QDialogButtonBox::Save)->setObjectName("compositionSave");
    connect(buttons, &QDialogButtonBox::accepted, this, [this] { finish(false); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    if (allowAssign) {
        auto b = buttons->addButton("Save and assign…", QDialogButtonBox::ActionRole);
        connect(b, &QPushButton::clicked, this, [this] { finish(true); });
    }
    new RecoveryDraft(this, "Composed effect", [this] {
        if (model_.pieces.isEmpty())
            return QJsonObject{};
        auto library = project_->sprites();
        library.replace(asset());
        return QJsonObject{{"spriteLibrary", library.json()}};
    });
    for (auto button : findChildren<QPushButton *>()) {
        button->setAutoDefault(false);
        button->setDefault(false);
    }
    undo_->setShortcut(QKeySequence::Undo);
    redo_->setShortcut(QKeySequence::Redo);
    if (!model_.pieces.isEmpty()) {
        const auto &top = model_.pieces.back();
        const QSignalBlocker block(time_);
        time_->setMaximum(std::max(0, model_.duration - 1));
        time_->setValue(top.start);
    }
    refresh();
}
EffectComposer::~EffectComposer() {
    hide();
}
void EffectComposer::keyPressEvent(QKeyEvent *event) {
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
        !qobject_cast<QPushButton *>(focusWidget())) {
        event->accept();
        return;
    }
    QDialog::keyPressEvent(event);
}
void EffectComposer::guarded(const std::function<void()> &fn) {
    try {
        fn();
        notice_->clear();
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
        refresh();
    }
}
void EffectComposer::record(EffectComposition m) {

    if (refreshing_ || !session_.record(std::move(m)))
        return;
    playing_ = false;
    play_->setText("Play");
    refresh();
}
void EffectComposer::setComposition(const EffectComposition &m) {
    record(m);
}
void EffectComposer::history(int delta) {
    if (!session_.move(delta))
        return;
    playing_ = false;
    play_->setText("Play");
    refresh();
}
void EffectComposer::editPiece(const std::function<void(EffectPiece &)> &fn) {
    if (refreshing_ || !pieces_->currentItem())
        return;
    guarded([&] {
        auto m = model_;
        fn(m.pieces[pieces_->selectedIndex(model_)]);
        const auto &piece = m.pieces[pieces_->selectedIndex(model_)];
        // Moving or extending one piece grows the canvas timeline instead of
        // rejecting an ordinary edit. The model still enforces the total budget.
        m.duration = std::max(m.duration, piece.start + piece.duration);
        record(m);
    });
}
void EffectComposer::refresh() {
    QScopedValueRollback guard(refreshing_, true);
    name_->setText(model_.name);
    width_->setValue(model_.size.width());
    height_->setValue(model_.size.height());
    length_->setValue(model_.duration);
    placement_->setCurrentIndex(placement_->findData(model_.placement));
    time_->setMaximum(model_.duration - 1);

    pieces_->sync(model_);
    auto percent = [](qint64 used, qint64 maximum) {
        return QString::number(100.0 * used / maximum, 'f', 2);
    };
    budget_->setText(
        QString("Pieces: %1 / %2    Duration: %3 / %4 ticks · %5 s    "
                "Source artwork: %6%    Rendered pixels: %7%")
            .arg(model_.pieces.size())
            .arg(EffectComposition::maxPieces)
            .arg(model_.duration)
            .arg(EffectComposition::maxTicks)
            .arg(model_.duration / 30.0, 0, 'f', 1)
            .arg(percent(model_.sourcePixels(), EffectComposition::maxSourcePixels),
                 percent(model_.renderedPixels(), EffectComposition::maxRenderedPixels)));
    inspector_->setEnabled(!model_.pieces.isEmpty());
    findChild<QPushButton *>("compositionReplacePiece")->setEnabled(!model_.pieces.isEmpty());
    if (alignBtn_)
        alignBtn_->setEnabled(!model_.pieces.isEmpty());
    if (pieces_->currentItem()) {
        const auto &p = model_.pieces[pieces_->selectedIndex(model_)];
        if (placeStartBtn_)
            placeStartBtn_->setText(
                QString("Place start (%1, %2)").arg(p.from.x()).arg(p.from.y()));
        if (placeEndBtn_)
            placeEndBtn_->setText(QString("Place end (%1, %2)").arg(p.to.x()).arg(p.to.y()));

        inspector_->display(p);
        findChild<QPushButton *>("compositionPlaceEnd")->setEnabled(p.duration > 1);
        if (p.duration == 1 && editEnd_) {
            editEnd_ = false;
            findChild<QPushButton *>("compositionPlaceStart")->setChecked(true);
        }
    } else {
        if (placeStartBtn_)
            placeStartBtn_->setText("Place start");
        if (placeEndBtn_)
            placeEndBtn_->setText("Place end");
    }

    undo_->setEnabled(session_.canUndo());
    redo_->setEnabled(session_.canRedo());
    updatePreview();
}
void EffectComposer::updatePreview() {
    pieces_->setProperty("tick", time_->value());
    pieces_->viewport()->update();
    canvas_->model = model_;
    canvas_->tick = time_->value();
    canvas_->end = editEnd_;
    canvas_->playing = playing_;
    canvas_->showOtherPieces = !showOtherPieces_ || showOtherPieces_->isChecked();
    canvas_->selected = pieces_->selectedIndex(model_);
    canvas_->update();
    timeLabel_->setText(QString("%1 / %2 ticks · %3 s")
                            .arg(time_->value())
                            .arg(model_.duration)
                            .arg(time_->value() / 30.0, 0, 'f', 2));
}
bool EffectComposer::addPiece(SpriteAsset artwork) {

    auto next = model_;
    if (!EffectPieceImporter::insert(this, next, std::move(artwork), time_->value()))
        return false;
    const auto id = next.pieces.last().id;
    record(std::move(next));
    pieces_->selectId(id);
    return true;
}
void EffectComposer::replacePiece(int index, SpriteAsset artwork) {
    if (index < 0 || index >= model_.pieces.size())
        throw Error("Select a piece to replace");

    auto next = model_;
    if (EffectPieceImporter::insert(this, next, std::move(artwork), time_->value(), index))
        record(std::move(next));
}
void EffectComposer::finish(bool assign) {
    guarded([this, assign] {
        asset();
        assignAfter_ = assign;
        accept();
    });
}
} // namespace lordly
