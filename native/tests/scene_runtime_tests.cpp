#include "engine/scene_world_drawing.h"
#include "engine/actor_matrices.h"
#include "engine/actor_renderer.h"
#include "engine/color_combiner.h"
#include "engine/rom.h"
#include "engine/scene_actors.h"
#include "engine/scene_actor_renderer.h"
#include "engine/scene_background_renderer.h"
#include "engine/scene_selection.h"
#include "engine/scene_draw_queue.h"
#include "engine/scene_playback.h"
#include "engine/scene_playback_inputs.h"
#include "engine/scene_panels.h"
#include "engine/scene_report_art.h"
#include "engine/field_resources.h"
#include "engine/scene_story_cast.h"
#include "engine/scenarios.h"
#include "engine/scene_events.h"
#include "engine/scene_launch_plan.h"
#include "engine/scene_party.h"
#include "engine/squad_members.h"
#include "engine/project.h"
#include "engine/save_document.h"
#include "game/classes/save_format.h"
#include "engine/scene_programs.h"
#include "game/director/actor_render.h"
#include "game/director/scene_matrix.h"
#include "game/director/scene_schedule.h"
#include "engine/scene_chapter_card.h"
#include "game/director/actor_roster.h"
#include "game/images/stride.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
#include <bit>
using namespace lordly;
class SceneRuntimeTests : public QObject {
    Q_OBJECT
  private slots:
    void playbackRoomInputs() {
        QFile file(QFINDTESTDATA("support/fixtures/cutscene-room-input.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto data = file.readAll();
        const QString asset = "rom-director:01F4558C";
        const auto input = ScenePlaybackInputs::parse(data, asset);
        QCOMPARE(input.updateLimit(), 4000);
        QCOMPARE(input.controller(0).value(), 0x8000);
        QCOMPARE(input.history(29), 0);
        QCOMPARE(input.history(30), 0x8000);
        QCOMPARE(input.direction(30), 0);
        QVERIFY_THROWS_EXCEPTION(Error, ScenePlaybackInputs::parse(data, "wrong"));
        QVERIFY_THROWS_EXCEPTION(Error, ScenePlaybackInputs::parse(data.left(100), asset));
        QVERIFY_THROWS_EXCEPTION(Error, ScenePlaybackInputs::parse(QByteArray(131073, ' '), asset));

        auto json = input.json();
        auto parse = [&] {
            return ScenePlaybackInputs::parse(QJsonDocument(json).toJson(QJsonDocument::Compact), asset);
        };
        auto external = input.known("externalProducers").toObject();
        auto schedule = external["resourceSchedule"].toObject();
        auto control = schedule["controller"].toObject();
        auto changes = control["changes"].toArray();
        const auto first = changes.first().toObject();
        auto setFirst = [&](const QString &key, QJsonValue value) {
            auto row = first;
            row[key] = value;
            changes[0] = row;
            control["changes"] = changes;
            schedule["controller"] = control;
            external["resourceSchedule"] = schedule;
            json["externalProducers"] = QJsonObject{{"status", "known"}, {"value", external}};
        };
        setFirst("pass", 1);
        QVERIFY_THROWS_EXCEPTION(Error, parse());
        setFirst("dummyMask", 65536);
        QVERIFY_THROWS_EXCEPTION(Error, parse());
        setFirst("actionMask", 0.5);
        QVERIFY_THROWS_EXCEPTION(Error, parse());
        external.remove("initialDialogue");
        setFirst("pass", 0);
        QVERIFY_THROWS_EXCEPTION(Error, parse());
        json = input.json();
        auto rows = input.known("actorInputRows").toArray();
        rows[0] = rows.first().toString().chopped(2);
        json["actorInputRows"] = QJsonObject{{"status", "known"}, {"value", rows}};
        QVERIFY_THROWS_EXCEPTION(Error, parse());
    }
    void playbackProducerAndPoseRecords() {
        const QString asset = "fixture";
        QJsonObject root{{"schema", "ob64-cutscene-launch-inputs.v1"}, {"assetId", asset},
                         {"invocationId", "run"}, {"sourceIdentity", "test"}, {"evidenceGrade", "Candidate"}};
        auto known = [](QJsonValue value) { return QJsonObject{{"status", "known"}, {"value", value}}; };
        auto parse = [&] {
            return ScenePlaybackInputs::parse(QJsonDocument(root).toJson(QJsonDocument::Compact), asset);
        };
        QJsonObject helper{{"address", 1}, {"preservesOtherRegisters", true}, {"args", QJsonArray{0}},
                           {"result", -1}, {"writes", QJsonArray{}}};
        QJsonObject event{{"kind", "dialogue"}, {"phase", "after-director"}, {"ownerId", "window"},
                          {"eligible", true}, {"service", "callback"}, {"slot", 5}};
        auto history = [&](QJsonArray sequence) {
            event["helpers"] = QJsonArray{helper};
            const QJsonObject events{{"templates", QJsonArray{event}}, {"sequence", sequence}};
            root["externalProducers"] = known(QJsonObject{{"throughTick", 1}, {"events", events},
                {"poseCalls", QJsonArray{}}, {"menuCreates", QJsonArray{}}, {"colorCreates", QJsonArray{}}});
        };
        const QJsonArray sequence{QJsonArray{0, 0}, QJsonArray{1, 0}};
        history(sequence);
        QVERIFY(parse().boundary().contains("externalProducers.events"));
        history({QJsonArray{1, 0}, QJsonArray{0, 0}});
        QVERIFY_THROWS_EXCEPTION(Error, parse());
        history({QJsonArray{0, 1}});
        QVERIFY_THROWS_EXCEPTION(Error, parse());
        helper["registerWrites"] = QJsonArray{QJsonObject{{"register", 29}, {"value", 0}}};
        history(sequence);
        QVERIFY_THROWS_EXCEPTION(Error, parse());
        helper.remove("registerWrites");
        helper["writes"] = QJsonArray{QJsonObject{{"address", qint64(0xffffffff)}, {"bytes", QJsonArray{1, 2}}}};
        history(sequence);
        QVERIFY_THROWS_EXCEPTION(Error, parse());
        root.remove("externalProducers");

        auto pose = [&](const QString &hex) {
            const QJsonObject program{{"state", 0}, {"programHex", hex}};
            const QJsonObject row{{"sourceArt", 1}, {"flagA", 0}, {"programs", QJsonArray{program}}};
            root["poseRegistry"] = known(QJsonObject{{"ordinary", QJsonArray{row}}, {"alternate", QJsonArray{}}});
        };
        pose("01010304");
        QCOMPARE(parse().json(), root);
        for (const auto hex : {"010103", "0101030400", "01160000", "0101GG04", "02010304"}) {
            pose(hex);
            QVERIFY_THROWS_EXCEPTION(Error, parse());
        }
        root.remove("poseRegistry");
        QJsonObject service{{"nodeId", "setup"}, {"occurrence", 0}, {"allocations", QJsonArray{true}},
                            {"preparations", QJsonArray{}}};
        root["subordinateServices"] = known(QJsonArray{service});
        QCOMPARE(parse().json(), root);
        root["subordinateServices"] = known(QJsonArray{service, service});
        QVERIFY_THROWS_EXCEPTION(Error, parse());
        service["allocations"] = QJsonArray{1};
        root["subordinateServices"] = known(QJsonArray{service});
        QVERIFY_THROWS_EXCEPTION(Error, parse());
    }
    void playbackResumeMemory() {
        QFile file(QFINDTESTDATA("support/fixtures/cutscene-graduation-resume.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto json = QJsonDocument::fromJson(file.readAll()).object()["input"].toObject();
        auto parse = [&] {
            return ScenePlaybackInputs::parse(QJsonDocument(json).toJson(QJsonDocument::Compact),
                                              json["assetId"].toString());
        };
        QCOMPARE(parse().resumeLimit(), 69);
        auto group = json["capturedResume"].toObject();
        auto resume = group["value"].toObject();
        resume["menuRootAddress"] = resume["primaryOwnerAddress"];
        group["value"] = resume;
        json["capturedResume"] = group;
        QVERIFY_THROWS_EXCEPTION(Error, parse());
    }
    void explicitActorHeight() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        SceneActors actors(rom, 2, 0, [](int, float, float) { return 12.f; });
        int value = 0;
        QVERIFY(actors.service(0x14, {0, 30, 1, 2, 0, 12000, 0, 0, 0}, value));
        QVERIFY(actors.service(0x14, {2, 30, 1, 2, 0, 7000, 0, 0, 0}, value));
        QVERIFY(actors.service(0x69, {0, 5000, 0}, value));
        QVERIFY(actors.service(0x9d, {0, quint32(-1)}, value));
        QCOMPARE(actors.actor(0)->pose().actor().position.y, 12.f);
        QCOMPARE(u32(actors.actor(0)->record(), 0x128), 0U);
        QCOMPARE(u8(actors.actor(0)->record(), 0x145), 6);
        QCOMPARE(actors.actor(2)->pose().actor().position.y, 7.f);
        QVERIFY(actors.service(0x9d, {quint32(-1), quint32(-40)}, value));
        for (int slot : {0, 2}) {
            QCOMPARE(actors.actor(slot)->pose().actor().position.y, -40.f);
            QCOMPARE(u32(actors.actor(slot)->record(), 0x128), 0U);
            QVERIFY(!(u8(actors.actor(slot)->record(), 0x145) & 1));
            QVERIFY(u8(actors.actor(slot)->record(), 0x145) & 4);
        }
        QVERIFY(!actors.actor(1));
        const auto before = actors.actorRecords();
        QVERIFY_THROWS_EXCEPTION(Error, actors.service(0x9d, {28, 0}, value));
        QCOMPARE(actors.actorRecords(), before);
    }
    void inheritedSceneContexts() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto scenes = ScenePrograms::load(rom);
        const auto events = SceneEvents::load(rom);
        const auto choices = SceneLaunchPlan::choices(scenes.runtimeDirectors(), events, 12);
        QVERIFY(!choices.isEmpty());
        QCOMPARE(choices.first().steps.first().selector, 11);
        QCOMPARE(choices.first().steps.last().selector, 12);
        const auto parent = scenes.createScene("Parent context", 0x1a14970, false);
        const auto child = scenes.createScene("Child context", 0x1a14970, false);
        auto encode = [](const QVector<quint32> &words) {
            QByteArray bytes(words.size() * 4, 0);
            for (int i = 0; i < words.size(); ++i)
                put32(bytes, i * 4, words[i]);
            return bytes;
        };
        scenes.replace(
            parent,
            encode({0x80000006, 34,         0x14,       0,          30,   1,          2,
                    0,          0,          0,          0,          0,    0,          0x80000000,
                    0,          0x80000000, 0,          0x80000000, 0xbf, 0,          5,
                    0,          0,          160,        180,        192,  0,          0,
                    0,          0,          0,          1,          0,    0x80000000, 0x7d,
                    0x80000002, 0x80000000, 0x80000001, 0xff000001}));
        scenes.replace(child, encode({0x10, 0, 2, 0, 0x48, 0, 77, 0, 0x80000000, 0, 0x80000000,
                                      0x7d, 0x80000002, 0x80000000, 0x80000001, 0xff000001}));
        const auto directories = scenes.runtimeDirectors();
        const int parentSelector = scenes.resource(parent).selectors.first();
        const int childSelector = scenes.resource(child).selectors.first();
        ScenePlaybackStart start;
        start.mode = 2;
        start.sceneFlags = 0;
        ScenePlayback playback(rom, directories, childSelector, start,
                               SceneCameras::freshModeTwo(rom),
                               [](int, float, float) { return 0.f; });
        playback.supplyLaunchPlan(directories,
                                  {"test", "Inherited", {{parentSelector, 0}, {childSelector, 1}}});
        playback.supplyDialogue(SceneResources({1, -1, 0xffff}), SceneDialogue(0));
        playback.dialogue()->context =
            SceneDialogueContext::preview({QByteArray("Joe\0", 4), QByteArray("Army\0", 5),
                                           QByteArray("Party\0", 6), QByteArray("Actor\0", 6)});
        auto advance = [](ScenePlayback &scene) {
            return scene.advance(
                [](LordlySceneService) { return true; },
                [](quint32 op, const QVector<quint32> &, int &) { return op == 0x80000006; });
        };
        for (int i = 0; i < 3; ++i) {
            QCOMPARE(advance(playback), ScenePlayback::Advanced);
            QVERIFY(!playback.selectedSceneEntered());
        }
        QVERIFY(playback.actors().actor(0));
        QCOMPARE(u8(playback.actors().actor(0)->record(), 0x13c), 0);
        QCOMPARE(advance(playback), ScenePlayback::Advanced);
        QVERIFY(!playback.selectedSceneEntered());
        auto &resources = playback.dialogue()->resources;
        bool found = false;
        for (int slot = 0; slot < 6; ++slot)
            if (resources.active(slot)) {
                auto record = resources.record(slot);
                put8(record, 0x8a, u8(record, 0x8a) | 1);
                resources.supplyRecord(slot, record);
                found = true;
            }
        QVERIFY(found);
        QCOMPARE(advance(playback), ScenePlayback::Advanced);
        QVERIFY(playback.selectedSceneEntered());
        QCOMPARE(u8(playback.actors().actor(0)->record(), 0x13c), 77);
        const auto checkpoint = playback;
        QCOMPARE(advance(playback), ScenePlayback::Advanced);
        QCOMPARE(advance(playback), ScenePlayback::Released);
        auto replay = checkpoint;
        QCOMPARE(advance(replay), ScenePlayback::Advanced);
        QCOMPARE(advance(replay), ScenePlayback::Released);
        QCOMPARE(replay.actors().actorRecords(), playback.actors().actorRecords());
        QCOMPARE(replay.director().state().cursor, playback.director().state().cursor);
        // A pending event request replaces its predecessor via BB, exactly once.
        auto handoffProgram = scenes.program(parent);
        for (auto &c : handoffProgram.commands)
            if (c.opcode == 0x7d)
                c.opcode = 0xbb;
        scenes.replace(parent, handoffProgram.encode());
        auto translated = scenes.program(child);
        for (auto &c : translated.commands)
            if (c.opcode == 0x48)
                c.operands[1] = 0x08880001U;
        scenes.replace(child, translated.encode());
        DirectorLaunchTranslations parentValues, childValues;
        parentValues.set(1, 33);
        childValues.set(1, 77);
        auto handoffStart = start;
        handoffStart.translations = childValues;
        const auto handoffResources = scenes.runtimeDirectors();
        ScenePlayback handoff(rom, handoffResources, childSelector, handoffStart,
                              SceneCameras::freshModeTwo(rom),
                              [](int, float, float) { return 0.f; });
        handoff.supplyLaunchPlan(handoffResources, {"handoff",
                                                    "Handoff",
                                                    {{parentSelector, 0, parentValues},
                                                     {childSelector, 1000, childValues}}});
        handoff.supplyDialogue(SceneResources({1, -1, 0xffff}), SceneDialogue(0));
        handoff.dialogue()->context =
            SceneDialogueContext::preview({QByteArray("Joe\0", 4), QByteArray("Army\0", 5),
                                           QByteArray("Party\0", 6), QByteArray("Actor\0", 6)});
        for (int i = 0; i < 4; ++i)
            QCOMPARE(advance(handoff), ScenePlayback::Advanced);
        auto &handoffWindows = handoff.dialogue()->resources;
        for (int slot = 0; slot < 6; ++slot)
            if (handoffWindows.active(slot)) {
                auto record = handoffWindows.record(slot);
                put8(record, 0x8a, u8(record, 0x8a) | 1);
                handoffWindows.supplyRecord(slot, record);
            }
        QCOMPARE(advance(handoff), ScenePlayback::Advanced);
        QVERIFY(handoff.selectedSceneEntered());
        QCOMPARE(handoff.director().selector(), childSelector);
        QCOMPARE(u8(handoff.actors().actor(0)->record(), 0x13c), 0); // Child starts next pass.
        QCOMPARE(advance(handoff), ScenePlayback::Advanced);
        QCOMPARE(u8(handoff.actors().actor(0)->record(), 0x13c), 77); // Child event's value, not33.
        QCOMPARE(advance(handoff), ScenePlayback::Advanced);
        QCOMPARE(advance(handoff), ScenePlayback::Released);
        auto rebound = events;
        rebound.bind("event-director:4:b003E", parentSelector, scenes);
        const auto edited = SceneLaunchPlan::choices(directories, rebound, 12);
        QVERIFY(!edited.isEmpty());
        QVERIFY(std::any_of(edited.cbegin(), edited.cend(), [&](const auto &plan) {
            return plan.steps.first().selector == parentSelector;
        }));
        QCOMPARE(Rom::open(path).bytes(), rom.bytes());
    }
    void partyLaunchBindings() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto classes = ClassData::load(rom);
        auto routes = AnimationRoutes::load(rom);
        const int added = classes.append(2, QByteArray("New Fighter"));
        routes.cloneClass(2, added);
        auto data = std::make_shared<BodyAnimationData>(classes, routes);
        SceneParty party{{81, added}, {}, false, false, false};
        SceneActors actors(rom, 2, 0, [](int, float, float) { return 0.f; }, data);
        actors.supplyBodyRows(QVector<QByteArray>(28, QByteArray(248, 0)));
        party.supply(actors, *data);
        // Original Stage probe: Hero/Fighter at cells 4/1 become lane 1,
        // depths 7/8, with target X 114/152. Reset appends deployed copies.
        QCOMPARE(u32(actors.bodyRow(0), 0x40), 0x200U);
        QCOMPARE(u32(actors.bodyRow(0), 0x58), 7U);
        QCOMPARE(u32(actors.bodyRow(1), 0x58), 8U);
        const auto originalRow = actors.bodyRow(0);
        actors.materializeRoster(-1, -1, 0);
        QVERIFY(actors.actor(0));
        QCOMPARE(actors.actor(0)->pose().actor().position.x, 114.f);
        int result = 0;
        QVERIFY(actors.service(0x92, {7, 83}, result)); // Appearance alias of Hero.
        QCOMPARE(u32(actors.actor(7)->record(), 0xe8), 81U);
        QVERIFY(actors.service(0x92, {8, quint32(added)}, result));
        QCOMPARE(u32(actors.actor(8)->record(), 0xe8), quint32(added));
        QCOMPARE(actors.actor(8)->pose().actor().position.x, 152.f);
        party.supply(actors, *data, true);
        QCOMPARE(actors.bodyRow(0), originalRow);
        QCOMPARE(u32(actors.bodyRow(2), 0x40), 0x700U);
        QCOMPARE(u32(actors.bodyRow(3), 0x40), 0x500U);
        QCOMPARE(u32(actors.bodyRow(2), 0x58), 1U);
        actors.materializeRoster(-1, 0, 0);
        QVERIFY(actors.service(0xa6, {9, 1}, result));
        QCOMPARE(u8(actors.actor(9)->record(), 0x147), 3);
        QCOMPARE(u32(actors.actor(9)->record(), 0xe8), quint32(added));
        QVERIFY(actors.service(0x95, {10, 5}, result)); // One-based cell5: lane1/depth1.
        QCOMPARE(u8(actors.actor(10)->record(), 0x147), 2);
        QCOMPARE(actors.actor(10)->pose().actor().position.x, -114.f);
        QVERIFY(actors.actor(0)); // Materialization normalizes the current leader back to slot0.
        QCOMPARE(u8(actors.actor(0)->record(), 0x147), 0);
        QVERIFY(actors.service(0xa1, {0, 0, 0}, result));
        QCOMPARE(result, 1);
        QVERIFY(actors.service(0xa1, {0, 0, 9}, result));
        QCOMPARE(result, 2);
        QVERIFY(actors.service(0xa1, {0, 0, 27}, result));
        QCOMPARE(result, 0);
        const auto saved = actors.actorRecords();
        QVERIFY(actors.service(0x92, {10, 164}, result));
        QCOMPARE(actors.actorRecords(), saved); // Absent classes do not erase a slot.
        const auto scenes = ScenePrograms::load(rom);
        auto inferred =
            SceneParty::infer(scenes.program(0x1f40650 - 0x594284), classes.entries().size());
        QVERIFY(inferred);
        QVERIFY(inferred->deployed);
        QCOMPARE(inferred->encounter.first(), 12); // Dialogue names the Wizard member.
        auto customSpeaker = scenes.program(0x1f40650 - 0x594284);
        for (auto &command : customSpeaker.commands)
            if (command.opcode == 0xbf && command.operands[10] == 12)
                command.operands[10] = 256 + 165;
        QCOMPARE(SceneParty::infer(customSpeaker, 166)->encounter.value(0), 165);
        for (auto &command : customSpeaker.commands)
            if (command.opcode == 0xbf && command.operands[10] == 256 + 165)
                command.operands[10] = 165; // The original NPC cannot identify a roster class.
        QVERIFY(!SceneParty::infer(customSpeaker, 166)->encounter.contains(165));
        auto ordinary =
            SceneParty::infer(scenes.program(0x1fa8bf4 - 0x594284), classes.entries().size());
        QVERIFY(!ordinary); // Independent dynamic story-cast launch remains separate.
        QCOMPARE(Rom::open(path).bytes(), rom.bytes());
    }
    void actorPlacementCoordinates() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        const auto resources = ScenePrograms::load(rom);
        const std::optional<LordlyActorLighting> lighting =
            LordlyActorLighting{{0, 0, 0}, {{200, -200, 50}, {-200, 200, 75}}};
        for (int mode : {0, 2}) {
            auto cameras = SceneCameras::freshModeTwo(rom);
            if (mode == 0) {
                for (const auto &entry : resources.original().entries()) {
                    if (entry.program.resourceClass() != 5 || !resources.canCreateBlank(entry.key))
                        continue;
                    for (const auto &command : entry.program.commands)
                        if (command.opcode == 0x35 || command.opcode == 0x36)
                            cameras.service(0, command.opcode, command.operands);
                    break;
                }
            }
            SceneTransforms transforms;
            transforms.prepareMatrices(rom, cameras.actor(), 20);
            SceneActors actors(rom, mode, 0, [](int, float, float) { return 0.f; });
            int ignored = 0;
            QVERIFY(actors.service(0x14, {0, 1, 0, 0, 40000, 0, 10000, 0, 0}, ignored));
            const auto original = actors.actor(0)->record();
            for (const auto position : {SceneVector{45, 0, 15}, SceneVector{30, 0, 7}}) {
                const auto screen =
                    actors.projectPosition(0, position, cameras, transforms, lighting);
                const auto mapped = actors.positionAt(0, screen, cameras, transforms, lighting);
                const auto verified =
                    actors.projectPosition(0, mapped, cameras, transforms, lighting);
                QVERIFY(QLineF(screen, verified).length() <= .1);
                QVERIFY(std::abs(mapped.x - position.x) < .5 &&
                        std::abs(mapped.z - position.z) < .5);
                QCOMPARE(mapped.y, position.y);
            }
            QCOMPARE(actors.actor(0)->record(), original);
            QVERIFY_THROWS_EXCEPTION(
                Error, actors.positionAt(1, {160, 120}, cameras, transforms, lighting));
        }
    }
    void visibleSpriteSelection() {
        ActorRasterLayer actor;
        actor.slot = 3;
        actor.image = QImage(4, 4, QImage::Format_RGBA8888);
        actor.image.fill(Qt::red);
        actor.plane.mapping = {1, 0, 0, 0, 1, 0, 10, 20, 1};
        actor.plane.clip = {{10, 20}, {14, 20}, {14, 24}, {10, 24}};
        auto sprite = actor;
        sprite.image.fill(Qt::blue);
        sprite.image.setPixelColor(1, 1, Qt::transparent);
        SceneSelection selection;
        selection.actors({actor});
        selection.sprites({sprite});
        QCOMPARE(selection.objectAt({10, 20}).kind, SceneObjectKind::Sprite);
        QCOMPARE(selection.spriteAt({10, 20}), 3);
        QCOMPARE(selection.actorAt({10, 20}), -1);
        QCOMPARE(selection.objectAt({11, 21}).kind, SceneObjectKind::Actor);
        QCOMPARE(selection.actorAt({11, 21}), 3);
        QCOMPARE(selection.spriteAt({11, 21}), -1);
        QCOMPARE(selection.spriteBounds(3), QRectF(10, 20, 4, 4));
        QCOMPARE(selection.actorBounds(3), QRectF(10, 20, 4, 4));
        QVERIFY(selection.bounds({}).isEmpty());
        auto front = actor;
        front.slot = 7;
        front.image.fill(Qt::transparent);
        front.image.setPixelColor(0, 0, Qt::green);
        selection.actors({front});
        QCOMPARE(selection.actorAt({10, 20}), 7);
        QCOMPARE(selection.spriteAt({12, 20}), 3);
        auto scenery = sprite;
        scenery.image.fill(Qt::transparent);
        scenery.image.setPixelColor(2, 0, Qt::black);
        selection.cover(QVector<ActorRasterLayer>{scenery});
        QVERIFY(!selection.objectAt({12, 20}));
        QCOMPARE(selection.spriteAt({13, 20}), 3);
        selection.clip({10, 20, 3, 4});
        QVERIFY(!selection.objectAt({13, 20}));
        QCOMPARE(selection.actorAt({10, 20}), 7);
        auto faded = selection;
        faded.cover(quint8(128));
        QCOMPARE(faded.actorAt({10, 20}), 7);
        faded.cover(quint8(255));
        QVERIFY(!faded.objectAt({10, 20}));
        QVERIFY(!selection.objectAt({-1, 0}));
    }
    void visibleActorSelection() {
        ActorRasterLayer back;
        back.slot = 3;
        back.image = QImage(4, 4, QImage::Format_RGBA8888);
        back.image.fill(Qt::red);
        back.plane.mapping = {1, 0, 0, 0, 1, 0, 10, 20, 1};
        back.plane.clip = {{10, 20}, {14, 20}, {14, 24}, {10, 24}};
        auto front = back;
        front.slot = 7;
        front.image.fill(Qt::blue);
        front.image.setPixelColor(1, 1, Qt::transparent);
        SceneSelection selected;
        selected.actors({back, front});
        QCOMPARE(selected.actorAt({10, 20}), 7);
        QCOMPARE(selected.actorAt({11, 21}), 3);
        QCOMPARE(selected.actorAt({14, 20}), -1);
        QCOMPARE(selected.actorAt({-1, 20}), -1);
        auto shadow = back;
        shadow.slot = 19;
        shadow.shadow = true;
        selected.actors({shadow});
        QCOMPARE(selected.actorAt({10, 20}), 7);
        auto prop = back;
        prop.image.fill(Qt::transparent);
        prop.image.setPixelColor(0, 0, Qt::black);
        selected.cover(QVector<ActorRasterLayer>{prop});
        QCOMPARE(selected.actorAt({10, 20}), -1);
        QCOMPARE(selected.actorAt({11, 21}), 3);
        QImage overlay(320, 240, QImage::Format_RGBA8888);
        overlay.fill(Qt::transparent);
        overlay.setPixelColor(11, 21, Qt::black);
        auto translucent = selected;
        translucent.cover(overlay, .5);
        QCOMPARE(translucent.actorAt({11, 21}), 3);
        selected.cover(overlay);
        QCOMPARE(selected.actorAt({11, 21}), -1);
        selected.clip({0, 0, 12, 240});
        QCOMPARE(selected.actorAt({12, 22}), -1);
        QCOMPARE(selected.actorAt({11, 22}), 7);
        selected.cover(quint8(255));
        QCOMPARE(selected.actorAt({11, 22}), -1);
        // Independent full-frame composition checks the click-pixel rasterizer's
        // clipping and non-affine mapping against the actual renderer.
        front.plane.mapping = {2, .3, .001, -.1, 1.7, .002, 100, 40, 1};
        front.plane.clip = {{100, 41}, {107, 42}, {105, 47}, {99, 46}};
        QImage image(320, 240, QImage::Format_RGBA8888);
        image.fill(Qt::transparent);
        ActorRenderer::paint(image, {front});
        SceneSelection projected;
        projected.actors({front});
        int visible = 0;
        for (int y = 37; y < 52; ++y)
            for (int x = 96; x < 113; ++x) {
                const bool painted = image.pixelColor(x, y).alpha() > 0;
                QCOMPARE(projected.actorAt({x, y}), painted ? 7 : -1);
                visible += painted;
            }
        QVERIFY(visible > 10);
        QCOMPARE(projected.actorAt({320, 240}), -1);
    }
    void rewardPanelAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        QTemporaryDir work;
        QProcess reference;
        reference.start(
            "node", {QFINDTESTDATA("reward-panel-mips.cjs"), path, work.filePath("reward.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("reward.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto cases = QJsonDocument::fromJson(file.readAll()).object()["results"].toArray();
        QCOMPARE(cases.size(), 32);
        for (const auto &value : cases) {
            const auto row = value.toObject();
            ScenePanels panels(rom);
            QVERIFY_THROWS_EXCEPTION(Error, panels.create(6, 34, 320, 240));
            QVERIFY(panels.empty());
            panels.supplyReward(quint16(row["item"].toInt()));
            panels.create(6, 34, 320, 240);
            QCOMPARE(panels.ownerData(6).toHex(), row["data"].toString().toLatin1());
            int tick = 0;
            for (const auto &s : row["states"].toArray()) {
                const auto state = s.toObject();
                if (tick++)
                    panels.advance(quint16(state["input"].toInt()), 0);
                QCOMPARE(panels.query(6), state["status"].toInt());
                QCOMPARE(panels.empty(), state["record"].isNull());
                if (!panels.empty()) {
                    auto record = panels.entities().first().record;
                    for (int at : {0, 4, 0xd0})
                        put32(record, at, 0);
                    QCOMPARE(record.toHex(), state["record"].toString().toLatin1());
                    QCOMPARE(panels.entities().first().payload.toHex(),
                             state["payload"].toString().toLatin1());
                }
                QVector<int> sounds;
                for (const auto &a : state["audio"].toArray())
                    sounds << a.toInt();
                QCOMPARE(panels.audioRequests(), sounds);
            }
        }
        QCOMPARE(ScenePanels::rewardName(rom, 1), QString("Short Sword"));
        QCOMPARE(ScenePanels::rewardName(rom, 0x201), QString("Heal Leaf"));
    }
    void uncapturedAudioFade() {
        LordlyAudioInputs inputs{9, {1}, 0, 1};
        SceneAudio audio(inputs, {32767, 32767, 32767, 32767});
        QVERIFY(audio.service(0xb4, {0, 44, quint32(-637), 30}));
        QCOMPARE(audio.missingGain().value_or(0), 44u);
        for (int i = 0; i < 30; ++i) {
            audio.clearRequests();
            audio.advance();
            QCOMPARE(audio.requests().size(), 1);
            QCOMPARE(audio.requests().first().kind, int(LORDLY_AUDIO_BUS_GAIN_UNKNOWN));
            QCOMPARE(audio.state().remaining, 29 - i);
        }
        QVERIFY(audio.service(0x6e, {0, 0, 1}));
        inputs.voices[0] = 0;
        audio.supplyInputs(inputs);
        audio.advance();
        QVERIFY(!audio.state().envelope_present);
        QCOMPARE(int(audio.state().unknown_gain_mask), 0);
        QCOMPARE(audio.state().gains[1], 32767u);
    }
    void nativeAudioArguments() {
        using D = SceneAudioDelivery;
        // Use a deliberately different indexed pointer to distinguish index 0 from the default.
        QByteArray ram(0x400000, 0);
        put16(ram, 0x22a994, 9);
        for (const auto mode : {0, 11, 12, 13}) {
            put16(ram, 0xe810e, mode);
            SceneAudio audio({0, {}, 0, 1}, {});
            audio.useEntryState(ram);
            for (quint32 request : {0u, 1u, 303u, 0x12340021u, 0x80000001u, 0xffffffffu}) {
                QVERIFY(audio.service(0x6e, {0, 0, request}));
                const auto delivery = audio.lastDelivery().value();
                QCOMPARE(delivery.destination, mode == 12 ? D::Suppressed : D::Queue);
                QCOMPARE(delivery.channel, 0u);
                QCOMPARE(delivery.argument, request);
                QCOMPARE(delivery.stored, mode == 12 ? 0u : request & 0xffffu);
            }
        }
        for (int i = 0; i < 7; ++i)
            put32(ram, 0x22a8a8 + 4 * i, 0x800eb100u + 0x50u * i);
        SceneAudio audio({0, {}, 0, 1}, {});
        audio.useEntryState(ram);
        for (quint32 index = 0; index < 8; ++index) {
            for (quint32 gain : {0u, 128u, 0x10000u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
                QVERIFY(audio.service(0x6f, {index, gain}));
                const auto delivery = audio.lastDelivery().value();
                QCOMPARE(delivery.destination, index == 7 ? D::DefaultGain : D::IndexedGain);
                QCOMPARE(delivery.channel, index == 7 ? 0x800eb0b0u : 0x800eb100u + index * 0x50u);
                QCOMPARE(delivery.argument, gain);
                QCOMPARE(delivery.stored, gain);
            }
        }
        QVERIFY(audio.service(0x6e, {0, 0, 0xff001234}));
        QCOMPARE(audio.lastDelivery()->destination, D::Registered);
        QCOMPARE(audio.lastDelivery()->registerSlot, 1);
        QCOMPARE(audio.lastDelivery()->stored, 0xff001234u);
        put32(ram, 0x22a974, 0x80300000);
        put8(ram, 0x301cb3, 12);
        put32(ram, 0x22a8c4, 0x80302000);
        put16(ram, 0x302000, quint16(-3));
        put16(ram, 0x302002, 6000);
        put16(ram, 0x302004, 4);
        put16(ram, 0x302006, 7);
        audio.useEntryState(ram);
        QVERIFY(!audio.lastDelivery());
        QCOMPARE(audio.requestCount(), 0u);
        QCOMPARE(audio.state().pending[1], 12);
        QCOMPARE(audio.state().step, -3);
        QCOMPARE(audio.state().level, 6000);
        QCOMPARE(audio.state().remaining, 4);
        QCOMPARE(audio.state().group, 7);
    }
    void audioRequestsAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start(
            "node",
            {QFileInfo(QString::fromUtf8(__FILE__)).absoluteDir().filePath("scene-audio-mips.cjs"),
             path, work.filePath("audio.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("audio.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto sequences =
            QJsonDocument::fromJson(file.readAll()).object()["results"].toArray();
        QVERIFY(sequences.size() > 300);
        for (int index = 0; index < sequences.size(); ++index) {
            const auto sequence = sequences[index].toObject();
            LordlyAudioInputs inputs{};
            inputs.route = qint16(sequence["route"].toInt());
            inputs.controller_suppressed = sequence["suppressed"].toInt();
            inputs.scene_present = 1;
            SceneAudio audio(inputs, {6000, 14000, 9000, 21000});
            if (!sequence["indexedGain"].isNull()) {
                const quint32 gain = quint32(sequence["indexedGain"].toInteger());
                audio.setGainReader([gain](quint32 addr) -> std::optional<quint32> {
                    if (addr == 0x800eb440) return gain;
                    return {};
                });
            }
            for (const auto &value : sequence["steps"].toArray()) {
                const auto step = value.toObject();
                for (int i = 0; i < 7; ++i)
                    inputs.voices[i] = quint32(step["voices"].toArray()[i].toInt());
                audio.supplyInputs(inputs);
                audio.clearRequests();
                QVector<quint32> args;
                for (const auto &a : step["args"].toArray())
                    args << quint32(a.toDouble());
                const auto op = quint32(step["op"].toInt());
                if (op)
                    QVERIFY(audio.service(op, args));
                else
                    audio.advance();
                QVector<SceneAudioRequest> expected;
                for (const auto &c : step["calls"].toArray()) {
                    const auto call = c.toObject();
                    expected << SceneAudioRequest{call["kind"].toInt(), call["context"].toInt(),
                                                  quint32(call["value"].toDouble()),
                                                  quint32(call["extra"].toDouble())};
                }
                QVERIFY2(audio.requests() == expected,
                         qPrintable(QString("Audio sequence %1 opcode %2").arg(index).arg(op)));
                const auto &state = audio.state();
                for (int i = 0; i < 3; ++i)
                    QCOMPARE(state.pending[i], quint8(step["pending"].toArray()[i].toInt()));
                QCOMPARE(bool(state.envelope_present), !step["envelope"].isNull());
                if (state.envelope_present) {
                    QByteArray bytes(8, 0);
                    put16(bytes, 0, quint16(state.step));
                    put16(bytes, 2, quint16(state.level));
                    put16(bytes, 4, quint16(state.remaining));
                    put16(bytes, 6, quint16(state.group));
                    QVERIFY2(
                        bytes.toHex() == step["envelope"].toString().toLatin1(),
                        qPrintable(QString("Envelope sequence %1 opcode %2").arg(index).arg(op)));
                }
                for (int i = 0; i < 2; ++i)
                    QCOMPARE(state.gains[i], quint32(step["gains"].toArray()[i].toDouble()));
            }
            const auto before = audio.requests();
            QVERIFY_THROWS_EXCEPTION(Error, audio.service(0x6e, {8, 0, 1}));
            QCOMPARE(audio.requests(), before);
        }
    }
    void currentArmyStoryCast() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            using Row = std::array<int, 4>;
            const QVector<QVector<Row>> armies{
                {},
                {{0x56, 0x56, 100, 0}},
                {{0x61, 0x61, 100, 0},
                 {0x58, 0x58, 100, 0},
                 {0x56, 0x57, 100, 0},
                 {0x54, 0x55, 100, 0},
                 {0x5b, 0x5b, 100, 0},
                 {0x5c, 0x5c, 100, 0}},
                {{0x56, 0x2d, 100, 0},
                 {0x54, 0x54, 0, 0},
                 {0x61, 0x61, 100, 4},
                 {0x58, 0x58, 100, 0},
                 {0x5b, 0x24, 100, 0},
                 {0x5c, 0x2b, 100, 0}},
                {{0x56, 0x56, 0, 0}, {0x57, 0x57, 100, 0}},
                {{0x55, 0x55, 100, 0}, {0x60, 0x60, 100, 0}, {0x57, 0x57, 100, 0}}};
            const QVector<QVector<int>> expected{
                {4, 4, 2, 2, 4, 4, 2, 2, 4, 4},
                {0x56, 0x56, 4, 4, 2, 2, 4, 4, 2, 2},
                {0x56, 0x57, 0x54, 0x55, 0x61, 0x61, 0x58, 0x58, 0x5b, 0x5b},
                {0x58, 0x58, 4, 4, 2, 2, 4, 4, 2, 2},
                {4, 4, 2, 2, 4, 4, 2, 2, 4, 4},
                {0x57, 0x57, 0x55, 0x55, 0x60, 0x60, 4, 4, 2, 2}};
            QJsonArray cases;
            for (int n = 0; n < armies.size(); ++n) {
                QByteArray memory(0x400000, 0);
                put8(memory, 0x193bc0 + 56 + 17, 5);
                put8(memory, 0x193bc0 + 56 + 18, 5);
                put8(memory, 0x193bc0 + 56 + 19, 1);
                for (int i = 0; i < armies[n].size(); ++i) {
                    const int at = 0x193bc0 + (i + 2) * 56;
                    const auto row = armies[n][i];
                    put8(memory, at + 17, quint8(row[0]));
                    put8(memory, at + 18, quint8(row[1]));
                    put16(memory, at + 24, quint16(row[2]));
                    put8(memory, at + 51, quint8(row[3]));
                }
                const auto save = SaveDocument::open(rom, memory);
                const auto cast = SceneStoryCast::army(rom, save, 165);
                QJsonArray values;
                for (int i = 0; i < 5; ++i) {
                    QCOMPARE(int(cast[i].primary), expected[n][i * 2]);
                    QCOMPARE(int(cast[i].secondary), expected[n][i * 2 + 1]);
                    values << int(cast[i].primary) << int(cast[i].secondary);
                }
                QCOMPARE(save.serialize(), memory);
                cases << QJsonObject{
                    {"roster", QString::fromLatin1(memory.mid(0x193bc0, 5600).toHex())},
                    {"cast", values}};
            }
            QTemporaryDir work;
            const auto pathToCases = work.filePath("army-casts.json");
            atomicWrite(
                pathToCases,
                QJsonDocument(QJsonObject{{"program", QString::fromLatin1(
                                                          SceneEvents::readRow(rom, 67).toHex())},
                                          {"cases", cases}})
                    .toJson());
            QProcess reference;
            reference.start("node", {QFINDTESTDATA("story-cast-army-mips.cjs"), pathToCases});
            QVERIFY(reference.waitForFinished(30000));
            QVERIFY2(!reference.exitCode(), reference.readAllStandardError().constData());
            qInfo().noquote() << reference.readAllStandardOutput();
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void storyCastLaunch() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        const auto directors = Directors::load(rom);
        int supported = 0;
        for (const auto &r : directors.entries())
            supported += SceneStoryCast::supports(r.program);
        QCOMPARE(supported, 18);
        const auto resource = directors.entries().value(0x1fa8bf4 - 0x594284);
        QVERIFY(SceneStoryCast::supports(resource.program));
        const auto source = resource.program.encode();
        const std::array<StoryCastMember, 5> casts[]{
            SceneStoryCast::sample(), {{{0x54, 0x55}, {0x56, 0x57}, {0x61, 0x61}, {4, 4}, {2, 2}}}};
        for (const auto &cast : casts) {
            ScenePlaybackStart start;
            start.mode = 2;
            start.sceneFlags = 0;
            start.translations = SceneStoryCast::translations(cast);
            ScenePlayback scene(rom, directors, resource.selectors.first(), start,
                                SceneCameras::freshModeTwo(rom),
                                [](int, float, float) { return 0.f; });
            scene.actors().supplyBodyRows(QVector<QByteArray>(28, QByteArray(248, 0)));
            for (int tick = 0; tick < 5; ++tick) {
                const auto result = scene.advance(
                    [](LordlySceneService) { return true; },
                    [](quint32 op, const QVector<quint32> &, int &) { return op == 0x80000006U; });
                QVERIFY2(result == ScenePlayback::Advanced, qPrintable(scene.reason()));
                if (scene.actors().actor(0) &&
                    u32(scene.actors().actor(0)->record(), 0xe8) == cast[0].primary)
                    break;
            }
            for (int slot = 0; slot < 5; ++slot) {
                QVERIFY(scene.actors().actor(slot));
                const auto actor = scene.actors().actor(slot)->record();
                QCOMPARE(u32(actor, 0xe8), quint32(cast[slot].primary));
                QCOMPARE(u32(actor, 0xec), quint32(cast[slot].secondary));
                const auto command =
                    std::find_if(resource.program.commands.cbegin(),
                                 resource.program.commands.cend(), [&](const DirectorCommand &c) {
                                     return c.opcode == 0x14 && c.operands[0] == quint32(slot);
                                 });
                QVERIFY(command != resource.program.commands.cend());
                for (int i = 0; i < 3; ++i)
                    QCOMPARE(std::bit_cast<float>(u32(actor, 0x11c + i * 4)),
                             float(qint32(command->operands[4 + i])) / 1000.f);
            }
        }
        QCOMPARE(resource.program.encode(), source);
        auto invalid = SceneStoryCast::sample();
        invalid[0].primary = 0x33;
        QVERIFY_THROWS_EXCEPTION(Error, SceneStoryCast::translations(invalid));
    }
    void savedStoryCast() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            QTemporaryDir work;
            QProcess generator;
            generator.start("node", {QFINDTESTDATA("story-cast-save-mips.cjs"), work.path()});
            QVERIFY(generator.waitForFinished(30000));
            QVERIFY2(generator.exitCode() == 0, generator.readAllStandardError().constData());
            qInfo().noquote() << generator.readAllStandardOutput();
            auto read = [&](const QString &name) {
                QFile f(work.filePath(name));
                if (!f.open(QIODevice::ReadOnly))
                    throw Error("Missing saved-cast fixture");
                return f.readAll();
            };
            QByteArray battery(0x10000, char(0x6d));
            for (int slot : {0, 1}) {
                const int at = int(lc_save_record_offset(slot, 0));
                battery[at + 12] = 0;
                battery.replace(at + 0x2a, 6180, read(QString("cast-%1.bin").arg(slot)));
                QVERIFY(lc_save_record_seal(reinterpret_cast<unsigned char *>(battery.data() + at),
                                            lc_save_record_size(slot, 0), slot, 0));
            }
            auto swapped = battery, expanded = battery;
            for (int i = 0; i < swapped.size(); i += 4) {
                std::swap(swapped[i], swapped[i + 3]);
                std::swap(swapped[i + 1], swapped[i + 2]);
            }
            QVERIFY(lc_save_expand_image(reinterpret_cast<unsigned char *>(expanded.data()),
                                         unsigned(expanded.size())));
            const std::array<StoryCastMember, 5> expected[]{
                {{{0x54, 0x55}, {0x56, 0x57}, {0x61, 0x61}, {4, 4}, {2, 2}}},
                SceneStoryCast::sample()};
            for (const auto &input : {battery, swapped, expanded}) {
                auto save = SaveDocument::open(rom, input);
                for (int slot : {0, 1}) {
                    save.selectSlot(slot);
                    const auto memory = save.memory();
                    const auto cast = SceneStoryCast::saved(save, 165);
                    const auto translations = SceneStoryCast::translations(cast);
                    for (int i = 0; i < 5; ++i) {
                        QCOMPARE(cast[i].primary, expected[slot][i].primary);
                        QCOMPARE(cast[i].secondary, expected[slot][i].secondary);
                        QCOMPARE(translations.values[i + 1], quint16(expected[slot][i].primary));
                        QCOMPARE(translations.values[i + 6], quint16(expected[slot][i].secondary));
                    }
                    QCOMPARE(save.memory(), memory);
                    QCOMPARE(save.serialize(), input);
                }
            }
            const auto raw = read("cast-0-ram.bin");
            const auto saved = SceneStoryCast::saved(SaveDocument::open(rom, raw), 165);
            QCOMPARE(saved[0].primary, quint8(0x54));
            QCOMPARE(saved[0].secondary, quint8(0x55));
            auto invalid = raw;
            invalid[0x19367c] = 0;
            QVERIFY_THROWS_EXCEPTION(Error,
                                     SceneStoryCast::saved(SaveDocument::open(rom, invalid), 165));
            invalid = raw;
            put8(invalid, 0x193681, 255);
            QVERIFY_THROWS_EXCEPTION(Error,
                                     SceneStoryCast::saved(SaveDocument::open(rom, invalid), 165));
            QVERIFY_THROWS_EXCEPTION(Error,
                                     SceneStoryCast::saved(SaveDocument::open(rom, raw), 32));
            QCOMPARE(Rom::open(path).bytes(), rom.bytes());
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void confirmationPanelsAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFINDTESTDATA("confirmation-panels-mips.cjs"), path,
                                 work.filePath("confirmations.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("confirmations.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto cases = QJsonDocument::fromJson(file.readAll()).object()["results"].toArray();
        QCOMPARE(cases.size(), 30);
        int snapshots = 0;
        for (const auto &v : cases) {
            const auto row = v.toObject();
            ScenePanels panels(rom);
            const auto layout = row["layout"].toArray();
            for (const auto &part : layout) {
                const auto a = part.toArray();
                panels.create(a[0].toInt(), a[1].toInt(), 320, 240);
            }
            int tick = 0;
            for (const auto &stepValue : row["steps"].toArray()) {
                const auto step = stepValue.toObject();
                if (!step["released"].isNull())
                    panels.release(step["released"].toInt());
                else if (tick)
                    panels.advance(quint16(step["action"].toInt()), quint16(step["dir"].toInt()));
                const auto queries = step["queries"].toArray(), records = step["records"].toArray();
                for (int i = 0; i < layout.size(); ++i)
                    QVERIFY2(
                        panels.query(layout[i].toArray()[0].toInt()) == queries[i].toInt(),
                        qPrintable(QString("Snapshot %1 slot %2 actual %3 expected %4 layout %5")
                                       .arg(snapshots)
                                       .arg(layout[i].toArray()[0].toInt())
                                       .arg(panels.query(layout[i].toArray()[0].toInt()))
                                       .arg(queries[i].toInt())
                                       .arg(QString::fromUtf8(
                                           QJsonDocument(layout).toJson(QJsonDocument::Compact)))));
                QCOMPARE(panels.entities().size(), records.size());
                for (int i = 0; i < records.size(); ++i) {
                    const auto expected = records[i].toObject();
                    auto record = panels.entities()[i].record;
                    for (const int at : {0, 4, 0xd0})
                        put32(record, at, 0);
                    QVERIFY2(
                        record.toHex() == expected["record"].toString().toLatin1(),
                        qPrintable(QString("Snapshot%1 entity%2 record").arg(snapshots).arg(i)));
                    QCOMPARE(panels.entities()[i].payload.toHex(),
                             expected["payload"].toString().toLatin1());
                }
                if (step["released"].isNull()) {
                    QVector<int> audio;
                    for (const auto &a : step["audio"].toArray())
                        audio << a.toInt();
                    QCOMPARE(panels.audioRequests(), audio);
                }
                ++tick;
                ++snapshots;
            }
        }
        QCOMPARE(ScenePanels::confirmationChoice(rom, 0), QString("Yes"));
        QCOMPARE(ScenePanels::confirmationChoice(rom, 1), QString("No"));
        auto edited = rom.bytes();
        edited.replace(0x65d10, 4, QByteArray("Yup\0", 4));
        edited.replace(0x65d14, 4, QByteArray("Nah\0", 4));
        const auto alternate = Rom::fromBytes(edited);
        QCOMPARE(ScenePanels::confirmationChoice(alternate, 0), QString("Yup"));
        QCOMPARE(ScenePanels::confirmationChoice(alternate, 1), QString("Nah"));
        edited.replace(0x65d10, 4, QByteArray("ABCD", 4));
        QVERIFY_THROWS_EXCEPTION(Error, ScenePanels::confirmationChoice(Rom::fromBytes(edited), 0));
        QVERIFY_THROWS_EXCEPTION(Error, ScenePanels::confirmationChoice(rom, 2));
        qInfo() << snapshots << "original confirmation entity/payload/query snapshots agree";
    }
    void actorProfileAndRosterSource() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("US Rev 0 ROM required");
        const auto rom = Rom::open(path);
        SceneActors actors(rom, 2, 0);
        int value = 100;
        auto query = [&](int op) {
            if (!actors.service(op, {0, 0, 3}, value))
                throw Error("Missing actor service");
            return value;
        };
        QCOMPARE(query(0x90), -1);
        QCOMPARE(query(0xa1), 0);
        actors.service(0x14, {3, 30, 1, 2, 0, 0, 0, 0, 0}, value);
        auto actor = actors.actor(3)->record();
        put8(actor, 0x147, 255);
        actors.supplyActor(3, actor);
        QCOMPARE(query(0xa1), 0);
        put8(actor, 0x147, 2);
        actors.supplyActor(3, actor);
        QVector<QByteArray> rows(20, QByteArray(248, 0));
        actors.supplyBodyRows(rows);
        QCOMPARE(query(0x90), -1);
        for (bool deployed : {false, true}) {
            put32(rows[2], 0x48, 2);
            put8(rows[2], 0xf6, 7);
            put32(rows[2], 0x40, deployed ? 256 : 0);
            const int gender = deployed ? 2 : 1;
            actors.supplyMemberGender(deployed, 7, gender);
            for (int alignment : {0, 32, 33, 65, 66, 98, 99, 255}) {
                put8(rows[2], 0x34, alignment);
                actors.supplyBodyRows(rows);
                QCOMPARE(query(0xa1), deployed ? 2 : 1);
                QCOMPARE(query(0x90), gender * 3 + std::min(alignment, 98) / 33);
            }
        }
        put32(rows[2], 0x48, 0x56);
        actors.supplyBodyRows(rows);
        QCOMPARE(query(0x90), 5);
        put32(rows[2], 0x48, 0x7c);
        actors.supplyBodyRows(rows);
        QCOMPARE(query(0x90), 1);
    }
    void reportUnitLabelArtwork() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("US Rev 0 ROM required");
        const auto rom = Rom::open(path);
        SceneReportArt art(rom);
        const auto unpack = [&](quint32 key) {
            const auto packed = fieldResource(rom, key);
            return decodeLzss(packed.mid(4), u32(packed, 0));
        };
        const auto pixels = unpack(0x1dfa632), palette = unpack(0x1dfb536);
        const int texels[]{0x1120, 0x12a0, 0x0da0, 0x0f20};
        const int palettes[]{0x120, 0x140, 0xe0, 0x100};
        for (quint32 callback : {0x8017c584U, 0x8023b704U, 0x8023b9b4U}) {
            for (int key = 0; key <= 4; ++key) {
                QImage actual(120, 80, QImage::Format_ARGB32);
                actual.fill(Qt::transparent);
                QImage expected = actual;
                QByteArray record(232, 0), content(0x604, 0);
                put32(record, 8, callback);
                put32(content, 0x600, (key << 16) | 19);
                QPainter painter(&actual);
                art.decorations(painter, {30, 40, 70, 35}, 19, record, content, false, 0);
                painter.end();
                if (key && callback != 0x8023b9b4U) {
                    const int width = key == 4 ? 64 : 48, height = key == 2 ? 8 : 16;
                    for (int y = 0; y < height; ++y)
                        for (int x = 0; x < width - 1; ++x) {
                            const int packed = u8(pixels, texels[key-1] + (width*y+x)/2);
                            const int index = (x & 1) ? packed & 15 : packed >> 4;
                            const int c = u16(palette, palettes[key-1] + 2*index);
                            if (c & 1) {
                                auto channel = [c](int shift) { return (((c >> shift) & 31)*255+15)/31; };
                                expected.setPixel(36+x, 39-height/2+y, qRgb(channel(11),channel(6),channel(1)));
                            }
                        }
                }
                QCOMPARE(actual, expected);
            }
        }
    }
    void reportArtworkFromOpenRom() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("US Rev 0 ROM required");
        const auto rom = Rom::open(path);
        auto render = [](const Rom &source) {
            ScenePanels panels(source);
            panels.setReportArtwork({});
            panels.createArmy(1, 5);
            panels.createArmy(0, 4);
            panels.createArmy(6, 13);
            panels.replaceArmyHelp(1, 1);
            for (int i = 0; i < 32; ++i)
                panels.advanceArmy(0, 0);
            return panels.render();
        };
        const auto original = render(rom);
        QSet<QRgb> grain;
        for (int y = 72; y < 80; ++y)
            for (int x = 140; x < 230; ++x)
                grain.insert(original.pixel(x, y));
        QVERIFY(grain.size() >= 5);
        auto edited = rom.bytes();
        for (int i = 1; i < 4; ++i)
            put16(edited, 0x66b88 + 2 * i, 0xf801);
        const auto recolored = render(Rom::fromBytes(edited));
        QCOMPARE(original.copy(140, 72, 90, 8), recolored.copy(140, 72, 90, 8));
        for (const QRect box :
             {QRect(32, 24, 100, 14), QRect(54, 100, 44, 14), QRect(198, 100, 88, 14)}) {
            int changed = 0;
            for (int y = box.top(); y <= box.bottom(); ++y)
                for (int x = box.left(); x <= box.right(); ++x)
                    if (original.pixel(x, y) != recolored.pixel(x, y)) {
                        ++changed;
                        QCOMPARE(recolored.pixelColor(x, y), QColor(Qt::red));
                    }
            QVERIFY(changed > 25);
        }
    }
    void armyMenuHelpAndClosing() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("US Rev 0 ROM required");
        ScenePanels panels(Rom::open(path));
        panels.supplyArmyFlag(true);
        panels.createArmy(1, 5);
        panels.createArmy(0, 4);
        QCOMPARE(panels.query(6), -5);
        auto text = [&] {
            for (const auto &e : panels.entities())
                if (u32(e.payload, 0x600) == 5) {
                    QByteArray result;
                    for (int k = 0; k < u8(e.payload, 0x5f5); ++k)
                        result += e.payload.constData() + u32(e.payload, 0x530 + 4 * k);
                    return result;
                }
            return QByteArray{};
        };
        panels.replaceArmyHelp(1, 0);
        QVERIFY(text().contains("Knowledge is a strong weapon"));
        panels.supplyArmySubject(0xdc, {{0x6d, "Subject"}}, "Selected");
        panels.replaceArmyHelp(1, 7);
        QVERIFY(text().contains("Subject"));
        for (int section : {8, 9}) {
            panels.replaceArmyHelp(1, section);
            QVERIFY(text().contains("Selected"));
        }
        panels.supplyArmySubject(0x51, {{0x53, "Fallback"}}, {});
        panels.replaceArmyHelp(1, 7);
        QVERIFY(text().contains("Fallback"));
        panels.supplyArmySubject(0x4d, {}, {});
        panels.replaceArmyHelp(1, 7);
        QVERIFY(text().contains("Saldian"));
        for (int tick = 0; tick < 32 && u16(panels.entities().last().record, 0x18) != 255; ++tick)
            panels.advanceArmy(0, 0);
        QCOMPARE(u16(panels.entities().last().record, 0x18), 255);
        QCOMPARE(u8(panels.entities().last().payload, 0x5f0), 6);
        QCOMPARE(u8(panels.entities().last().record, 0x25), 4);
        panels.advanceArmy(0, 0x400);
        QCOMPARE(u8(panels.entities().last().record, 0x22), 1);
        panels.advanceArmy(0x8000, 0);
        QCOMPARE(panels.query(0), 1);
        panels.closeArmy(1, true);
        QCOMPARE(panels.query(1), -6);
        panels.release(1);
        QCOMPARE(panels.query(1), -5);
    }
    void retailHostHelpers() {
        // Digest captured with the original class comparison and sprite stride C.
        QByteArray results;
        for (int a = 0; a < 256; ++a)
            for (int b = 0; b < 256; ++b)
                results.append(char(lordly_roster_same(a, b)));
        for (int format = -1; format <= 4; ++format)
            for (int width = 0; width <= 4096; ++width)
                results += QByteArray::number(lordly_image_stride(format, width)) + ',';
        QCOMPARE(sha256(results), QByteArray("38471d7f6261676c25c26a9b37b09e5ab701545361e9bf40b0b57753a38b92dc"));
    }
    void chapterCardRetailFrames() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("US Rev 0 ROM required");
        const auto rom = Rom::open(path);
        // Golden samples from the four accepted C routines at 05a011be.
        constexpr int durations[] = {263, 258, 289, 291, 248};
        QCryptographicHash frames(QCryptographicHash::Sha256);
        for (int selector = 1073; selector <= 1077; ++selector) {
            SceneChapterCard card(rom, selector, 0, 0);
            card.startFade();
            for (int i = 0; i < 85; ++i) card.advance();
            card.startReveal();
            int tick = 0;
            for (; tick < 600; ++tick) {
                if (tick % 13 == 0 || !card.revealing()) {
                    const auto frame = card.render();
                    frames.addData(QByteArrayView(frame.constBits(), frame.sizeInBytes()));
                }
                if (!card.revealing()) break;
                card.advance();
            }
            QCOMPARE(tick, durations[selector - 1073]);
        }
        QCOMPARE(frames.result().toHex(), QByteArray("9ff720ea3ce45148d6f139dd6873b8804b4cb2b755340a4d05d221344ee347e7"));
    }
    void chapterCardImagesAndReveal() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("US Rev 0 ROM required");
        const auto rom = Rom::open(path);
        SceneChapterCard chapter(rom, 1073, 0, 0);
        chapter.startFade();
        const auto dark = chapter.render();
        for (int i = 0; i < 85; ++i)
            chapter.advance();
        const auto initial = chapter.render();
        QVERIFY(dark != initial);
        QVERIFY(!chapter.revealing());
        chapter.startReveal();
        QVERIFY(chapter.revealing());
        for (int i = 0; i < 32; ++i)
            chapter.advance();
        const auto progress = chapter.render();
        QVERIFY(progress != initial);
        int ticks = 32;
        while (chapter.revealing() && ticks++ < 500)
            chapter.advance();
        QVERIFY(!chapter.revealing());
        QVERIFY(chapter.render() != progress);
        SceneChapterCard first(rom, 1078, 20, 0), alias(rom, 1078, 21, 0), second(rom, 1078, 23, 0);
        const auto before = first.render(), other = second.render();
        QCOMPARE(before, alias.render());
        QVERIFY(before.copy(0, 110, 320, 30) != other.copy(0, 110, 320, 30));
        QCOMPARE(before.copy(0, 0, 320, 55), other.copy(0, 0, 320, 55));
        first.advance();
        QVERIFY(first.render() != before);
    }
    void panelsNativeReference() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        int snapshots = 0;
        auto normalized = [](QByteArray r) {
            for (int at : {0, 4, 0xd0})
                put32(r, at, 0);
            return r;
        };
        for (const auto name : {"cutscene-map-menu.json", "cutscene-map-option-menu.json"}) {
            QFile f(QFINDTESTDATA(QString("support/fixtures/") + name));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const auto rows = QJsonDocument::fromJson(f.readAll()).object()["cases"].toArray();
            for (const auto &v : rows) {
                const auto row = v.toObject();
                ScenePanels panels(rom);
                const int preset = row["preset"].toInt(QString(name).contains("option") ? 3 : 33);
                panels.create(4, preset, row["width"].toInt(), row["height"].toInt());
                if (row["replacement"].toBool())
                    panels.create(4, 3, row["width"].toInt(), row["height"].toInt());
                QVector<int> audio;
                const auto states = row["states"].toArray();
                for (int i = 0; i < states.size(); ++i) {
                    if (i == states.size() - 1)
                        panels.release(4);
                    else if (i) {
                        panels.advance(
                            i - 1 == row["press"].toInt() ? row["mask"].toInt() : 0,
                            row["directions"].toObject()[QString::number(i - 1)].toInt());
                        audio += panels.audioRequests();
                    }
                    const auto s = states[i].toObject();
                    QCOMPARE(panels.query(4), qint32(quint32(s["query"].toInteger())));
                    QCOMPARE(panels.query(5), -5);
                    QCOMPARE(!panels.empty(), s["attached"].toBool());
                    if (!panels.empty()) {
                        const auto expected =
                            QByteArray::fromHex(s["entityHex"].toString().toLatin1());
                        QVERIFY2(normalized(panels.entities().first().record) ==
                                     normalized(expected),
                                 qPrintable(
                                     QString("%1 preset%2 state%3 actual%4 expected%5")
                                         .arg(name)
                                         .arg(preset)
                                         .arg(i)
                                         .arg(normalized(panels.entities().first().record).toHex(),
                                              normalized(expected).toHex())));
                        auto payload = QByteArray::fromHex(s["payloadHex"].toString().toLatin1());
                        for (int at = 0x530; at < 0x5f0; at += 4)
                            if (u32(payload, at))
                                put32(payload, at,
                                      u32(payload, at) - quint32(s["payload"].toInteger()));
                        QCOMPARE(panels.entities().first().payload, payload);
                    }
                    if (s.contains("entities")) {
                        const auto entities = s["entities"].toArray();
                        QCOMPARE(panels.entities().size(), entities.size());
                        for (int j = 0; j < entities.size(); ++j)
                            QCOMPARE(
                                normalized(panels.entities()[j].record),
                                normalized(QByteArray::fromHex(
                                    entities[j].toObject()["recordHex"].toString().toLatin1())));
                    }
                    ++snapshots;
                }
                QVector<int> expectedAudio;
                for (const auto &a : row["audio"].toArray())
                    expectedAudio << a.toInt();
                QCOMPARE(audio, expectedAudio);
            }
        }
        ScenePanels panels(rom);
        panels.create(0, 33, 240, 144);
        const auto before = panels.entities().first().record;
        QVERIFY_THROWS_EXCEPTION(Error, panels.create(0, 99, 240, 144));
        QCOMPARE(panels.entities().first().record, before);
        auto copy = panels;
        copy.advance(0, 0);
        QCOMPARE(panels.entities().first().record, before);
        QVERIFY(copy.entities().first().record != before);
        qInfo() << snapshots << "original panel snapshots and audio requests agree";
    }
    void screenCropAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node",
                        {QFINDTESTDATA("screen-crop-mips.cjs"), path, work.filePath("crop.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("crop.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["rows"].toArray();
        QCOMPARE(rows.size(), 128);
        int snapshots = 0;
        for (const auto &v : rows) {
            SceneCrop crop;
            for (const auto &s : v.toObject()["steps"].toArray()) {
                const auto step = s.toObject();
                if (step.contains("start")) {
                    QVector<quint32> args;
                    for (const auto &a : step["start"].toArray())
                        args << quint32(a.toInteger());
                    crop.start(args);
                } else {
                    crop.draw();
                    const auto scissor = step["scissor"].toArray();
                    QCOMPARE(crop.scissor()[0], quint32(scissor[0].toInteger()));
                    QCOMPARE(crop.scissor()[1], quint32(scissor[1].toInteger()));
                }
                QCOMPARE(crop.record(), QByteArray::fromHex(step["record"].toString().toLatin1()));
                QCOMPARE(int(crop.active()), step["query"].toInt());
                ++snapshots;
            }
        }
        SceneCrop crop;
        crop.start({0xffffffff, 0xffffffff, 0, 0, 4, 1});
        const auto record = crop.record();
        QVERIFY_THROWS_EXCEPTION(Error, crop.start({1, 2}));
        QCOMPARE(crop.record(), record);
        auto copy = crop;
        copy.draw();
        QCOMPARE(crop.record(), record);
        QVERIFY(copy.record() != record);
        qInfo() << snapshots << "original crop records, queries and scissor commands agree";
    }
    void displayControlAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start(
            "node", {QFINDTESTDATA("display-state-mips.cjs"), path, work.filePath("display.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("display.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["rows"].toArray();
        QCOMPARE(rows.size(), 36);
        int snapshots = 0;
        for (const auto &v : rows) {
            const auto row = v.toObject(), initial = row["initial"].toObject();
            LordlyDisplayState state{quint32(initial["request"].toInteger()),
                                     quint32(initial["outstanding"].toInteger()),
                                     quint8(initial["black"].toBool())};
            for (const auto &value : row["steps"].toArray()) {
                const auto step = value.toObject();
                const auto kind = step["kind"].toString();
                if (kind == "black")
                    QCOMPARE(lordly_display_black(&state) != 0, step["accepted"].toBool());
                else if (kind == "request")
                    lordly_display_reveal(&state);
                else if (kind == "submit")
                    ++state.outstanding;
                else if (kind == "complete")
                    lordly_display_complete(&state, quint16(step["event"].toInt()));
                QCOMPARE(state.reveal_request, quint32(step["request"].toInteger()));
                QCOMPARE(state.outstanding, quint32(step["outstanding"].toInteger()));
                QCOMPARE(state.black != 0, step["black"].toBool());
                ++snapshots;
            }
        }
        SceneDisplay display;
        QImage frame(4, 3, QImage::Format_RGBA8888);
        frame.fill(QColor(10, 90, 210, 173));
        const auto original = frame.copy();
        display.submit();
        QVERIFY(!display.blackout());
        display.complete();
        QVERIFY(display.blackout());
        auto hidden = display.present(frame);
        QCOMPARE(hidden.pixelColor(1, 1), QColor(Qt::black));
        QCOMPARE(frame, original);
        display.requestReveal();
        QVERIFY(display.black());
        QCOMPARE(display.present(frame), hidden);
        display.submit();
        display.complete(8);
        QVERIFY(display.black());
        QCOMPARE(display.request(), 128U);
        display.submit();
        auto before = display;
        display.complete();
        QVERIFY(!display.black());
        QVERIFY(before.black());
        QCOMPARE(display.present(frame), original);
        QVERIFY_THROWS_EXCEPTION(Error, display.complete());
        QVERIFY_THROWS_EXCEPTION(Error, display.complete(2));
        qInfo() << snapshots << "original display requests, task counts and VI black states agree";
    }
    void controllerQueryPlayback() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto scenes = ScenePrograms::load(rom);
        struct Query { quint16 pressed; quint32 mask, expected; bool enters; };
        for (const auto &q : {Query{0, 0x8000, 0, false}, Query{0x8000, 0x8000, 0, true},
                              Query{0x4000, 0x8000, 1, true}, Query{0x8000, 0, 0x8000, true},
                              Query{0xffff, 0x10000, 1, true}}) {
            const QVector<quint32> words{0x56, 0x57, 0, q.expected, q.mask, 1,
                                         0x80000002U, 0, 0x80000000U, 0x80000001U, 0xff000006U};
            QByteArray script(words.size() * 4, 0);
            for (int i = 0; i < words.size(); ++i) put32(script, i * 4, words[i]);
            scenes.replace(SceneId(scenes.original().selectors()[0]), script);
            ScenePlayback scene(rom, scenes.runtimeDirectors(), 0, {}, SceneCameras::freshModeTwo(rom));
            scene.setImageInput({}, q.pressed);
            scene.director().setCounter(0);
            QCOMPARE(scene.advance(), ScenePlayback::Advanced);
            QCOMPARE(scene.director().state().counter, quint32(q.enters));
        }
    }
    void displayControlPlayback() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto scenes = ScenePrograms::load(rom);
        QVector<quint32> words{0x84, 0,           0x80000000U, 0x85,
                               0,    0x80000000U, 0x80000001U, 0xff000006U};
        QByteArray source(words.size() * 4, 0);
        for (int i = 0; i < words.size(); ++i)
            put32(source, i * 4, words[i]);
        scenes.replace(SceneId(scenes.original().selectors()[0]), source);
        ScenePlayback scene(rom, scenes.runtimeDirectors(), 0, {}, SceneCameras::freshModeTwo(rom));
        scene.director().setCounter(1);
        scene.display().submit();
        QCOMPARE(scene.advance(), ScenePlayback::Suspended);
        QVERIFY(!scene.display().black());
        QCOMPARE(scene.director().state().counter, 2U);
        scene.display().complete();
        QCOMPARE(scene.advance(), ScenePlayback::Advanced);
        QCOMPARE(scene.director().state().counter, 2U);
        QVERIFY(scene.display().black());
        QCOMPARE(scene.advance(), ScenePlayback::Advanced);
        QVERIFY(scene.display().black());
        QCOMPARE(scene.display().request(), 128U);
        auto checkpoint = scene;
        scene.display().submit();
        scene.display().complete();
        QVERIFY(!scene.display().black());
        QVERIFY(checkpoint.display().black());
        checkpoint.display().submit();
        checkpoint.display().complete();
        QCOMPARE(checkpoint.display().request(), scene.display().request());
    }
    void titleRevealAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start(
            "node", {QFINDTESTDATA("title-reveal-mips.cjs"), path, work.filePath("title.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("title.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["rows"].toArray();
        QCOMPARE(rows.size(), 256);
        int snapshots = 0;
        for (const auto &v : rows) {
            const auto row = v.toObject();
            SceneTitleReveal reveal;
            for (const auto &s : row["steps"].toArray()) {
                const auto step = s.toObject();
                if (step.contains("start")) {
                    QVector<quint32> args;
                    for (const auto &a : step["start"].toArray())
                        args << quint32(a.toInteger());
                    reveal.start(args);
                } else
                    reveal.advance();
                QCOMPARE(reveal.record(),
                         QByteArray::fromHex(step["record"].toString().toLatin1()));
                QCOMPARE(int(reveal.active()), step["query"].toInt());
                const bool high = row["high"].toInt() != 0;
                if (step["fault"].toBool()) {
                    QVERIFY_THROWS_EXCEPTION(Error, reveal.rectangles(high));
                } else {
                    const auto expected = step["words"].toArray();
                    const auto actual = reveal.rectangles(high);
                    for (int i = 0; i < expected.size(); ++i)
                        QCOMPARE(actual[i], quint32(expected[i].toInteger()));
                    const auto before = reveal.record();
                    QCOMPARE(reveal.rectangles(high), actual);
                    QCOMPARE(reveal.record(), before);
                }
                ++snapshots;
            }
        }
        SceneTitleReveal reveal;
        reveal.start({0, 240, 80, 160, 4, 1});
        reveal.advance();
        const auto before = reveal.record();
        QVERIFY_THROWS_EXCEPTION(Error, reveal.start({1, 2}));
        QCOMPARE(reveal.record(), before);
        auto copy = reveal;
        copy.advance();
        QCOMPARE(reveal.record(), before);
        QVERIFY(copy.record() != before);
        const auto image = reveal.render(false);
        QCOMPARE(image.pixelColor(160, 19), QColor(Qt::black));
        QCOMPARE(image.pixelColor(160, 20).alpha(), 0);
        QCOMPARE(image.pixelColor(160, 219).alpha(), 0);
        QCOMPARE(image.pixelColor(160, 220), QColor(Qt::black));
        QCOMPARE(image.pixelColor(319, 0).alpha(), 0);
        QCOMPARE(image.pixelColor(160, 239).alpha(), 0);
        qInfo() << snapshots << "original title records, queries and rectangle packets agree";
    }
    void titleRevealPlayback() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto scenes = ScenePrograms::load(rom);
        const SceneId id(scenes.original().selectors()[0]);
        QVector<quint32> words{0x3b, 0, 240,         80,          160,        4,
                               1,    0, 0x80000000U, 0xb8,        0,          0x80000000U,
                               0xb7, 0, 0x80000000U, 0x80000001U, 0xff000006U};
        QByteArray source(words.size() * 4, 0);
        for (int i = 0; i < words.size(); ++i)
            put32(source, i * 4, words[i]);
        scenes.replace(id, source);
        ScenePlaybackStart start;
        start.mode = 2;
        ScenePlayback scene(rom, scenes.runtimeDirectors(), 0, start,
                            SceneCameras::freshModeTwo(rom));
        scene.director().setCounter(1);
        QCOMPARE(scene.advance({}, {}, 10000, 1), ScenePlayback::Budget);
        QCOMPARE(scene.director().state().counter, 2U);
        QVERIFY(scene.titleReveal().record().isEmpty());
        QCOMPARE(scene.advance({}, {}, 10000, 1), ScenePlayback::Budget);
        QCOMPARE(scene.director().state().counter, 2U);
        QCOMPARE(u16(scene.titleReveal().record(), 8), quint16(0));
        QCOMPARE(scene.advance({}, {}, 10000, 1), ScenePlayback::Advanced);
        QCOMPARE(u16(scene.titleReveal().record(), 8), quint16(1));
        QVERIFY(!scene.highResolution());
        auto checkpoint = scene;
        QCOMPARE(scene.advance(), ScenePlayback::Advanced);
        QVERIFY(scene.highResolution());
        QCOMPARE(u16(scene.titleReveal().record(), 8), quint16(2));
        QCOMPARE(checkpoint.advance(), ScenePlayback::Advanced);
        QCOMPARE(checkpoint.titleReveal().record(), scene.titleReveal().record());
        QCOMPARE(checkpoint.highResolution(), scene.highResolution());
        QCOMPARE(scene.advance(), ScenePlayback::Advanced);
        QVERIFY(!scene.highResolution());
        QCOMPARE(u16(scene.titleReveal().record(), 8), quint16(3));
    }
    void irisPlaybackLifecycle() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            auto scenes = ScenePrograms::load(rom);
            DirectorResource source;
        for (const auto &candidate : scenes.original().entries())
            if (!candidate.selectors.isEmpty() && candidate.selectors.first() != 0) {
                source = candidate;
                break;
            }
        QVERIFY(source.key);
            QVector<quint32> words{0x3a, 2, 0, 0, 0, 70, 70, 130, 8};
            for (int i = 0; i < 40; ++i)
                words << 0 << 0x80000000U;
            words << 0x80000001U << (0xff000000U | quint32(source.program.resourceClass()));
            QByteArray script(words.size() * 4, 0);
            for (int i = 0; i < words.size(); ++i)
                put32(script, i * 4, words[i]);
            scenes.replace(source.key, script);
            ScenePlaybackStart start;
            start.mode = 0;
            start.sceneFlags = 0;
            ScenePlayback scene(rom, scenes.runtimeDirectors(), source.selectors.first(), start,
                                SceneCameras::freshModeTwo(rom));
            const auto empty = [](LordlySceneService) { return true; };
            scene.loadImagePresentation(47);
            QCOMPARE(scene.advance(empty), ScenePlayback::Advanced);
            QByteArray actor(336, 0);
            put32(actor, 0xe8, 30);
            put8(actor, 0x13e, 2);
            scene.actors().supplyActor(0, actor);
            int unused = 0;
            QVERIFY(scene.sprites().service(0x46, {0, 56, 700, 0, 0, 0, 2, 100, 0}, unused));
            const auto spriteIdentity = scene.sprites().identity(0);
            const auto spriteBefore = scene.sprites().sprite(0)->record();
            std::array<quint32, 20> backgrounds{};
            backgrounds[0] = 3;
            backgrounds[3] = 4;
            QImage frame(320, 240, QImage::Format_RGBA8888);
            frame.fill(QColor(93, 151, 201));
            const QVector<quint32> close{320, 240, 0, 0, 0, 255, 3, 0, 0};
            scene.startIris(close, frame, backgrounds, 6);
            QCOMPARE(u8(scene.actors().actor(0)->record(), 0x13e), quint8(1));
            QCOMPARE(scene.sprites().sprite(0)->record(), spriteBefore);
            QCOMPARE(scene.sprites().identity(0), spriteIdentity);
            QCOMPARE(scene.iris()->layers()[2].resource, 4U);
            QCOMPARE(scene.iris()->layers()[5].resource, 2U);
            QCOMPARE(u8(*scene.imageView(), 0x838), quint8(5));
            QVERIFY(scene.imagePresentation()->contains(5));
            const auto checkpoint = scene;
            auto invalid = close;
            invalid[6] = 0;
            QVERIFY_THROWS_EXCEPTION(Error, scene.startIris(invalid, frame, backgrounds, 6));
            QCOMPARE(scene.iris()->record(), checkpoint.iris()->record());
            QCOMPARE(scene.sprites().sprite(0)->record(), spriteBefore);
            // Remove the intentionally minimal Actor before ordinary pose updates.
            scene.actors().vacate(0);
            for (int i = 0; i < 3; ++i)
                QCOMPARE(scene.advance(empty), ScenePlayback::Advanced);
            QVERIFY(scene.iris()->active());
            QVERIFY(scene.sprites().sprite(0));
            scene.actors().supplyActor(0, actor);
            // The final close releases owners before later stages reach their poses.
            QCOMPARE(scene.advance(empty), ScenePlayback::Advanced);
            QVERIFY(!scene.iris()->active());
            QVERIFY(!scene.sprites().sprite(0));
            QVERIFY(!scene.actors().actor(0));
            QCOMPARE(scene.iris()->layers()[0].resource, SceneIris::CapturedFrame);
            QCOMPARE(scene.iris()->frame(), SceneCapture::framebuffer(frame));
            QVERIFY(scene.imagePresentation()->contains(1));
            auto opening = close;
            opening[7] = 1;
            scene.startIris(opening, {}, backgrounds, 6);
            QVERIFY(scene.iris()->frame().isNull());
            QVERIFY(scene.imagePresentation()->contains(5));
            for (int i = 0; i < 4; ++i)
                QCOMPARE(scene.advance(empty), ScenePlayback::Advanced);
            QVERIFY(scene.iris()->record().isEmpty());
            QCOMPARE(u8(*scene.imageView(), 0x838), quint8(2));
            QVERIFY(scene.imagePresentation()->contains(2));
            QCOMPARE(scene.iris()->layers()[3].resource, 4U);
            QVERIFY(checkpoint.iris()->active());
            QVERIFY(checkpoint.sprites().sprite(0));
            QVERIFY(checkpoint.actors().actor(0));
            // A later group with fewer layers is independent of the finished iris.
            scene.replaceIrisBackgrounds(backgrounds, 1);
            QVERIFY(!scene.iris());
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void imageSkipHandoff() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM");if(path.isEmpty())QSKIP("Private ROM required");
        const auto rom=Rom::open(path);auto scenes=ScenePrograms::load(rom);
        const auto source=scenes.original().entries().value(scenes.original().selectors().at(1));
        const auto empty=[](LordlySceneService){return true;};
        for(const bool cancel:{false,true}) {
            QVector<quint32> words{0xb2,0,0x80000000U};if(cancel)words<<0xb3;
            for(int i=0;i<3;++i)words<<0<<0x80000000U;
            const int destination=int(words.size());words<<0x80000005U<<12345<<2<<0<<0x80000000U<<0x80000001U<<(0xff000000U|quint32(source.program.resourceClass()));
            QByteArray script(words.size()*4,0);for(int i=0;i<words.size();++i)put32(script,i*4,words[i]);scenes.replace(source.key,script);
            ScenePlaybackStart start;start.mode=0;
            ScenePlayback scene(rom,scenes.runtimeDirectors(),source.selectors.first(),start,SceneCameras::freshModeTwo(rom));
            auto absent=scene;QCOMPARE(absent.advance(empty),ScenePlayback::Advanced);QVERIFY(!absent.skipArmed());
            scene.supplyImageView(QByteArray(0x848,0));
            scene.director().setCounter(10);
            scene.setImageInput({},0x1000); // A press before B2 cannot latch.
            QCOMPARE(scene.advance(empty),ScenePlayback::Advanced);QVERIFY(scene.skipArmed());QCOMPARE(u8(*scene.imageView(),0x840),quint8(1));
            auto normal=scene;normal.setImageInput({});QCOMPARE(normal.advance(empty),ScenePlayback::Advanced);
            QVERIFY(normal.director().state().resume_cursor<destination);
            auto alternate=scene;alternate.setAlternate(1);alternate.setImageInput({},0x1000);
            QCOMPARE(alternate.advance(empty),ScenePlayback::Advanced);QVERIFY(alternate.director().state().resume_cursor<destination);
            scene.setImageInput({},0x1000);QCOMPARE(scene.advance(empty),ScenePlayback::Advanced);
            if(cancel){QVERIFY(scene.director().state().resume_cursor<destination);QVERIFY(!scene.skipArmed());}
            else {
                QCOMPARE(scene.director().state().resume_cursor,destination);QVERIFY(!scene.skipArmed());
                QVERIFY(scene.director().state().counter!=0);scene.setImageInput({});
                QCOMPARE(scene.advance(empty),ScenePlayback::Advanced);QCOMPARE(scene.director().state().counter,0U);
            }
            QCOMPARE(u8(*scene.imageView(),0x840),quint8(0));
        }
    }
    void imageMotionAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        QTemporaryDir work; QProcess reference;
        reference.start("node", {QFINDTESTDATA("image-motion-mips.cjs"),path,work.filePath("motion.json")});
        QVERIFY(reference.waitForFinished(60000)); QVERIFY2(reference.exitCode()==0,reference.readAllStandardError().constData());
        QFile file(work.filePath("motion.json")); QVERIFY(file.open(QIODevice::ReadOnly));
        const auto data=QJsonDocument::fromJson(file.readAll()).object();
        const auto rom=Rom::open(path);
        auto bytes=[](const QJsonObject &row,const char *key) { return QByteArray::fromHex(row[key].toString().toLatin1()); };
        auto compare=[&](const SceneImageMotion &motion,const QByteArray &context,const QByteArray &channel,const QJsonObject &row) {
            QCOMPARE(motion.record(),bytes(row,"job")); QCOMPARE(context,bytes(row,"context")); QCOMPARE(channel,bytes(row,"channel"));
            QCOMPARE(int(motion.active()),row["query"].toInt());
        };
        QCOMPARE(data["rows"].toArray().size(),288);
        int updates=0;
        for (const auto &value:data["rows"].toArray()) {
            const auto row=value.toObject(),initial=row["initial"].toObject();
            auto context=bytes(initial,"context"),channel=bytes(initial,"channel"); SceneImageMotion motion(rom);
            for (const auto &step:row["steps"].toArray()) {
                const auto entry=step.toObject();
                if (entry.contains("start")) {
                    QVector<quint32> args;for(const auto &a:entry["start"].toArray())args<<quint32(a.toInteger());
                    motion.start(args,context,channel);
                } else { motion.advance(context,channel); ++updates; }
                compare(motion,context,channel,entry["after"].toObject());
            }
        }
        QCOMPARE(data["boundaries"].toArray().size(),5);
        for(const auto &value:data["boundaries"].toArray()) {
            const auto row=value.toObject(),initial=row["initial"].toObject();
            auto context=bytes(initial,"context"),channel=bytes(initial,"channel");SceneImageMotion motion(rom);
            motion.supplyRecord(bytes(initial,"job"));
            for(const auto &step:row["steps"].toArray()) { motion.advance(context,channel);compare(motion,context,channel,step.toObject());++updates; }
        }
        SceneImageMotion motion(rom);QByteArray context(0x848,0);SceneTransforms transforms;auto channel=transforms.channel(1);
        const auto beforeContext=context,beforeChannel=channel;
        QVERIFY_THROWS_EXCEPTION(Error,motion.start({0,0,0,9,2,1,0},context,channel));
        QVERIFY(!motion.active());QCOMPARE(context,beforeContext);QCOMPARE(channel,beforeChannel);
        motion.start({0,0,0,1,1,0,0},context,channel);QVERIFY(motion.active());motion.advance(context,channel);QVERIFY(!motion.active());
        put8(context,0x83c,3);motion.start({0,0,0,1,1,0,0},context,channel);
        const auto beforeJob=motion.record(),invalidContext=context;
        QVERIFY_THROWS_EXCEPTION(Error,motion.advance(context,channel));
        QCOMPARE(motion.record(),beforeJob);QCOMPARE(context,invalidContext);QCOMPARE(channel,beforeChannel);
        qInfo()<<updates<<"original image-motion update snapshots agree";
    }
    void pathSpritePlayback() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto scenes = ScenePrograms::load(rom);
        DirectorResource source;
        for (const auto &candidate : scenes.original().entries())
            if (!candidate.selectors.isEmpty() && candidate.selectors.first() != 0) {
                source = candidate;
                break;
            }
        QVERIFY(source.key);
        const QVector<quint32> words{
            0x49,        0,
            3,           0,
            90,          quint32(-1),
            3,           0,
            0,           1,
            0x63,        0,
            30,          1,
            0,           48,
            0,           180,
            quint32(-1), 0,
            quint32(-1), 0,
            0x80000000U, 0x63,
            0,           0,
            0,           0,
            0,           0,
            180,         4,
            0,           0,
            0,           0x80000000U,
            0x4b,        0,
            0,           0,
            0x80000000U, 0x63,
            0,           0,
            0,           0,
            0,           0,
            180,         quint32(-1),
            0,           0,
            0,           0x80000000U,
            0x80000001U, 0xff000000U | quint32(source.program.resourceClass())};
        QByteArray bytes(words.size() * 4, 0);
        for (int i = 0; i < words.size(); ++i)
            put32(bytes, i * 4, words[i]);
        scenes.replace(source.key, bytes);
        ScenePlaybackStart start;
        start.mode = 0;
        ScenePlayback scene(rom, scenes.runtimeDirectors(), source.selectors.first(), start,
                            SceneCameras::freshModeTwo(rom));
        scene.supplyImageView(QByteArray(0x848, 0));
        const auto empty = [](LordlySceneService) { return true; };
        QCOMPARE(scene.advance(empty), ScenePlayback::Advanced);
        QVERIFY(scene.sprites().sprite(0));
        const auto first = scene.sprites().sprite(0)->record();
        QCOMPARE(qint16(u16(first, 0x40)), scene.ribbons().rotation(-1, 0));
        const auto identity = scene.sprites().identity(0);
        auto checkpoint = scene;
        QCOMPARE(scene.advance(empty), ScenePlayback::Advanced);
        QCOMPARE(qint16(u16(scene.sprites().sprite(0)->record(), 0x40)),
                 SceneRibbons(rom).rotation(4, 0));
        QCOMPARE(scene.sprites().identity(0), identity);
        QCOMPARE(checkpoint.sprites().sprite(0)->record(), first);
        QCOMPARE(checkpoint.advance(empty), ScenePlayback::Advanced);
        QCOMPARE(checkpoint.sprites().sprite(0)->record(), scene.sprites().sprite(0)->record());
        QCOMPARE(scene.advance(empty), ScenePlayback::Advanced);
        QVERIFY(scene.ribbons().empty());
        QVERIFY(!checkpoint.ribbons().empty());
        const auto angle = u16(scene.sprites().sprite(0)->record(), 0x40);
        QCOMPARE(scene.advance(empty), ScenePlayback::Suspended);
        QVERIFY(scene.reason().contains("existing sampled scene path"));
        QCOMPARE(scene.sprites().identity(0), identity);
        QCOMPARE(u16(scene.sprites().sprite(0)->record(), 0x40), angle);
        // The pending replacement is passed to path lookup, while failed lookup
        // retains the prior sprite rather than committing half of a command.
        SceneSprites sprites(rom);
        int value = 0;
        QVERIFY(sprites.service(0x46, {0, 30, 1, 0, 12, 13, 1, 100, 0}, value));
        const auto before = sprites.sprite(0)->record();
        bool called = false;
        SceneSprites::PreparedRotation reject = [&](qint32 group, qint32 entry, int slot,
                                                    const SpritePosePlayer &prepared) -> qint16 {
            called = group == 3 && entry == 0 && slot == 0 &&
                     qint32(u32(prepared.record(), 0x24)) == 48 &&
                     qint32(u32(prepared.record(), 0x28)) == -23;
            throw Error("Missing linked path marker");
        };
        QVERIFY_THROWS_EXCEPTION(
            Error,
            sprites.service(0x63, {0, 30, 1, 0, 48, 23, 180, 3, 0, quint32(-1)}, value, reject));
        QVERIFY(called);
        QCOMPARE(sprites.sprite(0)->record(), before);
        // A custom resource path links its first point to the sprite being
        // replaced. It must see the prepared position, not the previous record.
        auto customBytes = rom.bytes();
        const auto groupTable = u32(customBytes, 0x1a8d7a6 + 0x594280 + 4 + 4 * 4);
        QByteArray points(24, 0);
        put32(points, 0, 0);
        put32(points, 12, quint32(-1));
        put32(points, 16, 48);
        put32(points, 20, 100);
        QByteArray packed(4, 0);
        put32(packed, 0, quint32(points.size()));
        packed += encodeLzss(points);
        const auto at = customBytes.size();
        put32(customBytes, groupTable + 0x594280 + 4, quint32(at - 0x594280));
        customBytes.resize(at + 4);
        put32(customBytes, at, quint32(packed.size()));
        customBytes += packed;
        while (customBytes.size() % 4) customBytes.append(char(0));
        const auto customRom = Rom::fromBytes(customBytes);
        auto customScenes = ScenePrograms::load(customRom);
        const QVector<quint32> linkedWords{
            0x46,0,30,1,0,999,13,1,100,0,
            0x63,0,30,1,0,48,23,180,4,0,quint32(-1),
            0,0x80000000U,0x80000001U,
            0xff000000U|quint32(source.program.resourceClass())};
        QByteArray linkedBytes(linkedWords.size()*4,0);
        for(int i=0;i<linkedWords.size();++i)put32(linkedBytes,i*4,linkedWords[i]);
        customScenes.replace(source.key,linkedBytes);
        ScenePlayback linked(customRom,customScenes.runtimeDirectors(),source.selectors.first(),
                             start,SceneCameras::freshModeTwo(customRom));
        QCOMPARE(linked.advance(empty),ScenePlayback::Advanced);
        QVERIFY(linked.sprites().sprite(0));
        QCOMPARE(qint16(u16(linked.sprites().sprite(0)->record(),0x40)),qint16(0));
        QCOMPARE(qint32(u32(linked.sprites().sprite(0)->record(),0x24)),48);
    }
    void imageMotionPlayback() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto scenes = ScenePrograms::load(rom);
        DirectorResource source;
        for (const auto &candidate : scenes.original().entries())
            if (!candidate.selectors.isEmpty() && candidate.selectors.first() != 0) {
                source = candidate;
                break;
            }
        QVERIFY(source.key);
        const QVector<quint32> words{
            0x76, 0,           0,           99,
            12,   6,           1,           3,
            0,    0x80000000U, 0x80000001U, 0xff000000U | quint32(source.program.resourceClass())};
        QByteArray script(words.size() * 4, 0);
        for (int i = 0; i < words.size(); ++i)
            put32(script, i * 4, words[i]);
        scenes.replace(source.key, script);
        ScenePlaybackStart start;start.mode=0;
        ScenePlayback scene(rom,scenes.runtimeDirectors(),source.selectors.first(),start,SceneCameras::freshModeTwo(rom));
        const auto empty=[](LordlySceneService){return true;};
        QCOMPARE(scene.advance(empty),ScenePlayback::Suspended);
        QVERIFY(scene.reason().contains("launch image"));QVERIFY(!scene.imageMotion().active());
        QByteArray context(0x848,0);put8(context,0x83c,4);scene.supplyImageView(context);
        QCOMPARE(scene.advance(empty),ScenePlayback::Advanced);
        QCOMPARE(u32(scene.transforms().channel(1),0x40),0U); // Constructor does not move.
        const auto checkpoint=scene;
        for(int i=1;i<=3;++i) {
            QCOMPARE(scene.advance(empty),ScenePlayback::Advanced);
            QCOMPARE(std::bit_cast<float>(u32(scene.transforms().channel(1),0x40)),float(i*4));
            QVERIFY(scene.imageMotion().active());
        }
        QCOMPARE(scene.advance(empty),ScenePlayback::Advanced);QVERIFY(!scene.imageMotion().active());
        QCOMPARE(std::bit_cast<float>(u32(scene.transforms().channel(1),0x54)),.7f);
        auto replay=checkpoint;for(int i=0;i<4;++i)QCOMPARE(replay.advance(empty),ScenePlayback::Advanced);
        QCOMPARE(replay.transforms().channel(1),scene.transforms().channel(1));QCOMPARE(replay.imageView(),scene.imageView());
        auto alternate=checkpoint;alternate.setAlternate(1);const auto job=alternate.imageMotion().record();
        QCOMPARE(alternate.advance(empty),ScenePlayback::Advanced);QCOMPARE(alternate.imageMotion().record(),job);
    }
    void colorCombinerPrograms() {
        const CombineInputs inputs{{10, 20, 30, 160}, {200, 100, 50, 240},
                                   {128, 64, 255, 128}, {0, 0, 0, 1}, {255, 255, 255, 255}};
        // Independently reduced native formulas. Default: color*primitive,
        // alpha-mask*primitive-alpha+environment-alpha. Tint instead blends
        // toward white. The custom programs sample the other texture in cycle2.
        QCOMPARE(ColorCombiner(0xfc62fe03, 0x2f0d73fd, true).evaluate(inputs),
                 (RenderColor{100, 25, 50, 81}));
        QCOMPARE(ColorCombiner(0xfc62fec3, 0x200d723d, true).evaluate(inputs),
                 (RenderColor{227, 138, 255, 81}));
        QCOMPARE(ColorCombiner(0xfc629603, 0x2f2d7bfd, true).evaluate(inputs),
                 (RenderColor{100, 25, 50, 121}));
        QCOMPARE(ColorCombiner(0xfc2296c3, 0xf22ffa3d, true).evaluate(inputs),
                 (RenderColor{122, 58, 225, 121}));
        QCOMPARE(ColorCombiner(0xfcff97ff, 0xff2fffff, false).evaluate(inputs),
                 (RenderColor{0, 0, 0, 80}));
        auto changed = inputs;
        changed.environment = {40, 80, 120, 1};
        QCOMPARE(ColorCombiner(0xfc2296c3, 0xf22ffa3d, true).evaluate(changed),
                 (RenderColor{154, 90, 248, 121}));
        changed.environment = {255, 255, 255, 255};
        QCOMPARE(ColorCombiner(0xfc2296c3, 0xf22ffa3d, true).evaluate(changed),
                 (RenderColor{255, 158, 255, 255}));
        QVERIFY_THROWS_EXCEPTION(Error, ColorCombiner(0xfb62fe03, 0x2f0d73fd, true));
        QVERIFY_THROWS_EXCEPTION(Error,
            ColorCombiner(0xfc72fe03, 0x2f0d73fd, true).evaluate(inputs));
    }
    void actorMaterialPixelsAndState() {
        QByteArray bank(56, 0), record(336, 0);
        const float cameraValues[]{90, 4.f / 3, 1, 1000, 1, 0, 0, 120, 0, 0, 0, 0, 1, 0};
        for (int i = 0; i < 14; ++i)
            put32(bank, i * 4, std::bit_cast<quint32>(cameraValues[i]));
        for (int i = 0; i < 4; ++i)
            put16(record, 0xa0 + i * 10, 1);
        put8(record, 0, 128);
        put8(record, 0x142, 128);
        put8(record, 0x143, 64);
        put8(record, 0x144, 255);
        ActorFrameLayer frame;
        frame.metadata = {0, {0, 0}, 2, 2, 0, 1024, 1024};
        frame.pixels.image = {2, 2, QByteArray::fromHex("c86432a0c86432a0c86432a0c86432a0")};
        frame.pixels.colorAlpha = QByteArray(4, char(-1));
        frame.pixels.dualTexture = true;
        auto state = ActorRenderState::main({0, 0, 0, 1});
        auto render = [&] {
            return ActorRenderer::projectLayer(frame, record, 0, false, SceneCamera(bank, 1.f),
                {255, 255, 255}, 1., 0, 255, &state).image.pixelColor(0, 0);
        };
        QCOMPARE(render(), QColor(100, 25, 50, 81));
        state.apply(QByteArray::fromHex("fc62fec3200d723d"));
        QCOMPARE(render(), QColor(227, 138, 255, 81));
        ActorMaterials materials;
        materials.supplyMaterial(0, QByteArray::fromHex("010000008040ff"));
        state.apply(materials.render(record));
        QCOMPARE(render(), QColor(100, 25, 50, 129));
        materials.supplyMaterial(0, QByteArray::fromHex("002850788040ff"));
        state.apply(materials.render(record));
        QCOMPARE(render(), QColor(79, 55, 118, 129));
        // Malformed trailing commands cannot leave an earlier environment change.
        QVERIFY_THROWS_EXCEPTION(Error, state.apply(QByteArray::fromHex(
            "fb000000ffffffffde00000000000000")));
        QCOMPARE(render(), QColor(79, 55, 118, 129));
        QVERIFY_THROWS_EXCEPTION(Error, state.apply(QByteArray(7, 0)));
        // Original single-texture callback overrides a custom combiner, and
        // a following dual-texture layer does not reset that inherited command.
        frame.pixels.dualTexture = false;
        QCOMPARE(render(), QColor(104, 37, 146, 81));
        frame.pixels.dualTexture = true;
        QCOMPARE(render(), QColor(87, 47, 204, 81));
        frame.pixels.colorAlpha.clear();
        QVERIFY_THROWS_EXCEPTION(Error, render());
    }
    void actorEnvironmentAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFINDTESTDATA("actor-environment-mips.cjs"), path,
                                 work.filePath("environment.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("environment.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray();
        QCOMPARE(rows.size(), 198);
        for (const auto value : rows) {
            const auto row = value.toObject();
            std::array<quint8, 6> gradient;
            for (int i = 0; i < 6; ++i)
                gradient[i] = quint8(row["gradient"].toArray()[i].toInt());
            auto state = ActorRenderState::main({3, 7, 11, 255});
            state.worldEnvironment(float(row["x"].toDouble()), float(row["z"].toDouble()), gradient);
            const auto color = state.environment();
            QCOMPARE(quint32(color[0]) << 24 | quint32(color[1]) << 16 |
                     quint32(color[2]) << 8 | color[3], quint32(row["color"].toDouble()));
        }
        auto state = ActorRenderState::main({3, 7, 11, 255});
        QVERIFY_THROWS_EXCEPTION(Error, state.worldEnvironment(
            std::numeric_limits<float>::quiet_NaN(), 0, {}));
        QCOMPARE(state.environment(), (RenderColor{3, 7, 11, 255}));
    }
    void sceneActorCompositionAndRollback() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        QByteArray bank(56, 0), record(336, 0);
        const float cameraValues[]{90, 4.f / 3, 1, 1000, 1, 0, 0, 120, 0, 0, 0, 0, 1, 0};
        for (int i = 0; i < 14; ++i)
            put32(bank, i * 4, std::bit_cast<quint32>(cameraValues[i]));
        for (int at : {0x20, 0x60, 0xa0})
            for (int i = 0; i < 4; ++i)
                put16(record, at + i * 10, 1);
        for (int i = 0; i < 16; ++i)
            put8(record, i, 255);
        for (int i = 0; i < 3; ++i)
            put8(record, 0x142 + i, 255);
        put8(record, 0x13c, 255);
        put32(record, 0xe8, 30);
        put32(record, 0xf8, 35);
        SceneActors actors(rom, 0, 0);
        actors.supplyActor(0, record);
        put32(record, 0xe4, 1);
        put8(record, 0x141, 1); // Shadow eligible, main hidden.
        actors.supplyActor(1, record);
        int unused = 0;
        for (quint32 slot : {0U, 1U})
            QVERIFY(actors.service(0x1e, {slot, 255, 255, 255, 255, 0, 0, 4, 1}, unused));
        const auto before = actors.actorRecords();
        const auto tint = actors.materials().tint(0);
        QByteArray queueBytes(60, 0);
        for (int i = 0; i < 2; ++i) {
            put16(queueBytes, i * 20 + 16, 1);
            put16(queueBytes, i * 20 + 18, quint16(i));
        }
        const auto queue = SceneDrawQueue::fromRecord(queueBytes);
        const SceneActorRenderContext context{SceneCamera(bank, 1.f), {255, 255, 255}, {0, 0, 0, 0}};
        SceneActorRenderer renderer(rom);
        // The queued object follows the main Actor, so failure happens after a
        // tentative tint update. Neither that update nor any record may escape.
        QVERIFY_THROWS_EXCEPTION(Error, renderer.layered(actors, queue, 0, 0, context));
        QCOMPARE(actors.actorRecords(), before);
        QCOMPARE(actors.materials().tint(0), tint);
        int calls = 0;
        auto object = [&](int kind, int index, QImage &image, ActorRenderState &state) {
            if (kind != 0 || index != 0 || state.environment() != RenderColor{255, 192, 192, 1})
                throw Error("Incorrect material state at following scene object");
            image.setPixelColor(0, 0, QColor(4, 8, 12));
            ++calls;
        };
        const auto frame = renderer.layered(actors, queue, 0, 0, context, object);
        QCOMPARE(calls, 1);
        QCOMPARE(frame.image.pixelColor(0, 0), QColor(4, 8, 12));
        QCOMPARE(u16(actors.materials().tint(0), 10), 1);
        QCOMPARE(u16(actors.materials().tint(1), 10), 0);
        QVERIFY(!frame.layers.isEmpty());
        bool mainSeen = false, hiddenShadowSeen = false;
        for (const auto &layer : frame.layers) {
            if (layer.shadow) {
                QVERIFY(!mainSeen);
                QCOMPARE(layer.primitive[1], 255);
                hiddenShadowSeen |= layer.slot == 1;
            } else {
                mainSeen = true;
                QCOMPARE(layer.slot, 0);
                QCOMPARE(layer.primitive[1], 192);
            }
        }
        QVERIFY(mainSeen && hiddenShadowSeen);
        actors.setMode(2);
        const auto worldQueue = SceneDrawQueue::fromRecord(queueBytes.first(40));
        const auto world = renderer.world(actors, worldQueue, {}, {96, 128},
            {0, 0, 0, 100, 200, 40}, context);
        QCOMPARE(world.environment, (RenderColor{50, 100, 20, 1}));
        QCOMPARE(u16(actors.materials().tint(0), 10), 2);
        QCOMPARE(u16(actors.materials().tint(1), 10), 0);
        QVERIFY(world.layers.size() > frame.layers.size());
        QVERIFY(world.image.save(QDir::temp().filePath("composed-actors.png")));
    }
    void sceneLightingCommandUnits() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto scenes = ScenePrograms::load(rom);
        const auto source = scenes.original().entries().first();
        QByteArray script(24, 0);
        put32(script, 0, 0x47);
        put32(script, 4, quint32(-200));
        put32(script, 8, 50);
        put32(script, 12, 400);
        put32(script, 16, 0x80000001);
        put32(script, 20, 0xff000000U | quint32(source.program.resourceClass()));
        scenes.replace(source.key, script);
        for (int mode : {0, 2}) {
            ScenePlaybackStart start;
            start.mode = mode;
            start.lighting = LordlyActorLighting{{1,2,3}, {{4,5,6},{7,8,9}}};
            ScenePlayback playback(rom, scenes.runtimeDirectors(), source.selectors.first(),
                start, SceneCameras::freshModeTwo(rom));
            QCOMPARE(playback.advance([](LordlySceneService) { return true; }), ScenePlayback::Advanced);
            const auto light = *playback.lighting();
            QCOMPARE(light.point[0], -200.f);
            QCOMPARE(light.point[1], 50.f);
            QCOMPARE(light.point[2], 400.f);
            QCOMPARE(light.planar[0][0], mode == 2 ? -200.f : 4.f);
            QCOMPARE(light.planar[0][1], mode == 2 ? 400.f : 5.f);
            QCOMPARE(light.planar[0][2], mode == 2 ? 50.f : 6.f);
            QCOMPARE(light.planar[1][0], 7.f);
            QCOMPARE(light.planar[1][1], 8.f);
            QCOMPARE(light.planar[1][2], 9.f);
        }
    }
    void sceneWorldPassesAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFINDTESTDATA("scene-world-passes-mips.cjs"), path,
                                 work.filePath("passes.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("passes.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray();
        QCOMPARE(rows.size(), 192);
        qsizetype compared = 0;
        for (const auto value : rows) {
            const auto row = value.toObject();
            auto bytes = [](const QJsonValue &v) {
                return QByteArray::fromHex(v.toString().toLatin1());
            };
            std::array<QByteArray, 28> actors;
            QVector<QByteArray> objects;
            for (int i = 0; i < 28; ++i)
                actors[i] = bytes(row["actors"].toArray()[i]);
            for (const auto object : row["objects"].toArray())
                objects.append(bytes(object));
            const auto queue = SceneDrawQueue::fromRecord(bytes(row["queue"]));
            const auto alpha = row["alpha"].toArray();
            const auto passes = queue.modeTwoPasses(actors, objects,
                {qint16(alpha[0].toInt()), qint16(alpha[1].toInt())});
            const auto expected = row["calls"].toArray();
            QCOMPARE(passes.size(), expected.size());
            for (int i = 0; i < passes.size(); ++i) {
                const auto call = expected[i].toArray();
                QCOMPARE(passes[i].kind, call[0].toInt());
                QCOMPARE(passes[i].index, call[1].toInt());
                QCOMPARE(passes[i].shadow, call[2].toInt());
                QCOMPARE(passes[i].alpha, call[3].toInt());
            }
            compared += passes.size();
            objects[0].clear();
            QVERIFY_THROWS_EXCEPTION(Error, queue.modeTwoPasses(actors, objects, {0, 0}));
        }
        qInfo() << "192 original world driver cases; complete callbacks compared:" << compared;
        QByteArray invalid(20, 0);
        put16(invalid, 16, 1);
        put16(invalid, 18, 28);
        QVERIFY_THROWS_EXCEPTION(Error, SceneDrawQueue::fromRecord(invalid).modeTwoPasses({}, {}, {0, 0}));
        put16(invalid, 18, 0);
        QVERIFY_THROWS_EXCEPTION(Error, SceneDrawQueue::fromRecord(invalid).modeTwoPasses({}, {}, {0, 0}));
    }
    void actorWorldMatricesAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFINDTESTDATA("actor-world-matrix-mips.cjs"), path,
                                 work.filePath("world.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("world.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray();
        QCOMPARE(rows.size(), 732);
        const auto rom = Rom::open(path);
        int index = 0;
        for (const auto value : rows) {
            const auto row = value.toObject();
            auto bytes = [&](const QString &key) {
                return QByteArray::fromHex(row[key].toString().toLatin1());
            };
            LordlyActorLighting lighting{};
            for (int i = 0; i < 3; ++i) {
                lighting.point[i] = float(row["point"].toArray()[i].toDouble());
                for (int j = 0; j < 2; ++j)
                    lighting.planar[j][i] =
                        float(row["planar"].toArray()[j].toArray()[i].toDouble());
            }
            const auto matrices = ActorWorldMatrices::prepare(
                rom, bytes("actor"), SceneCamera(bytes("camera"), 0.1f),
                qint16(row["depth"].toInt()), float(row["terrain"].toDouble()), lighting);
            const auto expected = bytes("result");
            for (int i = 0; i < 3; ++i) {
                const auto actual = i < 2 ? matrices.shadows[i] : matrices.matrix;
                QVERIFY2(actual == expected.mid(0x20 + i * 64, 64),
                         qPrintable(QString("World matrix case %1 matrix %2 differs").arg(index).arg(i)));
            }
            ++index;
        }
        qInfo() << "732 original world Actor cases: all 2196 packed matrices match exactly";
    }
    void linkedPlacementAgainstMips() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"); if(path.isEmpty()) QSKIP("Private ROM required");
        QTemporaryDir work; QProcess reference;
        reference.start("node",{QFINDTESTDATA("linked-placement-mips.cjs"),path,work.filePath("linked.json")});
        QVERIFY(reference.waitForFinished(60000)); QVERIFY2(reference.exitCode()==0,reference.readAllStandardError().constData());
        QFile file(work.filePath("linked.json")); QVERIFY(file.open(QIODevice::ReadOnly));
        const auto cases=QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray(); QCOMPARE(cases.size(),240);
        const auto rom=Rom::open(path); const auto camera=SceneCameras::freshModeTwo(rom).actor();
        const LordlyActorLighting lights{{0,0,0},{{200,-200,50},{-200,200,75}}};
        for(const auto &value:cases) {
            const auto row=value.toObject(); SceneActors actors(rom,2,255);
            QVector<QByteArray> body;
            for(const auto &entry:row["rows"].toArray()) body<<QByteArray::fromHex(entry.toString().toLatin1());
            actors.supplyBodyRows(body);
            for(const auto &entry:row["initial"].toArray()) { const auto a=entry.toObject(); actors.supplyActor(a["slot"].toInt(),QByteArray::fromHex(a["record"].toString().toLatin1())); }
            actors.prepareModeTwoMatrices(camera,lights);
            for(const auto &entry:row["calls"].toArray()) { const auto a=entry.toObject(); QCOMPARE(actors.actor(a["slot"].toInt())->record().mid(0x11c,12).toHex(),a["position"].toString().toLatin1()); }
            const auto prepared=actors.actorRecords(); actors.prepareModeTwoMatrices(camera,lights); QCOMPARE(actors.actorRecords(),prepared);
            if(!row["initial"].toArray().isEmpty()) {
                actors.supplyBodyRows({}); QVERIFY_THROWS_EXCEPTION(Error,actors.prepareModeTwoMatrices(camera,lights)); QCOMPARE(actors.actorRecords(),prepared);
            }
        }
    }
    void actorWorldDrawingIsAtomic() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        const auto camera = SceneCameras::freshModeTwo(rom).actor();
        const LordlyActorLighting lighting{{0, 0, 0}, {{20, -40, 50}, {-30, 80, 75}}};
        QByteArray record(336, 0);
        put32(record, 0xe4, 4);
        put32(record, 0xe8, 30);
        put8(record, 0x147, 255); // Explicitly unbound, as in ordinary Actor construction.
        for (int i = 0; i < 3; ++i)
            put32(record, 0x104 + i * 4, std::bit_cast<quint32>(1.f));
        put32(record, 0x130, std::bit_cast<quint32>(1.f));
        put32(record, 0x11c, std::bit_cast<quint32>(65537.75f));
        put32(record, 0x124, std::bit_cast<quint32>(-65538.5f));
        put8(record, 0x145, 1);
        int calls = 0;
        SceneActors actors(rom, 2, 0, [&](int mode, float x, float z) {
            if (mode != 2 || x != 1 || z != -2)
                throw Error("Terrain shadow coordinates were not narrowed to signed16");
            ++calls;
            return -12.f;
        });
        actors.supplyActor(0, record);
        auto bad = record;
        put32(bad, 0x130, std::bit_cast<quint32>(std::numeric_limits<float>::quiet_NaN()));
        actors.supplyActor(27, bad);
        const auto before = actors.actorRecords();
        QVERIFY_THROWS_EXCEPTION(Error, actors.prepareModeTwoMatrices(camera, lighting));
        QCOMPARE(actors.actorRecords(), before);
        actors.vacate(27);
        QByteArray depth(4, 0);
        put16(depth, 0, quint16(-20));
        actors.supplyDepthAttachment(4, depth);
        actors.prepareModeTwoMatrices(camera, lighting);
        QVERIFY(calls >= 2);
        const auto after = actors.actor(0)->record();
        QCOMPARE(after.first(0x20), before[0].first(0x20));
        QCOMPARE(after.mid(0xe0), before[0].mid(0xe0));
        const auto expected = ActorWorldMatrices::prepare(rom, before[0], camera, -20, -12, lighting);
        QCOMPARE(after.mid(0xa0, 64), expected.matrix);
        QCOMPARE(after.mid(0x20, 64), expected.shadows[0]);
        QCOMPARE(after.mid(0x60, 64), expected.shadows[1]);
        SceneActors missing(rom, 2, 0);
        missing.supplyActor(0, record);
        QVERIFY_THROWS_EXCEPTION(Error, missing.prepareModeTwoMatrices(camera, lighting));
        QCOMPARE(missing.actor(0)->record(), before[0]);
        actors.setMode(0);
        QVERIFY_THROWS_EXCEPTION(Error, actors.prepareModeTwoMatrices(camera, lighting));
        QCOMPARE(actors.actor(0)->record(), after);
    }
    void sceneDrawQueueAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFINDTESTDATA("scene-draw-queue-mips.cjs"), path,
                                 work.filePath("queue.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("queue.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray();
        QCOMPARE(rows.size(), 648);
        qsizetype compared = 0;
        for (const auto value : rows) {
            const auto row = value.toObject();
            auto bytes = [](const QJsonValue &v) {
                return QByteArray::fromHex(v.toString().toLatin1());
            };
            std::array<QByteArray, 28> actors;
            QVector<QByteArray> objects;
            const auto sourceActors = row["actors"].toArray();
            for (int i = 0; i < 28; ++i)
                actors[i] = bytes(sourceActors[i]);
            for (const auto object : row["objects"].toArray())
                objects.append(bytes(object));
            const auto queue = SceneDrawQueue::build(
                actors, objects, SceneCamera(bytes(row["camera"]), 1.f),
                {quint32(row["queue"].toDouble()), quint32(row["temporary"].toDouble())});
            QCOMPARE(queue.record(), bytes(row["result"]));
            compared += queue.entries().size();
        }
        qInfo() << "648 complete original queues; entries compared:" << compared;
    }
    void sceneDrawPassesAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFINDTESTDATA("scene-draw-passes-mips.cjs"), path,
                                 work.filePath("passes.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("passes.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray();
        QCOMPARE(rows.size(), 288);
        for (const auto value : rows) {
            const auto row = value.toObject();
            const auto sourceActors = row["actors"].toArray();
            std::array<QByteArray, 28> actors;
            for (int i = 0; i < 28; ++i)
                actors[i] = QByteArray::fromHex(sourceActors[i].toString().toLatin1());
            const auto queue =
                SceneDrawQueue::fromRecord(QByteArray::fromHex(row["queue"].toString().toLatin1()));
            const auto passes = queue.modeZeroPasses(actors, quint8(row["objectChannel"].toInt()),
                                                     quint8(row["channel"].toInt()));
            const auto expected = row["calls"].toArray();
            QCOMPARE(passes.size(), expected.size());
            for (int i = 0; i < passes.size(); ++i) {
                QCOMPARE(passes[i].kind, expected[i].toArray()[0].toInt());
                QCOMPARE(passes[i].index, expected[i].toArray()[1].toInt());
            }
        }
    }
    void sceneDrawQueueBounds() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto cameras = SceneCameras::freshModeTwo(rom);
        ScenePlaybackStart start;
        start.mode = 0;
        const auto directors = Directors::load(rom);
        int selector = 0;
        while (!directors.selectors()[selector])
            ++selector;
        ScenePlayback scene(rom, directors, selector, start, cameras);
        QByteArray actor(336, 0);
        put32(actor, 0xe8, 30);
        put32(actor, 0x11c, std::bit_cast<quint32>(45.f));
        put32(actor, 0x124, std::bit_cast<quint32>(-80.f));
        scene.actors().supplyActor(7, actor);
        const LordlySceneDrawLayout layout{0x80300328, 0x80330000};
        auto queue = scene.drawQueue({}, layout);
        QCOMPARE(queue.record(), SceneDrawQueue::build(scene.actors().actorRecords(), {},
                                                       cameras.registered(), layout)
                                     .record());
        scene.setMode(2);
        QCOMPARE(scene.drawQueue({}, layout).record(),
                 SceneDrawQueue::build(scene.actors().actorRecords(), {}, cameras.actor(), layout)
                     .record());
        QCOMPARE(queue.entries()[0].x, 1350);
        QCOMPARE(queue.entries()[0].z, -2400);
        QCOMPARE(queue.entries()[0].index, 7);
        QVERIFY_THROWS_EXCEPTION(Error, SceneDrawQueue::fromRecord(QByteArray(21, 0)));
        QVERIFY_THROWS_EXCEPTION(Error, SceneDrawQueue::fromRecord(QByteArray(285 * 20, 0)));
        auto missing = queue.record();
        put16(missing, 18, 28);
        QVERIFY_THROWS_EXCEPTION(Error, SceneDrawQueue::fromRecord(missing).modeZeroPasses(
                                            scene.actors().actorRecords(), 0, 0));
        put16(missing, 18, 6);
        QVERIFY_THROWS_EXCEPTION(Error, SceneDrawQueue::fromRecord(missing).modeZeroPasses(
                                            scene.actors().actorRecords(), 0, 0));
        auto actors = scene.actors().actorRecords();
        put32(actors[7], 0x11c, std::bit_cast<quint32>(std::numeric_limits<float>::infinity()));
        QVERIFY_THROWS_EXCEPTION(Error, SceneDrawQueue::build(actors, {}, cameras.actor(), layout));
        QVERIFY_THROWS_EXCEPTION(Error, scene.drawQueue(QVector<QByteArray>(257), layout));
        scene.setMode(0);
        QCOMPARE(queue.record(), scene.drawQueue({}, layout).record());
    }
    void actorPrimitiveColorsAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start(
            "node", {QFINDTESTDATA("actor-render-mips.cjs"), path, work.filePath("colors.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("colors.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray();
        QCOMPARE(rows.size(), 216);
        for (const auto value : rows) {
            const auto row = value.toObject();
            const auto actor = QByteArray::fromHex(row["actor"].toString().toLatin1());
            const auto globals = row["global"].toArray();
            int16_t rgb[]{int16_t(globals[0].toInt()), int16_t(globals[1].toInt()),
                          int16_t(globals[2].toInt())};
            uint8_t rgba[4]{};
            QVERIFY(lordly_actor_primitive(
                rgba, reinterpret_cast<const uint8_t *>(actor.constData()), 0,
                uint8_t(row["alpha"].toInt()), uint8_t(row["shadow"].toInt()), rgb));
            const quint32 color =
                quint32(rgba[0]) << 24 | quint32(rgba[1]) << 16 | quint32(rgba[2]) << 8 | rgba[3];
            QCOMPARE(color, quint32(row["color"].toDouble()));
        }
    }
    void actorLayerProjectionAndComposition() {
        QByteArray bank(56, 0);
        const float values[]{90, 4.f / 3, 1, 1000, 1, 0, 0, 120, 0, 0, 0, 0, 1, 0};
        for (int i = 0; i < 14; ++i)
            put32(bank, i * 4, std::bit_cast<quint32>(values[i]));
        SceneCamera camera(bank, 1.f);
        QByteArray actor(336, 0);
        for (int at : {0x20, 0xa0})
            for (int i = 0; i < 4; ++i)
                put16(actor, at + i * 10, 1);
        put8(actor, 0, 128);
        put8(actor, 0x13c, 64);
        put8(actor, 0x142, 128);
        put8(actor, 0x143, 255);
        put8(actor, 0x144, 64);
        ActorFrameLayer frame;
        frame.metadata = {0, {-8, -16}, 16, 16, 0, 1024, 1024};
        frame.pixels.image = {16, 16, QByteArray(16 * 16 * 4, 0)};
        frame.pixels.colorAlpha = QByteArray(16 * 16, char(-1));
        frame.pixels.dualTexture = true;
        for (int i = 0; i < 16 * 16; ++i) {
            put8(frame.pixels.image.rgba, i * 4, 200);
            put8(frame.pixels.image.rgba, i * 4 + 1, 100);
            put8(frame.pixels.image.rgba, i * 4 + 2, 50);
            put8(frame.pixels.image.rgba, i * 4 + 3, 255);
        }
        const auto main =
            ActorRenderer::projectLayer(frame, actor, 0, false, camera, {255, 255, 255});
        const auto shadow =
            ActorRenderer::projectLayer(frame, actor, 0, true, camera, {255, 255, 255});
        const QVector<QPointF> expected{{152, 104}, {167, 104}, {167, 119}, {152, 119}};
        QCOMPARE(main.plane.clip.size(), 4);
        for (int i = 0; i < 4; ++i)
            QVERIFY(QLineF(main.plane.clip[i], expected[i]).length() < 0.0001);
        QCOMPARE(main.image.pixelColor(0, 0), QColor(100, 100, 12, 128));
        QCOMPARE(shadow.image.pixelColor(0, 0), QColor(0, 0, 0, 32));
        actor.replace(0x60, 64, actor.mid(0x20, 64));
        put16(actor, 0x60 + 24, 20);
        const auto secondShadow = ActorRenderer::projectLayer(
            frame, actor, 0, true, camera, {255, 255, 255}, 1., 1, 128);
        QCOMPARE(secondShadow.shadowIndex, 1);
        QCOMPARE(secondShadow.image.pixelColor(0, 0), QColor(0, 0, 0, 16));
        QCOMPARE(secondShadow.plane.clip.size(), 4);
        for (int i = 0; i < 4; ++i)
            QVERIFY(QLineF(secondShadow.plane.clip[i], expected[i] + QPointF(20, 0)).length() < 0.0001);
        QVERIFY_THROWS_EXCEPTION(Error, ActorRenderer::projectLayer(
            frame, actor, 0, true, camera, {255, 255, 255}, 1., 2));
        QImage composed(320, 240, QImage::Format_RGBA8888);
        composed.fill(Qt::transparent);
        ActorRenderer::paint(composed, {main});
        QCOMPARE(composed.pixelColor(150, 110).alpha(), 0);
        QVERIFY(composed.pixelColor(155, 110).alpha() > 0);
        auto foreground = main;
        foreground.image.fill(QColor(10, 20, 240, 255));
        ActorRenderer::paint(composed, {foreground});
        QCOMPARE(composed.pixelColor(155, 110), QColor(10, 20, 240, 255));
        auto invalid = frame;
        invalid.metadata.width = 17;
        QVERIFY_THROWS_EXCEPTION(
            Error, ActorRenderer::projectLayer(invalid, actor, 0, false, camera, {255, 255, 255}));
        QVERIFY_THROWS_EXCEPTION(
            Error, ActorRenderer::projectLayer(frame, actor, 16, false, camera, {255, 255, 255}));
        QByteArray classes(144, 0);
        put8(classes, 4, 2);
        put8(classes, 72 + 4, 1);
        put8(classes, 69, 1);
        uint8_t size = 0;
        QVERIFY(lordly_actor_render_class_size(
            reinterpret_cast<const uint8_t *>(classes.constData()), 2, 0, 1, &size));
        QCOMPARE(size, 2);
        put8(classes, 69, 0);
        QVERIFY(lordly_actor_render_class_size(
            reinterpret_cast<const uint8_t *>(classes.constData()), 2, 0, 1, &size));
        QCOMPARE(size, 1);
        QVERIFY(!lordly_actor_render_class_size(
            reinterpret_cast<const uint8_t *>(classes.constData()), 2, 2, 0, &size));
    }
    void actorRendererUsesBodyVariant() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        const auto camera = SceneCameras::freshModeTwo(rom).actor();
        ActorRenderer renderer(rom);
        bool found = false;
        for (int source = 1; source < 165 && !found; ++source) {
            ActorArt art = ActorArt::loadBody(rom, source, source, 0, 0);
            if (!art.bodyVariant())
                continue;
            // Final body drawing now includes the original replacement-frame
            // and equipment rules, independently covered by bodyImagesAgainstMips.
            const auto frame = art.bodyFrame(rom, 0, art.defaultAppearance(rom));
            const auto wrong = art.frame(rom, 0, 0);
            if (frame.isEmpty() || wrong.isEmpty() ||
                frame[0].pixels.requestedChild != art.bodyVariant() ||
                frame[0].pixels.image.rgba == wrong[0].pixels.image.rgba)
                continue;
            QByteArray record(336, 0);
            for (int i = 0; i < 16; ++i)
                put8(record, i, 255);
            for (int i = 0; i < 3; ++i)
                put8(record, 0x142 + i, 255);
            for (int i = 0; i < 4; ++i)
                put16(record, 0xa0 + i * 10, 1);
            put32(record, 0xe8, source);
            put32(record, 0xec, source);
            put8(record, 0x13d, 1);
            ActorInstance actor(rom, record);
            const auto rendered = renderer.project(actor, false, camera, {255, 255, 255});
            QCOMPARE(rendered.size(), frame.size());
            const auto &r = frame[0].pixels.image;
            const QImage expected(reinterpret_cast<const uchar *>(r.rgba.constData()), r.width,
                                  r.height, r.width * 4, QImage::Format_RGBA8888);
            QCOMPARE(rendered[0].image, expected);
            const auto cached = renderer.project(actor, false, camera, {255, 255, 255});
            QCOMPARE(cached[0].image, expected);
            qInfo() << "Body image variant" << art.bodyVariant() << "from class" << source
                    << "retained across cached redraw";
            found = true;
        }
        QVERIFY(found);
    }
    void actorMainMatricesAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start(
            "node", {QFINDTESTDATA("actor-matrix-mips.cjs"), path, work.filePath("actors.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("actors.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray();
        QCOMPARE(rows.size(), 468);
        const auto rom = Rom::open(path);
        qint64 maximum = 0;
        for (const auto value : rows) {
            const auto row = value.toObject();
            auto bytes = [&](const QString &key) {
                return QByteArray::fromHex(row[key].toString().toLatin1());
            };
            auto changedRom = rom.bytes();
            const auto aspect = std::bit_cast<quint64>(row["probeAspect"].toDouble());
            put32(changedRom, 0x2a8b70, quint32(aspect >> 32));
            put32(changedRom, 0x2a8b74, quint32(aspect));
            const auto result =
                ActorMatrices::prepare(Rom::fromBytes(changedRom), bytes("actor"), bytes("channel"),
                                       SceneCamera(bytes("camera"), 0.1f));
            const auto expected = bytes("result").mid(0xa0, 64),
                       expectedShadow = bytes("result").mid(0x20, 64);
            const auto prepass = row["prepass"].toObject();
            const auto position = QByteArray::fromHex(prepass["position"].toString().toLatin1()),
                       scale = QByteArray::fromHex(prepass["scale"].toString().toLatin1());
            QVERIFY(qAbs(result.position.x() - std::bit_cast<float>(u32(position, 0))) < 0.0001);
            QVERIFY(qAbs(result.position.y() - std::bit_cast<float>(u32(position, 4))) < 0.0001);
            QVERIFY(qAbs(result.scale.x() - std::bit_cast<float>(u32(scale, 0))) < 0.000001);
            QVERIFY(qAbs(result.scale.y() - std::bit_cast<float>(u32(scale, 4))) < 0.000001);
            auto fixed = [](const QByteArray &b, int i) {
                return qint32(quint32(u16(b, i * 2)) << 16 | u16(b, 32 + i * 2));
            };
            for (int i = 0; i < 32; ++i) {
                const qint64 difference =
                    qAbs(qint64(fixed(i < 16 ? result.matrix : result.shadow, i % 16)) -
                         fixed(i < 16 ? expected : expectedShadow, i % 16));
                maximum = qMax(maximum, difference);
                QVERIFY2(difference <= 4,
                         qPrintable(QString("Actor matrix field %1 differs by %2 units")
                                        .arg(i)
                                        .arg(difference)));
            }
        }
        qInfo() << "468 original Actor main/shadow matrices; maximum fixed-point difference:"
                << maximum;
    }
    void actorMainDrawingIsAtomic() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        const auto resources = Directors::load(rom);
        int selector = 0;
        while (!resources.selectors()[selector])
            ++selector;
        ScenePlaybackStart start;
        start.mode = 0;
        auto cameras = SceneCameras::freshModeTwo(rom);
        ScenePlayback scene(rom, resources, selector, start, cameras);
        QByteArray record(336, 0);
        put32(record, 0xe8, 30);
        for (int i = 0; i < 3; ++i)
            put32(record, 0x104 + i * 4, std::bit_cast<quint32>(1.f));
        scene.actors().supplyActor(0, record);
        const auto before = scene.actors().actor(0)->record(),
                   channel = scene.transforms().channel(0);
        auto bad = record;
        put8(bad, 0x13e, 20);
        scene.actors().supplyActor(27, bad);
        QVERIFY_THROWS_EXCEPTION(Error, scene.prepareModeZeroDrawing(20));
        QCOMPARE(scene.actors().actor(0)->record(), before);
        QCOMPARE(scene.transforms().channel(0), channel);
        QCOMPARE(scene.completedUpdates(), 0U);
        put8(bad, 0x13e, 0);
        put32(bad, 0x130, std::bit_cast<quint32>(std::numeric_limits<float>::quiet_NaN()));
        scene.actors().supplyActor(27, bad);
        QVERIFY_THROWS_EXCEPTION(Error, scene.prepareModeZeroDrawing(20));
        QCOMPARE(scene.actors().actor(0)->record(), before);
        QCOMPARE(scene.transforms().channel(0), channel);
        bad = before;
        put8(bad, 0x13f, 10);
        QVERIFY_THROWS_EXCEPTION(Error,
                                 ActorMatrices::prepare(rom, bad, channel, cameras.registered()));
        scene.actors().supplyActor(27, record);
        scene.prepareModeZeroDrawing(20);
        const auto drawing = ActorMatrices::prepare(rom, before, scene.transforms().channel(0),
                                                    cameras.registered());
        auto expected = before;
        expected.replace(0xa0, 64, drawing.matrix);
        expected.replace(0x20, 64, drawing.shadow);
        expected.replace(0x60, 64, drawing.shadow);
        put32(expected, 0xfc, std::bit_cast<quint32>(float(drawing.position.x())));
        put32(expected, 0x100, std::bit_cast<quint32>(float(drawing.position.y())));
        QCOMPARE(scene.actors().actor(0)->record(), expected);
        QCOMPARE(scene.actors().actor(27)->record(), expected);
        QCOMPARE(scene.completedUpdates(), 0U);
        const auto prepared = scene.transforms().channel(0);
        QVERIFY_THROWS_EXCEPTION(Error, scene.prepareModeZeroDrawing(21));
        QCOMPARE(scene.transforms().channel(0), prepared);
        QCOMPARE(scene.actors().actor(0)->record(), expected);
        scene.setMode(2);
        QVERIFY_THROWS_EXCEPTION(Error, scene.prepareModeZeroDrawing(20));
        QCOMPARE(scene.transforms().channel(0), prepared);
        QCOMPARE(scene.actors().actor(0)->record(), expected);
    }
    void sceneMatricesAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start(
            "node", {QFINDTESTDATA("scene-matrix-mips.cjs"), path, work.filePath("matrices.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile input(work.filePath("matrices.json"));
        QVERIFY(input.open(QIODevice::ReadOnly));
        const auto cases = QJsonDocument::fromJson(input.readAll()).object()["cases"].toArray();
        QCOMPARE(cases.size(), 36);
        const auto rom = Rom::open(path);
        qint64 maxDifference = 0;
        for (const auto entry : cases) {
            const auto row = entry.toObject();
            const auto initial = QByteArray::fromHex(row["initial"].toString().toLatin1());
            const auto expected = QByteArray::fromHex(row["result"].toString().toLatin1());
            SceneTransforms state;
            for (int i = 0; i < 20; ++i)
                state.supplyChannel(i, initial.mid(i * 88, 88));
            const auto camera =
                SceneCamera(QByteArray::fromHex(row["camera"].toString().toLatin1()), 1.f);
            state.prepareMatrices(rom, camera, row["count"].toInt());
            for (int i = 0; i < 20; ++i) {
                const auto actual = state.channel(i), target = expected.mid(i * 88, 88);
                QCOMPARE(actual.mid(64), target.mid(64));
                if (i >= row["count"].toInt()) {
                    QCOMPARE(actual, target);
                    continue;
                }
                QCOMPARE(state.layerMatrix(i),
                         QByteArray::fromHex(row["layers"].toArray()[i].toString().toLatin1()));
                auto fixed = [](const QByteArray &b, int field) {
                    return qint32(quint32(u16(b, field * 2)) << 16 | u16(b, 32 + field * 2));
                };
                for (int field = 0; field < 16; ++field) {
                    const auto difference =
                        qAbs(qint64(fixed(actual, field)) - fixed(target, field));
                    maxDifference = qMax(maxDifference, difference);
                    // Allow two 16.16 least-significant units for host trig rounding.
                    // Final pixel accuracy is a separate rendering concern.
                    QVERIFY2(difference <= 2,
                             qPrintable(QString("Channel %1 field %2 differs by %3 fixed units")
                                            .arg(i)
                                            .arg(field)
                                            .arg(difference)));
                }
            }
        }
        qInfo() << "36 camera/count cases, 300 matrices; maximum 16.16 difference:"
                << maxDifference;
    }
    void worldDrawingAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFileInfo(QString::fromUtf8(__FILE__)).absoluteDir().filePath(
            "world-drawing-mips.cjs"), path, work.filePath("draw.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("draw.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto cases = QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray();
        QCOMPARE(cases.size(), 15);
        const auto clip = SceneWorldDrawing::clipMatrix();
        const auto camera = SceneCamera::orthographic(clip);
        for (const auto &value : cases) {
            const auto row = value.toObject();
            auto record = SceneProjection().record();
            for (const auto &entry : {qMakePair("sx", 0x24), qMakePair("sy", 0x28),
                                      qMakePair("x", 0x30), qMakePair("y", 0x34)})
                put32(record, entry.second, std::bit_cast<quint32>(float(row[entry.first].toDouble())));
            const auto model = SceneWorldDrawing::modelMatrix(SceneProjection(record));
            const auto events = row["events"].toArray();
            QCOMPARE(events.size(), 5);
            for (const auto &event : events) {
                const auto expected = event.toObject();
                QCOMPARE(clip, QByteArray::fromHex(expected["clip"].toString().toLatin1()));
                QCOMPARE(model, QByteArray::fromHex(expected["model"].toString().toLatin1()));
            }
            const auto center = camera.projectPackedOrigin(model);
            const auto projected = camera.projectPackedPlane(model, {-20, 30, 0}, {1, 0, 0}, {0, -1, 0}, {40, 60});
            QVERIFY(center.visible);
            QCOMPARE(projected.mapping[2], 0.);
            QCOMPARE(projected.mapping[5], 0.);
            QCOMPARE(projected.mapping[8], 1.);
            QVERIFY(qAbs(center.screen.x() - (160 + row["x"].toDouble())) < .25);
            QVERIFY(qAbs(center.screen.y() - (120 - row["y"].toDouble())) < .1);
            for (const auto &point : projected.clip) {
                QVERIFY(point.x() >= -.001 && point.x() <= 320.001);
                QVERIFY(point.y() >= -.001 && point.y() <= 240.001);
            }
        }
        QVERIFY(!camera.project({0, 0, 1}).visible);
        QVERIFY(!camera.project({0, 0, -3000}).visible);
        const auto model = SceneWorldDrawing::modelMatrix(SceneProjection());
        QVERIFY(camera.projectPackedPlane(model, {0, 0, 200}, {1, 0, 0}, {0, 1, 0}, {20, 20}).clip.isEmpty());
        const auto crossed = camera.projectPackedPlane(model, {-20, 0, 200}, {1, 0, -20}, {0, 1, 0}, {20, 20});
        QVERIFY(crossed.clip.size() >= 3);
        QVERIFY_THROWS_EXCEPTION(Error, SceneCamera::orthographic({}));
        QVERIFY_THROWS_EXCEPTION(Error, SceneCamera::orthographic(QByteArray(64, 0)));
        auto selected = camera;
        QVERIFY_THROWS_EXCEPTION(Error, selected.select({0, 0, 0, 0, 0, 120000, 45000}));
    }
    void sceneMatrixProjectionAndBounds() {
        float matrix[16], scale[16];
        lordly_matrix_translate(matrix, 10.f, 20.f, -30.f);
        lordly_matrix_scale(scale, 2.f, 3.f, 4.f);
        lordly_matrix_multiply(matrix, matrix, scale);
        QCOMPARE(matrix[12], 20.f);
        QCOMPARE(matrix[13], 60.f);
        QCOMPARE(matrix[14], -120.f);
        QByteArray packed(64, 0);
        QVERIFY(lordly_matrix_pack(reinterpret_cast<uint8_t *>(packed.data()), matrix));
        const auto before = packed;
        matrix[12] = 32768.f;
        QVERIFY(!lordly_matrix_pack(reinterpret_cast<uint8_t *>(packed.data()), matrix));
        QCOMPARE(packed, before);
        QByteArray bank(56, 0);
        const float values[14] = {90, 4.f / 3, 0.1f, 1000, 1, 0, 0, 120, 0, 0, 0, 0, 1, 0};
        for (int i = 0; i < 14; ++i)
            put32(bank, i * 4, std::bit_cast<quint32>(values[i]));
        const SceneCamera camera(bank, 1);
        // Translated/scaled (5, -10, 30) is world (30,30,0), hence (190,90).
        const auto point = camera.projectPackedPoint(packed, {5, -10, 30});
        QVERIFY(qAbs(point.screen.x() - 190) < 0.0001);
        QVERIFY(qAbs(point.screen.y() - 90) < 0.0001);
        QVERIFY(point.visible);
        // Eye at Z10, near Z8. A tilted 2x2 plane spans Z7..9, so exactly
        // its left half survives. Expected screen corners are hand-computed.
        put32(bank, 8, std::bit_cast<quint32>(2.f));
        put32(bank, 28, std::bit_cast<quint32>(10.f));
        const SceneCamera clipping(bank, 1);
        lordly_matrix_identity(matrix);
        QByteArray identityMatrix(64, 0);
        QVERIFY(lordly_matrix_pack(reinterpret_cast<uint8_t *>(identityMatrix.data()), matrix));
        const auto plane =
            clipping.projectPackedPlane(identityMatrix, {-1, 1, 7}, {1, 0, 1}, {0, -1, 0}, {2, 2});
        QCOMPARE(plane.clip.size(), 4);
        const QVector<QPointF> expected{{120, 80}, {160, 60}, {160, 180}, {120, 160}};
        for (const auto p : expected) {
            bool found = false;
            for (const auto actual : plane.clip)
                found |= qAbs(actual.x() - p.x()) < 0.001 && qAbs(actual.y() - p.y()) < 0.001;
            QVERIFY(found);
        }
        QVERIFY(
            clipping.projectPackedPlane(identityMatrix, {-1, 1, 11}, {1, 0, 1}, {0, -1, 0}, {2, 2})
                .clip.isEmpty());
        QVERIFY(
            clipping
                .projectPackedPlane(identityMatrix, {-1, 1, -2000}, {1, 0, 0}, {0, -1, 0}, {2, 2})
                .clip.isEmpty());
        QVERIFY_THROWS_EXCEPTION(
            Error, clipping.projectPackedPlane(identityMatrix, {}, {1, 0, 0}, {0, 1, 0}, {0, 1}));
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required for current-ROM matrix constants");
        const auto rom = Rom::open(path);
        SceneTransforms state;
        const auto identity = state.channel(0);
        auto overflow = state.channel(19);
        put32(overflow, 0x40, std::bit_cast<quint32>(1e30f));
        state.supplyChannel(19, overflow);
        QVERIFY_THROWS_EXCEPTION(Error, state.prepareMatrices(rom, camera, 20));
        QCOMPARE(state.channel(0), identity);
        QCOMPARE(state.channel(19), overflow);
        QVERIFY_THROWS_EXCEPTION(Error, state.prepareMatrices(rom, camera, 21));
        QCOMPARE(state.channel(0), identity);
    }
    void sceneTransformsAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            QTemporaryDir work;
            QProcess reference;
            reference.start("node", {QFINDTESTDATA("scene-transform-mips.cjs"), path,
                                     work.filePath("transforms.json")});
            QVERIFY(reference.waitForFinished(60000));
            QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
            QFile input(work.filePath("transforms.json"));
            QVERIFY(input.open(QIODevice::ReadOnly));
            const auto oracle = QJsonDocument::fromJson(input.readAll()).object();
            const auto rom = Rom::open(path);
            QMap<int, SceneTransformAsset> assets;
            for (const auto entry : oracle["assets"].toArray()) {
                const auto item = entry.toObject();
                const int selector = item["selector"].toInt();
                if (item["decoded"].isNull()) {
                    QVERIFY_THROWS_EXCEPTION(Error, SceneTransformAsset::load(rom, selector));
                    continue;
                }
                const auto asset = SceneTransformAsset::load(rom, selector);
                QCOMPARE(asset.key, quint32(item["key"].toInteger()));
                QCOMPARE(asset.decoded, QByteArray::fromHex(item["decoded"].toString().toLatin1()));
                assets[selector] = asset;
            }
            QCOMPARE(oracle["assets"].toArray().size(), 62);
            QCOMPARE(assets.size(), 61);
            QCOMPARE(oracle["rejected"].toArray().size(), 3);
            for (const auto entry : oracle["rejected"].toArray()) {
                const auto row = entry.toObject();
                SceneTransforms state;
                QVERIFY_THROWS_EXCEPTION(
                    Error, state.start(assets[row["selector"].toInt()], row["group"].toInt(), 3));
                QVERIFY(state.done());
            }
            auto records = [](const SceneTransforms &state) {
                QByteArray bytes;
                for (int channel = 0; channel < 20; ++channel)
                    bytes += state.channel(channel);
                return bytes;
            };
            QCOMPARE(records(SceneTransforms{}),
                     QByteArray::fromHex(oracle["identity"].toString().toLatin1()));
            int snapshots = 0;
            const auto results = oracle["results"].toArray();
            for (const auto value : results) {
                const auto row = value.toObject();
                const auto asset = row["changed"].isNull()
                                       ? assets[row["selector"].toInt()]
                                       : SceneTransformAsset::parse(QByteArray::fromHex(
                                             row["changed"].toString().toLatin1()));
                SceneTransforms state;
                state.start(asset, row["group"].toInt(), row["duration"].toInt());
                const auto expected = row["states"].toArray();
                for (int i = 0; i < expected.size(); ++i) {
                    if (i)
                        state.advance();
                    const auto snapshot = expected[i].toObject();
                    QCOMPARE(records(state),
                             QByteArray::fromHex(snapshot["channels"].toString().toLatin1()));
                    QCOMPARE(state.done(), snapshot["done"].toBool());
                    QCOMPARE(state.remaining(), quint32(snapshot["remaining"].toInteger()));
                    QCOMPARE(state.nextKeyframe(), snapshot["next"].toInt());
                    QCOMPARE(state.deltas(),
                             QByteArray::fromHex(snapshot["deltas"].toString().toLatin1()));
                    ++snapshots;
                }
            }
            qInfo() << "Transform comparison:" << assets.size() << "resources," << results.size()
                    << "sequences," << snapshots << "snapshots";
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void sceneTransformInvalidInputsAreAtomic() {
        QByteArray bytes(8 + 960 + 16, 0);
        put32(bytes, 0, 2);
        put32(bytes, 4, 1);
        put32(bytes, 488, 12345);
        put32(bytes, 976, 1);
        put32(bytes, 980, 0xffffffffU);
        const auto asset = SceneTransformAsset::parse(bytes);
        SceneTransforms state;
        state.start(asset, 0, 3);
        state.advance();
        const auto before = state.channel(0), deltas = state.deltas();
        const auto remaining = state.remaining();
        QVERIFY_THROWS_EXCEPTION(Error, state.start(asset, 0, 0));
        QCOMPARE(state.channel(0), before);
        QCOMPARE(state.deltas(), deltas);
        QCOMPARE(state.remaining(), remaining);
        QVERIFY_THROWS_EXCEPTION(Error, state.start(asset, 1, 1));
        auto malformed = bytes;
        put32(malformed, 976, 2);
        QVERIFY_THROWS_EXCEPTION(Error, state.start(SceneTransformAsset::parse(malformed), 0, 3));
        QVERIFY_THROWS_EXCEPTION(Error, SceneTransformAsset::parse(bytes.first(bytes.size() - 4)));
        auto overflow = bytes;
        put32(overflow, 488, 0x80000000U);
        QVERIFY_THROWS_EXCEPTION(Error, state.start(SceneTransformAsset::parse(overflow), 0, -1));
        QCOMPARE(state.channel(0), before);
        QCOMPARE(state.deltas(), deltas);
        QCOMPARE(state.remaining(), remaining);
        auto oversized = asset;
        oversized.groups[0] = QVector<int>(21, 0);
        QVERIFY_THROWS_EXCEPTION(Error, state.start(oversized, 0, 1));
        QCOMPARE(state.channel(0), before);
        QVERIFY_THROWS_EXCEPTION(Error, state.supplyChannel(20, QByteArray(88, 0)));
        auto invalid = before;
        put32(invalid, 64, 0x7f800000);
        QVERIFY_THROWS_EXCEPTION(Error, state.supplyChannel(0, invalid));
        QCOMPARE(state.channel(0), before);
    }
    void sceneTransformPlaybackTiming() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        auto bytes = Rom::open(path).bytes();
        int allocation = 0x2700000;
        auto resource = [&](const QByteArray &raw) {
            const auto packed = encodeLzss(raw);
            const auto key = quint32(allocation - 0x594280);
            put32(bytes, allocation, quint32(packed.size() + 4));
            put32(bytes, allocation + 4, quint32(raw.size()));
            bytes.replace(allocation + 8, packed.size(), packed);
            allocation += (int(packed.size()) + 9) & ~1;
            return key;
        };
        QByteArray transform(8 + 960 + 16, 0);
        put32(transform, 0, 2);
        put32(transform, 4, 1);
        put32(transform, 8 + 0xa0, 2000);
        put32(transform, 488 + 0xa0, 8000);
        put32(transform, 976, 1);
        put32(transform, 980, 0xffffffffU);
        put32(bytes, 0x594280 + 0x19a63ec + 4, resource(transform));
        const QVector<quint32> words{8,    0, 0,           3,          0,           0x80000000U,
                                     0xd,  0, 1,           0,          0x80000002U, 0x80000000U,
                                     0x7d, 0, 0x80000001U, 0xff000001U};
        QByteArray script(words.size() * 4, 0);
        for (int i = 0; i < words.size(); ++i)
            put32(script, i * 4, words[i]);
        put32(bytes, 0x1f3ca84, 8);
        put32(bytes, 0x1f3ca8c, resource(script)); // Regular scene, outside the title selector.
        const auto rom = Rom::fromBytes(bytes);
        const auto directors = Directors::load(rom);
        auto create = [&] {
            ScenePlaybackStart start;
            start.mode = 0;
            return ScenePlayback(rom, directors, 1, start, SceneCameras::freshModeTwo(rom));
        };
        // This scene contains no other scheduled domain objects.
        auto emptyDomains = [](LordlySceneService) { return true; };
        auto baseline = create(), resumed = create();
        const float positions[] = {2, 4, 6, 8, 8};
        bool retry = false;
        auto delayedDomains = [&](LordlySceneService) {
            retry = !retry;
            return !retry;
        };
        for (int tick = 0; tick < 5; ++tick) {
            const auto expected = tick == 4 ? ScenePlayback::Released : ScenePlayback::Advanced;
            const auto result = baseline.advance(emptyDomains);
            QVERIFY2(result == expected, qPrintable(baseline.reason()));
            QCOMPARE(std::bit_cast<float>(u32(baseline.transforms().channel(0), 0x40)),
                     positions[tick]);
            QCOMPARE(baseline.transforms().remaining(), quint32(qMax(3 - tick, 0)));
            QCOMPARE(baseline.transforms().done(), tick >= 3);
            ScenePlayback::Result continued;
            int attempts = 0;
            do {
                continued = resumed.advance(delayedDomains, {}, 1, 1);
                QVERIFY2(++attempts < 200, qPrintable(resumed.reason()));
            } while (continued == ScenePlayback::Suspended || continued == ScenePlayback::Budget);
            QCOMPARE(continued, expected);
            QCOMPARE(resumed.transforms().channel(0), baseline.transforms().channel(0));
            QCOMPARE(resumed.transforms().remaining(), baseline.transforms().remaining());
            QCOMPARE(resumed.director().state().resume_cursor,
                     baseline.director().state().resume_cursor);
        }
        auto alternate = create();
        QCOMPARE(alternate.advance(emptyDomains), ScenePlayback::Advanced);
        alternate.setAlternate(1);
        const auto held = alternate.transforms().channel(0);
        QCOMPARE(alternate.advance(), ScenePlayback::Advanced);
        QCOMPARE(alternate.transforms().channel(0), held);
        QCOMPARE(alternate.transforms().remaining(), 3U);
        alternate.setAlternate(0);
        QCOMPARE(alternate.advance(emptyDomains), ScenePlayback::Advanced);
        QCOMPARE(std::bit_cast<float>(u32(alternate.transforms().channel(0), 0x40)), 4.f);
    }
    void actorDividerAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            QTemporaryDir work;
            QProcess reference;
            reference.start("node", {QFINDTESTDATA("actor-divider-mips.cjs"), path,
                                     work.filePath("divider.json")});
            QVERIFY(reference.waitForFinished(60000));
            QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
            QFile input(work.filePath("divider.json"));
            QVERIFY(input.open(QIODevice::ReadOnly));
            const auto rows =
                QJsonDocument::fromJson(input.readAll()).object()["results"].toArray();
            QCOMPARE(rows.size(), 72);
            const auto rom = Rom::open(path);
            for (const auto value : rows) {
                const auto row = value.toObject();
                SceneActors actors(rom, 0, 0);
                ActorDivider divider;
                divider.supply(QByteArray::fromHex(row["initialDivider"].toString().toLatin1()));
                actors.supplyDivider(divider);
                for (const auto entry : row["initial"].toArray()) {
                    const auto item = entry.toObject();
                    actors.supplyActor(item["slot"].toInt(),
                                       QByteArray::fromHex(item["record"].toString().toLatin1()));
                }
                const auto operations = row["operations"].toArray(),
                           states = row["states"].toArray();
                for (int i = 0; i < operations.size(); ++i) {
                    const auto op = operations[i].toObject(), state = states[i].toObject();
                    if (op.contains("positions")) {
                        for (const auto p : op["positions"].toArray()) {
                            const auto item = p.toObject();
                            const int slot = item["slot"].toInt();
                            auto record = actors.actor(slot)->record();
                            put32(record, 0x11c,
                                  std::bit_cast<quint32>(float(item["x"].toDouble())));
                            put32(record, 0x124,
                                  std::bit_cast<quint32>(float(item["z"].toDouble())));
                            actors.supplyActor(slot, record);
                        }
                        actors.advanceDivider();
                    } else {
                        QVector<quint32> args;
                        for (const auto arg : op["args"].toArray())
                            args << quint32(arg.toInteger());
                        int ignored = 0;
                        QVERIFY(actors.service(quint32(op["op"].toInt()), args, ignored));
                    }
                    QCOMPARE(actors.divider().record(),
                             QByteArray::fromHex(state["divider"].toString().toLatin1()));
                    for (const auto entry : state["actors"].toArray()) {
                        const auto item = entry.toObject();
                        QCOMPARE(actors.actor(item["slot"].toInt())->record(),
                                 QByteArray::fromHex(item["record"].toString().toLatin1()));
                    }
                }
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void actorDividerPrecedesMovement() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto resources = Directors::load(rom);
        int selector = 1;
        while (!resources.selectors()[selector])
            ++selector;
        ScenePlaybackStart start;
        start.mode = 0;
        ScenePlayback scene(rom, std::move(resources), selector, start,
                            SceneCameras::freshModeTwo(rom));
        QByteArray record(336, 0);
        put32(record, 0xe8, 30);
        put32(record, 0x11c, std::bit_cast<quint32>(-1.f));
        scene.actors().supplyActor(0, record);
        int ignored = 0;
        QVERIFY(scene.actors().service(0x5f, {0, 0, 10, 0, 3, 1}, ignored));
        LordlyActorMotion motion{};
        motion.present = 1;
        motion.remaining = 2;
        motion.vx = 2;
        scene.actors().supplyMotion(0, motion);
        auto emptyOtherDomains = [](LordlySceneService) { return true; };
        int attempts = 0;
        while (scene.schedule().phase != 12) {
            QCOMPARE(scene.advance(emptyOtherDomains, {}, 100, 1), ScenePlayback::Budget);
            QVERIFY(++attempts < 20);
        }
        QCOMPARE(u8(scene.actors().actor(0)->record(), 0x13e), quint8(1));
        QCOMPARE(scene.actors().actor(0)->pose().actor().position.x, -1.f);
        QCOMPARE(scene.advance(emptyOtherDomains, {}, 100, 1), ScenePlayback::Budget);
        QCOMPARE(scene.actors().actor(0)->pose().actor().position.x, 1.f);
        QCOMPARE(u8(scene.actors().actor(0)->record(), 0x13e), quint8(1));
        scene.actors().advanceDivider();
        QCOMPARE(u8(scene.actors().actor(0)->record(), 0x13e), quint8(3));
        QVERIFY(scene.actors().service(0x75, {}, ignored));
        QCOMPARE(u8(scene.actors().actor(0)->record(), 0x13e), quint8(3));
        const auto before = scene.actors().actor(0)->record();
        QVERIFY_THROWS_EXCEPTION(Error, scene.actors().service(0x1c, {28, 1}, ignored));
        QCOMPARE(scene.actors().actor(0)->record(), before);
    }
    void actorMaterialsAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        try {
            QTemporaryDir work;
            QProcess reference;
            reference.start("node", {QFINDTESTDATA("actor-material-mips.cjs"), path,
                                     work.filePath("materials.json")});
            QVERIFY(reference.waitForFinished(60000));
            QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
            QFile input(work.filePath("materials.json"));
            QVERIFY(input.open(QIODevice::ReadOnly));
            const auto results =
                QJsonDocument::fromJson(input.readAll()).object()["results"].toArray();
            QCOMPARE(results.size(), 200);
            const auto rom = Rom::open(path);
            for (const auto value : results) {
                const auto row = value.toObject();
                SceneActors actors(rom, 2, 0);
                for (const auto entry : row["initial"].toArray()) {
                    const auto item = entry.toObject();
                    actors.supplyActor(item["slot"].toInt(),
                                       QByteArray::fromHex(item["record"].toString().toLatin1()));
                }
                const auto operations = row["operations"].toArray(),
                           states = row["states"].toArray();
                for (int i = 0; i < operations.size(); ++i) {
                    const auto op = operations[i].toObject(), state = states[i].toObject();
                    QByteArray commands;
                    if (op.contains("draw")) {
                        for (const auto slot : op["draw"].toArray())
                            commands += actors.renderMaterials(slot.toInt());
                    } else {
                        QVector<quint32> args;
                        for (const auto arg : op["args"].toArray())
                            args << quint32(arg.toInteger());
                        int result = 0;
                        QVERIFY(actors.service(quint32(op["op"].toInt()), args, result));
                    }
                    QCOMPARE(commands,
                             QByteArray::fromHex(state["commands"].toString().toLatin1()));
                    for (const auto entry : state["actors"].toArray()) {
                        const auto item = entry.toObject();
                        QCOMPARE(actors.actor(item["slot"].toInt())->record(),
                                 QByteArray::fromHex(item["record"].toString().toLatin1()));
                    }
                    QMap<int, QByteArray> tints, materials;
                    for (const auto entry : state["tints"].toArray()) {
                        const auto item = entry.toObject();
                        tints[item["slot"].toInt()] =
                            QByteArray::fromHex(item["record"].toString().toLatin1());
                    }
                    for (const auto entry : state["materials"].toArray()) {
                        const auto item = entry.toObject();
                        materials[item["slot"].toInt()] =
                            QByteArray::fromHex(item["record"].toString().toLatin1());
                    }
                    for (int slot = 0; slot < 28; ++slot) {
                        QCOMPARE(actors.materials().tint(slot), tints.value(slot));
                        QCOMPARE(actors.materials().material(slot), materials.value(slot));
                        int result = -1;
                        QVERIFY(actors.service(0x1f, {0, 0, quint32(slot)}, result));
                        QCOMPARE(bool(result), state["active"].toArray().contains(slot));
                    }
                }
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void actorMaterialOwnership() {
        ActorMaterials materials;
        materials.startTint({3, 1, 2, 3, 4, 5, 6, 10, 1}, {});
        const auto prior = materials.tint(3);
        QVERIFY_THROWS_EXCEPTION(Error,
                                 materials.startTint({0xffffffffU, 9, 8, 7, 6, 5, 4, 2, 0}, {0}));
        QCOMPARE(materials.tint(3), prior);
        QVERIFY(materials.tint(0).isEmpty());
        QVERIFY_THROWS_EXCEPTION(Error, materials.startMaterial({28, 1, 2, 3, 4, 5, 6, 0}));
        QVERIFY_THROWS_EXCEPTION(Error, materials.releaseMaterial(65536));
        QVERIFY_THROWS_EXCEPTION(Error, materials.active(-1));
        auto invalid = prior;
        put16(invalid, 8, 0);
        put16(invalid, 10, 65535);
        materials.supplyTint(3, invalid);
        QByteArray actor(336, char(-89));
        put32(actor, 0xe4, 3);
        const auto actorBefore = actor;
        QVERIFY_THROWS_EXCEPTION(Error, materials.render(actor));
        QCOMPARE(actor, actorBefore);
        QCOMPARE(materials.tint(3), invalid);
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            return;
        SceneActors actors(Rom::open(path), 2, 0);
        int result = 0;
        QVERIFY_THROWS_EXCEPTION(Error, actors.service(0xa7, {0xffffffffU}, result));
        QVERIFY_THROWS_EXCEPTION(Error, actors.renderMaterials(0));
    }
    void poseAudioSurvivesBudget() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        for (int bank = 1; bank <= ActorArt::bankCount(rom); ++bank) {
            const auto art = ActorArt::load(rom, bank);
            for (int state = 0; state < art.poses().size(); ++state) {
                const auto &program = art.poses()[state].records;
                if (program.isEmpty() || program.first().opcode < 17 || program.first().opcode > 20)
                    continue;
                ActorPosePlayer uninterrupted(rom, art, state), resumed(rom, art, state);
                QCOMPARE(uninterrupted.advance(), LORDLY_POSE_OK);
                QCOMPARE(resumed.advance(1), LORDLY_POSE_BUDGET);
                QVERIFY(!resumed.audioRequests().isEmpty());
                int attempts = 0, status;
                do {
                    status = resumed.advance(1);
                    QVERIFY(++attempts < 100);
                } while (status == LORDLY_POSE_BUDGET);
                QCOMPARE(status, LORDLY_POSE_OK);
                QCOMPARE(resumed.audioRequests().size(), uninterrupted.audioRequests().size());
                for (int i = 0; i < resumed.audioRequests().size(); ++i) {
                    QCOMPARE(resumed.audioRequests()[i].context,
                             uninterrupted.audioRequests()[i].context);
                    QCOMPARE(resumed.audioRequests()[i].value,
                             uninterrupted.audioRequests()[i].value);
                }
                return;
            }
        }
        QFAIL("The retail corpus should contain a program beginning with sound");
    }
    void actorSweepBudgetResume() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        SceneActors baseline(rom, 2, 0), resumed(rom, 2, 0);
        const int actorSlots[] = {0, 7, 27};
        const int banks[] = {30, 57, 63};
        for (int i = 0; i < 3; ++i) {
            int result = 0;
            const QVector<quint32> args{
                quint32(actorSlots[i]), quint32(banks[i]), 0, 0, 1000, 2000, 3000, 0, 0};
            QVERIFY(baseline.service(0x14, args, result));
            QVERIFY(resumed.service(0x14, args, result));
        }
        int pauses = 0;
        for (int tick = 0; tick < 64; ++tick) {
            QVERIFY(baseline.advancePoses());
            int attempts = 0;
            while (!resumed.advancePoses(1)) {
                ++pauses;
                QVERIFY(++attempts < 100);
            }
            for (const int slot : actorSlots)
                QCOMPARE(resumed.actor(slot)->record(), baseline.actor(slot)->record());
        }
        QVERIFY(pauses > 0);
    }
    void imageCacheAgainstMips() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"); if(path.isEmpty()) QSKIP("Private ROM required");
        QTemporaryDir work; QProcess reference;
        reference.start("node",{QFINDTESTDATA("scene-image-cache-mips.cjs"),path,work.filePath("images.json")});
        QVERIFY(reference.waitForFinished(60000)); QVERIFY2(reference.exitCode()==0,reference.readAllStandardError().constData());
        QFile file(work.filePath("images.json")); QVERIFY(file.open(QIODevice::ReadOnly));
        const auto data=QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(data["decisions"].toArray().size(),240);
        for(const auto &value:data["decisions"].toArray()) {
            const auto row=value.toObject(); SceneEffects effects;
            if(!row["focus"].isNull()) {
                effects.setSepia(true);
                if(row["focus"].toInt()>=0) effects.selectColorActor(row["focus"].toInt(),{});
            }
            effects.setImageProcessing(row["processing"].toInt()&1);
            if(!row["selector"].isNull()) effects.capture().start(row["selector"].toInt(),4);
            const auto processed=effects.processActorImage(row["slot"].toInt());
            QCOMPARE(processed,row["flag"].toInt()!=0);
            QCOMPARE(effects.images().touch(30,2,0,processed),quint8(row["flag"].toInt()));
            QCOMPARE(effects.images().touch(30,2,0,!processed),quint8(row["flag"].toInt()));
        }
        SceneImageCache images;
        int conversions=0;
        for(const auto &value:data["sequence"].toArray()) {
            const auto row=value.toObject(); const auto action=row["action"].toString();
            if(action=="convert") { images.convertAll(); ++conversions; }
            else if(action=="age") images.finishDraw();
            else if(action=="focus") images.invalidate(30,2);
            else {
                const int decoded=row["decodes"].toArray().last().toInt();
                const bool newlyDecoded=action=="normal"||action=="miss"||action=="focused miss";
                const int expected=newlyDecoded ? decoded : action=="hit" ? decoded+conversions : decoded;
                QCOMPARE(images.touch(30,2,0,action!= "normal" && action!="focused miss"),quint8(expected));
            }
            // Probe a copy so checking expiry cannot keep the original entry alive.
            if(action=="age") { auto copy=images; QCOMPARE(copy.touch(30,2,0,false),quint8(row["present"].toBool()?1:0)); }
        }
        SceneEffects effects; QVERIFY_THROWS_EXCEPTION(Error,effects.selectColorActor(0,{}));
        effects.setSepia(true); effects.selectColorActor(257,{}); QCOMPARE(effects.selectedColorActor(),1);
        QVERIFY_THROWS_EXCEPTION(Error,effects.selectColorActor(28,{})); QCOMPARE(effects.selectedColorActor(),1);
    }
    void focusRenderingKeepsPriorImages() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"); if(path.isEmpty()) QSKIP("Private ROM required");
        const auto rom=Rom::open(path); SceneActors actors(rom,0,255); int value=0;
        QVERIFY(actors.service(0x14,{0,30,1,2,quint32(-40000),0,0,0,0},value));
        QVERIFY(actors.service(0x14,{1,31,1,2,40000,0,0,0,0},value));
        QByteArray bank(56,0); const float values[]{90,4.f/3,1,20000,1,0,0,120,0,0,0,0,1,0};
        for(int i=0;i<14;++i) put32(bank,i*4,std::bit_cast<quint32>(values[i]));
        const auto camera=SceneCamera(bank,1); SceneTransforms transforms;
        transforms.prepareMatrices(rom,camera,20); actors.prepareModeZeroMatrices(camera,transforms);
        const auto queue=SceneDrawQueue::build(actors.actorRecords(),{},camera,{0x80300000,0x80310000});
        SceneEffects effects; effects.setSepia(true); SceneActorRenderer renderer(rom);
        auto render=[&] { return renderer.layered(actors,queue,0,0,{camera,{255,255,255},{},true,&effects}).image; };
        const auto sepia=render(); effects.selectColorActor(0,actors.actorRecords()); const auto one=render(); QVERIFY(one!=sepia);
        const auto prior=effects;
        effects.selectColorActor(1,actors.actorRecords()); const auto both=render(); QVERIFY(both!=one);
        const auto bothState=effects;
        auto normalActors=actors; const auto normal=renderer.layered(normalActors,queue,0,0,{camera,{255,255,255},{}}).image;
        QCOMPARE(both,normal);
        effects=prior; QCOMPARE(render(),one);
        effects=bothState;
        for(int i=0;i<3;++i) effects.images().finishDraw();
        QVERIFY(render()!=both); // The previous non-selected owner's expired art reloads with sepia.
    }
    void specialPassAgainstMips() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"); if(path.isEmpty()) QSKIP("Private ROM required");
        QTemporaryDir work; QProcess reference;
        reference.start("node", {QFINDTESTDATA("scene-special-mips.cjs"),path,work.filePath("special.json")});
        QVERIFY(reference.waitForFinished(60000)); QVERIFY2(reference.exitCode()==0,reference.readAllStandardError().constData());
        QFile file(work.filePath("special.json")); QVERIFY(file.open(QIODevice::ReadOnly));
        const auto rows=QJsonDocument::fromJson(file.readAll()).object()["cases"].toArray(); QCOMPARE(rows.size(),126);
        for(const auto &value:rows) {
            const auto row=value.toObject(); SceneEffects effects;
            if(row["enabled"].toBool()) effects.service(0xa9,{});
            if(row["selector"].toInt()>=0) {
                effects.capture().start(row["selector"].toInt(),4);
                for(int i=0;i<row["progress"].toInt();++i) effects.capture().advance();
            }
            std::array<QByteArray,28> records;
            const auto sources=row["sources"].toArray();
            for(int i=0;i<sources.size();++i) { records[i]=QByteArray(336,0); put32(records[i],0xe8,sources[i].toInt()); put8(records[i],0x13c,quint8(17+i)); put8(records[i],0x141,quint8(i%4)); }
            const auto passes=effects.specialActorPasses(records);
            const auto expected=row["calls"].toArray();
            QCOMPARE(passes.size(),expected.size());
            for(int i=0;i<passes.size();++i) {
                const auto call=expected[i].toObject(); QCOMPARE(passes[i].slot,call["slot"].toInt());
                QCOMPARE(passes[i].sepia,call["processing"].toInt()!=0);
                QCOMPARE(passes[i].alpha,call["pass"].toInt() ? call["opacity"].toInt() : call["alpha"].toInt());
            }
        }
    }
    void specialActorRendering() {
        const auto path=qEnvironmentVariable("LORDLY_TEST_ROM"); if(path.isEmpty()) QSKIP("Private ROM required");
        const auto rom=Rom::open(path); SceneActors actors(rom,2,17,[](int,float,float){return 0.f;}); int value=0;
        actors.supplyBodyRows(QVector<QByteArray>(28,QByteArray(248,0)));
        for(int slot=0;slot<2;++slot) {
            QVERIFY(actors.service(0x14,{quint32(slot),30,1,2,0,0,0,0,0},value));
            QVERIFY(actors.service(0x2a,{quint32(slot),81,10,1,0,81},value));
        }
        QVERIFY(actors.service(0x1e,{0,255,255,255,0,0,0,30,0},value));
        const auto camera=SceneCameras::freshModeTwo(rom).actor();
        actors.prepareModeTwoMatrices(camera,{{0,0,0},{{200,-200,50},{-200,200,75}}});
        const auto before=actors.actorRecords();
        const auto tint=actors.materials().tint(0);
        SceneEffects effects; effects.service(0xa9,{}); SceneActorRenderer renderer(rom);
        const auto normal=renderer.special(actors,effects,{0,0,0,0,0,0},{camera,{255,255,255},{}});
        QVERIFY(!normal.layers.isEmpty());
        for(const auto &layer:normal.layers) { QCOMPARE(layer.slot,0); QVERIFY(!layer.shadow); }
        effects.capture().start(4,4); effects.capture().advance();
        const auto blended=renderer.special(actors,effects,{0,0,0,0,0,0},{camera,{255,255,255},{}});
        QCOMPARE(blended.layers.size(),normal.layers.size()*2);
        QVERIFY(blended.image!=normal.image);
        QCOMPARE(actors.actorRecords(),before); QCOMPARE(actors.materials().tint(0),tint);
        QVERIFY(!effects.sepia());
        QCOMPARE(renderer.special(actors,effects,{0,0,0,0,0,0},{camera,{255,255,255},{}}).image,blended.image);
    }
    void captureAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFileInfo(QString::fromUtf8(__FILE__)).absoluteDir().filePath("scene-capture-mips.cjs"), path, work.filePath("capture.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("capture.json")); QVERIFY(file.open(QIODevice::ReadOnly));
        const auto data = QJsonDocument::fromJson(file.readAll()).object();
        auto compare = [](const SceneCapture &capture, const QJsonObject &row) {
            QCOMPARE(capture.record().toHex(), row["record"].toString().toLatin1());
            if (!row["alpha"].isNull()) QCOMPARE(capture.alpha(), row["alpha"].toInt());
        };
        QCOMPARE(data["sequences"].toArray().size(), 112);
        for (const auto &value : data["sequences"].toArray()) {
            const auto row = value.toObject(); SceneCapture capture;
            capture.start(row["selector"].toInt(), row["duration"].toInt());
            compare(capture, row["initial"].toObject());
            for (const auto &state : row["states"].toArray()) { capture.advance(); compare(capture, state.toObject()); }
        }
        QCOMPARE(data["boundaries"].toArray().size(), 96);
        for (const auto &value : data["boundaries"].toArray()) {
            const auto row = value.toObject(); SceneCapture capture;
            capture.supplyRecord(QByteArray::fromHex(row["input"].toString().toLatin1()));
            capture.advance(); compare(capture, row);
        }
        const auto vertices = SceneCapture::vignetteVertices();
        QCOMPARE(data["vertices"].toArray().size(), 10);
        for (int i=0; i<10; ++i) {
            const auto row = data["vertices"].toArray()[i].toObject();
            QCOMPARE(vertices[i].x, row["x"].toInt()); QCOMPARE(vertices[i].y, row["y"].toInt()); QCOMPARE(vertices[i].alpha, row["alpha"].toInt());
        }
        SceneCapture capture; capture.start(2, 30);
        const auto before = capture.record();
        QVERIFY_THROWS_EXCEPTION(Error, capture.start(2, 65536)); QCOMPARE(capture.record(), before);
        QVERIFY_THROWS_EXCEPTION(Error, capture.supplyRecord(QByteArray(15, 0))); QCOMPARE(capture.record(), before);
    }
    void capturedPixels() {
        QImage original(320,240,QImage::Format_RGBA8888); original.fill(QColor(255,137,33,255));
        auto frame = SceneCapture::framebuffer(original);
        QCOMPARE(frame.pixelColor(0,0), QColor(255,140,33,255));
        QCOMPARE(original.pixelColor(0,0), QColor(255,137,33,255));
        SceneCapture capture; capture.start(2,4,original);
        QCOMPARE(capture.alpha(), 255); capture.advance(); QCOMPARE(capture.alpha(),192);
        const auto snapshot = capture;
        original.fill(Qt::blue); QCOMPARE(snapshot.frame(),frame);
        capture.advance(); capture.advance(); capture.advance(); QVERIFY(!capture.present());
        QVERIFY(!snapshot.frame().isNull()); QCOMPARE(snapshot.alpha(),192);
        const auto camera = SceneCamera::orthographic(SceneWorldDrawing::clipMatrix());
        const auto mask = SceneCapture::vignette(camera,SceneWorldDrawing::modelMatrix(SceneProjection{}));
        QCOMPARE(mask.pixelColor(160,120),QColor(0,0,0,10));
        QVERIFY(mask.pixelColor(2,120).alpha()>180);
        QCOMPARE(mask.pixelColor(160,0).alpha(),0);
    }
    void effectsAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFileInfo(QString::fromUtf8(__FILE__))
                                     .absoluteDir()
                                     .filePath("scene-effects-mips.cjs"),
                                 path, work.filePath("effects.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("effects.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto data = QJsonDocument::fromJson(file.readAll()).object();
        const auto cases = data["results"].toArray();
        QCOMPARE(cases.size(), 88);
        for (const auto &v : cases) {
            const auto row = v.toObject();
            SceneEffects effects;
            effects.setSharedColor({0x11, 0x22, 0x33, 0x44, 0x55});
            for (const auto &a : row["initial"].toArray()) {
                const auto record = a.toObject();
                effects.supplyColor(record["slot"].toInt(),
                                    QByteArray::fromHex(record["record"].toString().toLatin1()));
            }
            const auto operations = row["operations"].toArray(), states = row["states"].toArray();
            for (int step = 0; step < operations.size(); ++step) {
                const auto op = operations[step].toObject();
                if (op.contains("args")) {
                    QVector<quint32> args;
                    for (const auto &a : op["args"].toArray())
                        args << quint32(a.toInt());
                    QVERIFY(effects.service(0x33, args));
                } else
                    effects.advanceColors();
                QJsonArray actual;
                for (int slot = 0; slot < 20; ++slot)
                    if (!effects.colorRecord(slot).isEmpty())
                        actual.append(QJsonObject{
                            {"slot", slot},
                            {"record", QString::fromLatin1(effects.colorRecord(slot).toHex())}});
                QCOMPARE(actual, states[step].toObject()["records"].toArray());
                const auto &shared = effects.sharedColor();
                QCOMPARE(QByteArray(reinterpret_cast<const char *>(shared.data()), 5).toHex(),
                         states[step].toObject()["shared"].toString().toLatin1());
            }
        }
        SceneEffects effects;
        QCOMPARE(effects.specialBlackAlpha(), 0);
        QCOMPARE(data["special"].toArray().size(), 70);
        for (const auto &v : data["special"].toArray()) {
            const auto row = v.toObject();
            if (row["restart"].toBool())
                QVERIFY(effects.service(0xa9, {}));
            else
                effects.advanceSpecialBlack();
            QCOMPARE(effects.specialBlackRecord().toHex(), row["record"].toString().toLatin1());
            QCOMPARE(effects.specialBlackAlpha(), row["alpha"].toInt());
        }
        for (const auto &v : data["sources"].toArray()) {
            const auto row = v.toObject();
            QCOMPARE(SceneEffects::visibleAboveSpecialBlack(row["source"].toInt()),
                     row["visible"].toBool());
        }
        QVERIFY(effects.service(0x33, {1, 2, 3, 4, 5, 6, 3, 0}));
        const auto before = effects.colorRecord(0);
        auto invalid = before;
        put16(invalid, 0, 0);
        put16(invalid, 2, 0xffff);
        effects.supplyColor(19, invalid);
        QVERIFY_THROWS_EXCEPTION(Error, effects.advanceColors());
        QCOMPARE(effects.colorRecord(0), before);
        QCOMPARE(effects.colorRecord(19), invalid);
        QVERIFY_THROWS_EXCEPTION(Error, effects.service(0x33, {1, 2, 3, 4, 5, 6, 3, 20}));
        QCOMPARE(effects.colorRecord(0), before);
    }
    void turnsAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start(
            "node",
            {QFileInfo(QString::fromUtf8(__FILE__)).absoluteDir().filePath("actor-turn-mips.cjs"),
             path, work.filePath("turns.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("turns.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto cases = QJsonDocument::fromJson(file.readAll()).object()["results"].toArray();
        QCOMPARE(cases.size(), 266);
        const auto rom = Rom::open(path);
        for (const auto &v : cases) {
            const auto row = v.toObject();
            SceneActors scene(rom, 2, 0);
            scene.supplyActor(3, QByteArray::fromHex(row["initial"].toString().toLatin1()));
            scene.supplyTurnJob(
                3, ActorTurnJob(QByteArray::fromHex(row["initialJob"].toString().toLatin1())));
            const auto operations = row["operations"].toArray(), states = row["states"].toArray();
            for (int i = 0; i < operations.size(); ++i) {
                const auto operation = operations[i].toObject();
                int result = 0;
                if (operation.contains("args")) {
                    QVector<quint32> args;
                    for (const auto &a : operation["args"].toArray())
                        args << quint32(a.toInt());
                    QVERIFY(scene.service(0x15, args, result));
                } else
                    scene.advanceTurns();
                const auto expected = states[i].toObject();
                QCOMPARE(scene.actor(3)->record().toHex(), expected["actor"].toString().toLatin1());
                QCOMPARE(scene.turnJob(3).record().toHex(), expected["job"].toString().toLatin1());
                QVERIFY(scene.service(0x16, {0, 0, 3}, result));
                QCOMPARE(result, expected["query"].toInt());
            }
        }
        SceneActors missing(rom, 2, 0);
        int result = 0;
        QVERIFY(missing.service(0x15, {0, 0, 1, 0xffffffffU, 12}, result));
        const auto before = missing.turnJob(0).record();
        QVERIFY_THROWS_EXCEPTION(Error, missing.advanceTurns());
        QCOMPARE(missing.turnJob(0).record(), before);
        QVERIFY_THROWS_EXCEPTION(Error, missing.service(0x15, {0, 1, 1, 1, 12}, result));
        QCOMPARE(missing.turnJob(0).record(), before);
        QVERIFY_THROWS_EXCEPTION(Error, missing.service(0x15, {0, 0, 1, 0, 12}, result));
        QCOMPARE(missing.turnJob(0).record(), before);
    }
    void movementAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFileInfo(QString::fromUtf8(__FILE__))
                                     .absoluteDir()
                                     .filePath("scene-movement-mips.cjs"),
                                 path, work.filePath("movement.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("movement.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto cases = QJsonDocument::fromJson(file.readAll()).object()["results"].toArray();
        QCOMPARE(cases.size(), 234);
        const auto rom = Rom::open(path);
        auto fromMotion = [](const QByteArray &b, bool present) {
            return LordlyActorMotion{std::bit_cast<float>(u32(b, 0)),
                                     std::bit_cast<float>(u32(b, 4)),
                                     std::bit_cast<float>(u32(b, 8)),
                                     u16(b, 12),
                                     u8(b, 14),
                                     u8(b, 15),
                                     present ? 1 : 0};
        };
        auto motionBytes = [](const LordlyActorMotion &m) {
            QByteArray b(16, 0);
            put32(b, 0, std::bit_cast<quint32>(m.vx));
            put32(b, 4, std::bit_cast<quint32>(m.vy));
            put32(b, 8, std::bit_cast<quint32>(m.vz));
            put16(b, 12, m.remaining);
            put8(b, 14, m.pause);
            put8(b, 15, m.retained);
            return b;
        };
        for (const auto &v : cases) {
            const auto row = v.toObject(), options = row["options"].toObject();
            QJsonArray terrain;
            SceneActors scene(rom, options["mode"].toInt(), 0, [&](int mode, float x, float z) {
                terrain.append(QJsonArray{mode, x, z});
                return 7.25f + float(terrain.size()) / 4;
            });
            scene.supplySceneFlags(quint32(options["stateFlags"].toInt()));
            for (const auto &a : row["actors"].toArray()) {
                const auto actor = a.toObject();
                scene.supplyActor(actor["slot"].toInt(),
                                  QByteArray::fromHex(actor["record"].toString().toLatin1()));
            }
            for (const auto &a : row["motions"].toArray()) {
                const auto motion = a.toObject();
                scene.supplyMotion(
                    motion["slot"].toInt(),
                    fromMotion(QByteArray::fromHex(motion["record"].toString().toLatin1()),
                               motion["present"].toBool()));
            }
            for (const auto &a : row["depths"].toArray()) {
                const auto depth = a.toObject();
                scene.supplyDepthAttachment(
                    depth["slot"].toInt(),
                    QByteArray::fromHex(depth["record"].toString().toLatin1()));
            }
            for (const auto &s : row["states"].toArray()) {
                scene.advanceMovement();
                const auto state = s.toObject();
                for (const auto &a : state["actors"].toArray()) {
                    const auto actor = a.toObject();
                    QCOMPARE(scene.actor(actor["slot"].toInt())->record().toHex(),
                             actor["record"].toString().toLatin1());
                }
                for (const auto &a : state["motions"].toArray()) {
                    const auto motion = a.toObject();
                    const auto &actual = scene.motion(motion["slot"].toInt());
                    QCOMPARE(motionBytes(actual).toHex(), motion["record"].toString().toLatin1());
                    QCOMPARE(bool(actual.present), motion["present"].toBool());
                }
                QJsonArray depths;
                for (int slot = 0; slot < 28; ++slot)
                    if (!scene.depthAttachment(slot).isEmpty())
                        depths.append(QJsonObject{
                            {"slot", slot},
                            {"record", QString::fromLatin1(scene.depthAttachment(slot).toHex())}});
                QCOMPARE(depths, state["depths"].toArray());
                QCOMPARE(terrain, state["terrain"].toArray());
            }
        }
        const auto initial = QByteArray::fromHex(
            cases[0].toObject()["actors"].toArray()[0].toObject()["record"].toString().toLatin1());
        SceneActors missingFlags(rom, 2, 0);
        missingFlags.supplyActor(0, initial);
        missingFlags.supplyMotion(0, {1, 0, 2, 3, 0, 0, 1});
        QVERIFY_THROWS_EXCEPTION(Error, missingFlags.advanceMovement());
        QCOMPARE(missingFlags.actor(0)->record(), initial);
        QCOMPARE(missingFlags.motion(0).remaining, 3);
        missingFlags.supplySceneFlags(0);
        auto ground = initial;
        put8(ground, 0x145, 1);
        missingFlags.supplyActor(27, ground);
        missingFlags.supplyMotion(27, {1, 0, 2, 3, 0, 0, 1});
        QVERIFY_THROWS_EXCEPTION(Error, missingFlags.advanceMovement());
        QCOMPARE(missingFlags.actor(0)->record(), initial);
        QCOMPARE(missingFlags.motion(0).remaining, 3);
        QCOMPARE(missingFlags.actor(27)->record(), ground);
    }
    void playbackCompositionAndSuspension() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        auto bytes = Rom::open(path).bytes();
        int allocation = 0x2700000;
        auto program = [&](const QVector<quint32> &words) {
            QByteArray raw(words.size() * 4, 0);
            for (int i = 0; i < words.size(); ++i)
                put32(raw, i * 4, words[i]);
            const auto compressed = encodeLzss(raw);
            const auto key = quint32(allocation - 0x594280);
            put32(bytes, allocation, quint32(compressed.size() + 4));
            put32(bytes, allocation + 4, quint32(raw.size()));
            bytes.replace(allocation + 8, compressed.size(), compressed);
            allocation += (int(compressed.size()) + 9) & ~1;
            return key;
        };
        const QVector<quint32> setup{
            0x46, 0, 57,  0,    0,     13,    17,   1,    100, 0,    0x46, 29,   63, 0, 0,    40,
            15,   3, 100, 0,    0x14,  0,     30,   1,    2,   1000, 2000, 3000, 0,  0, 0x7b, 0,
            1,    5, 3,   0x2c, 10000, 20000, 1000, 1000, 2,   0x1b, 3,    5,    6,  7, 255,  0};
        auto ordinary = setup;
        ordinary << 1 << 0 << 0x80000000U << 0xe << 2 << 2 << 0 << 0x80000002U << 0x80000000U
                 << 0x7d << 2 << 0x80000001U << 0xff000001U;
        auto alternate = setup;
        alternate << 0x97 << 0 << 0x80000000U << 0x39 << 1 << 0 << 0x80000000U << 0x7d
                  << 0x80000001U << 0xff000001U;
        put32(bytes, 0x1f3ca84, 12);
        put32(bytes, 0x1f3ca8c, program(ordinary));
        put32(bytes, 0x1f3ca90, program(alternate));
        const auto rom = Rom::fromBytes(bytes);
        const auto resources = Directors::load(rom);
        auto create = [&](int selector) {
            return ScenePlayback(rom, resources, selector, {}, SceneCameras::freshModeTwo(rom));
        };
        // This fixture explicitly has no terrain motion, channels or
        // other scheduled objects. Their callbacks acknowledge those empty pools.
        auto emptyDomains = [](LordlySceneService) { return true; };
        auto baseline = create(1);
        QCOMPARE(baseline.advance(), ScenePlayback::Suspended);
        QCOMPARE(baseline.pendingService(), std::optional{LORDLY_SCENE_AFTER_DIRECTOR});
        QCOMPARE(baseline.completedUpdates(), 0U);
        QVector<QByteArray> actors, projections, fades, sprites, lastSprites;
        QVector<int> cursors;
        const float heights[] = {2, 7, 12, 12};
        const int counts[] = {2, 1, 0, 0};
        for (int tick = 0; tick < 4; ++tick) {
            const auto result = baseline.advance(emptyDomains);
            QVERIFY2(result == (tick == 3 ? ScenePlayback::Released : ScenePlayback::Advanced),
                     qPrintable(baseline.reason()));
            QCOMPARE(baseline.completedUpdates(), quint64(tick + 1));
            QCOMPARE(baseline.director().state().counter, quint32(tick + 1));
            QCOMPARE(baseline.actors().actor(0)->pose().actor().position.y, heights[tick]);
            QCOMPARE(baseline.projection().remaining(), counts[tick]);
            QCOMPARE(baseline.fade().rgba()[3], 255); // Separate scheduler slot.
            actors << baseline.actors().actor(0)->record();
            projections << baseline.projection().record();
            fades << baseline.fade().record();
            sprites << baseline.sprites().sprite(0)->record();
            lastSprites << baseline.sprites().sprite(29)->record();
            cursors << baseline.director().state().resume_cursor;
        }
        QCOMPARE(baseline.advance(emptyDomains), ScenePlayback::Released);
        QCOMPARE(baseline.completedUpdates(), 4U);
        baseline.advanceFade();
        QVERIFY(!baseline.fade().present());
        auto resumed = create(1);
        bool retry = false;
        auto delayedDomains = [&](LordlySceneService) {
            retry = !retry;
            return !retry;
        };
        for (int tick = 0; tick < 4; ++tick) {
            ScenePlayback::Result result;
            int attempts = 0;
            do {
                result = resumed.advance(delayedDomains, {}, 1, 1);
                QVERIFY(++attempts < 200);
            } while (result == ScenePlayback::Suspended || result == ScenePlayback::Budget);
            QCOMPARE(result, tick == 3 ? ScenePlayback::Released : ScenePlayback::Advanced);
            QCOMPARE(resumed.actors().actor(0)->record(), actors[tick]);
            QCOMPARE(resumed.projection().record(), projections[tick]);
            QCOMPARE(resumed.fade().record(), fades[tick]);
            QCOMPARE(resumed.sprites().sprite(0)->record(), sprites[tick]);
            QCOMPARE(resumed.sprites().sprite(29)->record(), lastSprites[tick]);
            QCOMPARE(resumed.director().state().resume_cursor, cursors[tick]);
            QCOMPARE(resumed.director().state().counter, quint32(tick + 1));
            QCOMPARE(resumed.completedUpdates(), quint64(tick + 1));
        }
        auto switched = create(2);
        QCOMPARE(switched.advance(emptyDomains), ScenePlayback::Advanced);
        QCOMPARE(switched.schedule().alternate, 1);
        const auto heldSprite = switched.sprites().sprite(0)->record();
        QCOMPARE(switched.advance(), ScenePlayback::Advanced); // Alternate needs no other domains.
        QCOMPARE(switched.schedule().alternate, 0);
        QCOMPARE(switched.sprites().sprite(0)->record(), heldSprite);
        QCOMPARE(switched.actors().actor(0)->pose().actor().position.y, 2.f);
        QCOMPARE(switched.projection().remaining(), 2);
        QCOMPARE(switched.advance(emptyDomains), ScenePlayback::Released);
        QCOMPARE(switched.actors().actor(0)->pose().actor().position.y, 7.f);
        QCOMPARE(switched.projection().remaining(), 1);
    }
    void heightAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start(
            "node",
            {QFileInfo(QString::fromUtf8(__FILE__)).absoluteDir().filePath("actor-height-mips.cjs"),
             path, work.filePath("height.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("height.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto cases = QJsonDocument::fromJson(file.readAll()).object()["results"].toArray();
        QCOMPARE(cases.size(), 247);
        const auto rom = Rom::open(path);
        for (const auto &v : cases) {
            const auto row = v.toObject();
            const int slot = row["slot"].toInt();
            SceneActors scene(rom, 2, 0);
            scene.supplyActor(slot, QByteArray::fromHex(row["initialActor"].toString().toLatin1()));
            scene.supplyHeightJob(
                slot, ActorHeightJob(QByteArray::fromHex(row["initial"].toString().toLatin1())));
            if (row["args"].isArray()) {
                QVector<quint32> args{quint32(slot)};
                for (const auto &a : row["args"].toArray())
                    args << quint32(a.toInt());
                int ignored = 0;
                QVERIFY(scene.service(0x7b, args, ignored));
            }
            const auto states = row["states"].toArray();
            for (int step = 0; step < states.size(); ++step) {
                if (step)
                    scene.advanceHeights();
                const auto expected = states[step].toObject();
                QCOMPARE(scene.actor(slot)->record().toHex(),
                         expected["actor"].toString().toLatin1());
                QCOMPARE(scene.heightJob(slot).record().toHex(),
                         expected["job"].toString().toLatin1());
            }
        }
        // Failure in a later slot must not commit an earlier actor's update.
        SceneActors scene(rom, 2, 0);
        const auto initial =
            QByteArray::fromHex(cases[0].toObject()["initialActor"].toString().toLatin1());
        scene.supplyActor(0, initial);
        int ignored = 0;
        QVERIFY(scene.service(0x7b, {0, 1, 5, 4}, ignored));
        QVERIFY(scene.service(0x7b, {27, 1, 5, 4}, ignored));
        const auto job = scene.heightJob(0).record();
        QVERIFY_THROWS_EXCEPTION(Error, scene.advanceHeights());
        QCOMPARE(scene.actor(0)->record(), initial);
        QCOMPARE(scene.heightJob(0).record(), job);
        QVERIFY_THROWS_EXCEPTION(Error, scene.service(0x7b, {0, 0xffffffffU, 100, 0}, ignored));
        QCOMPARE(scene.heightJob(0).record(), job);
        QVERIFY(scene.service(0x7b, {0, 0, 5, 4}, ignored));
        const auto invalid = scene.heightJob(0).record();
        QVERIFY_THROWS_EXCEPTION(Error, scene.advanceHeights());
        QCOMPARE(scene.heightJob(0).record(), invalid);
    }
    void schedulerAgainstMips() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        QTemporaryDir work;
        QProcess reference;
        reference.start("node", {QFileInfo(QString::fromUtf8(__FILE__))
                                     .absoluteDir()
                                     .filePath("scene-schedule-mips.cjs"),
                                 path, work.filePath("schedule.json")});
        QVERIFY(reference.waitForFinished(60000));
        QVERIFY2(reference.exitCode() == 0, reference.readAllStandardError().constData());
        QFile file(work.filePath("schedule.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto data = QJsonDocument::fromJson(file.readAll()).object();
        const auto cases = data["results"].toArray();
        QCOMPARE(cases.size(), 265);
        DirectorSession counter(Directors::load(Rom::open(path)), 2, 2);
        for (const auto &v : data["counterCases"].toArray()) {
            const auto row = v.toObject();
            counter.setCounter(quint32(row["before"].toInteger()));
            counter.advanceCounter();
            QCOMPARE(counter.state().counter, quint32(row["after"].toInteger()));
        }
        for (const auto &v : cases) {
            const auto row = v.toObject();
            // Repeat with a one-service host budget and a pause before every
            // service. Both must preserve native order and all state snapshots.
            for (const bool interrupted : {false, true}) {
                struct Context {
                    LordlySceneSchedule state{};
                    QJsonObject change;
                    QJsonArray calls;
                    bool interrupted = false, retry = false;
                } context;
                context.state.mode = quint8(row["mode"].toInt());
                context.state.alternate = quint8(row["alternate"].toInt());
                context.state.delayed_counter = quint8(row["counter"].toInt());
                context.change = row["change"].toObject();
                context.interrupted = interrupted;
                auto invoke = [](void *opaque, LordlySceneService service) -> int {
                    auto &c = *static_cast<Context *>(opaque);
                    if (c.interrupted && !c.retry) {
                        c.retry = true;
                        return 0;
                    }
                    c.retry = false;
                    const auto address = lordly_scene_service_address(service);
                    c.calls.append(QJsonObject{{"address", qint64(address)},
                                               {"mode", c.state.mode},
                                               {"alternate", c.state.alternate},
                                               {"counter", c.state.delayed_counter}});
                    if (c.change["address"].toInteger() == address) {
                        c.state.mode = quint8(c.change["mode"].toInt());
                        c.state.alternate = quint8(c.change["alternate"].toInt());
                        c.state.delayed_counter = quint8(c.change["counter"].toInt());
                    }
                    return 1;
                };
                int result, attempts = 0;
                do {
                    result = lordly_scene_schedule(&context.state, invoke, &context,
                                                   interrupted ? 1 : 100);
                    QVERIFY(++attempts < 100);
                    QVERIFY(result != LORDLY_SCENE_INVALID);
                } while (result != LORDLY_SCENE_COMPLETE);
                QCOMPARE(context.calls, row["sequence"].toArray());
                const auto after = row["after"].toObject();
                QCOMPARE(context.state.mode, after["mode"].toInt());
                QCOMPARE(context.state.alternate, after["alternate"].toInt());
                QCOMPARE(context.state.delayed_counter, after["counter"].toInt());
                QCOMPARE(context.state.active, 0);
            }
        }
    }
    void sampledPathsGroundToggleAndChannelReplace() {
        const auto romPath = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (romPath.isEmpty())
            QSKIP("Set LORDLY_TEST_ROM to verify retail sampled paths and background replacement");
        const auto rom = Rom::open(romPath);
        // 1. C-verified grammar: 0x5E is named and zero non-reserved opcodes keep generic operand_N.
        const auto &grammar = Directors::grammar();
        QVERIFY(grammar.contains(0x5e));
        QCOMPARE(grammar.value(0x5e).name, QStringLiteral("scene_background_channel_replace"));
        QCOMPARE(grammar.value(0x5e).operands,
                 QStringList({"channel_slot", "member_index", "group_selector"}));
        QCOMPARE(grammar.value(0x26).operands,
                 QStringList({"resource_index", "actor_slot", "path_index", "sample_count"}));
        for (auto it = grammar.cbegin(); it != grammar.cend(); ++it) {
            if (it->name.contains("reserved"))
                continue;
            for (const auto &operand : it->operands)
                QVERIFY2(!operand.startsWith("operand_"),
                         qPrintable(QString("Generic operand %1 left on 0x%2 (%3)")
                                        .arg(operand)
                                        .arg(it.key(), 0, 16)
                                        .arg(it->name)));
        }

        // 2. Linear sampled path (0x26 resource=0, slot=3, path=0, samples=10) + 0x27 + advancePaths.
        SceneActors actors(rom, 0, 0);
        int value = -1;
        QVERIFY(actors.service(0x14, {3, 3, 0, 0, 0, 0, 0, 0, 0}, value));
        QVERIFY(actors.service(0x14, {5, 3, 0, 0, 0, 0, 0, 0, 0}, value));
        QVERIFY(actors.service(0x27, {0, 0, 3}, value));
        QCOMPARE(value, 0);
        QVERIFY(actors.service(0x26, {0, 3, 0, 10}, value));
        QVERIFY(actors.service(0x27, {0, 0, 3}, value));
        QCOMPARE(value, 1);
        for (int step = 0; step < 10; ++step) {
            actors.advancePaths();
            const auto pos = actors.actor(3)->pose().actor().position;
            QVERIFY(std::isfinite(pos.x) && std::isfinite(pos.y) && std::isfinite(pos.z));
            if (step == 0)
                QVERIFY(std::abs(pos.x - 450.01f) < 1e-3f);
            QVERIFY(actors.service(0x27, {0, 0, 3}, value));
            QCOMPARE(value, step < 9 ? 1 : 0);
        }

        // 3. Natural cubic spline path (resource=1, slot=5, path=0, count=3, samples=12).
        QVERIFY(actors.service(0x26, {1, 5, 0, 12}, value));
        QVERIFY(actors.service(0x27, {0, 0, 5}, value));
        QCOMPARE(value, 1);
        float firstX = 0.0f, lastX = 0.0f;
        for (int step = 0; step < 12; ++step) {
            actors.advancePaths();
            const auto pos = actors.actor(5)->pose().actor().position;
            QVERIFY(std::isfinite(pos.x) && std::isfinite(pos.y) && std::isfinite(pos.z));
            if (step == 0)
                firstX = pos.x;
            lastX = pos.x;
            QVERIFY(actors.service(0x27, {0, 0, 5}, value));
            QCOMPARE(value, step < 11 ? 1 : 0);
        }
        QVERIFY(std::abs(firstX - (-279.99f)) < 1e-3f);
        QVERIFY(lastX > firstX + 50.0f);

        // 4. 0x9C actor ground-height placement toggle (single slot and -1 all occupied slots).
        QVERIFY(actors.service(0x9c, {3, 1}, value));
        QCOMPARE(u8(actors.actor(3)->record(), 0x145) & 1, 1);
        QVERIFY(actors.service(0x9c, {3, 0}, value));
        QCOMPARE(u8(actors.actor(3)->record(), 0x145) & 1, 0);
        QVERIFY(actors.service(0x9c, {0xffffffffU, 1}, value));
        QCOMPARE(u8(actors.actor(3)->record(), 0x145) & 1, 1);
        QCOMPARE(u8(actors.actor(5)->record(), 0x145) & 1, 1);

        // 5. 0x5E background channel clear and replace (retail Scene 270 group 12 and Scene 456 group 14).
        auto bg = SceneBackgroundRenderer::group(rom, 12);
        QVERIFY(bg.channelCount() >= 3);
        bg.replaceChannel(rom, 2, -1, 12, false);
        QVERIFY(bg.channel(2).records.isEmpty());
        bg.replaceChannel(rom, 0, 0, 12, false);
        QVERIFY(!bg.channel(0).records.isEmpty());
        auto bg14 = SceneBackgroundRenderer::group(rom, 14);
        bg14.replaceChannel(rom, 2, 2, 14, false);
        bg14.replaceChannel(rom, 0, 0, 14, false);
        QVERIFY(!bg14.channel(0).records.isEmpty());
    }
    void enemySquadScenarioInference() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        const auto directors = Directors::load(rom);
        const auto events = SceneEvents::load(rom);
        auto scenarios = Scenarios::load(rom);
        const auto classes = ClassData::load(rom);
        const int classCount = classes.entries().size();

        auto inferFor = [&](int selector, int expectedRow, const Scenarios *sc) {
            const auto plans = SceneLaunchPlan::choices(directors, events, selector);
            SceneLaunchPlan chosen;
            for (const auto &p : plans) {
                if (expectedRow < 0) {
                    chosen = p;
                    break;
                }
                if (!p.site.isEmpty() && SceneEvents::site(p.site).row == expectedRow) {
                    chosen = p;
                    break;
                }
            }
            if (chosen.steps.isEmpty())
                chosen = SceneLaunchPlan{"direct", "Direct", {{selector}}};
            const auto hint = SceneParty::eventHint(events, directors, chosen, sc);
            const auto &prog = directors.entries()[directors.selectors()[chosen.steps.first().selector]].program;
            return SceneParty::infer(prog, classCount, hint);
        };

        // 1. Volmus Mine · Sparks (Row 5, selector 21 / 01F41406): Knight + 2 Fighters, cells 1/6/8.
        const auto p21 = inferFor(21, 5, &scenarios);
        QVERIFY(p21.has_value());
        QCOMPARE(p21->encounter, (QVector<int>{5, 2, 2}));
        QCOMPARE(p21->leaderOnly, false);
        QCOMPARE(p21->encounterSquad.size(), 3);
        QCOMPARE(p21->encounterSquad[0].cell, 1);
        QCOMPARE(p21->encounterSquad[1].cell, 6);
        QCOMPARE(p21->encounterSquad[2].cell, 8);
        QVERIFY(p21->description().contains("deployment 35"));

        // 2. Liberation of Alba (Row 12, selectors 118 & 94): Godeslas squad, no slot-0 Magnus leak.
        const auto p118 = inferFor(118, 12, &scenarios);
        QVERIFY(p118.has_value());
        QVERIFY(!p118->encounter.isEmpty());
        QVERIFY(!p118->encounter.contains(81));

        // 3. Dardunnelles I (Row 11, selector 85): automatic -1 portrait still gets real enemy squad.
        const auto p85 = inferFor(85, 11, &scenarios);
        QVERIFY(p85.has_value());
        QCOMPARE(p85->encounter, (QVector<int>{12, 53, 53, 55}));

        // 4. Temple of Berthe II (Row 34, selector 339): player-only 0x45 [0, 91] keeps encounter empty.
        const auto p339 = inferFor(339, 34, &scenarios);
        QVERIFY(p339.has_value());
        QVERIFY(p339->encounter.isEmpty());

        // 5. Denizens of the Netherworld (Row 42, selector 344, direct without scenarios): Gorgon fallback.
        const auto p344Direct = inferFor(344, -1, nullptr);
        QVERIFY(p344Direct.has_value());
        QVERIFY(!p344Direct->encounter.isEmpty());
        QCOMPARE(p344Direct->encounter.first(), 157);

        // 6. Direct launch of selector 21 without scenarios: silent enemy leader never borrows Gladiator (81).
        const auto p21Direct = inferFor(21, -1, nullptr);
        QVERIFY(p21Direct.has_value());
        QVERIFY(!p21Direct->encounter.contains(81));

        // 7. Live scenario edit: changing Scenario 2 deployment 35 leader to Paladin (6) updates SceneParty.
        const auto &sc2 = scenarios.scenario(2);
        int depRow = -1;
        for (int i = 0; i < sc2.layout.deployments.size(); ++i)
            if ((u8(sc2.layout.deployments[i], 0) & 127) == 35) {
                depRow = i;
                break;
            }
        QVERIFY(depRow >= 0);
        auto members = squadMembers(sc2.squads[depRow]);
        QVERIFY(!members.isEmpty());
        members[0].classId = 6;
        scenarios.setSquad(2, depRow, editSquadMembers(sc2.squads[depRow], members), classes);
        const auto p21Edited = inferFor(21, 5, &scenarios);
        QVERIFY(p21Edited.has_value());
        QCOMPARE(p21Edited->encounter.first(), 6);
    }
};
QTEST_GUILESS_MAIN(SceneRuntimeTests)
#include "scene_runtime_tests.moc"
