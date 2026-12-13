#pragma once
#include "app/agent_common.h"

namespace lordly {

const QMap<QString, QString> &agentReferenceKinds();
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

    bool supportsPage() const {
        return mode != None;
    }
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

    bool readOnly() const {
        return effects.kind == AgentEffects::ReadOnly;
    }
    bool eligibleForReadBatch(const QJsonObject &request) const;
    QJsonObject definition() const;
    void validate(const QJsonObject &request) const;
};

class AgentRegistry {
  public:
    static const AgentRegistry &instance();
    const AgentOperationSpec *find(const QString &name) const;
    const QMap<QString, AgentOperationSpec> &operations() const {
        return operations_;
    }

  private:
    AgentRegistry();
    void registerOperations();
    void insert(AgentOperationSpec spec);
    QMap<QString, AgentOperationSpec> operations_;
};

} // namespace lordly
