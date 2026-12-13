#include "app/attack_catalog_model.h"
#include "app/attack_controls.h"
#include "app/attack_effect_assignment.h"
#include "app/attack_effect_editor.h"
#include "app/effect_preview_widget.h"
#include "app/recovery_draft.h"
#include "app/sprite_editor.h"
#include "engine/animation_file_import.h"
#include "engine/image.h"
#include "engine/image_colors.h"
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QImageReader>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>
namespace lordly {

using namespace attack_controls;
void AttackEffectEditor::buildArtwork(QVBoxLayout *options) {
    nativeControls_ = new QGroupBox("Retail effect");
    auto nativeRoot = new QVBoxLayout(nativeControls_);
    auto nativeTabs = new QTabWidget;
    nativeTabs->setObjectName("effectRetailTabs");
    nativeRoot->addWidget(nativeTabs);
    auto artworkPage = new QWidget;
    auto nativeLayout = new QVBoxLayout(artworkPage);
    nativeTabs->addTab(artworkPage, "Artwork");
    auto placementPage = new QWidget;
    auto placementLayout = new QVBoxLayout(placementPage);
    nativeTabs->addTab(placementPage, "Position and movement");
    options->addWidget(nativeControls_, 1);
    nativeForm_ = new QFormLayout;
    placementLayout->addLayout(nativeForm_);
    effectSize_ = spin("effectSize", 25, 400);
    effectSize_->setSuffix("%");
    effectX_ = spin("effectOffsetX", -320, 320);
    effectX_->setSuffix(" px");
    effectY_ = spin("effectOffsetY", -240, 240);
    effectY_->setSuffix(" px");
    nativeForm_->addRow("Size", effectSize_);
    nativeForm_->addRow("Horizontal offset", effectX_);
    nativeForm_->addRow("Vertical offset", effectY_);
    note("Size scales the effect around the screen centre. Positive offsets move it right or down. "
         "These change the visual only; targeting and damage stay the same.",
         placementLayout);
    auto nativeValue = [this](QSpinBox *control, int AttackVisual::*member) {
        connect(control, &QSpinBox::valueChanged, this, [this, member](int value) {
            if (!refreshing_) {
                auto v = visual_;
                v.*member = value;
                record(v);
            }
        });
    };
    nativeValue(effectSize_, &AttackVisual::sizePercent);
    nativeValue(effectX_, &AttackVisual::offsetX);
    nativeValue(effectY_, &AttackVisual::offsetY);
    motionMode_ = new QComboBox;
    motionMode_->setObjectName("effectMotionMode");
    motionMode_->addItems({"Keep position", "Move to position"});
    nativeForm_->addRow("Movement", motionMode_);
    motionControls_ = new QWidget;
    auto motionForm = new QFormLayout(motionControls_);
    motionForm->setContentsMargins(0, 0, 0, 0);
    placementLayout->addWidget(motionControls_);
    motionX_ = spin("effectMotionX", -320, 320);
    motionX_->setSuffix(" px");
    motionY_ = spin("effectMotionY", -240, 240);
    motionY_->setSuffix(" px");
    motionStart_ = spin("effectMotionStart", 0, 300);
    motionStart_->setSuffix(" ticks");
    motionTicks_ = spin("effectMotionTicks", 1, 300);
    motionTicks_->setSuffix(" ticks");
    motionEasing_ = new QComboBox;
    motionEasing_->setObjectName("effectMotionEasing");
    motionEasing_->addItems(
        {"Constant speed", "Start slowly", "Finish slowly", "Start and finish slowly"});
    motionForm->addRow("End horizontal offset", motionX_);
    motionForm->addRow("End vertical offset", motionY_);
    motionForm->addRow("Start moving after", motionStart_);
    motionForm->addRow("Move over", motionTicks_);
    motionForm->addRow("Motion curve", motionEasing_);
    nativeValue(motionX_, &AttackVisual::motionX);
    nativeValue(motionY_, &AttackVisual::motionY);
    nativeValue(motionStart_, &AttackVisual::motionStart);
    nativeValue(motionTicks_, &AttackVisual::motionTicks);
    connect(motionEasing_, &QComboBox::currentIndexChanged, this, [this](int n) {
        if (!refreshing_) {
            auto v = visual_;
            v.motionEasing = n;
            record(v);
        }
    });
    connect(motionMode_, &QComboBox::currentIndexChanged, this, [this](int n) {
        if (refreshing_)
            return;
        auto v = visual_;
        v.motionTicks = n ? 30 : 0;
        v.motionStart = v.motionEasing = 0;
        v.motionX = n ? v.offsetX : 0;
        v.motionY = n ? v.offsetY : 0;
        record(v);
    });
    note(
        "Move the whole effect from its current offsets to the end offsets. Timing starts after "
        "the effect delay; 30 ticks = 1 second. The original animation and its ending stay intact.",
        placementLayout);
    placementLayout->addStretch();
    note("Artwork used by this effect", nativeLayout);
    artworkList_ = new QListWidget;
    artworkList_->setObjectName("effectRetailArtwork");
    artworkList_->setIconSize({64, 64});
    artworkList_->setWordWrap(true);
    artworkList_->setMinimumHeight(120);
    nativeLayout->addWidget(artworkList_, 1);
    artworkColourForm_ = new QFormLayout;
    nativeLayout->addLayout(artworkColourForm_);
    colourMode_ = new QComboBox;
    colourMode_->setObjectName("effectColourMode");
    colourMode_->addItems({"Original colours", "Shift colours", "Single colour"});
    artworkColourForm_->addRow("Selected artwork", colourMode_);
    hue_ = spin("effectHue", -180, 180);
    hue_->setSuffix("°");
    artworkColourForm_->addRow("Colour shift", hue_);
    effectColour_ = new QPushButton("Choose colour…");
    effectColour_->setObjectName("effectColour");
    artworkColourForm_->addRow("Colour", effectColour_);
    note("Colour changes affect only the highlighted artwork. Each texture keeps its own settings.",
         nativeLayout);
    connect(colourMode_, &QComboBox::currentIndexChanged, this, [this](int mode) {
        editArtworkColour([mode](EffectArtwork &art) {
            art.hue = mode == 1 ? (art.hue ? art.hue : 120) : 0;
            art.color = mode == 2 ? (art.color >= 0 ? art.color : 0x4080ff) : -1;
        });
    });
    connect(hue_, &QSpinBox::valueChanged, this, [this](int hue) {
        editArtworkColour([hue](EffectArtwork &art) {
            art.hue = hue;
            art.color = -1;
        });
    });
    connect(effectColour_, &QPushButton::clicked, this, [this] {
        const auto item = artworkList_->currentItem();
        if (!item || !item->data(Qt::UserRole).isValid())
            return;
        const auto art = visual_.artwork.value(item->data(Qt::UserRole).toUInt());

        const auto key = item->data(Qt::UserRole).toUInt();
        chooseColor(QColor::fromRgb(art.color < 0 ? 0x4080ff : art.color),
                    [this, key](QColor color) {
                        auto v = visual_;
                        auto &edited = v.artwork[key];
                        if (!edited.width)
                            edited = sourceArtwork_.value(key);
                        edited.color = color.rgb() & 0xffffff;
                        edited.hue = 0;
                        record(v);
                    });
    });
    legacyColour_ = new QWidget;
    auto legacyLayout = new QVBoxLayout(legacyColour_);
    legacyLayout->setContentsMargins(0, 0, 0, 0);
    note("This effect also has a whole-effect colour edit saved by an earlier version.",
         legacyLayout);
    auto clearLegacy = new QPushButton("Remove earlier whole-effect colour");
    clearLegacy->setObjectName("effectClearLegacyColour");
    legacyLayout->addWidget(clearLegacy);
    connect(clearLegacy, &QPushButton::clicked, this, [this] {
        auto v = visual_;
        v.color = -1;
        v.hue = 0;
        record(v);
    });
    nativeLayout->addWidget(legacyColour_);
    auto artworkButtons = new QHBoxLayout;
    nativeLayout->addLayout(artworkButtons);
    replaceArtwork_ = new QPushButton("Replace artwork…");
    replaceArtwork_->setObjectName("effectReplaceArtwork");
    auto artworkMenu = new QMenu(replaceArtwork_);
    artworkMenu->addAction("From file…", this,
                           [this] { guarded([this] { chooseArtworkFile(); }); });
    artworkMenu->addAction("From Art Library…", this,
                           [this] { guarded([this] { chooseArtworkLibrary(); }); });
    replaceArtwork_->setMenu(artworkMenu);
    restoreArtwork_ = new QPushButton("Restore artwork");
    restoreArtwork_->setObjectName("effectRestoreArtwork");
    artworkButtons->addWidget(replaceArtwork_);
    artworkButtons->addWidget(restoreArtwork_);
    connect(artworkList_, &QListWidget::currentRowChanged, this,
            [this] { refreshArtworkColour(); });
    connect(restoreArtwork_, &QPushButton::clicked, this, [this] {
        if (const auto item = artworkList_->currentItem()) {
            auto v = visual_;
            v.artwork.remove(item->data(Qt::UserRole).toUInt());
            record(v);
        }
    });
    note("Replacements fit the selected texture's original dimensions and keep the retail movement "
         "and timing. Each texture may appear several times during the effect. Colours and alpha "
         "use the retail effect's RGBA32 format.",
         nativeLayout);
    compositionHelp_ = note("This effect has independent pieces. Use Edit pieces… to change "
                            "movement, timing, size or fades. "
                            "Full colour and partial transparency are retained in the game.",
                            options);
    frameControls_ = new QWidget;
    auto frameLayout = new QVBoxLayout(frameControls_);
    frameLayout->setContentsMargins(0, 0, 0, 0);
    options->addWidget(frameControls_, 1);
    note("Imported frames appear over the centre of the battle. The origin places the image "
         "relative to that centre. They keep the same orientation in Player and Enemy views; "
         "the game does not automatically mirror imported sequences.",
         frameLayout);
    frames_ = new QListWidget;
    frames_->setObjectName("effectFrames");
    frames_->setIconSize({48, 48});
    frameLayout->addWidget(frames_, 1);
    auto form = new QFormLayout;
    frameLayout->addLayout(form);
    ticks_ = spin("effectFrameTicks", 1, 255);
    originX_ = spin("effectOriginX", -1024, 1024);
    originY_ = spin("effectOriginY", -1024, 1024);
    form->addRow("Selected frame duration", ticks_);
    form->addRow("Origin X", originX_);
    form->addRow("Origin Y", originY_);
    connect(frames_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!visual_.frames || row < 0)
            return;
        QScopedValueRollback guard(refreshing_, true);
        ticks_->setValue(visual_.frames->frames[row].ticks);
        const auto original = visual_.frames->composite(row);
        const auto decoded =
            decodeN64Image(AttackVisual::gameImage(original, visual_.fullColorFrames()));
        const auto game =
            QImage(reinterpret_cast<const uchar *>(decoded.rgba.constData()), decoded.width,
                   decoded.height, decoded.width * 4, QImage::Format_RGBA8888)
                .copy();
        QImage comparison(320, 130, QImage::Format_RGBA8888);
        comparison.fill(Qt::transparent);
        QPainter painter(&comparison);
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(0, 0, 155, 22, Qt::AlignCenter, "Original");
        painter.drawText(165, 0, 155, 22, Qt::AlignCenter, "Game result");
        painter.drawImage(
            QPoint(0, 26),
            effectChecker(original).scaled(150, 100, Qt::KeepAspectRatio, Qt::FastTransformation));
        painter.drawImage(QPoint(165, 26), effectChecker(game).scaled(150, 100, Qt::KeepAspectRatio,
                                                                      Qt::FastTransformation));
        painter.end();
        comparison_->setPixmap(QPixmap::fromImage(comparison));
    });
    connect(ticks_, &QSpinBox::valueChanged, this, [this](int n) {
        if (!refreshing_ && visual_.frames && frames_->currentRow() >= 0) {
            auto v = visual_;
            v.frames->frames[frames_->currentRow()].ticks = n;
            record(v);
        }
    });
    for (auto s : {originX_, originY_})
        connect(s, &QSpinBox::valueChanged, this, [this] {
            if (!refreshing_ && visual_.frames) {
                auto v = visual_;
                v.frames->anchor = {originX_->value(), originY_->value()};
                record(v);
            }
        });
    auto editRow = new QHBoxLayout;
    frameLayout->addLayout(editRow);
    paint_ = new QPushButton("Paint frame…");
    resize_ = new QPushButton("Resize frames…");
    paint_->setObjectName("effectPaintFrame");
    editRow->addWidget(paint_);
    editRow->addWidget(resize_);
    connect(paint_, &QPushButton::clicked, this, [this] { guarded([this] { paintFrame(); }); });
    connect(resize_, &QPushButton::clicked, this, [this] { guarded([this] { resizeFrames(); }); });
    comparison_ = note({}, frameLayout);
    note("Imports convert to the game's 5-bit RGB channels and on/off transparency. Tagged images "
         "convert to sRGB first; untagged images assume sRGB. Original artwork is retained for "
         "further editing.",
         frameLayout);
}
void AttackEffectEditor::refreshArtwork() {
    const auto selected =
        artworkList_->currentItem() ? artworkList_->currentItem()->data(Qt::UserRole).toUInt() : 0;
    QSignalBlocker blocker(artworkList_);
    artworkList_->clear();
    for (auto i = sourceArtwork_.begin(); i != sourceArtwork_.end(); ++i) {
        const auto art = visual_.artwork.value(i.key(), i.value());
        const bool localMode = art.color >= 0 || art.hue != 0;
        const auto image = effectArtworkImage(art, visual_);
        auto item = new QListWidgetItem(
            QIcon(QPixmap::fromImage(
                effectChecker(image).scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation))),
            QString("Texture %1:%2 · %3 × %4%5")
                .arg(i.key() >> 16)
                .arg(i.key() & 65535)
                .arg(art.width)
                .arg(art.height)
                .arg((art.rgba != i->rgba ? QString(" · replaced") : QString()) +
                     (localMode ? QString(" · recoloured") : QString())));
        item->setData(Qt::UserRole, i.key());
        artworkList_->addItem(item);
        if (i.key() == selected)
            artworkList_->setCurrentItem(item);
    }
    if (sourceArtwork_.isEmpty() && stage_->controller()->clip().ticks > 0 && !visual_.frames) {
        auto item = new QListWidgetItem(
            "No image textures in this effect. Use Replace effect… to supply new artwork.",
            artworkList_);
        item->setFlags(Qt::NoItemFlags);
    }
    if (!artworkList_->currentItem() && !sourceArtwork_.isEmpty())
        artworkList_->setCurrentRow(0);
    refreshArtworkColour();
}
void AttackEffectEditor::refreshArtworkColour() {
    QScopedValueRollback guard(refreshing_, true);
    const auto item = artworkList_->currentItem();
    const bool selectedArtwork = item && item->data(Qt::UserRole).isValid();
    replaceArtwork_->setEnabled(selectedArtwork);
    restoreArtwork_->setEnabled(selectedArtwork &&
                                visual_.artwork.contains(item->data(Qt::UserRole).toUInt()));
    const auto art = selectedArtwork ? visual_.artwork.value(item->data(Qt::UserRole).toUInt())
                                     : EffectArtwork{};
    colourMode_->setEnabled(selectedArtwork);
    colourMode_->setCurrentIndex(art.color >= 0 ? 2 : art.hue ? 1 : 0);
    hue_->setValue(art.hue);
    artworkColourForm_->setRowVisible(hue_, selectedArtwork && art.hue != 0 && art.color < 0);
    artworkColourForm_->setRowVisible(effectColour_, selectedArtwork && art.color >= 0);
    effectColour_->setText(art.color >= 0 ? QColor::fromRgb(art.color).name() + "…"
                                          : "Choose colour…");
}
void AttackEffectEditor::editArtworkColour(const std::function<void(EffectArtwork &)> &edit) {
    if (refreshing_)
        return;
    const auto item = artworkList_->currentItem();
    if (!item || !item->data(Qt::UserRole).isValid())
        return;
    const auto key = item->data(Qt::UserRole).toUInt();
    if (!sourceArtwork_.contains(key))
        return;
    const auto source = sourceArtwork_.value(key);
    auto art = visual_.artwork.value(key, source);
    edit(art);
    auto v = visual_;
    if (art == source)
        v.artwork.remove(key);
    else
        v.artwork[key] = std::move(art);
    record(v);
}
void AttackEffectEditor::replaceArtwork(quint32 key, const QImage &image) {
    if (!sourceArtwork_.contains(key))
        throw Error("Choose artwork from the current effect preview");
    if (image.isNull() || qint64(image.width()) * image.height() > 16 * 1024 * 1024)
        throw Error("Choose an image with at most 16 million pixels");
    auto art = visual_.artwork.value(key, sourceArtwork_.value(key));
    const auto pixels =
        imageToSrgb(image)
            .convertToFormat(QImage::Format_RGBA8888)
            .scaled(art.width, art.height, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    art.rgba =
        QByteArray(reinterpret_cast<const char *>(pixels.constBits()), art.width * art.height * 4);
    auto v = visual_;
    v.artwork[key] = std::move(art);
    record(v);
}
void AttackEffectEditor::chooseArtworkFile() {
    const auto item = artworkList_->currentItem();
    if (!item)
        return;
    const auto key = item->data(Qt::UserRole).toUInt();
    const auto path = QFileDialog::getOpenFileName(this, "Replace selected effect artwork", {},
                                                   "PNG image (*.png)");
    if (path.isEmpty())
        return;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const auto image = reader.read();
    if (image.isNull())
        throw Error("Cannot read artwork: " + reader.errorString());
    replaceArtwork(key, image);
}
void AttackEffectEditor::chooseArtworkLibrary() {
    const auto item = artworkList_->currentItem();
    if (!item)
        return;
    const auto key = item->data(Qt::UserRole).toUInt();
    QStringList labels, ids;
    for (const auto &asset : project_->sprites().assets()) {
        labels << QString("%1 · %2 (%3 frames)")
                      .arg(labels.size() + 1)
                      .arg(asset.name)
                      .arg(asset.frames.size());
        ids << asset.id;
    }
    if (labels.isEmpty())
        throw Error("The Art Library is empty. Add artwork there or choose From file.");
    bool ok = false;
    const auto selection = QInputDialog::getItem(this, "Choose replacement artwork", "Art Library",
                                                 labels, 0, false, &ok);
    if (!ok)
        return;
    const auto asset = project_->sprites().asset(ids.at(labels.indexOf(selection)));
    int frame = 0;
    if (asset.frames.size() > 1) {
        QStringList frames;
        for (int i = 0; i < asset.frames.size(); ++i)
            frames << QString("Frame %1").arg(i + 1);
        const auto selected = QInputDialog::getItem(this, "Choose a frame", "Replacement artwork",
                                                    frames, 0, false, &ok);
        if (!ok)
            return;
        frame = frames.indexOf(selected);
    }
    replaceArtwork(key, asset.composite(frame));
}
void AttackEffectEditor::copyFromAttack(int id) {
    if (!AttackCatalogModel(*project_).accepts(id, AttackCatalogModel::EffectDonors) ||
        !canAssignAttackEffect(*project_, attack_))
        throw Error("Choose existing attacks or resolved spells to copy an effect");
    const auto &source = project_->attacks()->entry(id);
    auto visual = source.visual;
    if (!visual.frames && visual.nativeEffect < 0) {
        if (u8(source.data, 0) < 2)
            throw Error("Choose an attack with a visual effect");
        visual.nativeEffect = EffectPlayer::retailEffect(source.animation);
    }
    if (visual.frames)
        visual.frames->id = SpriteLibrary::newId();
    record(visual);
}
void AttackEffectEditor::chooseAttack() {
    QDialog dialog(this);
    dialog.setWindowTitle("Copy an attack's edited effect");
    dialog.resize(460, 560);
    auto layout = new QVBoxLayout(&dialog);
    note("Copies the effect and its edits into this attack. Later edits to either copy stay "
         "independent.",
         layout);
    auto search = new QLineEdit;
    search->setPlaceholderText("Search attacks or IDs…");
    layout->addWidget(search);
    auto list = new QListWidget;
    layout->addWidget(list, 1);
    const auto &attacks = *project_->attacks();

    for (int id : AttackCatalogModel(*project_).ids(AttackCatalogModel::EffectDonors)) {
        if (id == attack_)
            continue;
        const auto &a = attacks.entry(id);
        auto item = new QListWidgetItem(QString("%1 · ID %2%3")
                                            .arg(AttackData::displayName(a))
                                            .arg(id)
                                            .arg(a.visual.modified() ? " · edited effect" : ""));
        item->setData(Qt::UserRole, id);
        list->addItem(item);
    }
    if (list->count())
        list->setCurrentRow(0);
    connect(search, &QLineEdit::textChanged, &dialog, [list](const QString &query) {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setHidden(!list->item(i)->text().contains(query, Qt::CaseInsensitive));
    });
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setEnabled(list->count() > 0);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(list, &QListWidget::itemDoubleClicked, &dialog, &QDialog::accept);
    if (dialog.exec() == QDialog::Accepted && list->currentItem())
        copyFromAttack(list->currentItem()->data(Qt::UserRole).toInt());
}
void AttackEffectEditor::importLibrary(const QString &id) {
    record(replaceVisualSource(visual_, project_->sprites().asset(id)));
}
void AttackEffectEditor::importFiles(const QStringList &paths) {
    record(replaceVisualSource(visual_, importAnimationFiles(paths)));
}

void AttackEffectEditor::chooseColor(QColor initial, std::function<void(QColor)> apply) {
    auto picker = new QColorDialog(initial, this);
    picker->setOption(QColorDialog::DontUseNativeDialog);
    showTool(picker, [picker, apply] { apply(picker->currentColor()); });
}
void AttackEffectEditor::resizeFrames() {
    if (!visual_.frames)
        return;
    auto dialog = new QDialog(this);
    dialog->setWindowTitle("Resize all effect frames");
    auto form = new QFormLayout(dialog);
    auto w = spin("effectResizeWidth", 1, 256), h = spin("effectResizeHeight", 1, 256);
    w->setValue(visual_.frames->size.width());
    h->setValue(visual_.frames->size.height());
    form->addRow("Width", w);
    form->addRow("Height", h);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);

    showTool(dialog, [this, w, h] {
        auto v = visual_;
        v.frames = v.frames->resized({w->value(), h->value()}, true);
        record(v);
    });
}
void AttackEffectEditor::paintFrame() {
    if (!visual_.frames || frames_->currentRow() < 0)
        return;
    const int row = frames_->currentRow();
    auto image = visual_.frames->composite(row);
    auto asset = std::make_shared<SpriteAsset>(SpriteAsset::fromImage("Effect frame", image));
    auto dialog = new QDialog(this);
    dialog->setWindowTitle("Paint effect frame");
    dialog->setObjectName("attackEffectFramePaint");
    dialog->resize(780, 650);
    auto layout = new QVBoxLayout(dialog);
    auto tools = new QHBoxLayout;
    layout->addLayout(tools);
    auto tool = new QComboBox;
    tool->addItems({"Pencil", "Eraser", "Fill", "Pick color"});
    tools->addWidget(tool);
    auto color = new QPushButton("Color…");
    tools->addWidget(color);
    auto zoom = spin("effectPaintZoom", 1, 24);
    zoom->setValue(4);
    tools->addWidget(zoom);
    tools->addStretch();
    auto canvas = new SpriteCanvas;
    canvas->setAsset(asset.get(), 0, 0);
    canvas->setZoom(4);
    auto scroll = new QScrollArea;
    scroll->setWidget(canvas);
    scroll->setAlignment(Qt::AlignCenter);
    layout->addWidget(scroll, 1);
    auto setInk = [canvas, color](QColor ink) {
        canvas->setColor(ink);
        color->setText(ink.name());
    };
    setInk(Qt::white);
    connect(tool, &QComboBox::currentIndexChanged, canvas,
            [canvas](int i) { canvas->setTool(SpriteCanvas::Tool(i)); });
    connect(zoom, &QSpinBox::valueChanged, canvas, &SpriteCanvas::setZoom);

    connect(color, &QPushButton::clicked, dialog,
            [this, color, setInk] { chooseColor(QColor(color->text()), setInk); });
    connect(canvas, &SpriteCanvas::colorPicked, dialog, setInk);
    connect(canvas, &SpriteCanvas::committed, dialog,
            [canvas, asset](const QImage &pixels, QPoint) {
                asset->frames[0].layers[0].image = pixels;
                canvas->setAsset(asset.get(), 0, 0);
            });
    note("This paints a flattened copy of the selected frame. Other frames and library artwork are "
         "unchanged.",
         layout);
    new RecoveryDraft(dialog, "Unconfirmed effect frame painting", [this, asset, row] {
        auto v = visual_;
        v.frames->frames[row].layers = asset->frames[0].layers;
        auto data = *project_->attacks();
        auto attack = data.entry(attack_);
        attack.visual = v;
        data.set(attack_, attack);
        return QJsonObject{{"attacks", data.json()}};
    });
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);

    showTool(dialog, [this, row, asset] {
        auto v = visual_;
        v.frames->frames[row].layers = asset->frames[0].layers;
        record(v);
    });
}
} // namespace lordly
