#include "app/event_step_inspector_box.h"
#include "app/event_tree_dialog.h"
#include "app/scenario_flowchart_model.h"
#include "engine/event_authoring.h"
#include "engine/project.h"
#include <QJsonArray>

namespace lordly {
namespace {

QString conditionPlainText(const QJsonObject &c, int row, const SceneEvents *flags) {
    const auto type = c["type"].toString();
    if (type == "all")
        return "All of the nested conditions below must be true for the THEN branch to run.";
    if (type == "any")
        return "At least one of the nested conditions below must be true for the THEN branch to run.";
    if (type == "not")
        return "Inverts the nested condition below (runs THEN when the nested check is false).";
    const auto text = eventConditionSummary(c, row, flags);
    return QString("Checks whether %1. If true, runs THEN; otherwise runs ELSE.").arg(text);
}

QString actionPlainText(const QJsonObject &n, const QString &displayLabel) {
    const auto type = n["type"].toString();
    if (type == "scene")
        return "Plays the selected cutscene, then continues to the next step in this rule.";
    if (type == "flag") {
        const bool on = n["value"].toInt(1) != 0;
        return on ? "Turns this story flag ON, then continues to the next step."
                  : "Clears this story flag OFF, then continues to the next step.";
    }
    if (type == "transientFlag") {
        const bool on = n["value"].toInt(1) != 0;
        return on ? "Sets this temporary (mission-only) flag ON, then continues."
                  : "Clears this temporary (mission-only) flag OFF, then continues.";
    }
    if (type == "giveItem")
        return "Adds the chosen item to the player's army inventory, then continues.";
    if (type == "takeItem")
        return "Removes the chosen item from the player's army inventory (if owned), then continues.";
    if (type == "goth") {
        const int amount = n["amount"].toInt();
        return amount < 0 ? "Takes Goth from the player's war funds, then continues."
                          : "Adds Goth to the player's war funds, then continues.";
    }
    if (type == "days")
        return "Adjusts the campaign calendar date by the chosen number of days, then continues.";
    if (type == "chaos")
        return "Sets the army's Chaos Frame directly to this value, then continues.";
    if (type == "chaosDelta")
        return "Raises or lowers the army's Chaos Frame by this offset, then continues.";
    if (type == "recruit")
        return "Recruits the selected squad or characters into the player's army, then continues.";
    if (type == "removeCharacter")
        return "Removes the matching character from the selected roster, then continues.";
    if (type == "squadState")
        return "Changes whether the selected battlefield squad is present and friendly or hostile.";
    if (type == "townOwner")
        return "Changes who controls the selected town (player, enemy, or neutral).";
    if (type == "worldRoad")
        return n["open"].toBool(true)
                   ? "Opens this World Map road so its dots are shown and squads can travel along it."
                   : "Closes this World Map road so it cannot be traveled.";
    if (type == "worldLocationState")
        return "Updates this World Map location's visibility state (hidden, cleared, or active scenario) and optional mission marker.";
    if (type == "historyEntry")
        return "Records this chronicle entry in the campaign history log.";
    if (type == "reportSection")
        return n["include"].toBool(true) ? "Unlocks this section in Hugo's Report / Tips."
                                         : "Hides this section in Hugo's Report / Tips.";
    if (type == "sceneSubstitution")
        return "Sets a dynamic portrait, sprite, or reward-text token used by the next cutscene.";
    if (type == "choice")
        return "Plays the question cutscene and branches based on which dialogue option the player picks.";
    if (type == "program")
        return "Switches execution to the selected event row (and optionally clears a range of flags).";
    if (type == "prepareBattlefield")
        return "Loads the selected battlefield map and scenario setup.";
    if (type == "completeMission")
        return "Marks this scenario complete, opens the post-mission flow, and returns to the World Map.";
    if (type == "returnToMap")
        return "Ends this scenario and returns directly to the chosen World Map location.";
    if (type == "battleResults")
        return "Opens the post-mission save menu and returns to the chosen World Map location.";
    if (type == "initializeCampaign")
        return "Initializes a fresh campaign's starting map state, flags, and progression settings.";
    if (type == "startingArmy")
        return "Populates the player's starting army roster for a new campaign.";
    if (type == "stop")
        return "Stops running this rule and prevents later rules in this trigger from running.";
    if (type == "return")
        return "Stops running this rule and returns directly to gameplay.";
    if (type == "continue")
        return "Finishes this rule and allows the next rule in this trigger to run.";
    return displayLabel.isEmpty() ? "Runs this event step, then continues." : displayLabel + ".";
}

} // namespace

QString describeRetailStep(const StoryAction &action, const StoryCondition &predicate,
                           bool isDecision, bool isRequirement, bool isReference,
                           const QString &referenceDestination) {
    if (isReference) {
        return QString("Jumps directly to: %1 (shared with another branch in this rule).")
            .arg(referenceDestination.isEmpty() ? QString("another step") : referenceDestination);
    }
    if (isDecision || isRequirement || !predicate.operation.isEmpty()) {
        const QString check = predicate.operation.isEmpty() ? action.title : storyConditionText(predicate);
        if (isRequirement)
            return QString("Requirement: checks whether %1. If false, skips the rest of this rule.").arg(check);
        return QString("Checks whether %1. If true, runs THEN; otherwise runs ELSE.").arg(check);
    }
    const QString t = action.title;
    if (t == "Finish this event")
        return "Stops running this rule immediately and returns control to the scenario. None of the remaining steps below run.";
    if (t == "Return to gameplay")
        return "Ends this rule and returns directly to gameplay.";
    if (t == "Stay on the world map")
        return "Keeps the player on the World Map without launching a scenario.";
    if (action.scene >= 0)
        return "Plays this cutscene, then continues to the next step in this rule.";
    if (action.kind == "program")
        return "Switches execution to the selected event row (for example, launching a scenario or returning to World Map arrival routing).";
    if (t.startsWith("Update world map"))
        return "Queues a built-in World Map reveal sequence (location icons, active mission markers, and animated road dots) to play when returning to the World Map.";
    if (t.startsWith("Set Flag") || t.startsWith("Clear Flag"))
        return "Updates this story flag, then continues to the next step.";
    if (t.startsWith("Set map location"))
        return "Updates this location's visibility/state on the World Map, then continues.";
    if (t.startsWith("Clear active scenario marker") || t.startsWith("Set active scenario marker"))
        return "Changes whether this World Map location displays its selectable mission marker.";
    if (t.startsWith("Store current event row"))
        return "Saves which event row runs next (such as returning to Row 0 Story Arrival Routing after a mission).";
    if (t.startsWith("Record history"))
        return "Records this chronicle entry in the campaign history log.";
    if (t.startsWith("Start army character scan"))
        return "Starts scanning through the player's army character slots from this index (built-in game logic).";
    if (t.startsWith("Visited town is"))
        return "Checks whether the squad arrived at this specific town.";
    if (t.startsWith("Request ·"))
        return "Sends this built-in engine request to the game loop, then continues.";
    if (!action.detail.isEmpty())
        return action.detail;
    return t.isEmpty() ? "Runs this built-in game step." : t + ".";
}

AuthoredStepInfo describeAuthoredStep(const QJsonObject &tree, const QVector<int> &path,
                                      const QString &displayLabel, int row, Project *project) {
    AuthoredStepInfo info;
    if (path.isEmpty()) return info;
    const SceneEvents *flags = project && project->sceneEvents() ? &*project->sceneEvents() : nullptr;

    QJsonArray currentList = tree["nodes"].isArray() ? tree["nodes"].toArray() : tree["steps"].toArray();
    QJsonObject currentNode;
    QString branchContext;
    QVector<int> owningIfPath;
    bool inCondition = false;

    for (int depth = 0; depth < path.size(); ++depth) {
        const int idx = path[depth];
        if (!inCondition) {
            if (idx < 0 || idx >= currentList.size()) return info;
            currentNode = currentList[idx].toObject();
            const QString type = currentNode["type"].toString();
            const bool isLast = (depth == path.size() - 1);
            if (isLast) {
                info.node = currentNode;
                info.branchContext = branchContext;
                if (type == "if") {
                    info.kind = AuthoredStepInfo::DecisionIf;
                    info.boxTitle = "IF Condition";
                    info.changeLabel = "Change IF…";
                    info.ifPath = path;
                    info.editPath = path + QVector<int>{0};
                    const auto cond = currentNode["condition"].toObject();
                    if (cond["type"] == "flag") info.flagId = cond["flag"].toInt(-1);
                    info.description = conditionPlainText(cond, row, flags);
                } else {
                    info.kind = AuthoredStepInfo::Action;
                    info.boxTitle = branchContext.isEmpty() ? "Action" : branchContext + " Action";
                    info.changeLabel = branchContext.isEmpty() ? "Change Action…"
                                                               : QString("Change %1…").arg(branchContext);
                    info.editPath = path;
                    if (type == "flag") info.flagId = currentNode["flag"].toInt(-1);
                    info.description = actionPlainText(currentNode, displayLabel);
                }
                return info;
            }
            // Descend into IF or CHOICE children.
            ++depth;
            const int childSlot = path[depth];
            if (type == "if") {
                owningIfPath = path.mid(0, depth);
                if (childSlot == 0) {
                    inCondition = true;
                    currentNode = currentNode["condition"].toObject();
                    if (depth == path.size() - 1) {
                        info.kind = AuthoredStepInfo::ConditionLeaf;
                        info.node = currentNode;
                        info.branchContext = branchContext;
                        info.boxTitle = "IF Condition";
                        info.changeLabel = "Change IF…";
                        info.editPath = path;
                        info.ifPath = owningIfPath;
                        if (currentNode["type"] == "flag") info.flagId = currentNode["flag"].toInt(-1);
                        info.description = conditionPlainText(currentNode, row, flags);
                        return info;
                    }
                    continue;
                }
                const bool isThen = (childSlot == 1);
                branchContext = isThen ? "THEN" : "ELSE";
                currentList = currentNode[isThen ? "then" : "else"].toArray();
                if (depth == path.size() - 1) {
                    info.kind = AuthoredStepInfo::BranchFolder;
                    info.node = currentNode;
                    info.branchContext = branchContext;
                    info.boxTitle = branchContext + " Branch";
                    info.branchPath = path;
                    info.ifPath = owningIfPath;
                    info.childCount = currentList.size();
                    info.description =
                        isThen
                            ? QString("Steps that run when the IF condition above is TRUE (%1 step%2).")
                                  .arg(info.childCount)
                                  .arg(info.childCount == 1 ? "" : "s")
                            : QString("Steps that run when the IF condition above is FALSE (%1 step%2).")
                                  .arg(info.childCount)
                                  .arg(info.childCount == 1 ? "" : "s");
                    return info;
                }
            } else if (type == "choice") {
                const auto branches = currentNode["branches"].toArray();
                const bool isOther = (childSlot >= branches.size());
                branchContext = isOther ? "Otherwise" : "Answer";
                currentList = isOther ? currentNode["otherwise"].toArray()
                                      : branches[childSlot].toObject()["nodes"].toArray();
                if (depth == path.size() - 1) {
                    info.kind = AuthoredStepInfo::BranchFolder;
                    info.node = currentNode;
                    info.branchContext = branchContext;
                    info.boxTitle = isOther ? "Otherwise Branch" : "Answer Branch";
                    info.branchPath = path;
                    info.childCount = currentList.size();
                    info.description =
                        QString("Steps that run when the player chooses \"%1\" (%2 step%3).")
                            .arg(displayLabel)
                            .arg(info.childCount)
                            .arg(info.childCount == 1 ? "" : "s");
                    return info;
                }
            } else {
                return info;
            }
        } else {
            const QString ctype = currentNode["type"].toString();
            if (ctype == "not") {
                currentNode = currentNode["condition"].toObject();
            } else if (ctype == "all" || ctype == "any") {
                const auto conds = currentNode["conditions"].toArray();
                if (idx < 0 || idx >= conds.size()) return info;
                currentNode = conds[idx].toObject();
            } else {
                return info;
            }
            if (depth == path.size() - 1) {
                info.kind = AuthoredStepInfo::ConditionLeaf;
                info.node = currentNode;
                info.branchContext = branchContext;
                info.boxTitle = "IF Condition";
                info.changeLabel = "Change IF…";
                info.editPath = path;
                info.ifPath = owningIfPath;
                if (currentNode["type"] == "flag") info.flagId = currentNode["flag"].toInt(-1);
                info.description = conditionPlainText(currentNode, row, flags);
                return info;
            }
        }
    }
    return info;
}

} // namespace lordly
