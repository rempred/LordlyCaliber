#pragma once
#include "app/agent_common.h"

namespace lordly {

void validateAgentValue(const QJsonValue &value, const QJsonObject &schema, const QString &path);
void validateAgentRequest(const QJsonObject &request, const QJsonObject &schema, const QString &name);

using AgentHandler = QJsonValue(AgentExecutionContext &, const QJsonObject &);

struct AgentEffects {
    enum Kind { ReadOnly, WritesProject, WritesSave };
    enum BatchAction { None, FlushEdits, InstallBattery };
    Kind kind;
    QString outputField;
    bool (*additionalOutput)(const QJsonObject &) = nullptr;
    BatchAction batchAction = None;

    bool fileOutputPredicate(const QJsonObject &request) const;
};

struct AgentPagination {
    enum Mode { None, Slice, Window, RomMap };
    Mode mode;
    QString collection;

    bool supportsPage() const;
    QJsonObject apply(const QJsonObject &command, const QJsonValue &value) const;
};

struct AgentOperationSpec {
    QString name;
    QString description;
    AgentEffects effects;
    AgentPagination pagination;
    AgentHandler *handler;
    QJsonObject requestSchema;
    QJsonObject responseSchema;
    QJsonObject unpagedResponse;
    QJsonObject example;
    QJsonValue notes;

    bool readOnly() const;
    bool eligibleForReadBatch(const QJsonObject &request) const;
    QJsonObject definition() const;
    void validate(const QJsonObject &request) const;
};

class AgentRegistry {
  public:
    static const AgentRegistry &instance();
    const AgentOperationSpec *find(const QString &name) const;
    const QMap<QString, AgentOperationSpec> &operations() const;

    void add(const QString &op, AgentHandler *handler, AgentEffects effects,
             AgentPagination pagination, const QString &description, QJsonObject properties,
             const QStringList &required, const QJsonObject &response, QJsonObject example,
             const QString &notes = {}, const QJsonObject &constraints = {});
    void insert(AgentOperationSpec spec);

  private:
    AgentRegistry();
    void registerOperations();
    QMap<QString, AgentOperationSpec> operations_;
};

} // namespace lordly
