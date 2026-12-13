#pragma once
#include "app/agent_registry.h"

namespace lordly {
namespace agent_schema {
QJsonObject type(const char *name);
QJsonObject text();
QJsonObject number();
QJsonObject either(const QJsonArray &schemas);
QJsonObject intOrHex();
QJsonObject boundedIntOrHex(int minimum, int maximum);
QJsonObject object();
QJsonObject list(const QJsonObject &items = {});
QJsonObject options(const QStringList &values);
QJsonObject shape(const QJsonObject &properties, const QStringList &required = {});
QJsonObject strictShape(const QJsonObject &properties, const QStringList &required = {});
QJsonObject binary();
QJsonObject pngBinary();
QJsonObject bytePatch(bool typed);

extern const AgentEffects readOnly;
extern const AgentEffects writesProject;
extern const AgentPagination noPage;
extern const AgentPagination arrayPage;
extern const AgentPagination itemPage;
} // namespace agent_schema

QJsonObject agentSchema(const QString &operation = {});
} // namespace lordly
