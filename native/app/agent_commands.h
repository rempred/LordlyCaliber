#pragma once
#include "app/agent_registry.h"
#include "app/agent_schema.h"
#include "engine/project.h"

namespace lordly {
QStringList agentCommandInputs(const QJsonObject &command);
QJsonArray runAgentCommands(Project &project, const QJsonArray &commands, const QString &library,
                            const QString &tools, bool &edited, bool independentReads = false,
                            const QStringList &protectedPaths = {}, bool allowProjectEdits = true);
QJsonObject agentCapabilities();
QString agentOnboarding();
QJsonObject agentCapabilityReport();
bool agentOperationIsReadOnly(const QString &operation);

namespace agent_handlers {
AgentHandler capabilities;
AgentHandler schema;
AgentHandler search;
AgentHandler xrefs;
AgentHandler routine;
AgentHandler extension;
AgentHandler checkPatch;
AgentHandler edits;
AgentHandler lookup;
AgentHandler symbol;
AgentHandler mission;
AgentHandler region;
AgentHandler domainsList;
AgentHandler references;
AgentHandler assignments;
AgentHandler loop;
AgentHandler weaponLayers;
AgentHandler projectDomain;
AgentHandler choicesCatalog;
AgentHandler texts;
AgentHandler create;
AgentHandler image;
AgentHandler table;
AgentHandler manifest;
AgentHandler applyManifest;
AgentHandler changes;
AgentHandler sources;
AgentHandler owners;
AgentHandler assembly;
AgentHandler assets;
AgentHandler toolchain;
AgentHandler patches;
AgentHandler editPatch;
AgentHandler save;
AgentHandler simulate;
AgentHandler combat;
AgentHandler world;
AgentHandler story;
AgentHandler artwork;
AgentHandler romToolbox;
} // namespace agent_handlers
} // namespace lordly
