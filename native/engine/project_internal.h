#pragma once
#include <QJsonObject>
#include <QString>

namespace lordly::project_detail {
QString classLabel(const QJsonObject &labels, int id, const QString &name);
} // namespace lordly::project_detail
