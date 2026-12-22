#include "app/scene_launch_session.h"
#include "engine/avatar_artwork.h"
#include "engine/class_data.h"
#include "engine/save_document.h"
#include "engine/scene_images.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <bit>

namespace lordly {
namespace {
const QJsonObject &sceneIdentityCatalog() {
    static const auto rows = [] {
        QFile file(":/game/director/legacy-scenes.json");
        if (!file.open(QIODevice::ReadOnly))
            throw Error("Missing scene identity catalog");
        const auto root = QJsonDocument::fromJson(file.readAll()).object();
        if (root["version"] != 1 || !root["scenes"].isObject())
            throw Error("Invalid scene identity catalog");
        return root["scenes"].toObject();
    }();
    return rows;
}
} // namespace
void SceneLaunchSession::select(const ScenePrograms &programs, SceneId id, int mode,
                                std::optional<Dialogues> dialogues,
                                std::optional<SceneEvents> sourceEvents) {
    session_.sceneId = programs.canonical(id);
    session_.playbackAssetId =
        id.authoredId.isEmpty()
            ? "rom-director:" +
                  QString::number(id.nativeKey + 0x594284, 16).rightJustified(8, '0').toUpper()
            : "authored:" + id.authoredId;
    const auto selectors = programs.resource(id).selectors;
    const auto &catalog = sceneIdentityCatalog();
    if (id.authoredId.isEmpty())
        for (auto it = catalog.begin(); it != catalog.end(); ++it) {
            const auto row = it.value().toObject();
            if (!selectors.isEmpty() && row["selectors"].toArray().contains(selectors.first())) {
                session_.playbackAssetId = row["assetId"].toString();
                break;
            }
        }
    session_.dialogues = std::move(dialogues);
    session_.clearHistory();
    session_.reset();
    storyCastEnabled = false;
    classDefaultsEnabled = false;
    session_.scriptInputControls = false;
    session_.inputResource.reset();
    session_.party.reset();
    sampleFlags.clear();
    refreshAnswers = {};
    const auto resource = programs.resource(id);
    if (resource.selectors.isEmpty() || (mode != 0 && mode != 2))
        throw Error("Select a layered or world preview mode for this scene");
    session_.resources = programs.runtimeDirectors();
    session_.selector = resource.selectors.first();
    originalReportScript =
        session_.selector == 0
            ? programs.original().entries()[programs.original().selectors()[0]].program.encode()
            : QByteArray{};
    session_.mode = session_.defaultMode = mode;
    const auto program = programs.program(id);
    session_.currentProgram = program;
    if (!sourceEvents)
        sourceEvents.emplace(SceneEvents::load(session_.rom));
    events = std::move(sourceEvents);
    flagNames.clear();
    for (const auto &entry : events->customFlags()) {
        const auto flag = entry.toObject();
        flagNames.insert(flag["id"].toInt(), flag["name"].toString());
    }
    launchPlans = SceneLaunchPlan::choices(*session_.resources, *events, session_.selector);
    if (std::any_of(program.commands.cbegin(), program.commands.cend(),
                    [](const auto &c) { return c.opcode == 0xbb; })) {
        refreshAnswers = [this, programs] {
            SceneLaunchPlan::addAnswerRoutes(launchPlans, session_.rom, programs,
                                             *session_.resources, *events, session_.selector,
                                             sampleFlags);
        };
        refreshAnswers();
    }
    storyCastEnabled = SceneStoryCast::supports(program);
    classDefaultsEnabled = std::any_of(program.commands.cbegin(), program.commands.cend(),
                                       [](const auto &command) { return command.opcode == 0x2a; });
}
int SceneLaunchSession::eventIndex(int row, int requestOffset) {
    for (int i = 0; i < launchPlans.size(); ++i) {
        if (launchPlans[i].site.isEmpty())
            continue;
        const auto &s = SceneEvents::site(launchPlans[i].site);
        if (s.row == row && s.offset == requestOffset)
            return i;
    }
    // A new or redirected event can have no recorded launch context. Keep it
    // selectable without borrowing another event's cast or answer mapping.
    const auto id = QString("event:%1:%2").arg(row).arg(requestOffset);
    for (int i = 0; i < launchPlans.size(); ++i)
        if (launchPlans[i].id == id)
            return i;
    SceneLaunchPlan plan;
    plan.id = id;
    plan.name = QString("Event %1 · request %2").arg(row).arg(requestOffset);
    const auto key = session_.resources->selectors().at(session_.selector);
    if (SceneLaunchPlan::fresh(session_.resources->entries()[key].program))
        plan.steps.append(SceneLaunchStep{session_.selector});
    else
        plan.name += " · starting state unavailable";
    launchPlans.append(plan);
    return int(launchPlans.size()) - 1;
}

SceneLaunchPlan SceneLaunchSession::planFor(int index) const {
    const auto inputs = session_.activeInputs();
    return inputs ? SceneLaunchPlan{"imported", "Imported playback inputs", {{session_.selector}}}
                  : launchPlans.value(
                        index,
                        SceneLaunchPlan{"direct", "Direct scene launch", {{session_.selector}}});
}

QVector<QPair<int, QString>> SceneLaunchSession::visitingUnits() const {
    QVector<QPair<int, QString>> units;
    const auto save = saveProvider ? saveProvider() : nullptr;
    if (session_.mode == 2 && save && !session_.activeInputs()) {
        for (const auto &unit : save->units()) {
            if (unit.members.isEmpty() || !unit.members.first() || unit.members.first() >= 100)
                continue;
            const auto name =
                save->value(SaveTable::Characters, unit.members.first(), "name").toString();
            units.append(
                {unit.index, QString("Visiting unit %1 · %2").arg(unit.index + 1).arg(name)});
        }
    }
    return units;
}

std::array<StoryCastMember, 5> SceneLaunchSession::roster(const SaveDocument &save,
                                                          bool army) const {
    return army ? SceneStoryCast::army(session_.rom, save, classCount)
                : SceneStoryCast::saved(save, classCount);
}

QString SceneLaunchSession::initialize(const SceneLaunchPlan &plan,
                                       const SceneLaunchOptions &options,
                                       const DialogueDrawing::PortraitProvider &portraits) {
    const auto inputs = session_.activeInputs();
    QString runtimeNotes;
    session_.party.reset();
    if (inputs)
        inputs->validatePoseRegistry(session_.rom, session_.bodyAnimations);
    const auto &selectedProgram =
        session_.resources->entries()[session_.resources->selectors()[session_.selector]].program;
    if (plan.steps.isEmpty())
        throw Error("This event has no recorded launch inputs for the scene's starting state.");
    const int startupSelector = plan.steps.first().selector;
    const auto &startupProgram =
        session_.resources->entries()[session_.resources->selectors()[startupSelector]].program;
    if (session_.mode == 2) {
        const Scenarios *scenarios = nullptr;
        if (!inputs && events && session_.resources) {
            if (scenariosProvider) {
                scenarios = scenariosProvider();
            } else {
                if (!fallbackScenarios_) {
                    try {
                        fallbackScenarios_.emplace(Scenarios::load(session_.rom));
                    } catch (const Error &) {
                    }
                }
                if (fallbackScenarios_)
                    scenarios = &*fallbackScenarios_;
            }
        }
        const auto hint = (!inputs && events && session_.resources)
                              ? SceneParty::eventHint(*events, *session_.resources, plan, scenarios)
                              : SceneParty::EventHint{};
        session_.party = SceneParty::infer(startupProgram, classCount, hint);
    }

    if (session_.party && !inputs && options.visitingUnit >= 0 && saveProvider) {
        if (auto *save = saveProvider())
            session_.party->useSavedUnit(*save, options.visitingUnit);
    }
    const bool inherited = plan.steps.size() > 1 || plan.tailCall >= 0;
    // An authored presentation can supply its own image or use the launch image
    // picker below. Retail continuations still require their recorded context.
    const bool authoredImage =
        !session_.sceneId.authoredId.isEmpty() && selectedProgram.resourceClass() == 4;
    bool usingSampleContext = false;
    if (!inputs && !authoredImage && launchPlans.isEmpty() &&
        !SceneLaunchPlan::fresh(selectedProgram) &&
        (selectedProgram.resourceClass() == 1 || selectedProgram.resourceClass() == 8 ||
         selectedProgram.resourceClass() == 4 || selectedProgram.resourceClass() == 5)) {
        usingSampleContext = true;
        runtimeNotes += "\nUsing default preview context (no event predecessor supplies this "
                        "scene's runtime state).";
    }
    auto camera = [](float fov, float x, float y, float z) {
        QByteArray data(56, 0);
        const float values[]{fov, 4.f / 3, 1, 20000, 1, x, y, z, 0, 0, 0, 0, 1, 0};
        for (int i = 0; i < 14; ++i)
            put32(data, i * 4, std::bit_cast<quint32>(values[i]));
        return SceneCamera(data, 1.f);
    };
    auto world = camera(45, 272, 80, 127);
    // The mode-zero shared-Actor producer uses game-to-world scale0.1
    // (native global801D06FC); the final screen camera remains independent.
    world = SceneCamera(world.bank(), .1f);
    auto cameras = session_.mode ? SceneCameras::freshModeTwo(session_.rom)
                                 : SceneCameras(camera(90, 0, 0, 120), world, world);
    ScenePlaybackStart start;
    start.missionScenario = options.missionScenario;
    start.missionSequenceBefore = options.missionNumber - 1;
    start.bodyAnimations = session_.bodyAnimations;
    start.mode = session_.mode;
    start.sceneFlags = 0;
    start.lighting = LordlyActorLighting{{0, 0, 0}, {{200, -200, 50}, {-200, 200, 75}}};
    start.translations = plan.steps.last().translations;
    if (storyCastEnabled && !inputs) {
        start.translations = SceneStoryCast::translations(options.cast);
    }
    auto effectivePlan = plan;
    if (!inputs) {
        bool filledDefaults = false;
        auto fillMissing = [&](DirectorLaunchTranslations &tr) {
            for (int i = 0; i < 256; ++i) {
                if (!tr.known[i]) {
                    tr.values[i] = (i == 255) ? 0 : 1;
                    tr.known[i] = 1;
                    filledDefaults = true;
                }
            }
        };
        fillMissing(start.translations);
        for (auto &step : effectivePlan.steps)
            fillMissing(step.translations);
        if (filledDefaults && !usingSampleContext) {
            runtimeNotes += "\nDynamic launch tokens not supplied by an event default to sample "
                            "preview values.";
        }
    }
    if (inputs)
        inputs->configure(start, cameras);
    const int physicalSelector =
        session_.selector == 1073 ? 1073 + options.chapter : session_.selector;
    ScenePlayback playback(session_.rom, *session_.resources, physicalSelector, start, cameras,
                           [](int, float, float) { return 0.f; });
    playback.supplyLaunchPlan(*session_.resources, effectivePlan);
    // Selector zero can also host a replacement title script. The report paper
    // belongs to the report panels and must not cover a standalone title reveal.
    const bool report =
        session_.selector == 0 &&
        std::any_of(selectedProgram.commands.cbegin(), selectedProgram.commands.cend(),
                    [](const auto &cmd) { return cmd.opcode == 0x62 || cmd.opcode == 0xae; });
    if (report) {
        auto portrait = portraits ? portraits(125, false)
                                  : AvatarArtwork::load(session_.rom)
                                        .dialogueWords(ClassData::load(session_.rom), 125, 0);
        playback.panels().setReportArtwork(portrait);
    }
    if (!inputs)
        playback.actors().allowNewBodyAppearance(true);
    if (!inputs && (storyCastEnabled || session_.party || inherited))
        playback.actors().supplyBodyRows(QVector<QByteArray>(28, QByteArray(248, 0)));
    if (session_.party && !inputs)
        session_.party->supply(playback.actors(),
                               *(session_.bodyAnimations ? session_.bodyAnimations
                                                         : BodyAnimationData::load(session_.rom)),
                               false, items ? &*items : nullptr);
    std::array<QByteArray, 4> names;
    for (int i = 0; i < 4; ++i) {
        names[i] = options.names[i].toLatin1();
        if (QString::fromLatin1(names[i]) != options.names[i])
            throw Error("Preview names require supported native single-byte characters");
        names[i].append(char(0));
    }
    session_.dialogueEnvironment = DialoguePlayback::environment(session_.rom);
    playback.supplyDialogue(SceneResources({1, -1, 0xffff}), SceneDialogue(0));
    playback.dialogue()->context =
        SceneDialogueContext::preview(std::move(names), inputs ? inputs->textSpeed(512) : 512);
    // A matching capture can replace these defaults when its script takes control.
    playback.supplyAudio(SceneAudio({0, {}, 0, 1}, {32767, 32767, 32767, 32767}));
    if (items && itemIcons)
        playback.panels().setItems(*items, *itemIcons);
    if (options.reward >= 0)
        playback.panels().supplyReward(quint16(options.reward));
    if (inputs)
        inputs->supply(playback);
    if (!inputs && saveProvider) {
        const auto save = saveProvider();
        if (report && save && save->memory().size() > 0x196a2b) {
            const auto &ram = save->memory();
            playback.panels().supplyArmyFlag((u8(ram, 0x193686) & 2) != 0);
            playback.panels().supplyReportClock(u16(ram, 0x196a28), u8(ram, 0x196a2a),
                                                u8(ram, 0x196a2b));
        }
        if (save && save->selectedSlot() < 0) {
            const auto &ram = save->memory();
            if (report && ram.size() >= 0x400000) {
                const auto ptr = u32(ram, 0x22a958);
                const auto &script = originalReportScript;
                const qint64 at = qint64(ptr) - 0x80000000LL;
                if (at >= 0 && at + script.size() <= ram.size() &&
                    ram.mid(at, script.size()) == script) {
                    playback.panels().supplyReportRuntime(ram, script);
                    runtimeNotes += "\nHugo's Report uses the open state's report records "
                                    "and selected names.";
                }
            }
            if (!inputs && ram.size() >= 0x22a95c &&
                (u16(ram, 0x18f1a0) & 0xfff) == session_.selector) {
                const qint64 scriptAt = qint64(u32(ram, 0x22a958)) - 0x80000000LL;
                const auto &source = selectedProgram.source;
                if (scriptAt >= 0 && !source.isEmpty() && scriptAt + source.size() <= ram.size() &&
                    QByteArrayView(ram).sliced(scriptAt, source.size()) == source) {
                    session_.sceneRam = ram;
                    runtimeNotes += "\nThe selected scene uses actor and sound data from the open "
                                    "runtime state.";
                }
            }
        }
    }
    const auto launch = SceneImages::launch(startupProgram);
    if (launch.resource_class == 4) {
        const int overrideRow = options.imageRow;
        int row = overrideRow >= 0 ? overrideRow : launch.image_row;
        if (row < 0) {
            if (!inputs) {
                for (int candidate = 0; candidate < 69; ++candidate) {
                    try {
                        (void)SceneImages::presentationImage(session_.rom, candidate);
                        row = candidate;
                        break;
                    } catch (const Error &) {
                    }
                }
                if (row >= 0)
                    runtimeNotes += QString("\nUsing default launch image row %1 (choose another "
                                            "in Launch image above).")
                                        .arg(row);
            }
            if (row < 0)
                throw Error("Choose the event's launch image to preview this scene. The scene does "
                            "not select an image itself.");
        }
        playback.loadImagePresentation(row);
    }
    session_.current.emplace(ScenePreviewSession::Snapshot{std::move(playback), {}, {}, {}, false});
    if (!inherited && !session_.sceneRam.isEmpty())
        session_.applySceneRam(*session_.current);
    if (inputs && !inputs->boundary().isEmpty()) {
        session_.current->stopped = true;
        session_.current->reason = inputs->boundary();
    }
    if (session_.party && session_.party->preserved && !inputs)
        session_.referenceCommand(*session_.current, 0x80000006U, {0});
    session_.current->dialogue.emplace(session_.rom, session_.dialogues);

    session_.preparing = inherited;
    return runtimeNotes;
}

} // namespace lordly
