#pragma once

namespace lordly {
class AgentRegistry;

void registerDiscoveryOperations(AgentRegistry &registry);
void registerProjectOperations(AgentRegistry &registry);
void registerRecordOperations(AgentRegistry &registry);
void registerTextOperations(AgentRegistry &registry);
void registerContentOperations(AgentRegistry &registry);
void registerArtworkOperations(AgentRegistry &registry);
void registerCombatOperations(AgentRegistry &registry);
void registerRulesOperations(AgentRegistry &registry);
void registerAnimationOperations(AgentRegistry &registry);
void registerWorldOperations(AgentRegistry &registry);
void registerMapOperations(AgentRegistry &registry);
void registerScenarioOperations(AgentRegistry &registry);
void registerBattlefieldOperations(AgentRegistry &registry);
void registerDialogueOperations(AgentRegistry &registry);
void registerSceneOperations(AgentRegistry &registry);
void registerStoryOperations(AgentRegistry &registry);
void registerCodeOperations(AgentRegistry &registry);
void registerScopeOperations(AgentRegistry &registry);
void registerPatchOperations(AgentRegistry &registry);
void registerSaveOperations(AgentRegistry &registry);
void registerMissionOperations(AgentRegistry &registry);
void registerSimulationOperations(AgentRegistry &registry);
void registerToolboxOperations(AgentRegistry &registry);
void registerRoutineOperations(AgentRegistry &registry);
void registerSearchOperations(AgentRegistry &registry);
void registerSymbolOperations(AgentRegistry &registry);
void registerXrefOperations(AgentRegistry &registry);
} // namespace lordly
