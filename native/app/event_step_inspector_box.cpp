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
    if (type == "visitingLeaderReady")
        return "Checks that the contacting squad (0xFE) is present & friendly and its slot-0 leader has HP > 0 and is not Petrified. If true, runs THEN; otherwise runs ELSE.";
    if (type == "targetLeaderDefeated")
        return "Checks whether the target squad's (0xFD) slot-0 leader is empty, has 0 HP, or is Petrified. Required in Unit Defeats (Group 4) because Group 4 evaluates on every battle round.";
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
    if (type == "recruit") {
        if (n["solo"].toBool()) {
            return n["mode"].toInt(1) == 0
                       ? "Recruits this single character as a new 1-character squad, then continues."
                       : "Recruits this single character into your reserve roster, then continues.";
        }
        return n["mode"].toInt(1) == 0
                   ? "Recruits every member in the selected squad template and forms them into a new squad, then continues."
                   : "Recruits every member in the selected squad template individually into your reserve roster, then continues.";
    }
    if (type == "removeCharacter")
        return "Removes the matching character from the selected roster, then continues.";
    if (type == "squadState")
        return "Changes whether the selected battlefield squad is present and friendly or hostile.";
    if (type == "deathSubject")
        return "Writes the battle engine's scripted death subject selector (0xE4: 255 = dying squad leader, 0 = disabled, or specific identity ID) so the following cutscene takes over the death sequence cleanly.";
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
        return "Selects the scenario battlefield (writes selected & staged scenario IDs 0xE9/0xE7) and snapshots the current World Map location (opcode 0x29) so returns and story scripts remember where the player entered from.";
    if (type == "completeMission") {
        const bool next = n["nextMission"].toBool();
        const bool save = n["saveMenu"].toBool();
        return QString("Runs complete mission teardown: (1) sets this World Map location to %1, (2) %2 its active scenario marker, (3) writes the return location (0xF9 + 0x29), (4) resets the active event row to Row 0, and (5) %3.")
            .arg(next ? "Active (open for follow-up mission)" : "Cleared (Blue Flag)",
                 next ? "keeps" : "clears",
                 save ? "opens the post-mission / chapter-end Save Menu (token 27)"
                      : "returns to the World Map (token 3)");
    }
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
    if (t.startsWith("Set world return location"))
        return "Sets which World Map location the game returns to next and whether that location's arrival script should re-run on return.";
    if (t.startsWith("Set map location"))
        return "Updates this location's visibility and mission availability on the World Map, then continues.";
    if (t.startsWith("Open world road"))
        return "Unlocks this connecting road on the World Map so the army can travel along it.";
    if (t.startsWith("Close world road"))
        return "Closes this connecting road on the World Map.";
    if (t.startsWith("Clear active scenario marker") || t.startsWith("Set active scenario marker"))
        return "Changes whether this World Map location displays its selectable mission marker.";
    if (t.startsWith("Request world-map travel"))
        return "Sets a forced World Map travel destination for the next time the World Map processes movement.";
    if (t.startsWith("Remember the current world map location"))
        return "Snapshots the player's current World Map location so later events or returns know where they came from.";
    if (t.startsWith("Save world-map scroll"))
        return "Stores the World Map camera scroll coordinates (X and Y) to use when returning to the World Map.";
    if (t.startsWith("Clear world-location snapshot substitution"))
        return "Clears any temporary World Map location-snapshot override so future snapshots record the true location.";
    if (t.startsWith("Substitute world-location snapshots"))
        return "Redirects World Map location snapshots from the original location to the replacement location until cleared.";
    if (t.startsWith("Select scenario"))
        return "Selects which playable mission scenario loads next.";
    if (t.startsWith("Store current event row"))
        return "Saves which event row runs next (such as returning to Row 0 Story Arrival Routing after a mission).";
    if (t.startsWith("Record history"))
        return "Records this chronicle entry in the campaign history log.";
    if (t.startsWith("Advance the calendar") || t.startsWith("Rewind the calendar"))
        return "Moves the in-game campaign calendar forward or backward by this number of days.";
    if (t.startsWith("Give the army") || t.startsWith("Take from the army"))
        return "Adds or subtracts Goth from the player's army treasury.";
    if (t.startsWith("Raise Chaos Frame") || t.startsWith("Lower Chaos Frame") || t.startsWith("Set Chaos Frame"))
        return "Adjusts the hidden Chaos Frame meter (0 to 100), which governs story routes and endings.";
    if (t.startsWith("Recruit ") || t.startsWith("Queue recruitment") || t.startsWith("Queue opposing squad recruitment"))
        return "Adds or queues these characters/squads for recruitment into the player's army.";
    if (t.startsWith("Remove characters") || t.startsWith("Permanently remove character"))
        return "Removes matching character records from the active roster.";
    if (t.startsWith("Change story character classes"))
        return "Replaces the matching story character's identity and current class in the roster.";
    if (t.startsWith("Set reward-panel item") || t.startsWith("Select birthday reward-panel item"))
        return "Sets the item icon and name displayed on the upcoming reward popup panel.";
    if (t.startsWith("Select biography") || t.startsWith("Hide from the People board"))
        return "Updates this character's biography entry or visibility on the People report screen.";
    if (t.startsWith("Select People relationship board"))
        return "Switches which relationship layout chart is displayed on the People report screen.";
    if (t.startsWith("Initialize the first legion"))
        return "Initializes the player's first Legion movement group with default game settings.";
    if (t.startsWith("Enable the Legion-count menu") || t.startsWith("Disable the Legion-count menu"))
        return "Toggles whether the Legion-count overview is enabled in the Army organization menu.";
    if (t.startsWith("Add starting squad"))
        return "Creates one of the player's opening campaign squads based on Warren's opening questions.";
    if (t.startsWith("Set squad "))
        return "Updates this squad's saved deployment presence and friendly/hostile allegiance flags.";
    if (t.startsWith("Set scene actor "))
        return "Assigns an identity or current class to a cutscene actor slot.";
    if (t.startsWith("Set cutscene text substitution"))
        return "Sets a text substitution slot used by upcoming cutscene dialogue lines.";
    if (t.startsWith("Select scene dispatch") || t.startsWith("Set scene dispatch") || t.startsWith("Select contacted-town"))
        return "Sets the scene/event target index passed into the next cutscene or event check.";
    if (t.startsWith("Select scripted key-death") || t.startsWith("Disable the scripted key-death"))
        return "Configures which character identity triggers a scripted key-death cutscene check.";
    if (t.startsWith("Override the scripted opposing squad") || t.startsWith("Clear the scripted opposing-squad"))
        return "Temporarily overrides or clears the opposing squad template shown in an upcoming cutscene.";
    if (t.startsWith("Set owned copies") || t.startsWith("Set carried copies") || t.startsWith("Set equipped copies") || t.startsWith("Set item in "))
        return "Modifies the player's consumable or equipment inventory table directly.";
    if ((t.startsWith("Set ") || t.startsWith("Clear ")) &&
        (t.contains("Area Investigation") || t.contains("Qad boss") || t.contains("Dardunnelles") ||
         t.contains("Rhade") || t.contains("Ziggiveld") || t.contains("Gullsvinter") ||
         t.contains("Paladin challenger") || t.contains("Europea") || t.contains("Amrius") ||
         t.contains("Carth") || t.contains("Yumil squad") || t.contains("Danika") ||
         t.contains("temporary gameplay flag", Qt::CaseInsensitive)))
        return "Updates this mission's temporary stage state bit (separate from persistent story flags; resets when leaving the mission).";
    if (t.startsWith("Build-stamp query"))
        return "Checks the retail ROM build-stamp word (always zero on US retail ROMs).";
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
