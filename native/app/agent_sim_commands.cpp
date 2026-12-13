#include "app/agent_common.h"
#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/attack_data.h"
#include "engine/class_data.h"
#include "engine/dialogue_session.h"
#include "engine/dialogues.h"
#include "engine/effect_player.h"
#include "engine/map_edits.h"
#include "engine/movement_types.h"
#include "engine/project.h"
#include "engine/route_preview.h"
#include "engine/scenarios.h"
#include "engine/scene_events.h"
#include "engine/scene_launch_plan.h"
#include "engine/scene_playback.h"
#include "engine/scene_programs.h"
#include <QJsonArray>

namespace lordly {
namespace {
QJsonValue simulate(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const QString op = o["op"].toString();
    if (op == "scene.check") {
        if (p.runtimeRom().revision() != 0)
            throw Error("scene.check requires a US Rev 0 ROM");
        p.loadScenePrograms();
        p.loadSceneEvents();
        p.loadDialogues();
        const auto &scenes = *p.scenePrograms();
        const auto directors = scenes.runtimeDirectors();

        int selector = -1;
        if (o.contains("selector")) {
            selector = agentBoundedInt(o["selector"], "selector", 0, 65535);
        } else if ((o.contains("id") && !o["id"].toString().trimmed().isEmpty()) ||
                   (o.contains("authoredId") && !o["authoredId"].toString().trimmed().isEmpty())) {
            const QString idStr = o.contains("authoredId") ? o["authoredId"].toString().trimmed()
                                                           : o["id"].toString().trimmed();
            if (scenes.authoredScenes().contains(idStr)) {
                selector = scenes.authoredScenes().value(idStr).selector;
            } else {
                for (const auto &sid : scenes.scenes()) {
                    if (sid.label().compare(idStr, Qt::CaseInsensitive) == 0 ||
                        scenes.displayName(sid).compare(idStr, Qt::CaseInsensitive) == 0) {
                        if (!sid.authoredId.isEmpty()) {
                            selector = scenes.authoredScenes().value(sid.authoredId).selector;
                        } else {
                            const auto &res = scenes.resource(sid);
                            if (!res.selectors.isEmpty())
                                selector = res.selectors.first();
                        }
                        break;
                    }
                }
            }
            if (selector < 0)
                throw Error("Unknown or unplaced scene id: " + idStr);
        } else {
            throw Error("scene.check requires selector or id");
        }
        if (selector < 0 || selector >= directors.selectors().size() ||
            directors.selectors().at(selector) == 0)
            throw Error(QString("Director selector %1 is not present").arg(selector));

        const int maxUpdates = o.contains("maxUpdates")
                                   ? agentBoundedInt(o["maxUpdates"], "maxUpdates", 1, 20000)
                                   : 2000;
        const bool autoConfirm = agentOptBool(o, "autoConfirmDialogue", true);
        const bool useLaunchPlan = agentOptBool(o, "useLaunchPlan");

        ScenePlaybackStart start;
        start.mode = o.contains("mode") ? agentBoundedInt(o["mode"], "mode", 0, 2) : 2;
        start.sceneFlags = 0;
        const auto &rom = p.runtimeRom();
        ScenePlayback playback(rom, directors, selector, start, SceneCameras::freshModeTwo(rom),
                               [](int, float, float) { return 0.f; });

        if (useLaunchPlan && p.sceneEvents()) {
            const auto plans = SceneLaunchPlan::choices(directors, *p.sceneEvents(), selector);
            if (!plans.isEmpty())
                playback.supplyLaunchPlan(directors, plans.first());
        }

        playback.actors().allowNewBodyAppearance(true);
        playback.actors().supplyBodyRows(QVector<QByteArray>(28, QByteArray(248, 0)));

        playback.supplyDialogue(SceneResources({1, -1, 0xffff}), SceneDialogue(0));
        playback.dialogue()->context =
            SceneDialogueContext::preview({QByteArray("Magnus\0", 7), QByteArray("Blue\0", 5),
                                           QByteArray("Dio\0", 4), QByteArray("Leia\0", 5)});
        playback.dialogue()->project = [](int) -> std::optional<QPointF> {
            return QPointF{160.0, 120.0};
        };
        playback.supplyAudio(SceneAudio(LordlyAudioInputs{},
                                        std::array<quint32, 4>{0x7fff, 0x7fff, 0x7fff, 0x7fff}));

        if (o.contains("storyFlags")) {
            if (!o["storyFlags"].isObject())
                throw Error("storyFlags must be an object keyed by flag ID");
            const auto flags = o["storyFlags"].toObject();
            for (auto it = flags.begin(); it != flags.end(); ++it) {
                bool ok = false;
                const int flagId = it.key().toInt(&ok);
                if (!ok || flagId < 0 || flagId >= 768 || QString::number(flagId) != it.key())
                    throw Error("Invalid storyFlags key (expected 0..767): " + it.key());
                playback.setStoryFlag(flagId, it.value().toBool());
            }
        }

        DialoguePlayback dialoguePlayback(
            rom, p.dialogues() ? std::optional<Dialogues>(*p.dialogues()) : std::nullopt);
        const auto baseDialogueEnv = DialoguePlayback::environment(rom);
        bool autoConfirmLast = false;

        int updatesRun = 0;
        int commandsExecuted = 0;
        int previewChaos = 50;
        int armyCursorLatch = 0;
        QSet<quint32> uniqueOpcodes;
        ScenePlayback::Result lastResult = ScenePlayback::Advanced;

        while (updatesRun < maxUpdates && !playback.released()) {
            playback.advanceFade();
            lastResult = playback.advance(
                [](LordlySceneService) { return true; },
                [&](quint32 opcode, const QVector<quint32> &args, int &val) {
                    if (opcode == 0x8f && args.size() == 3) {
                        const int flag = (args[2] & 0xffff0000U) == 0x4c430000U
                                             ? int(args[2] & 65535)
                                             : int(qint16(args[2] + 0xaa));
                        val = playback.storyFlag(flag);
                        return true;
                    }
                    if (opcode == 0x8e && args.size() == 2 &&
                        (args[0] & 0xffff0000U) == 0x4c430000U) {
                        const int flag = int(args[0] & 65535);
                        if (flag >= 768 || args[1] > 2)
                            throw Error("Invalid scene story-flag action");
                        playback.setStoryFlag(flag, args[1] == 2 ? !playback.storyFlag(flag)
                                                                 : args[1] == 1);
                        return true;
                    }
                    if (opcode == 0xb6 && args.size() == 1) {
                        previewChaos =
                            std::clamp(previewChaos + int(qint8(args[0] & 0xff)), 0, 100);
                        return true;
                    }
                    if (opcode == 0xbc && args.size() == 2) {
                        val = 1;
                        return true;
                    }
                    if (opcode == 0xbd && args.size() == 2) {
                        val = 0;
                        return true;
                    }
                    if (opcode == 0xbe && args.size() == 2) {
                        val = std::clamp(previewChaos / 34, 0, 2);
                        return true;
                    }
                    if (opcode == 0x8c && args.size() == 1) {
                        armyCursorLatch = int(args[0] & 0xff);
                        return true;
                    }
                    if (opcode == 0x87 && args.size() == 2) {
                        val = armyCursorLatch == 1 ? 0 : 1;
                        return true;
                    }
                    if (opcode == 0x30 && args.size() == 2) {
                        val = 1;
                        return true;
                    }
                    return true;
                },
                10000, 64,
                [&](quint32, int, quint32 opcode) {
                    ++commandsExecuted;
                    uniqueOpcodes.insert(opcode);
                });
            if ((lastResult == ScenePlayback::Advanced || lastResult == ScenePlayback::Released) &&
                playback.dialogue()) {
                auto &state = *playback.dialogue();
                const int dState = dialoguePlayback.focusedState(state.resources);
                const quint16 confirmBtn =
                    (autoConfirm && !autoConfirmLast && (dState == 3 || dState == 6 || dState == 7))
                        ? quint16(0x8000)
                        : quint16(0);
                autoConfirmLast = confirmBtn != 0;
                auto env = baseDialogueEnv;
                if (state.context)
                    state.context->supplyTextSources(env);
                dialoguePlayback.advance(state.resources, state.windows, env,
                                         {state.context ? state.context->textParameter() : 0U,
                                          confirmBtn, 0, confirmBtn});
            }
            ++updatesRun;
            if (lastResult == ScenePlayback::Released || lastResult == ScenePlayback::Suspended ||
                lastResult == ScenePlayback::Budget)
                break;
        }

        int activeActors = 0;
        for (int slot = 0; slot < 28; ++slot)
            if (playback.actors().actor(slot))
                ++activeActors;

        QJsonObject writtenFlags;
        for (auto it = playback.writtenStoryFlags().cbegin();
             it != playback.writtenStoryFlags().cend(); ++it)
            writtenFlags[QString::number(it.key())] = it.value();

        QJsonArray opcodesJson;
        QVector<quint32> sortedOps = uniqueOpcodes.values().toVector();
        std::sort(sortedOps.begin(), sortedOps.end());
        for (quint32 code : sortedOps)
            opcodesJson.append(QString("0x%1").arg(code, 2, 16, QChar('0')));

        const QString statusStr =
            lastResult == ScenePlayback::Released    ? QStringLiteral("released")
            : lastResult == ScenePlayback::Suspended ? QStringLiteral("suspended")
            : lastResult == ScenePlayback::Budget    ? QStringLiteral("instructionBudgetExceeded")
                                                     : QStringLiteral("maxUpdatesReached");
        const QString reason = playback.reason();
        const bool vmCoverage = playback.pendingService() != LORDLY_SCENE_DIRECTOR ||
                                playback.directorResult() == LORDLY_DIRECTOR_SERVICE;
        const QString stopCategory =
            lastResult == ScenePlayback::Released ? QStringLiteral("completed")
            : lastResult == ScenePlayback::Budget ? QStringLiteral("budgetExceeded")
            : lastResult == ScenePlayback::Suspended
                ? (vmCoverage ? QStringLiteral("vmCoverageLimit") : QStringLiteral("scriptError"))
                : QStringLiteral("maxUpdatesReached");
        QJsonObject res{{"selector", selector},
                        {"completed", playback.released()},
                        {"status", statusStr},
                        {"stopCategory", stopCategory},
                        {"updatesRun", updatesRun},
                        {"commandsExecuted", commandsExecuted},
                        {"opcodesVisited", opcodesJson},
                        {"selectedSceneEntered", playback.selectedSceneEntered()},
                        {"activeActors", activeActors},
                        {"writtenStoryFlags", writtenFlags}};
        if (!reason.isEmpty())
            res["reason"] = reason;
        return res;
    }

    if (op == "effect.check") {
        if (p.runtimeRom().revision() != 0)
            throw Error("effect.check requires a US Rev 0 ROM");
        p.loadAttacks();
        const int maxAttack = p.attacks() ? int(p.attacks()->entries().size()) - 1 : 254;
        EffectPlayer::Scene scene;
        scene.attack = o.contains("attack")
                           ? agentBoundedInt(o["attack"], "attack", 1, std::max(1, maxAttack))
                           : 55;
        scene.sourceClass = o.contains("sourceClass")
                                ? agentBoundedInt(o["sourceClass"], "sourceClass", 1,
                                                  int(p.records(Table::Classes).size()) - 1)
                                : 2;
        scene.targetClass = o.contains("targetClass")
                                ? agentBoundedInt(o["targetClass"], "targetClass", 1,
                                                  int(p.records(Table::Classes).size()) - 1)
                                : 2;
        scene.targetCount =
            o.contains("targetCount") ? agentBoundedInt(o["targetCount"], "targetCount", 1, 5) : 5;
        scene.allies = agentOptBool(o, "allies");
        scene.enemyCaster = agentOptBool(o, "enemyCaster", true);
        scene.bodyAnimations = p.bodyAnimationData();
        const int maxFrames =
            o.contains("maxFrames") ? agentBoundedInt(o["maxFrames"], "maxFrames", 1, 5000) : 600;

        const auto &atk = p.attacks()->entry(scene.attack);
        const int inheritedEffect = EffectPlayer::retailEffect(atk.animation);
        const int effectId = o.contains("effect") ? agentBoundedInt(o["effect"], "effect", 0, 1023)
                             : atk.visual.frames  ? -1
                             : atk.visual.nativeEffect >= 0 ? atk.visual.nativeEffect
                                                            : inheritedEffect;
        EffectPlayer player(p.runtimeRom());
        if (!o.contains("effect") && atk.visual.modified())
            player.startVisual(atk.visual, inheritedEffect, scene);
        else
            player.start(effectId, scene);
        int frames = 0;
        while (player.running() && frames < maxFrames) {
            player.advance();
            ++frames;
        }
        QJsonArray impactsJson;
        for (const auto &imp : player.impacts())
            impactsJson.append(
                QJsonObject{{"tick", imp.tick}, {"target", imp.target}, {"kind", imp.kind}});
        QJsonArray audioJson;
        for (const auto &cue : player.audioCues())
            audioJson.append(QJsonObject{{"tick", cue.tick},
                                         {"cue", cue.cue},
                                         {"request", cue.request},
                                         {"label", cue.label}});
        return QJsonObject{{"attack", scene.attack},
                           {"effect", effectId},
                           {"completed", !player.running()},
                           {"framesRun", player.tick()},
                           {"impactCount", impactsJson.size()},
                           {"impacts", impactsJson},
                           {"audioCueCount", audioJson.size()},
                           {"audioCues", audioJson},
                           {"resourcesLoaded", player.resources().size()}};
    }

    if (op == "route.check") {
        if (p.runtimeRom().revision() != 0)
            throw Error("route.check requires a US Rev 0 ROM");
        const auto classes = p.classData();
        const auto &mvTypes = p.movementTypes();
        if (o.contains("classes")) {
            if (!o["classes"].isArray() || o["classes"].toArray().isEmpty() ||
                o["classes"].toArray().size() > 5)
                throw Error("route.check classes must be an array of 1..5 class IDs");
            QVector<QPair<int, int>> members;
            for (const auto &cv : o["classes"].toArray()) {
                const int cid =
                    agentBoundedInt(cv, "classId", 1, int(classes.entries().size()) - 1);
                members.append({cid, classes.initialCurrentClass(cid)});
            }
            const int moveType = classes.unitMovementType(members, mvTypes.priorityBytes());
            const auto entry = mvTypes.entries().value(moveType);
            return QJsonObject{{"movementType", moveType},
                               {"behaviorName", entry.name},
                               {"baseSpeed", entry.baseSpeed},
                               {"canMove", entry.rules.canMove},
                               {"airborne", entry.rules.airborne},
                               {"mapFlight", entry.rules.mapFlight},
                               {"crossRegions", entry.rules.crossRegions}};
        }
        if (!o.contains("scenario") || !o.contains("squad"))
            throw Error("route.check requires either classes:[...] or both scenario and squad");
        p.loadScenarios();
        p.loadMapEdits();
        const int scenKey = agentBoundedInt(o["scenario"], "scenario", 1, 255);
        const int squadRow = agentBoundedInt(o["squad"], "squad", 0, 255);
        const auto preview = RoutePreview::squad(p.runtimeRom(), *p.scenarios(), classes,
                                                 *p.mapEdits(), scenKey, squadRow, &mvTypes);
        QJsonArray cellsJson;
        for (int c : preview.cells)
            cellsJson.append(c);
        return QJsonObject{{"scenario", scenKey},
                           {"squad", squadRow},
                           {"movementType", preview.movementType},
                           {"behaviorName", mvTypes.entries().value(preview.movementType).name},
                           {"reachable", preview.reachable},
                           {"leaderRow", preview.leaderRow},
                           {"cellCount", preview.cells.size()},
                           {"pointCount", preview.points.size()},
                           {"cells", cellsJson},
                           {"message", preview.message},
                           {"detail", preview.detail}};
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerSimulationOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add(
        "scene.check", simulate, readOnly, noPage,
        "run headless ScenePlayback verification on a cutscene selector or SceneId without UI",
        {{"selector", intOrHex()},
         {"id", text()},
         {"authoredId", text()},
         {"mode", intOrHex()},
         {"maxUpdates", intOrHex()},
         {"autoConfirmDialogue", type("boolean")},
         {"useLaunchPlan", type("boolean")},
         {"storyFlags",
          QJsonObject{{"type", "object"}, {"additionalProperties", type("boolean")}}}},
        {}, object(), {{"selector", 150}},
        "Headless ScenePlayback verification on a cutscene selector or SceneId.");
    registry.add("effect.check", simulate, readOnly, noPage,
                 "run headless EffectPlayer verification on a battle attack/effect ID without UI",
                 {{"attack", intOrHex()},
                  {"effect", intOrHex()},
                  {"sourceClass", intOrHex()},
                  {"targetClass", intOrHex()},
                  {"targetCount", intOrHex()},
                  {"allies", type("boolean")},
                  {"enemyCaster", type("boolean")},
                  {"maxFrames", intOrHex()}},
                 {}, object(), {{"attack", 55}},
                 "Headless EffectPlayer battle visual verification.");
    registry.add(
        "route.check", simulate, readOnly, noPage,
        "compute effective squad movement type from classes or verify a scenario squad route",
        {{"classes", list(intOrHex())}, {"scenario", intOrHex()}, {"squad", intOrHex()}}, {},
        object(), {{"classes", QJsonArray{34, 1, 1, 1, 1}}},
        "Compute effective squad movement type from class IDs or check a scenario squad route.");
}
} // namespace lordly
