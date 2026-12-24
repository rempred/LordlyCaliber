#pragma once
#include "app/view_drop.h"
#include "engine/encounters.h"
#include <QApplication>
#include <QDrag>
#include <QDragEnterEvent>
#include <QHeaderView>
#include <QListWidget>
#include <QMimeData>
#include <QPainter>
#include <QTableWidget>
#include <functional>
namespace lordly {
inline constexpr auto poolMime = "application/x-lordly-encounter-pool";
inline QMimeData *poolDragData(int pool, int row) {
    auto data = new QMimeData;
    data->setData(poolMime, QByteArray::number(pool) + ":" + QByteArray::number(row));
    return data;
}
inline void dragPool(QWidget *source, int pool, int row, const QString &label) {
    auto drag = new QDrag(source);
    drag->setMimeData(poolDragData(pool, row));
    const auto bounds = source->fontMetrics().boundingRect(QRect(0, 0, 240, 300), Qt::TextWordWrap, label);
    QPixmap image(256, qMax(40, bounds.height() + 16)); image.fill(QColor("#efe2c4"));
    QPainter painter(&image); painter.setFont(source->font());
    painter.setPen(QColor("#3b2d18"));
    painter.drawRect(image.rect().adjusted(0, 0, -1, -1));
    painter.drawText(image.rect().adjusted(8, 8, -8, -8), Qt::AlignLeft | Qt::TextWordWrap, label); painter.end();
    drag->setPixmap(image); drag->setHotSpot(QPoint(16, 16));
    drag->exec(Qt::MoveAction | Qt::CopyAction, row < 0 ? Qt::CopyAction : Qt::MoveAction);
}
class PoolTiles : public QListWidget {
  public:
    PoolTiles() { setDragEnabled(true); }
  protected:
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override {
        if (items.size() != 1)
            return nullptr;
        return poolDragData(items.front()->data(Qt::UserRole).toInt(), -1);
    }
    void startDrag(Qt::DropActions) override {
        if (currentItem()) dragPool(this, currentItem()->data(Qt::UserRole).toInt(), -1, currentItem()->text());
    }
};
class TerrainAssignments : public DroppableView<QTableWidget> {
  public:
    std::function<void(int, int, int)> assign;
    TerrainAssignments() : DroppableView<QTableWidget>(Encounters::terrainCount, 4) {
        setDragEnabled(true); setAcceptDrops(true); setDragDropMode(QAbstractItemView::DragDrop);
        setDropIndicatorShown(false); setSortingEnabled(false);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
    }

  protected:
    QMimeData *mimeData(const QList<QTableWidgetItem *> &items) const override {
        if (items.size() != 1 || items.front()->column() != 2)
            return nullptr;
        const auto item = items.front();
        const int pool = item->data(Qt::UserRole).toInt();
        if (!pool)
            return nullptr;
        return poolDragData(pool, item->row());
    }
    void startDrag(Qt::DropActions) override {
        auto cell = currentItem();
        if (cell && cell->column() == 2 && cell->data(Qt::UserRole).toInt())
            dragPool(this, cell->data(Qt::UserRole).toInt(), cell->row(), cell->text());
    }
    bool valid(const QMimeData *mime) const {
        return mime->hasFormat(poolMime);
    }
    void dragEnterEvent(QDragEnterEvent *event) override {
        if (valid(event->mimeData())) event->acceptProposedAction();
    }
    void dragMoveEvent(QDragMoveEvent *event) override {
        target_ = rowAt(event->position().toPoint().y());
        if (valid(event->mimeData()) && target_ >= 0) event->acceptProposedAction();
        else event->ignore();
        viewport()->update();
    }
    void dragLeaveEvent(QDragLeaveEvent *event) override { target_ = -1; viewport()->update(); event->accept(); }
    void dropEvent(QDropEvent *event) override {
        const int row = rowAt(event->position().toPoint().y());
        const auto payload = event->mimeData()->data(poolMime).split(':');
        if (valid(event->mimeData()) && row >= 0 && payload.size() == 2) {
            bool poolOk, rowOk;
            const int pool = payload[0].toInt(&poolOk), from = payload[1].toInt(&rowOk);
            if (poolOk && rowOk && assign) { assign(from, row, pool); event->acceptProposedAction(); }
        }
        target_ = -1; viewport()->update();
    }
    void paintEvent(QPaintEvent *event) override {
        QTableWidget::paintEvent(event);
        if (target_ >= 0) {
            QPainter painter(viewport()); painter.setPen(QPen(QColor("#73c9ec"), 3));
            painter.setBrush(QColor(80, 180, 210, 65));
            painter.drawRoundedRect(visualRect(model()->index(target_, 2)).adjusted(2, 2, -2, -2), 4, 4);
        }
    }
  private:
    int target_ = -1;
};
} // namespace lordly
