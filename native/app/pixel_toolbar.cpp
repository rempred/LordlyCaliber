#include "app/pixel_toolbar.h"
#include "app/content_refresh.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QUndoStack>
#include <QVBoxLayout>

namespace lordly {

PixelToolbar::PixelToolbar(SpriteCanvas *canvas, const QString &toolComboName, int initialZoom,
                           int maxZoom, const QString &zoomSpinName, QWidget *parent)
    : QWidget(parent), canvas_(canvas) {
    auto outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(4);

    leading_ = new QHBoxLayout;
    leading_->setContentsMargins(0, 0, 0, 0);
    leading_->setSpacing(4);
    outer->addLayout(leading_);

    pills_ = new QButtonGroup(this);
    pills_->setExclusive(true);
    const struct ToolDef {
        const char *pill;
        const char *combo;
        SpriteCanvas::Tool value;
    } defs[] = {
        {"Pencil", "Pencil", SpriteCanvas::Tool::Pencil},
        {"Erase", "Eraser", SpriteCanvas::Tool::Eraser},
        {"Fill", "Fill", SpriteCanvas::Tool::Fill},
        {"Pick", "Eyedropper", SpriteCanvas::Tool::Pick},
        {"Select", "Select", SpriteCanvas::Tool::Select},
        {"Move", "Move", SpriteCanvas::Tool::Move},
    };

    tool_ = new QComboBox;
    if (!toolComboName.isEmpty())
        tool_->setObjectName(toolComboName);
    for (int i = 0; i < 6; ++i) {
        tool_->addItem(defs[i].combo, int(defs[i].value));
        if (i < 4) { // 1-click quick pills for Pencil, Erase, Fill, Pick alongside the full Tool selector
            auto btn = new QPushButton(defs[i].pill);
            btn->setCheckable(true);
            btn->setProperty("segment", true);
            if (i == 0) btn->setChecked(true);
            pills_->addButton(btn, i);
            outer->addWidget(btn);
        }
    }
    tool_->setMinimumContentsLength(8);
    tool_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    outer->addWidget(tool_);

    connect(pills_, &QButtonGroup::idClicked, this, [this](int index) {
        if (tool_->currentIndex() != index)
            tool_->setCurrentIndex(index);
    });
    connect(tool_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (auto btn = pills_->button(index)) {
            const QSignalBlocker block(pills_);
            btn->setChecked(true);
        }
        if (canvas_ && index >= 0)
            canvas_->setTool(SpriteCanvas::Tool(tool_->itemData(index).toInt()));
    });

    brush_ = new QSpinBox;
    brush_->setObjectName(toolComboName + "Brush");
    brush_->setRange(1, 16);
    brush_->setValue(1);
    brush_->setPrefix("Brush ");
    outer->addWidget(brush_);

    zoom_ = new QSpinBox;
    if (!zoomSpinName.isEmpty())
        zoom_->setObjectName(zoomSpinName);
    zoom_->setRange(1, maxZoom);
    zoom_->setValue(initialZoom);
    zoom_->setPrefix("Zoom ");
    zoom_->setSuffix("×");
    outer->addWidget(zoom_);

    grid_ = new QCheckBox("Grid");
    grid_->setChecked(true);
    outer->addWidget(grid_);

    auto clear = new QPushButton("Deselect");
    outer->addWidget(clear);
    outer->addStretch(1);

    if (canvas_) {
        canvas_->setZoom(initialZoom);
        canvas_->setGrid(true);
        connect(brush_, &QSpinBox::valueChanged, canvas_, &SpriteCanvas::setBrush);
        connect(zoom_, &QSpinBox::valueChanged, canvas_, &SpriteCanvas::setZoom);
        connect(grid_, &QCheckBox::toggled, canvas_, &SpriteCanvas::setGrid);
        connect(clear, &QPushButton::clicked, canvas_, &SpriteCanvas::clearSelection);
    }
}

ProjectLibraryDrawer::ProjectLibraryDrawer(Project *project, QUndoStack *undo,
                                           std::function<void()> saveCurrent,
                                           std::function<void(const QImage &)> applyImage,
                                           QWidget *parent)
    : QWidget(parent), project_(project), saveCurrent_(std::move(saveCurrent)),
      applyImage_(std::move(applyImage)) {
    setObjectName("projectLibraryDrawer");
    setMinimumWidth(215);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(new QLabel("<b>Project Library</b>"));

    auto saveBtn = new QPushButton("+ Save current to Library");
    saveBtn->setObjectName("libraryDrawerSave");
    layout->addWidget(saveBtn);
    connect(saveBtn, &QPushButton::clicked, this, [this] {
        if (saveCurrent_) saveCurrent_();
    });

    search_ = new QLineEdit;
    search_->setObjectName("libraryDrawerSearch");
    search_->setPlaceholderText("Filter library sprites…");
    search_->setClearButtonEnabled(true);
    layout->addWidget(search_);

    assets_ = new QListWidget;
    assets_->setObjectName("libraryDrawerList");
    assets_->setIconSize({36, 36});
    layout->addWidget(assets_, 1);

    auto bottom = new QHBoxLayout;
    frame_ = new QSpinBox;
    frame_->setObjectName("libraryDrawerFrame");
    frame_->setMinimum(1);
    frame_->setPrefix("Frame ");
    bottom->addWidget(frame_);
    apply_ = new QPushButton("Apply to canvas…");
    apply_->setObjectName("libraryDrawerApply");
    bottom->addWidget(apply_, 1);
    layout->addLayout(bottom);

    connect(search_, &QLineEdit::textChanged, this, [this] {
        for (int i = 0; i < assets_->count(); ++i)
            assets_->item(i)->setHidden(
                !assets_->item(i)->text().contains(search_->text(), Qt::CaseInsensitive));
    });
    connect(assets_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0 || !assets_->item(row)) {
            frame_->setMaximum(1);
            apply_->setEnabled(false);
            return;
        }
        try {
            const auto id = assets_->item(row)->data(Qt::UserRole).toString();
            frame_->setMaximum(std::max(1, int(project_->sprites().asset(id).frames.size())));
            apply_->setEnabled(true);
        } catch (...) {
            apply_->setEnabled(false);
        }
    });
    connect(apply_, &QPushButton::clicked, this, [this] {
        if (!applyImage_ || !assets_->currentItem()) return;
        try {
            const auto id = assets_->currentItem()->data(Qt::UserRole).toString();
            applyImage_(project_->sprites().asset(id).composite(frame_->value() - 1));
        } catch (...) {
        }
    });
    if (undo)
        watchContentChanges(undo, this, [this] { refresh(); });
    refresh();
}

void ProjectLibraryDrawer::refresh() {
    const QString prev =
        assets_->currentItem() ? assets_->currentItem()->data(Qt::UserRole).toString() : QString{};
    const QSignalBlocker block(assets_);
    assets_->clear();
    int selectedRow = -1;
    for (const auto &asset : project_->sprites().assets()) {
        QPixmap thumb(36, 36);
        thumb.fill(QColor("#292e36"));
        if (!asset.frames.isEmpty()) {
            QPainter p(&thumb);
            auto img = asset.composite(0).scaled(34, 34, Qt::KeepAspectRatio, Qt::FastTransformation);
            p.drawImage(QPoint((36 - img.width()) / 2, (36 - img.height()) / 2), img);
        }
        auto item = new QListWidgetItem(
            QIcon(thumb),
            QString("%1 (%2f)").arg(asset.name).arg(asset.frames.size()), assets_);
        item->setData(Qt::UserRole, asset.id);
        item->setHidden(!item->text().contains(search_->text(), Qt::CaseInsensitive));
        if (asset.id == prev)
            selectedRow = assets_->count() - 1;
    }
    if (assets_->count() > 0) {
        assets_->setCurrentRow(selectedRow >= 0 ? selectedRow : 0);
        const auto id = assets_->currentItem()->data(Qt::UserRole).toString();
        frame_->setMaximum(std::max(1, int(project_->sprites().asset(id).frames.size())));
        apply_->setEnabled(true);
    } else {
        frame_->setMaximum(1);
        apply_->setEnabled(false);
    }
}

} // namespace lordly
