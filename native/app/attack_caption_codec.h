#pragma once
#include <QImage>
class QWidget;
namespace lordly {
class AttackData;
namespace AttackCaptionCodec {
QVector<QColor> palette();
QImage render(const QByteArray &);
QByteArray quantize(const QImage &);
void importImage(AttackData &, int id, const QImage &);
bool rename(QWidget *parent, AttackData &, int id, const QString &, bool shared);
} // namespace AttackCaptionCodec
} // namespace lordly
