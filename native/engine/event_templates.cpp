#include "engine/event_templates.h"
#include <QJsonValue>
#include <algorithm>
#include <functional>

namespace lordly {
namespace {

QJsonObject remapCondition(QJsonObject cond, int dstCompletionFlag, int srcCompletionFlag) {
    const QString type = cond["type"].toString();
    if (type == "all" || type == "any") {
        QJsonArray kids = cond["conditions"].toArray();
        for (int i = 0; i < kids.size(); ++i)
            if (kids[i].isObject())
                kids[i] = remapCondition(kids[i].toObject(), dstCompletionFlag, srcCompletionFlag);
        cond["conditions"] = kids;
    } else if (type == "not" && cond["condition"].isObject()) {
        cond["condition"] = remapCondition(cond["condition"].toObject(), dstCompletionFlag, srcCompletionFlag);
    } else if (type == "flag" && srcCompletionFlag >= 0 && dstCompletionFlag >= 0 &&
               srcCompletionFlag != dstCompletionFlag && cond["flag"].toInt(-1) == srcCompletionFlag) {
        cond["flag"] = dstCompletionFlag;
    }
    return cond;
}

QJsonArray remapNodes(QJsonArray nodes, int dstBattlefield, int dstLocation,
                      int dstCompletionFlag, int srcCompletionFlag) {
    for (int i = 0; i < nodes.size(); ++i) {
        if (!nodes[i].isObject())
            continue;
        QJsonObject n = nodes[i].toObject();
        const QString type = n["type"].toString();
        if (type == "prepareBattlefield" && dstBattlefield > 0) {
            n["battlefield"] = dstBattlefield;
        } else if (type == "completeMission" && dstLocation > 0) {
            n["location"] = dstLocation;
        } else if ((type == "returnToMap" || type == "battleResults") && dstLocation > 0) {
            n["type"] = "completeMission";
            n["location"] = dstLocation;
        } else if (type == "flag" && srcCompletionFlag >= 0 && dstCompletionFlag >= 0 &&
                   srcCompletionFlag != dstCompletionFlag && n["flag"].toInt(-1) == srcCompletionFlag) {
            n["flag"] = dstCompletionFlag;
        } else if (type == "if") {
            if (n["condition"].isObject())
                n["condition"] = remapCondition(n["condition"].toObject(), dstCompletionFlag, srcCompletionFlag);
            if (n["then"].isArray())
                n["then"] = remapNodes(n["then"].toArray(), dstBattlefield, dstLocation,
                                       dstCompletionFlag, srcCompletionFlag);
            if (n["else"].isArray())
                n["else"] = remapNodes(n["else"].toArray(), dstBattlefield, dstLocation,
                                       dstCompletionFlag, srcCompletionFlag);
        } else if (type == "choice") {
            if (n["branches"].isArray()) {
                QJsonArray branches = n["branches"].toArray();
                for (int b = 0; b < branches.size(); ++b) {
                    if (!branches[b].isObject())
                        continue;
                    QJsonObject br = branches[b].toObject();
                    if (br["nodes"].isArray())
                        br["nodes"] = remapNodes(br["nodes"].toArray(), dstBattlefield, dstLocation,
                                                 dstCompletionFlag, srcCompletionFlag);
                    branches[b] = br;
                }
                n["branches"] = branches;
            }
            if (n["otherwise"].isArray()) {
                n["otherwise"] = remapNodes(n["otherwise"].toArray(), dstBattlefield, dstLocation,
                                            dstCompletionFlag, srcCompletionFlag);
            }
        }
        nodes[i] = n;
    }
    return nodes;
}

} // namespace

QVector<EventTemplateMeta> standardEventTemplates() {
    return {
        {"opening-battle", "Opening: Standard Battle Start", "Opening", 0,
         "Loads the scenario battlefield, remembers the World Map location (0x29), plays the Start-skippable title banner (Scene 1078), and starts the mission."},
        {"opening-cutscene", "Opening: Cutscene + Battle Start", "Opening", 0,
         "Loads the battlefield, remembers the World Map location (0x29), plays the Start-skippable title banner and custom opening cutscene, then starts the mission."},
        {"town-visit-repeatable", "Town Visit: Repeatable Conversation", "Town & Liberation", 2,
         "Plays a town conversation cutscene every time the player enters the stronghold, then returns to gameplay (matches standard retail townspeople)."},
        {"town-visit-cutscene", "Town Visit: One-Time Cutscene", "Town & Liberation", 2,
         "When visiting a town for the first time (guard flag OFF), plays a cutscene, sets the flag ON, and returns to gameplay."},
        {"town-gift", "Town Visit: Item & Goth Gift", "Town & Liberation", 2,
         "One-time town gift (Consumable or Equipment): plays a cutscene, awards the chosen item and Goth, marks the visit flag ON, and returns to gameplay."},
        {"town-recruit", "Town Liberation: Character Recruit", "Town & Liberation", 1,
         "One-time recruitment on town liberation: checks that the visiting squad leader is alive and unpetrified, plays a cutscene, recruits a template character, sets the flag ON, and returns to gameplay."},
        {"town-recruit-choice", "Town Liberation: Accept / Refuse Choice Recruit", "Town & Liberation", 1,
         "Retail-style liberation recruitment with a dialogue choice: checks visiting leader readiness, branches on Accept (recruit) vs Refuse (alternate cutscene), sets the visit flag ON, and returns to gameplay."},
        {"encounter-dialogue", "Boss Encounter: One-Time Dialogue", "Encounters", 3,
         "When encountering a target squad for the first time with an active, unpetrified player squad leader, plays a dialogue cutscene, sets the flag ON, and resumes battle."},
        {"defeat-reaction", "Unit Defeat: Dialogue Reaction", "Unit Defeats", 4,
         "When the target squad's leader is defeated or petrified, sets the scripted death subject (0xE4 = 255), plays the defeat cutscene, marks the flag ON, and returns to gameplay."},
        {"victory-standard", "Victory: Standard Mission Completion (Blue Flag)", "Scenario Victory", 5,
         "Sets the scenario completion flag ON and runs Complete Mission (Blue Flag, clears active marker, resets Row 0, and returns to World Map or optional Save Menu)."},
        {"victory-cutscene", "Victory: Cutscene + Mission Completion", "Scenario Victory", 5,
         "Plays a victory cutscene, sets the scenario completion flag ON, and runs Complete Mission (Blue Flag, World Map return or optional Save Menu)."},
        {"victory-followup", "Victory: Multi-Stage Follow-Up on Same Location", "Scenario Victory", 5,
         "Plays a victory cutscene, sets the completion flag ON, and keeps the World Map location battle-ready (nextMission = true) for a second scenario on the same spot."},
        {"victory-chaos-branch", "Victory: Chaos Frame Branching Cutscene + Completion", "Scenario Victory", 5,
         "Checks Chaos Frame >= threshold to play a High-Chaos or Low-Chaos victory cutscene, then marks the scenario complete and returns to the World Map."},
        {"victory-chapter-save", "Victory: Chapter Finale + Save Menu", "Scenario Victory", 5,
         "Plays a chapter-finale cutscene, sets the scenario completion flag ON, marks the location Blue Flag, resets Row 0, and opens the post-mission Save Menu (token 27)."},
    };
}

QString uniqueEventRuleId(const QString &base, const QSet<QString> &existingIds) {
    QString clean = base.trimmed();
    if (clean.isEmpty())
        clean = "rule";
    if (!existingIds.contains(clean))
        return clean;
    for (int suffix = 2;; ++suffix) {
        const QString candidate = QString("%1-%2").arg(clean).arg(suffix);
        if (!existingIds.contains(candidate))
            return candidate;
    }
}

QJsonObject instantiateEventTemplate(const QString &templateId,
                                     const EventTemplateParams &p,
                                     const QSet<QString> &existingIds) {
    const int bf = std::clamp(p.battlefield, 1, 67);
    const int loc = std::clamp(p.location, 1, 40);
    const int compFlag = std::clamp(p.completionFlag, 0, 767);
    const int guardFlag = std::clamp(p.flagId, 0, 767);
    const int scene = std::clamp(p.sceneId, 0, 16383);
    const int altScene = std::clamp(p.altSceneId, 0, 16383);
    const QString inv = (p.giftInventory == "equipment") ? QStringLiteral("equipment")
                                                         : QStringLiteral("consumable");
    const int item = std::clamp(p.itemId, 1, 511);
    const int goth = std::clamp(p.gothAmount, -32767, 32767);
    const int tpl = std::clamp(p.recruitTemplate, 0, 16383);
    const int chaos = std::clamp(p.chaosThreshold, 0, 100);
    auto makeComplete = [&](bool nextMission, bool saveMenu) {
        QJsonObject node{{"type", "completeMission"}, {"location", loc}};
        if (nextMission) node["nextMission"] = true;
        if (saveMenu) node["saveMenu"] = true;
        return node;
    };

    QJsonObject tree;
    if (templateId == "opening-battle") {
        tree = {
            {"id", uniqueEventRuleId("mission-opening", existingIds)},
            {"name", "Start the battle"},
            {"group", 0},
            {"nodes", QJsonArray{
                QJsonObject{{"type", "prepareBattlefield"}, {"battlefield", bf}},
                QJsonObject{{"type", "flag"}, {"flag", 180}, {"value", 0}},
                QJsonObject{{"type", "flag"}, {"flag", 179}, {"value", 1}},
                QJsonObject{{"type", "scene"}, {"scene", 1078}},
                QJsonObject{{"type", "flag"}, {"flag", 179}, {"value", 0}},
                QJsonObject{{"type", "startBattlefield"}},
            }},
        };
    } else if (templateId == "opening-cutscene") {
        tree = {
            {"id", uniqueEventRuleId("mission-opening", existingIds)},
            {"name", "Opening cutscene and start battle"},
            {"group", 0},
            {"nodes", QJsonArray{
                QJsonObject{{"type", "prepareBattlefield"}, {"battlefield", bf}},
                QJsonObject{{"type", "flag"}, {"flag", 180}, {"value", 0}},
                QJsonObject{{"type", "flag"}, {"flag", 179}, {"value", 1}},
                QJsonObject{{"type", "scene"}, {"scene", 1078}},
                QJsonObject{{"type", "flag"}, {"flag", 179}, {"value", 0}},
                QJsonObject{{"type", "flag"}, {"flag", 180}, {"value", 0}},
                QJsonObject{{"type", "flag"}, {"flag", 179}, {"value", 1}},
                QJsonObject{{"type", "scene"}, {"scene", scene}},
                QJsonObject{{"type", "flag"}, {"flag", 179}, {"value", 0}},
                QJsonObject{{"type", "startBattlefield"}},
            }},
        };
    } else if (templateId == "town-visit-repeatable") {
        tree = {
            {"id", uniqueEventRuleId("town-talk", existingIds)},
            {"name", "Repeatable town conversation"},
            {"group", 2},
            {"target", p.targetId},
            {"nodes", QJsonArray{
                QJsonObject{{"type", "scene"}, {"scene", scene}},
                QJsonObject{{"type", "return"}},
            }},
        };
    } else if (templateId == "town-visit-cutscene") {
        tree = {
            {"id", uniqueEventRuleId("town-visit", existingIds)},
            {"name", "One-time town visit cutscene"},
            {"group", 2},
            {"target", p.targetId},
            {"nodes", QJsonArray{
                QJsonObject{
                    {"type", "if"},
                    {"condition", QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 0}}},
                    {"then", QJsonArray{
                        QJsonObject{{"type", "scene"}, {"scene", scene}},
                        QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 1}},
                        QJsonObject{{"type", "return"}},
                    }},
                },
            }},
        };
    } else if (templateId == "town-gift") {
        tree = {
            {"id", uniqueEventRuleId("town-gift", existingIds)},
            {"name", inv == "equipment" ? "One-time town equipment and Goth gift"
                                        : "One-time town item and Goth gift"},
            {"group", 2},
            {"target", p.targetId},
            {"nodes", QJsonArray{
                QJsonObject{
                    {"type", "if"},
                    {"condition", QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 0}}},
                    {"then", QJsonArray{
                        QJsonObject{{"type", "scene"}, {"scene", scene}},
                        QJsonObject{{"type", "giveItem"}, {"inventory", inv}, {"item", item}, {"count", 1}},
                        QJsonObject{{"type", "goth"}, {"amount", goth}},
                        QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 1}},
                        QJsonObject{{"type", "return"}},
                    }},
                },
            }},
        };
    } else if (templateId == "town-recruit") {
        tree = {
            {"id", uniqueEventRuleId("town-recruit", existingIds)},
            {"name", "Town liberation character recruit"},
            {"group", 1},
            {"target", p.targetId},
            {"nodes", QJsonArray{
                QJsonObject{
                    {"type", "if"},
                    {"condition", QJsonObject{
                        {"type", "all"},
                        {"conditions", QJsonArray{
                            QJsonObject{{"type", "visitingLeaderReady"}, {"comparison", 10}, {"value", 1}},
                            QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 0}},
                        }},
                    }},
                    {"then", QJsonArray{
                        QJsonObject{{"type", "scene"}, {"scene", scene}},
                        QJsonObject{{"type", "recruit"}, {"template", tpl}, {"mode", 1}},
                        QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 1}},
                        QJsonObject{{"type", "return"}},
                    }},
                },
            }},
        };
    } else if (templateId == "town-recruit-choice") {
        tree = {
            {"id", uniqueEventRuleId("town-recruit-choice", existingIds)},
            {"name", "Town liberation choice recruit"},
            {"group", 1},
            {"target", p.targetId},
            {"nodes", QJsonArray{
                QJsonObject{
                    {"type", "if"},
                    {"condition", QJsonObject{
                        {"type", "all"},
                        {"conditions", QJsonArray{
                            QJsonObject{{"type", "visitingLeaderReady"}, {"comparison", 10}, {"value", 1}},
                            QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 0}},
                        }},
                    }},
                    {"then", QJsonArray{
                        QJsonObject{
                            {"type", "choice"},
                            {"scene", scene},
                            {"branches", QJsonArray{
                                QJsonObject{
                                    {"answer", 1},
                                    {"label", "Accept"},
                                    {"nodes", QJsonArray{
                                        QJsonObject{{"type", "recruit"}, {"template", tpl}, {"mode", 1}},
                                    }},
                                },
                                QJsonObject{
                                    {"answer", 255},
                                    {"label", "Refuse"},
                                    {"nodes", QJsonArray{
                                        QJsonObject{{"type", "scene"}, {"scene", altScene}},
                                    }},
                                },
                            }},
                            {"otherwise", QJsonArray{}},
                        },
                        QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 1}},
                        QJsonObject{{"type", "return"}},
                    }},
                },
            }},
        };
    } else if (templateId == "encounter-dialogue") {
        tree = {
            {"id", uniqueEventRuleId("boss-encounter", existingIds)},
            {"name", "Boss encounter dialogue"},
            {"group", 3},
            {"target", p.targetId},
            {"nodes", QJsonArray{
                QJsonObject{
                    {"type", "if"},
                    {"condition", QJsonObject{
                        {"type", "all"},
                        {"conditions", QJsonArray{
                            QJsonObject{{"type", "visitingLeaderReady"}, {"comparison", 10}, {"value", 1}},
                            QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 0}},
                        }},
                    }},
                    {"then", QJsonArray{
                        QJsonObject{{"type", "scene"}, {"scene", scene}},
                        QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 1}},
                        QJsonObject{{"type", "return"}},
                    }},
                },
            }},
        };
    } else if (templateId == "defeat-reaction") {
        tree = {
            {"id", uniqueEventRuleId("defeat-reaction", existingIds)},
            {"name", "Unit defeat dialogue reaction"},
            {"group", 4},
            {"target", p.targetId},
            {"nodes", QJsonArray{
                QJsonObject{
                    {"type", "if"},
                    {"condition", QJsonObject{
                        {"type", "all"},
                        {"conditions", QJsonArray{
                            QJsonObject{{"type", "targetLeaderDefeated"}, {"comparison", 10}, {"value", 1}},
                            QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 0}},
                        }},
                    }},
                    {"then", QJsonArray{
                        QJsonObject{{"type", "deathSubject"}, {"subject", 255}},
                        QJsonObject{{"type", "scene"}, {"scene", scene}},
                        QJsonObject{{"type", "flag"}, {"flag", guardFlag}, {"value", 1}},
                        QJsonObject{{"type", "return"}},
                    }},
                },
            }},
        };
    } else if (templateId == "victory-standard") {
        tree = {
            {"id", uniqueEventRuleId("mission-victory", existingIds)},
            {"name", "Record victory and return to the map"},
            {"group", 5},
            {"nodes", QJsonArray{
                QJsonObject{{"type", "flag"}, {"flag", compFlag}, {"value", 1}},
                makeComplete(false, p.saveMenu),
            }},
        };
    } else if (templateId == "victory-cutscene") {
        tree = {
            {"id", uniqueEventRuleId("mission-victory", existingIds)},
            {"name", "Victory cutscene and complete mission"},
            {"group", 5},
            {"nodes", QJsonArray{
                QJsonObject{{"type", "scene"}, {"scene", scene}},
                QJsonObject{{"type", "flag"}, {"flag", compFlag}, {"value", 1}},
                makeComplete(false, p.saveMenu),
            }},
        };
    } else if (templateId == "victory-followup") {
        tree = {
            {"id", uniqueEventRuleId("mission-victory", existingIds)},
            {"name", "Complete stage and keep location ready for follow-up"},
            {"group", 5},
            {"nodes", QJsonArray{
                QJsonObject{{"type", "scene"}, {"scene", scene}},
                QJsonObject{{"type", "flag"}, {"flag", compFlag}, {"value", 1}},
                makeComplete(true, p.saveMenu),
            }},
        };
    } else if (templateId == "victory-chaos-branch") {
        tree = {
            {"id", uniqueEventRuleId("mission-victory", existingIds)},
            {"name", "Chaos Frame branching victory and complete mission"},
            {"group", 5},
            {"nodes", QJsonArray{
                QJsonObject{
                    {"type", "if"},
                    {"condition", QJsonObject{{"type", "chaos"}, {"comparison", 14}, {"value", chaos}}},
                    {"then", QJsonArray{QJsonObject{{"type", "scene"}, {"scene", scene}}}},
                    {"else", QJsonArray{QJsonObject{{"type", "scene"}, {"scene", altScene}}}},
                },
                QJsonObject{{"type", "flag"}, {"flag", compFlag}, {"value", 1}},
                makeComplete(false, p.saveMenu),
            }},
        };
    } else if (templateId == "victory-chapter-save") {
        tree = {
            {"id", uniqueEventRuleId("mission-victory", existingIds)},
            {"name", "Chapter finale cutscene and save menu"},
            {"group", 5},
            {"nodes", QJsonArray{
                QJsonObject{{"type", "scene"}, {"scene", scene}},
                QJsonObject{{"type", "flag"}, {"flag", compFlag}, {"value", 1}},
                makeComplete(false, true),
            }},
        };
    }
    return tree;
}

QJsonObject remapCopiedRule(QJsonObject tree, int dstBattlefield, int dstLocation,
                            int dstCompletionFlag, int srcCompletionFlag,
                            const QSet<QString> &existingIds, bool crossScenario) {
    if (crossScenario) {
        tree.remove("relativeTo");
        tree.remove("after");
    }
    const QString baseId = tree["id"].toString().isEmpty() ? QStringLiteral("copied-rule")
                                                           : tree["id"].toString();
    tree["id"] = uniqueEventRuleId(baseId, existingIds);
    if (tree["nodes"].isArray()) {
        tree["nodes"] = remapNodes(tree["nodes"].toArray(), dstBattlefield, dstLocation,
                                   dstCompletionFlag, srcCompletionFlag);
    }
    return tree;
}

int findCompletionFlagInTrees(const QJsonArray &trees) {
    std::function<int(const QJsonArray &)> scan = [&](const QJsonArray &nodes) -> int {
        for (const auto &v : nodes) {
            if (!v.isObject())
                continue;
            const auto o = v.toObject();
            const QString t = o["type"].toString();
            if (t == "flag" && o["value"].toInt(1) == 1)
                return o["flag"].toInt(-1);
            if (t == "if") {
                if (int f = scan(o["then"].toArray()); f >= 0) return f;
                if (int f = scan(o["else"].toArray()); f >= 0) return f;
            }
        }
        return -1;
    };
    for (const auto &v : trees) {
        const auto tree = v.toObject();
        if (tree["group"].toInt(-1) != 5)
            continue;
        if (int f = scan(tree["nodes"].toArray()); f >= 0)
            return f;
    }
    return -1;
}

} // namespace lordly
