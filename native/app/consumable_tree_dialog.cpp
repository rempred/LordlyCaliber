#include "app/consumable_tree_dialog.h"
#include "app/consumable_tree_model.h"
#include "app/view_drop.h"
#include "engine/consumable_tree.h"
#include "engine/event_script.h"
#include <QDrag>
#include <QDragMoveEvent>
#include <QHeaderView>
#include <QMimeData>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QTreeWidget>
namespace lordly {
namespace {
// Qt's tree size hint normally measures the whole line without the column width.
// Give it the width left for text after the disclosure arrows and indentation.
class WrappedStepDelegate final : public QStyledItemDelegate {
  public:
    explicit WrappedStepDelegate(QTreeWidget *tree) : QStyledItemDelegate(tree), tree_(tree) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        auto size = QStyledItemDelegate::sizeHint(option, index);
        if (index.column() != 0)
            return size;
        int width = tree_->columnWidth(0) - 10;
        for (auto ancestor = index; ancestor.isValid(); ancestor = ancestor.parent())
            width -= tree_->indentation();
        if (width > 0) {
            const auto text = index.data().toString();
            const QRect bounds =
                option.fontMetrics.boundingRect(QRect(0, 0, width, 32767), Qt::TextWordWrap, text);
            size.setHeight(std::max(size.height(), bounds.height() + 6));
        }
        return size;
    }

  private:
    QTreeWidget *tree_;
};

// A drag carries a live index in this view. A project refresh invalidates it.
// The callback edits the model. Qt must never copy or remove the displayed row.
class EffectDragData final : public QMimeData {
  public:
    explicit EffectDragData(const QModelIndex &index) : source(index) {
        setData("application/x-lordly-consumable-effect", {});
    }
    const QPersistentModelIndex source;
};

class EffectTreeView final : public DroppableView<QTreeWidget> {
  public:
    EffectTreeView(const ConsumableTreeModel &tree, MoveConsumableEffect moved)
        : tree_(tree), move_(std::move(moved)) {
        setDragDropMode(QAbstractItemView::DragDrop);
        setDefaultDropAction(Qt::MoveAction);
        setDropIndicatorShown(false);
        setAutoExpandDelay(500);
        setToolTip("Click any step to edit it below, or drag an effect onto THEN or ELSE to move it.");
    }

  protected:
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override {
        if (items.size() != 1)
            return nullptr;
        if (!tree_.isEffect(identity(items.first())))
            return nullptr;
        return new EffectDragData(indexFromItem(items.first()));
    }
    void startDrag(Qt::DropActions) override {
        const auto rows = selectedItems();
        auto mime = mimeData(rows);
        if (!mime)
            return;
        auto drag = new QDrag(this);
        drag->setMimeData(mime);
        const auto row = rows.first();
        auto rect = visualItemRect(row);
        rect.setWidth(qMin(rect.width(), fontMetrics().horizontalAdvance(row->text(0)) + 12));
        drag->setPixmap(viewport()->grab(rect));
        drag->exec(Qt::MoveAction);
    }
    void dragEnterEvent(QDragEnterEvent *event) override {
        if (sourceItem(event) && (event->possibleActions() & Qt::MoveAction)) {
            setState(DraggingState);
            event->setDropAction(Qt::MoveAction);
            event->accept();
        } else {
            event->ignore();
        }
    }
    void dragMoveEvent(QDragMoveEvent *event) override {
        QTreeWidget::dragMoveEvent(event); // Keep the view's scrolling and auto-expand.
        auto target = dropTarget(event);
        highlight_ = indexFromItem(target);
        viewport()->update();
        if (target) {
            event->setDropAction(Qt::MoveAction);
            event->accept();
        } else {
            event->ignore();
        }
    }
    void dragLeaveEvent(QDragLeaveEvent *event) override {
        highlight_ = QModelIndex{};
        viewport()->update();
        QTreeWidget::dragLeaveEvent(event);
    }
    void dropEvent(QDropEvent *event) override {
        auto target = dropTarget(event);
        highlight_ = QModelIndex{};
        stopAutoScroll();
        setState(NoState);
        viewport()->update();
        if (target && move_(identity(sourceItem(event)), identity(target))) {
            event->setDropAction(Qt::MoveAction);
            event->accept();
        } else {
            event->ignore();
        }
    }
    void paintEvent(QPaintEvent *event) override {
        QTreeWidget::paintEvent(event);
        if (!highlight_.isValid())
            return;
        auto *item = itemFromIndex(highlight_);
        if (!item)
            return;
        QPainter painter(viewport());
        painter.setPen(QPen(palette().highlight().color(), 2));
        painter.drawRect(visualItemRect(item).adjusted(1, 1, -1, -1));
    }

  private:
    QTreeWidgetItem *sourceItem(const QDropEvent *event) const {
        const auto mime = dynamic_cast<const EffectDragData *>(event->mimeData());
        return mime && mime->source.model() == model() ? itemFromIndex(mime->source) : nullptr;
    }
    static int identity(const QTreeWidgetItem *item) {
        return item->data(0, ConsumableIdentityRole).toInt();
    }
    QTreeWidgetItem *dropTarget(const QDropEvent *event) const {
        auto source = sourceItem(event);
        auto target = itemAt(event->position().toPoint());
        if (!source || !target || !(event->possibleActions() & Qt::MoveAction))
            return nullptr;
        return tree_.destinations(identity(source)).contains(identity(target)) ? target : nullptr;
    }
    const ConsumableTreeModel &tree_;
    MoveConsumableEffect move_;
    QPersistentModelIndex highlight_;
};
} // namespace

QTreeWidget *createConsumableTreeView(const ConsumableTreeModel &model, MoveConsumableEffect moved) {
    auto tree = new EffectTreeView(model, std::move(moved));
    tree->setWordWrap(true);
    tree->setTextElideMode(Qt::ElideNone);
    tree->setItemDelegate(new WrappedStepDelegate(tree));
    QObject::connect(tree->header(), &QHeaderView::sectionResized, tree,
                     &QTreeWidget::doItemsLayout, Qt::QueuedConnection);
    return tree;
}

QString consumableStepLabel(const Project &project, const QJsonObject &node) {
    const auto type = node["type"].toString();
    auto flagLabel = [&](int id) {
        if (project.sceneEvents())
            return project.sceneEvents()->flagName(id);
        return EventScript::flagName(id);
    };
    if (type == "if") {
        const auto condition = node["condition"].toObject();
        const auto ct = condition["type"].toString();
        const int id = condition["value"].toInt(1);
        if (ct == "class") {
            if (id >= 0 && id < project.records(Table::Classes).size())
                return QString("IF Current class %1 %2")
                    .arg(condition["not"].toBool() ? "differs from" : "is",
                         project.record(Table::Classes, id).name.simplified());
        } else if (ct == "storyFlag") {
            const QString fname = flagLabel(id);
            return condition["not"].toBool()
                ? QString("IF NOT (%1 is ON)").arg(fname)
                : QString("IF %1 is ON").arg(fname);
        }
        return ConsumableTree::label(node);
    }
    const int low = node["minimum"].toInt(1);
    if (type == "changeClass") {
        if (low >= 0 && low < project.records(Table::Classes).size())
            return QString("Change class to %1 [%2]")
                .arg(project.record(Table::Classes, low).name.simplified())
                .arg(low);
    } else if (type == "grantItem") {
        const int qty = node["count"].toInt(1);
        if (low >= 0 && low < project.records(Table::Consumables).size())
            return QString("Grant %1x %2 [%3]")
                .arg(qty)
                .arg(project.record(Table::Consumables, low).name.simplified())
                .arg(low);
    } else if (type == "setStoryFlag") {
        const bool on = node.contains("flagValue") ? node["flagValue"].toInt(1) != 0 : true;
        return QString("%1 %2").arg(on ? "Set ON" : "Clear OFF", flagLabel(low));
    }
    return ConsumableTree::label(node);
}
} // namespace lordly
