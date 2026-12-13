#include "app/effect_piece_list.h"
#include <QPainter>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
namespace lordly {
namespace {
enum Role { PieceId = Qt::UserRole, Start, Duration, Name, Speed };
class PieceTimeline : public QStyledItemDelegate {
    QListWidget *list_;

  public:
    explicit PieceTimeline(QListWidget *list) : QStyledItemDelegate(list), list_(list) {}
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
        return {200, 76};
    }
    void paint(QPainter *p, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        auto text = option;
        text.rect.adjust(0, 0, 0, -19);
        QStyledItemDelegate::paint(p, text, index);
        const QRect track = option.rect.adjusted(8, option.rect.height() - 16, -8, -5);
        const int duration = std::max(1, list_->property("duration").toInt());
        const auto scale = double(track.width()) / duration;
        p->save();
        p->fillRect(track, QColor("#d4c6a7"));
        p->fillRect(QRectF(track.left() + index.data(Start).toInt() * scale, track.top(),
                           index.data(Duration).toInt() * scale, track.height()),
                    QColor("#aa6a2c"));
        const int x = track.left() + qRound(list_->property("tick").toInt() * scale);
        p->setPen(QColor("#332313"));
        p->drawLine(x, track.top() - 2, x, track.bottom() + 2);
        p->restore();
    }
};

} // namespace
EffectPieceList::EffectPieceList() {
    setObjectName("compositionPieces");
    setWordWrap(true);
    setItemDelegate(new PieceTimeline(this));
}
QString EffectPieceList::selectedId() const {
    return currentItem() ? currentItem()->data(PieceId).toString() : QString();
}
int EffectPieceList::selectedIndex(const EffectComposition &model) const {
    const auto id = selectedId();
    for (int i = 0; i < model.pieces.size(); ++i)
        if (model.pieces[i].id == id)
            return i;
    return -1;
}
void EffectPieceList::selectId(const QString &id) {
    for (int i = 0; i < count(); ++i)
        if (item(i)->data(PieceId).toString() == id) {
            setCurrentRow(i);
            return;
        }
    if (count())
        setCurrentRow(0);
}
void EffectPieceList::sync(const EffectComposition &model) {
    const QSignalBlocker block(this);
    const auto selected = selectedId();
    setProperty("duration", model.duration);
    int row = 0;
    for (auto it = model.pieces.crbegin(); it != model.pieces.crend(); ++it, ++row) {
        const auto &p = *it;
        int old = row;
        while (old < count() && item(old)->data(PieceId).toString() != p.id)
            ++old;
        if (old == count()) {
            auto entry = new QListWidgetItem;
            entry->setData(PieceId, p.id);
            insertItem(row, entry);
        } else if (old != row)
            insertItem(row, takeItem(old));
        auto entry = item(row);
        if (entry->data(Name).toString() == p.name && entry->data(Start).toInt() == p.start &&
            entry->data(Duration).toInt() == p.duration &&
            entry->data(Speed).toInt() == p.speedPercent)
            continue;
        entry->setData(Name, p.name);
        entry->setData(Speed, p.speedPercent);
        entry->setText(QString("%1\n%2 to %3 s")
                           .arg(p.name)
                           .arg(p.start / 30.0, 0, 'f', 2)
                           .arg((p.start + p.duration) / 30.0, 0, 'f', 2));
        entry->setData(Start, p.start);
        entry->setData(Duration, p.duration);
        entry->setToolTip(QString("Start %1 · %2 ticks · artwork %3%")
                              .arg(p.start)
                              .arg(p.duration)
                              .arg(p.speedPercent));
    }
    while (count() > row)
        delete takeItem(row);
    selectId(selected);
}
} // namespace lordly
