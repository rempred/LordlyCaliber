#include "app/scene_preview_session.h"
#include "app/scene_frame_renderer.h"
#include <QJsonObject>
#include <algorithm>

namespace lordly {

void ScenePreviewSession::clearHistory() {
    inputHistory_.clear();
    pressedHistory_.clear();
}

void ScenePreviewSession::reset() {
    current.reset();
    checkpoints_.clear();
    commandTimes.clear();
    seekChoiceAnswers.clear();
    tick = 0;
    preparing = false;
    sceneRam.clear();
    liveInput = {};
    pendingPressed = 0;
    const auto inputs = activeInputs();
    mode = inputs ? inputs->mode(defaultMode) : defaultMode;
}

void ScenePreviewSession::checkpointLaunch() {
    checkpoints_.clear();
    checkpoints_.insert(0, *current);
}

void ScenePreviewSession::enterScene() {
    preparing = false;
    tick = 0;
    clearHistory();
    checkpointLaunch();
}

void ScenePreviewSession::restore(int target) {
    if (target >= tick)
        return;
    auto found = checkpoints_.upperBound(target);
    if (found == checkpoints_.begin())
        return;
    --found;
    current = found.value();
    tick = found.key();
}

void ScenePreviewSession::rewindBranch() {
    restore(0);
    branchInput();
}

void ScenePreviewSession::branchInput() {
    auto inputs = inputHistory_.lowerBound(tick);
    while (inputs != inputHistory_.end())
        inputs = inputHistory_.erase(inputs);
    auto presses = pressedHistory_.lowerBound(tick);
    while (presses != pressedHistory_.end())
        presses = pressedHistory_.erase(presses);
    auto snapshots = checkpoints_.upperBound(tick);
    while (snapshots != checkpoints_.end())
        snapshots = checkpoints_.erase(snapshots);
    for (auto it = commandTimes.begin(); it != commandTimes.end();)
        if (it.value() > tick)
            it = commandTimes.erase(it);
        else
            ++it;
}
bool ScenePreviewSession::hasDialogue() const {
    if (!current || !current->playback.dialogue())
        return false;
    for (int i = 0; i < 6; ++i)
        if (current->playback.dialogue()->resources.active(i))
            return true;
    return false;
}
bool ScenePreviewSession::waitingOnInteractivePrompt() const {
    if (!current || current->stopped || preparing || pendingPressed != 0)
        return false;
    if (const auto *inputs = activeInputs(); inputs && inputs->automaticPages())
        return false;
    if (current->playback.projection().remaining() > 0)
        return false;
    if (current->playback.fade().slotActive() && current->playback.fade().remaining() > 0)
        return false;
    for (int slot = 0; slot < 28; ++slot) {
        const auto &motion = current->playback.actors().motion(slot);
        if (current->playback.actors().actor(slot) && motion.present && motion.remaining > 0 &&
            !motion.pause)
            return false;
    }
    if (atDialoguePrompt())
        return true;
    if (!current->playback.panels().empty()) {
        if (current->playback.panels().waitingForInput())
            return true;
        const auto &menu = current->playback.panels().entities().last();
        if (!menu.payload.isEmpty() && u32(menu.payload, 0x600) == 0x21003 &&
            u8(menu.payload, 0x5f0) == 6 && u16(menu.record, 0x18) == 255 &&
            !u16(menu.record, 0x28))
            return true;
    }
    return false;
}

bool ScenePreviewSession::atDialoguePrompt() const {
    if (!current || !current->dialogue || !current->playback.dialogue())
        return false;
    const int state = current->dialogue->focusedState(current->playback.dialogue()->resources);
    return state == 3 || state == 6 || state == 7;
}

std::optional<QPointF> ScenePreviewSession::dialoguePoint(const Snapshot &snapshot,
                                                          int slot) const {
    const auto &playback = snapshot.playback;
    if (!playback.actors().actor(slot))
        return std::nullopt;
    // Keep placement on the same current packed matrix path as the desktop Actor draw.
    // Prepare on a copy: placement must not advance drawing or publish linked-body changes.
    auto actors = playback.actors();
    if (mode == 0)
        actors.prepareModeZeroMatrices(playback.cameras().registered(), playback.transforms());
    else {
        if (!playback.lighting())
            throw Error("Dialogue world projection requires current lighting inputs");
        actors.prepareModeTwoMatrices(playback.cameras().actor(), *playback.lighting());
    }
    return playback.worldActorCamera()
        .projectPackedOrigin(actors.actor(slot)->record().mid(0xa0, 64))
        .screen;
}
void ScenePreviewSession::applySceneRam(Snapshot &next) {
    const auto &ram = sceneRam;
    auto &playback = next.playback;
    if (u32(ram, 0x22a950) == 0)
        playback.audio()->useEntryState(ram);
    playback.audio()->setGainReader([ram](quint32 address) -> std::optional<quint32> {
        const qint64 at = qint64(address) - 0x80000000LL;
        if (at < 0 || at + 4 > ram.size())
            return {};
        return u32(ram, at);
    });
    const auto address = u32(ram, 0x1ce8bc);
    const qint64 rows = qint64(address) - 0x80000000LL + 0x1c4;
    if (address >= 0x80000000u && !(address & 3) && rows + 20 * 248 <= ram.size()) {
        QVector<QByteArray> captured;
        for (int i = 0; i < 20; ++i) {
            const auto row = ram.mid(rows + i * 248, 248);
            for (int member = 0; member < 3; ++member) {
                const auto object = u32(row, member * 4);
                const qint64 at = qint64(object) - 0x80000000LL;
                if (at >= 0 && !(object & 3) && at + 0x30 <= ram.size())
                    playback.actors().supplyBodyObject(object, ram.mid(at, 0x30));
            }
            captured << row;
        }
        playback.actors().supplyBodyRows(captured);
        for (int i = 0; i < 100; ++i) {
            playback.actors().supplyMemberGender(false, i, u8(ram, 0x193bd4 + i * 56));
            playback.actors().supplyMemberGender(true, i, u8(ram, 0x195574 + i * 52));
        }
    }
    next.sceneRamApplied = true;
}
void ScenePreviewSession::retainBackgrounds(Snapshot &next) {
    next.backgroundHandles = {};
    if (!next.backgrounds)
        return;
    for (int i = 0; i < next.backgrounds->channelCount(); ++i) {
        const auto &source = next.backgrounds->channel(i);
        if (source.records.isEmpty())
            continue;
        if (next.nextBackgroundHandle >= SceneIris::CapturedFrame)
            throw Error("Scene background resource identities are exhausted");
        const auto handle = next.nextBackgroundHandle++;
        next.backgroundResources.insert(handle, source);
        next.backgroundHandles[i] = handle;
    }
    next.playback.replaceIrisBackgrounds(next.backgroundHandles, next.backgrounds->channelCount());
}
bool ScenePreviewSession::referenceCommand(Snapshot &next, quint32 opcode,
                                           const QVector<quint32> &args, int *value) {
    if ((opcode == 0x60 || opcode == 0x61) && args.size() == 2) {
        if (opcode == 0x60 && next.flatProps)
            next.flatProps->resetPose(qint32(args[0]), args[1]);
        else if (opcode == 0x61 && next.worldProps)
            next.worldProps->resetPose(qint32(args[0]), args[1]);
        else
            throw Error("Scene prop reset requires the current Stage objects");
        return true;
    }
    if (value && opcode == 0x8f && args.size() == 3) {
        const int flag = (args[2] & 0xffff0000U) == 0x4c430000U ? int(args[2] & 65535)
                                                                : int(qint16(args[2] + 0xaa));
        *value = next.playback.storyFlag(flag);
        return true;
    }
    if (opcode == 0x8e && args.size() == 2 && (args[0] & 0xffff0000U) == 0x4c430000U) {
        const int flag = int(args[0] & 65535);
        if (flag >= 768 || args[1] > 2)
            throw Error("Invalid scene story-flag action");
        next.playback.setStoryFlag(flag,
                                   args[1] == 2 ? !next.playback.storyFlag(flag) : args[1] == 1);
        return true;
    }
    // Declared isolated preview inputs. The gameplay owner is absent here.
    if (value && args.size() == 2 && (opcode == 0xbc || opcode == 0xbd || opcode == 0xbe)) {
        if (opcode == 0xbc) {
            *value = previewDaytime ? 1 : 0;
            if (activeInputs() && activeInputs()
                                      ->services()["directorLaunch"]
                                      .toObject()["world"]
                                      .toObject()
                                      .contains("hour")) {
                const int hour = activeInputs()
                                     ->services()["directorLaunch"]
                                     .toObject()["world"]
                                     .toObject()["hour"]
                                     .toInt(12);
                *value = (hour >= 6 && hour <= 17) ? 1 : 0;
            }
        } else if (opcode == 0xbe) {
            *value = std::clamp(next.previewChaos / 34, 0, 2);
        } else {
            *value = 0;
            if (activeInputs())
                *value = activeInputs()
                             ->services()["directorLaunch"]
                             .toObject()["world"]
                             .toObject()["alternateContextPointer"]
                             .toInteger() != 0;
        }
        return true;
    }
    if (opcode == 0xb6 && args.size() == 1) {
        next.previewChaos = std::clamp(next.previewChaos + int(qint8(args[0] & 0xff)), 0, 100);
        return true;
    }
    if (opcode == 0x5d && args.size() == 3)
        return referenceCommand(next, 0x80000006U, {args[2]});
    if (opcode == 0x5e && args.size() == 3) {
        // ROM 2B0E8C (func_002B0E8C): replaces or clears one background channel slot.
        if (mode == 0) {
            if (!next.backgrounds)
                next.backgrounds = SceneBackgroundRenderer{};
            next.backgrounds->replaceChannel(rom, qint32(args[0]), qint32(args[1]), qint32(args[2]),
                                             next.playback.effects().sepia());
            retainBackgrounds(next);
        }
        return true;
    }
    if (value && opcode == 0x30 && args.size() == 2) {
        *value = 1;
        return true;
    }
    if (opcode == 0x8c && args.size() == 1) {
        next.armyCursorLatch = int(args[0] & 0xff);
        return true;
    }
    if (value && opcode == 0x87 && args.size() == 2) {
        *value = next.armyCursorLatch == 1 ? 0 : 1;
        return true;
    }
    if (value && opcode == 0xb1 && args.size() == 2) {
        *value = 0;
        return true;
    }
    if (opcode == 0xb7 || opcode == 0xb8 || opcode == 0xc3 || opcode == 0x9b || opcode == 0xaf ||
        opcode == 0xb0 || opcode == 0x82 || opcode == 0x83 || opcode == 0x86 || opcode == 0x88 ||
        opcode == 0x8b || opcode == 0x94 || opcode == 0xae || opcode == 0x80000005U ||
        opcode == 0x5f || opcode == 0x75 || opcode == 0x80000009U || opcode == 0xaa ||
        opcode == 0x8000000aU) {
        return true;
    }
    if (opcode == 0x96 && args.size() == 1) {
        if (mode == 2 && party && !activeInputs()) {
            party->supply(next.playback.actors(),
                          *(bodyAnimations ? bodyAnimations : BodyAnimationData::load(rom)), true);
        }
        return true;
    }
    if (opcode == 0x4d) {
        // Product capture timing: the current completed desktop draw, matching
        // the separate captured-frame transition's explicit framebuffer input.
        next.playback.startIris(args, next.frame, next.backgroundHandles,
                                SceneFrameRenderer::activeChannels(next));
        return true;
    }
    if (opcode == 0x73 && args.isEmpty()) {
        convertBackgrounds(next);
        // The installer resets the Stage caches, but does not run2A2BC8 on the
        // separate ordinary Actor cache. Existing Actor images keep their color.
        next.playback.effects().setSepia(true);
        return true;
    }
    if (opcode == 0x80000008U && args.size() == 2) {
        const int kind = quint8(args[0]);
        auto capture = next.playback.effects().capture();
        capture.start(args[0], args[1], next.frame);
        if (kind == 2) {
            convertBackgrounds(next);
            next.playback.effects().setSepia(true);
            next.playback.effects().images().convertAll();
        } else if (kind == 3) {
            next.playback.effects().setSepia(false);
            if (next.environmentSelector >= 0)
                referenceCommand(next, 0x80000006U, {quint32(next.environmentSelector)});
        }
        next.playback.effects().capture() = std::move(capture);
        return true;
    }
    if (opcode != 0x80000006 || args.size() != 1) {
        const auto def = Directors::grammar().constFind(opcode);
        if (def != Directors::grammar().cend() && def->queryWords == 0) {
            ++next.approximatedServiceCount;
            next.lastApproximatedService = def->name;
            return true;
        }
        return false;
    }
    const int environment = args[0] == 0xffffffffU && mode == 2 ? 0 : qint32(args[0]);
    if (environment < 0)
        throw Error("This environment selector requires gameplay launch context");
    if (mode == 0) {
        auto backgrounds = SceneBackgroundRenderer::group(rom, environment);
        if (next.playback.effects().sepia())
            backgrounds.convertToSepia();
        next.backgroundName = backgrounds.description();
        next.backgrounds = std::move(backgrounds);
        retainBackgrounds(next);
        next.environmentSelector = environment;
        return true;
    }
    // Common fresh mode-two launch copies environment into foreground selection.
    // Other launch paths must supply their separate foreground owner.
    auto backgrounds = SceneBackgroundRenderer::world(rom, environment, environment);
    if (next.playback.effects().sepia())
        backgrounds.convertToSepia();
    const auto placements = StagePlacements::load(rom, environment);
    auto randomState = next.previewRandom;
    auto random = [&] {
        // Stable desktop launch input, not a claim to reproduce the game's RNG state.
        randomState ^= randomState << 13;
        randomState ^= randomState >> 17;
        randomState ^= randomState << 5;
        return randomState & 0x7fffU;
    };
    auto props = StageOrthographic::load(rom, placements, random);
    const auto color =
        activeInputs() ? activeInputs()->globalColor() : std::array<qint16, 3>{255, 255, 255};
    auto objects = StagePerspective::load(
        rom, placements, {quint8(color[0]), quint8(color[1]), quint8(color[2])}, random);
    next.backgroundName = backgrounds.description();
    next.backgrounds = std::move(backgrounds);
    next.flatProps = std::move(props);
    next.worldProps = std::move(objects);
    next.foregroundSelector = environment;
    next.environmentSelector = environment;
    next.previewRandom = randomState;
    return true;
}
void ScenePreviewSession::convertBackgrounds(Snapshot &next) {
    if (next.backgrounds)
        next.backgrounds->convertToSepia();
    QSet<quint32> handles;
    for (int i = 0; i < 20; ++i)
        handles.insert(next.playback.iris() ? next.playback.iris()->layers()[i].resource
                                            : next.backgroundHandles[i]);
    for (const auto handle : handles)
        if (next.backgroundResources.contains(handle))
            SceneBackgroundRenderer::convertToSepia(next.backgroundResources[handle]);
}
void ScenePreviewSession::advance(SceneFrameRenderer &renderer, bool autoAdvance) {
    if (!canAdvance())
        return;
    auto next = *current;
    auto observedTimes = commandTimes;
    try {
        if (preparing && tick % 45 == 0)
            pendingPressed |= 0x8000;
        quint16 pageAdvance = 0, choiceDirection = 0;
        const auto inputs = activeInputs();
        const bool autoAdvanceSeek = autoAdvance && !inputs && next.dialogue;
        if (inputs && inputs->automaticPages() && next.dialogue) {
            const int state = next.dialogue->focusedState(next.playback.dialogue()->resources);
            if (!next.automaticInputLastUpdate) {
                if (state == 3 || state == 6)
                    pageAdvance = 0x8000;
                else if (state == 7 && !inputs->controller(tick).value_or(0) &&
                         !inputs->direction(tick) && !inputs->history(tick)) {
                    const int wanted = inputs->choice(next.automaticChoices);
                    if (wanted == 2 && !next.automaticChoiceMoved) {
                        choiceDirection = 0x400;
                        next.automaticChoiceMoved = true;
                    } else if (wanted) {
                        pageAdvance = 0x8000;
                        next.automaticChoiceMoved = false;
                        ++next.automaticChoices;
                    }
                }
            }
        } else if (autoAdvanceSeek && !pressedHistory_.contains(tick)) {
            const int state = next.dialogue->focusedState(next.playback.dialogue()->resources);
            if (!next.automaticInputLastUpdate) {
                if (state == 3 || state == 6) {
                    pageAdvance = 0x8000;
                } else if (state == 7) {
                    const int wanted =
                        seekChoiceAnswers.value(next.automaticChoices, preferredChoiceOption);
                    if (wanted == 2 && !next.automaticChoiceMoved) {
                        choiceDirection = 0x400;
                        next.automaticChoiceMoved = true;
                    } else {
                        pageAdvance = 0x8000;
                        next.automaticChoiceMoved = false;
                        ++next.automaticChoices;
                    }
                } else if (next.playback.panels().waitingForInput()) {
                    pageAdvance = 0x8000;
                }
            }
        }
        next.automaticInputLastUpdate = pageAdvance || choiceDirection;
        if (!inputHistory_.contains(tick))
            inputHistory_.insert(tick, liveInput);
        if (!pressedHistory_.contains(tick)) {
            const quint16 synth = !inputs ? quint16(pageAdvance | choiceDirection) : quint16(0);
            pressedHistory_.insert(tick, pendingPressed | synth |
                                             (inputs ? inputs->controller(tick).value_or(0) : 0));
        }
        auto imageInput = inputHistory_.value(tick);
        if (inputs)
            imageInput.digital |= inputs->direction(tick);
        next.playback.setImageInput(imageInput, pressedHistory_.value(tick),
                                    quint16((pressedHistory_.value(tick) & 0x0c00) |
                                            (inputs ? inputs->direction(tick) : 0)));
        pendingPressed = 0;
        next.playback.advanceFade();
        if (next.playback.audio() && liveAudioVoices && !inputs) {
            auto audioIn = next.playback.audio()->inputs();
            audioIn.voices[0] = quint32(qMax(0, liveAudioVoices()));
            next.playback.audio()->supplyInputs(audioIn);
        }
        next.playback.audio()->clearRequests();
        next.playback.audio()->advance();
        // This reference stage starts these job/object pools empty. Commands
        // needing an unimplemented owner stop rather than adding hidden jobs.
        auto empty = [](LordlySceneService service) {
            switch (service) {
            case LORDLY_SCENE_MODE_ZERO_2:
            case LORDLY_SCENE_MODE_ZERO_4:
            case LORDLY_SCENE_MODE_ZERO_5:
            case LORDLY_SCENE_MODE_ZERO_6:
            case LORDLY_SCENE_AFTER_DIRECTOR:
            case LORDLY_SCENE_PATHS:
            case LORDLY_SCENE_DELAYED_CALLBACK:
                return true;
            default:
                return false;
            }
        };
        const auto result =
            // This callback exists only during this invocation, never in a retained snapshot.
            [&] {
                next.playback.dialogue()->project = [&](int slot) {
                    return dialoguePoint(next, slot);
                };
                const auto result = next.playback.advance(
                    empty,
                    [&](quint32 op, const QVector<quint32> &args, int &value) {
                        return referenceCommand(next, op, args, &value);
                    },
                    10000, 64,
                    [&](quint32 key, int word, quint32 opcode) {
                        if (selector < 0 || key != resources->selectors().value(selector))
                            return;
                        if (!next.sceneRamApplied && !sceneRam.isEmpty() &&
                            next.playback.director().selector() == selector)
                            applySceneRam(next);
                        if (!observedTimes.contains(word))
                            observedTimes[word] = preparing ? 0 : tick + 1;
                        next.activeWord = word;
                        if (opcode == 0x7d) {
                            next.exitWord = word;
                            next.unfinishedActors.clear();
                            next.pausedMovement = false;
                            for (int slot = 0; slot < 28; ++slot) {
                                const auto &motion = next.playback.actors().motion(slot);
                                if (next.playback.actors().actor(slot) && motion.present &&
                                    motion.remaining) {
                                    next.unfinishedActors.insert(slot);
                                    next.pausedMovement |= motion.pause != 0;
                                }
                            }
                            next.unfinishedFade = next.playback.fade().slotActive() &&
                                                  next.playback.fade().remaining() > 0;
                            next.unfinishedPan = next.playback.projection().remaining();
                        }
                    });
                next.playback.dialogue()->project = {};
                return result;
            }();
        const bool complete =
            result == ScenePlayback::Advanced || result == ScenePlayback::Released;
        if (complete) {
            auto &state = *next.playback.dialogue();
            auto environment = dialogueEnvironment;
            state.context->supplyTextSources(environment);
            if (const auto word = next.playback.panels().oathChoiceWord(); !word.isEmpty()) {
                QByteArray z = word;
                if (!z.endsWith('\0')) z.append('\0');
                environment.substitutions.insert('7', std::move(z));
                environment.references.remove('7');
            } else if (!environment.substitutions.contains('7') &&
                       !environment.references.contains('7')) {
                environment.substitutions.insert('7', QByteArray("ardor\0", 6));
            }
            const auto pressed = pressedHistory_.value(tick);
            next.dialogue->advance(state.resources, state.windows, environment,
                                   {state.context->textParameter(), quint16(pressed | pageAdvance),
                                    quint16((pressed & 0x0c00) | choiceDirection |
                                            (inputs ? inputs->direction(tick) : 0)),
                                    quint16(pageAdvance | (inputs ? inputs->history(tick) : 0))});
        }
        renderer.render(next, complete);
        next.stopped = result != ScenePlayback::Advanced;
        next.finished = result == ScenePlayback::Released;
        next.reason = result == ScenePlayback::Released && next.playback.reason().isEmpty()
                          ? "Scene released."
                          : next.playback.reason();
        current = std::move(next);
        commandTimes = std::move(observedTimes);
        ++tick;
        if (onAudioRequests && current->playback.audio() &&
            !current->playback.audio()->requests().isEmpty()) {
            onAudioRequests(current->playback.audio()->requests());
        }
        if (inputs && inputs->updateLimit() >= 0 && tick >= inputs->updateLimit() &&
            !current->stopped) {
            current->stopped = true;
            current->finished = true;
            current->reason = QString("Playback input completed its declared %1 updates.")
                                  .arg(inputs->updateLimit());
        }
        const bool reportRuntime = current->playback.panels().usesReportRuntime();
        const int checkpointStride = reportRuntime ? 120 : 20;
        if (tick % checkpointStride == 0) {
            checkpoints_.insert(tick, *current);
            // A report checkpoint retains 8 or 12 MiB. Keep launch and the
            // most recent eight. Ordinary scenes retain denser 20-tick snapshots.
            const int maxCheckpoints = reportRuntime ? 9 : 256;
            if (checkpoints_.size() > maxCheckpoints)
                checkpoints_.erase(std::next(checkpoints_.begin()));
        }
    } catch (const std::exception &e) {
        current->stopped = true;
        current->reason = QString::fromUtf8(e.what());
    }
}
const ScenePlaybackInputs *ScenePreviewSession::activeInputs() const {
    const auto found = playbackInputs_.constFind(playbackAssetId);
    return found == playbackInputs_.cend() ? nullptr : &found.value();
}
void ScenePreviewSession::importInputs(const QByteArray &bytes) {
    if (!resources || playbackAssetId.isEmpty())
        throw Error("Select a scene before importing playback inputs");
    const auto candidate = ScenePlaybackInputs::parse(bytes, playbackAssetId);
    const auto launch =
        candidate.known("externalProducers").toObject()["directorLaunch"].toObject();
    if (!launch.isEmpty() && resources->selectors().value(launch["selector"].toInt(-1)) !=
                                 resources->selectors()[selector])
        throw Error("Playback launch selector does not identify the selected scene");

    playbackInputs_.insert(playbackAssetId, candidate);
    clearHistory();
}
void ScenePreviewSession::removeInputs() {
    playbackInputs_.remove(playbackAssetId);
    clearHistory();
}

} // namespace lordly
