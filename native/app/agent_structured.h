#pragma once
#include "engine/project.h"
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

namespace lordly {

qint64 agentInt(const QJsonValue &v, const QString &key);
int agentBoundedInt(const QJsonValue &v, const QString &key, int low, int high);
QString agentReqStr(const QJsonObject &o, const QString &key);
QJsonObject agentBinaryJson(const QByteArray &bytes);
QJsonObject agentPngJson(const QImage &image, const QString &savePath = {});
QImage agentLoadPng(const QJsonObject &o);
void agentRequireRev0(const Project &p, const QString &op);

bool tryStructuredCombatOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited);
bool tryStructuredWorldOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited);
bool tryStructuredStoryOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited);
bool tryStructuredArtworkOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited);

} // namespace lordly
