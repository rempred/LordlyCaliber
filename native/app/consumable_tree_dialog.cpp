#include "app/consumable_tree_dialog.h"
#include "app/view_drop.h"
#include "engine/consumable_tree.h"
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
// Move the original row explicitly so Qt never copies or removes it a second time.
class EffectDragData final : public QMimeData {
  public:
    explicit EffectDragData(const QModelIndex &index) : source(index) {
        setData("application/x-lordly-consumable-effect", {});
    }
    const QPersistentModelIndex source;
};

class EffectTreeView final : public DroppableView<QTreeWidget> {
  public:
    explicit EffectTreeView(MoveConsumableEffect moved) : move_(std::move(moved)) {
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
        const auto node = items.first()->data(0, ConsumableNodeRole).toJsonObject();
        if (node.isEmpty() || node["type"] == "if")
            return nullptr;
        return new EffectDragData(indexFromItem(items.first()));
    }
    void startDrag(Qt::DropActions) override {
        const auto rows = selectedItems();
        auto data = mimeData(rows);
        if (!data)
            return;
        auto drag = new QDrag(this);
        drag->setMimeData(data);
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
        if (target && move_(sourceItem(event), target)) {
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
        const auto data = dynamic_cast<const EffectDragData *>(event->mimeData());
        return data && data->source.model() == model() ? itemFromIndex(data->source) : nullptr;
    }
    QTreeWidgetItem *dropTarget(const QDropEvent *event) const {
        auto target = itemAt(event->position().toPoint());
        if (!sourceItem(event) || !(event->possibleActions() & Qt::MoveAction) || !target ||
            !target->data(0, ConsumableBranchRole).isValid())
            return nullptr;
        if (target == topLevelItem(0)) {
            for (int i = 0; i < target->childCount(); ++i) {
                if (target->child(i)->data(0, ConsumableNodeRole).toJsonObject()["type"] == "if")
                    return nullptr;
            }
        }
        return target;
    }
    MoveConsumableEffect move_;
    QPersistentModelIndex highlight_;
};
} // namespace

QTreeWidget *createConsumableTreeView(MoveConsumableEffect moved) {
    auto tree = new EffectTreeView(std::move(moved));
    tree->setWordWrap(true);
    tree->setTextElideMode(Qt::ElideNone);
    tree->setItemDelegate(new WrappedStepDelegate(tree));
    QObject::connect(tree->header(), &QHeaderView::sectionResized, tree,
                     &QTreeWidget::doItemsLayout, Qt::QueuedConnection);
    return tree;
}

void moveConsumableRow(QTreeWidgetItem *effect, QTreeWidgetItem *branch) {
    auto parent = effect->parent();
    branch->addChild(parent->takeChild(parent->indexOfChild(effect)));
    branch->setExpanded(true);
    branch->treeWidget()->setCurrentItem(effect);
    branch->treeWidget()->scrollToItem(effect);
}

QJsonArray consumableSteps(const QTreeWidgetItem *branch) {
    QJsonArray steps;
    for (int i = 0; i < branch->childCount(); ++i) {
        auto row = branch->child(i);
        auto node = row->data(0, ConsumableNodeRole).toJsonObject();
        if (node.isEmpty())
            continue;
        if (node["type"] == "if") {
            node["then"] = consumableSteps(row->child(0));
            node["else"] = consumableSteps(row->child(1));
        }
        steps.append(node);
    }
    return steps;
}

QString consumableStepLabel(const Project &project, const QJsonObject &node) {
    const auto condition = node["condition"].toObject();
    if (node["type"] == "if" && condition["type"] == "class") {
        const int id = condition["value"].toInt(1);
        if (id >= 0 && id < project.records(Table::Classes).size())
            return QString("IF Current class %1 %2")
                .arg(condition["not"].toBool() ? "differs from" : "is",
                     project.record(Table::Classes, id).name.simplified());
    }
    return ConsumableTree::label(node);
}
} // namespace lordly
