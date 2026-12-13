#pragma once
#include "engine/effect_composition.h"
#include <QWidget>
#include <functional>
namespace lordly {
class EffectCanvas final : public QWidget {
    Q_OBJECT
  public:
    EffectCanvas();
    EffectComposition model;
    int selected = -1, tick = 0;
    bool end = false, playing = false, showOtherPieces = true;
    std::function<void()> startDrag;
    std::function<void(QPoint, QPoint)> draggingEndpoints;
    std::function<void(QPoint)> moved;

    struct Marker {
        QPoint point;
        QString label;
        QStringList details;
        bool selected = false;
    };
    QVector<Marker> markers() const;

  protected:
    bool event(QEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;

  private:
    QRectF scene() const;
    void drawGhostPiece(QPainter &, const EffectPiece &, bool) const;
    void drag(QPointF, Qt::KeyboardModifiers);
    bool dragging_ = false;
    bool moveBoth_ = false;
};
} // namespace lordly
