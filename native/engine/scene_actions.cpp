#include "engine/scene_actions.h"
#include "engine/actor_art.h"
#include "engine/scene_action_control.h"
#include "engine/class_data.h"
#include "engine/dialogues.h"
#include "engine/scene_actors.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>
#include <algorithm>
#include <limits>
static void initCatalogResource() {
    Q_INIT_RESOURCE(catalog);
}
namespace lordly {
quint32 SceneActions::actorSlotWord(const DirectorCommand &command, int operand) {
    const auto raw = command.operands[operand];
    if (command.opcode == 0xc2 && operand == 0 && (raw & 0xffffff00U) != 0x08880000U)
        return quint32(qint16(raw));
    return raw;
}
bool SceneActionField::canonical(quint32 word) const {
    if ((word & 0xffffff00U) == 0x08880000U)
        return false; // A launch translation is not an editable literal.
    const auto value = qint64(lowHalf ? quint16(word) : qint32(word)) - bias;
    return value >= minimum && value <= maximum && (choices.isEmpty() || choices.contains(value));
}
QString SceneActionField::text(quint32 word) const {
    return scale == 1 ? QString::number(qint64(lowHalf ? quint16(word) : qint32(word)) - bias)
                      : QString::number(double(qint32(word)) / scale, 'f', 3);
}
quint32 SceneActionField::parse(const QString &text) const {
    const auto input = text.trimmed();
    qint64 value = 0;
    bool valid = false;
    if (scale == 1)
        value = input.toLongLong(&valid, input.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
    else {
        const auto match = QRegularExpression("^([+-]?)([0-9]+)(?:\\.([0-9]{1,3}))?$").match(input);
        if (match.hasMatch()) {
            const auto whole = match.captured(2).toLongLong(&valid);
            const auto fraction = match.captured(3).leftJustified(3, '0').toInt();
            if (valid && whole <= (std::numeric_limits<qint64>::max() - fraction) / scale) {
                value = whole * scale + fraction;
                if (match.captured(1) == "-")
                    value = -value;
            } else
                valid = false;
        }
    }
    if (!valid || value < minimum || value > maximum)
        throw Error(
            scale == 1
                ? "Enter a whole number within this field's range."
                : "Enter a position or angle with at most three decimal places within its range.");
    if (!choices.isEmpty() && !choices.contains(value)) {
        QStringList labels;
        for (auto choice : choices)
            labels << QString::number(choice);
        throw Error("Choose one of: " + labels.join(", "));
    }
    return quint32(value + bias);
}
static QString actionTitle(SceneActionKind kind) {
    switch (kind) {
    case SceneActionKind::MoveSprite:
        return QStringLiteral("Move sprite");
    case SceneActionKind::PlaceSprite:
        return QStringLiteral("Place sprite");
    case SceneActionKind::SetStoryFlag:
        return QStringLiteral("Set story flag");
    case SceneActionKind::WaitForStoryFlag:
        return QStringLiteral("Wait for story flag");
    case SceneActionKind::WaitForSpriteMovement:
        return QStringLiteral("Wait for sprite movement");
    case SceneActionKind::WaitForImageTransition:
        return QStringLiteral("Wait for image transition");
    case SceneActionKind::SkippableWait:
        return QStringLiteral("Wait (A button can skip)");
    case SceneActionKind::Wait:
        return QStringLiteral("Wait");
    case SceneActionKind::SkippableSharedWait:
        return QStringLiteral("Wait (shared counter, A can skip)");
    case SceneActionKind::SharedWait:
        return QStringLiteral("Wait (shared counter)");
    case SceneActionKind::CreateClassActor:
        return QStringLiteral("Create class Actor");
    case SceneActionKind::ConstructSceneImage:
        return QStringLiteral("Construct scene image");
    case SceneActionKind::ImageTransition:
        return QStringLiteral("Image transition");
    case SceneActionKind::PanImage:
        return QStringLiteral("Pan and zoom image");
    case SceneActionKind::CreatePathRibbon:
        return QStringLiteral("Create path ribbon");
    case SceneActionKind::SetPathRibbonEndpoint:
        return QStringLiteral("Set path ribbon endpoint");
    case SceneActionKind::ReleasePathRibbon:
        return QStringLiteral("Release path ribbon");
    case SceneActionKind::CreateSceneSprite:
        return QStringLiteral("Create scene sprite");
    case SceneActionKind::CreatePathSprite:
        return QStringLiteral("Create sprite with path heading");
    case SceneActionKind::CreateRotatedSceneSprite:
        return QStringLiteral("Create rotated scene sprite");
    case SceneActionKind::OrientSprite:
        return QStringLiteral("Set sprite heading from path");
    case SceneActionKind::RotateSceneSprite:
        return QStringLiteral("Rotate scene sprite");
    case SceneActionKind::SetSceneSpritePose:
        return QStringLiteral("Set scene sprite pose");
    case SceneActionKind::ReleaseSceneSprite:
        return QStringLiteral("Release scene sprite");
    case SceneActionKind::CheckActorGenderAndAlignment:
        return QStringLiteral("Check actor gender and alignment");
    case SceneActionKind::CheckActorRosterSource:
        return QStringLiteral("Check actor roster source");
    case SceneActionKind::ReplaceArmyHelpText:
        return QStringLiteral("Replace Army help text");
    case SceneActionKind::FadeInTheChapterTitle:
        return QStringLiteral("Fade in the chapter title");
    case SceneActionKind::RevealChapterLettering:
        return QStringLiteral("Reveal chapter lettering");
    case SceneActionKind::CheckChapterRevealProgress:
        return QStringLiteral("Check chapter reveal progress");
    case SceneActionKind::StartBriefingActors:
        return QStringLiteral("Start briefing actors");
    case SceneActionKind::SetActorClassPose:
        return QStringLiteral("Set Actor class and pose");
    case SceneActionKind::ReleaseActor:
        return QStringLiteral("Release Actor");
    case SceneActionKind::TurnActor:
        return QStringLiteral("Turn Actor");
    case SceneActionKind::RoomActorChannel:
        return QStringLiteral("Room Actor channel");
    case SceneActionKind::DialogueWindow:
        return QStringLiteral("Dialogue window");
    case SceneActionKind::Choice:
        return QStringLiteral("Choice");
    case SceneActionKind::Dialogue:
        return QStringLiteral("Dialogue");
    case SceneActionKind::SetActorPose:
        return QStringLiteral("Set Actor pose and position");
    case SceneActionKind::CreateActor:
        return QStringLiteral("Create Actor");
    case SceneActionKind::PlaceActor:
        return QStringLiteral("Place Actor");
    case SceneActionKind::MoveActor:
        return QStringLiteral("Move Actor");
    case SceneActionKind::ScreenFade:
        return QStringLiteral("Screen fade");
    case SceneActionKind::ScaleActor:
        return QStringLiteral("Scale Actor");
    case SceneActionKind::ActorOpacity:
        return QStringLiteral("Actor opacity");
    case SceneActionKind::PanCamera:
        return QStringLiteral("Camera pan and zoom");
    case SceneActionKind::ActorCamera:
        return QStringLiteral("Actor camera");
    case SceneActionKind::BackgroundCamera:
        return QStringLiteral("Background camera");
    }
    return {};
}

QVector<SceneAction> SceneActions::inspect(const DirectorProgram &program) {
    QVector<SceneAction> result;
    const auto &commands = program.commands;
    const auto choices = SceneActions::choices(program);
    const auto counterStates = action_detail::counterStates(program);
    for (int i = 0; i < commands.size(); ++i) {
        const auto &c = commands[i];
        SceneAction action{i, 1, {}, {}};
        const auto choice = std::find_if(choices.begin(), choices.end(),
                                         [i](const auto &v) { return v.command == i; });
        auto field = [&](QString name, int operand, int scale = 1, qint64 minimum = -2147483648LL,
                         qint64 maximum = 2147483647LL, int offset = 0) {
            action.fields << SceneActionField{name, offset, operand, scale, minimum, maximum};
        };
        const quint32 tag = c.opcode == 0x8e ? c.operands[0] & 0xffff0000U : 0;
        if ((tag == 0x4c500000U || tag == 0x4c4d0000U) && i + 1 < commands.size() &&
            commands[i + 1].opcode == 0x8e &&
            commands[i + 1].operands[0] == c.operands[0] + 0x10000U) {
            const bool moving = tag == 0x4c4d0000U;
            if (moving && (i + 2 >= commands.size() || commands[i + 2].opcode != 0x8e ||
                           commands[i + 2].operands[0] != (0x4c540000U | (c.operands[0] & 0xffff))))
                continue;
            action.kind = moving ? SceneActionKind::MoveSprite : SceneActionKind::PlaceSprite;
            action.commandCount = moving ? 3 : 2;
            field("Sprite slot", 0, 1, 0, 29);
            action.fields.last().bias = tag;
            field("X", 1, 1, -32767, 32767);
            field("Y", 1, 1, -32767, 32767, 1);
            if (moving)
                field("Duration (updates)", 1, 1, 1, 1800, 2);
            result << action;
            i += action.commandCount - 1;
            continue;
        }
        if (c.opcode == 0x8e && (c.operands[0] & 0xffff0000U) == storyFlagTag &&
            c.operands[1] <= 2) {
            action.kind = SceneActionKind::SetStoryFlag;
            field("Flag", 0, 1, 0, 767);
            action.fields.last().bias = storyFlagTag;
            field("State", 1, 1, 0, 2);
            result << action;
            continue;
        }
        if (i + 3 < commands.size() && c.opcode == 0 && commands[i + 1].opcode == 0x80000002 &&
            commands[i + 2].opcode == 0x80000000 && commands[i + 3].opcode == 0x8f &&
            QSet<quint32>{storyFlagTag, 0x4c4d0000U}.contains(commands[i + 3].operands[2] &
                                                              0xffff0000U)) {
            const bool flag = (commands[i + 3].operands[2] & 0xffff0000U) == storyFlagTag;
            action.kind =
                flag ? SceneActionKind::WaitForStoryFlag : SceneActionKind::WaitForSpriteMovement;
            action.commandCount = 4;
            action.timing = SceneActionTiming::Completion;
            field(flag ? "Flag" : "Sprite slot", 2, 1, 0, flag ? 767 : 29, 3);
            action.fields.last().bias = flag ? storyFlagTag : 0x4c4d0000U;
            if (flag)
                field("State", 1, 1, 0, 1, 3);
            result << action;
            i += 3;
            continue;
        }
        if (action_detail::completeImageTransitionWait(program, i)) {
            action.kind = SceneActionKind::WaitForImageTransition;
            action.commandCount = 4;
            action.timing = SceneActionTiming::Completion;
            result << action;
            i += 3;
            continue;
        }
        bool wait = i + 5 < commands.size() && c.opcode == 1 && commands[i + 1].opcode == 0 &&
                    commands[i + 2].opcode == 0x80000002 && commands[i + 3].opcode == 0x80000000 &&
                    (commands[i + 4].opcode == 0xe || commands[i + 4].opcode == 0xb5) &&
                    commands[i + 4].operands.size() == 2 && commands[i + 5].opcode == 2;
        if (wait) {
            const auto &query = commands[i + 4];
            wait = (query.operands[0] == 0 || query.operands[0] == 2) && query.operands[1] > 0 &&
                   query.operands[1] <= 0x7fffffff;
        }
        if (wait) {
            action.kind = commands[i + 4].opcode == 0xb5 ? SceneActionKind::SkippableWait
                                                         : SceneActionKind::Wait;
            action.commandCount = 6;
            action.timing = SceneActionTiming::Counter;
            field("Duration (updates)", 1, 1, 1, 2147483647, 4);
            result << action;
            i += 5;
            continue;
        }
        const auto &state = counterStates[i];
        bool sharedWait = state.known && state.arm >= 0 && i + 3 < commands.size() &&
                          c.opcode == 0 && commands[i + 1].opcode == 0x80000002 &&
                          commands[i + 2].opcode == 0x80000000 &&
                          (commands[i + 3].opcode == 0xe || commands[i + 3].opcode == 0xb5) &&
                          (commands[i + 3].operands[0] == 0 || commands[i + 3].operands[0] == 2) &&
                          qint32(commands[i + 3].operands[1]) > state.target;
        if (sharedWait) {
            try {
                action_detail::remainingGates(program, i + 4, qint32(commands[i + 3].operands[1]));
            } catch (const Error &) {
                sharedWait = false;
            }
        }
        if (sharedWait) {
            action.kind = commands[i + 3].opcode == 0xb5 ? SceneActionKind::SkippableSharedWait
                                                         : SceneActionKind::SharedWait;
            action.commandCount = 4;
            action.timing = SceneActionTiming::SharedCounter;
            field("Duration (updates)", 1, 1, 1, 2147483647 - state.target, 3);
            action.fields[0].bias = state.target;
            result << action;
            i += 3;
            continue;
        }
        switch (c.opcode) {
        case 3:
        case 7:
        case 0x13:
        case 0x14:
        case 0x15:
        case 0x1c:
        case 0x1d:
        case 0x48:
        case 0xc2:
        case 0x2a:
            action.actorOperand = 0;
            break;
        case 0xbf:
            action.actorOperand = 3;
            break;
        case 0x90:
        case 0xa1:
            action.actorOperand = 2;
            break;
        default:
            break;
        }
        if (c.opcode == 0x14 && i + 1 < commands.size() &&
            (program.resourceClass() == 1 || program.resourceClass() == 8) &&
            commands[i + 1].opcode == 0x2a && c.operands[0] < 28 &&
            commands[i + 1].operands[0] == c.operands[0]) {
            action.kind = SceneActionKind::CreateClassActor;
            action.commandCount = 2;
            field("Actor slot", 0, 1, 0, 27);
            action.fields.last().mirrors = {{1, 0}};
            field("Primary class", 1, 1, 1, 255, 1);
            field("Current class", 5, 1, 1, 255, 1);
            field("Pose ID", 2, 1, 0, 32767, 1);
            field("X", 4, 1000);
            field("Y", 5, 1000);
            field("Z", 6, 1000);
            field("Facing", 3, 1, 0, 4);
            field("Depth flag", 7, 1, 0, 255);
            // The temporary ordinary pose and independent body flags are retained.
            result << action;
            ++i;
            continue;
        }
        switch (c.opcode) {
        case 0x3a:
            action.kind = SceneActionKind::ConstructSceneImage;
            field("Drawing channel", 0, 1, 1, 19);
            field("X", 1);
            field("Y", 2);
            field("Horizontal scale (%)", 4);
            field("Vertical scale (%)", 5);
            field("Vignette opacity cap", 6, 1, 0, 255);
            field("Orientation preset (0 or 8)", 7, 1, 0, 8);
            action.fields.last().choices = {0, 8};
            // Preserve the ignored payload and unrecognized orientation flags.
            break;
        case 0x50:
            action.kind = SceneActionKind::ImageTransition;
            field("Direction (0 forward, 1 reverse)", 0, 1, 0, 1);
            field("Duration (updates)", 1, 1, 1, 255);
            field("Echo tail (5-update units)", 2, 1, 0, 255);
            break;
        case 0x76:
            action.kind = SceneActionKind::PanImage;
            field("Start X", 0);
            field("Start Y", 1);
            field("Target X", 3);
            field("Target Y", 4);
            field("Zoom (0 normal, 1 reduced)", 5, 1, 0, 1);
            field("Duration (updates)", 6, 1, 1, 2147483647);
            // Operand2 is unused by the native starter and remains unchanged.
            break;
        case 0x49:
            action.kind = SceneActionKind::CreatePathRibbon;
            field("Path slot", 0, 1, 0, 19);
            field("Resource group", 1, 1, 0);
            field("Path entry", 2, 1, 0);
            field("Reveal through (%) (-1 uses full path)", 3, 1, -1, 100);
            field("Endpoint point (-1 uses percentage)", 4, 1, -1, 15);
            field("Width", 5, 1, 1, 5);
            field("Palette", 6, 1, 0, 3);
            field("Show immediately (0 or 1)", 7, 1, 0, 1);
            field("Drawing channel", 8, 1, 0, 255);
            break;
        case 0x4a:
            action.kind = SceneActionKind::SetPathRibbonEndpoint;
            field("Path slot", 0, 1, 0, 19);
            field("Percentage (-1 keeps current)", 1, 1, -1, 100);
            field("Endpoint point (-1 writes percentage)", 2, 1, -1, 15);
            break;
        case 0x4b:
            action.kind = SceneActionKind::ReleasePathRibbon;
            field("Path slot (-1 selects all)", 0, 1, -1, 19);
            field("Release mode (0 immediate, 1 fade)", 1, 1, 0, 1);
            break;
        case 0x46:
            action.kind = SceneActionKind::CreateSceneSprite;
            field("Sprite slot", 0, 1, 0, 29);
            field("Art bank", 1, 1, 1, 32767);
            field("Animation", 2, 1, 0, 32767);
            field("Facing", 3, 1, 0, 9);
            field("X", 4);
            field("Y", 5);
            field("Drawing channel", 6, 1, 0, 255);
            field("Scale (%)", 7, 1, -32768, 32767);
            field("Variant", 8, 1, 0, 255);
            break;
        case 0x63: {
            // A launch-selected route or creation mode has no fixed field layout.
            if ((c.operands[8] & 0xffffff00U) == 0x08880000U ||
                (c.operands[9] & 0xffffff00U) == 0x08880000U)
                continue;
            const bool path = c.operands[8] != quint32(-1);
            action.kind = c.operands[9] == quint32(-1)
                    ? (path ? SceneActionKind::CreatePathSprite : SceneActionKind::CreateRotatedSceneSprite)
                    : (path ? SceneActionKind::OrientSprite : SceneActionKind::RotateSceneSprite);
            field("Sprite slot", 0, 1, 0, 29);
            if (c.operands[9] == quint32(-1)) {
                field("Art bank", 1, 1, 1, 32767);
                field("Animation", 2, 1, 0, 32767);
                field("Variant", 3, 1, 0, 255);
                field("X", 4);
                field("Y", 5);
            }
            if (path) {
                field("Resource group (-1 uses an active path)", 7, 1, -1);
                field("Path entry / active path slot", 8, 1, 0);
            } else
                field("Rotation (180 = unrotated)", 6, 1, -32768, 32767);
            break;
        }
        case 0x64:
            action.kind = SceneActionKind::SetSceneSpritePose;
            field("Sprite slot", 0, 1, 0, 29);
            field("Art bank (-1 keeps current)", 1, 1, -1, 32767);
            field("Animation (-1 keeps current)", 2, 1, -1, 32767);
            field("Variant", 3, 1, 0, 255);
            break;
        case 0x66:
            action.kind = SceneActionKind::ReleaseSceneSprite;
            field("Sprite slot (-1 selects all)", 0, 1, -1, 29);
            break;
        case 0x90:
        case 0xa1:
            action.kind = c.opcode == 0x90 ? SceneActionKind::CheckActorGenderAndAlignment : SceneActionKind::CheckActorRosterSource;
            field("Actor slot", 2, 1, 0, 27);
            field("Signed comparison target", 1);
            break;
        case 0xae:
            action.kind = SceneActionKind::ReplaceArmyHelpText;
            field("Open panel slot", 0, 1, 0, 13);
            field("Help section", 1, 1, 0, 9);
            break;
        case 0xaf:
            action.kind = SceneActionKind::FadeInTheChapterTitle;
            break;
        case 0xb0:
            action.kind = SceneActionKind::RevealChapterLettering;
            break;
        case 0xb1:
            action.kind = SceneActionKind::CheckChapterRevealProgress;
            field("Comparison target (0 finished, 1 revealing)", 1);
            break;
        case 0xc2:
            action.kind = SceneActionKind::StartBriefingActors;
            field("Anchor actor slot", 0, 1, 0, 27);
            action.fields.last().lowHalf = true;
            field("Initial body pose", 1, 1, 0, 65535);
            action.fields.last().lowHalf = true;
            break;
        case 0x2a:
            action.kind = SceneActionKind::SetActorClassPose;
            field("Actor slot (-1 skips)", 0, 1, -1, 27);
            field("Primary class (-1 keeps current)", 1, 1, -1, 255);
            field("Current class (-1 keeps existing)", 5, 1, -1, 255);
            field("Pose ID (-1 keeps current)", 2, 1, -1, 32767);
            // Keep the independent body flags exactly as authored. Their two
            // operands are not interchangeable with ordinary Actor facing.
            break;
        case 0x13:
            action.kind = SceneActionKind::ReleaseActor;
            field("Actor slot (-1 selects all)", 0, 1, -1, 27);
            break;
        case 0x15:
            action.kind = SceneActionKind::TurnActor;
            field("Actor slot", 0, 1, 0, 27);
            field("Start facing", 1, 1, 0, 3);
            field("Target facing", 2, 1, 0, 3);
            field("Turn phase direction", 3, 1, -1, 1);
            action.fields.last().choices = {-1, 1};
            field("Duration budget (updates)", 4, 1, 1, 32767);
            break;
        case 0x1c:
            action.kind = SceneActionKind::RoomActorChannel;
            field("Actor slot (-1 selects all)", 0, 1, -1, 27);
            field("Drawing channel", 1, 1, 0, 19);
            break;
        case 0xbf:
            action.kind = SceneActionKind::DialogueWindow;
            if (choice != choices.end()) {
                action.kind = SceneActionKind::Choice;
                action.commandCount = choice->end - i;
                action.timing = SceneActionTiming::Completion;
                field("Window ID", 0, 1, 0, 255);
                action.fields.last().mirrors = {
                    {6, 0}, {10, 0}, {15, 2}, {choice->secondBegin - 1 - i, 2}};
            } else if (const int count = action_detail::dialogueLength(program, i)) {
                action.kind = SceneActionKind::Dialogue;
                action.commandCount = count;
                action.timing = SceneActionTiming::Completion;
                field("Window ID", 0, 1, 0, 255);
                if (commands[i + 5].opcode == 5) {
                    action.fields.last().mirrors = {{4, 2}, {5, 0}};
                    if (count > 6)
                        action.fields.last().mirrors += {{9, 2}, {10, 2}};
                } else {
                    action.fields.last().mirrors = {{4, 2}, {5, 0}, {6, 0}};
                    if (count > 7)
                        action.fields.last().mirrors += {{10, 2}, {11, 2}};
                }
            }
            field("Text archive", 1, 1, 0, 502);
            field("Text entry (0x8000 selects alternate table)", 2, 1, 0, 65535);
            field("Owner Actor slot", 3, 1, 0, 27);
            field("X / horizontal preset", 4, 1, 0, 255);
            field("Y / vertical preset", 5, 1, -32768, 32767);
            field("Portrait side", 7, 1, 0, 1);
            field("Mirror portrait", 8, 1, 0, 1);
            field("Pointer edge", 9, 1, 0, 1);
            field("Portrait ID (-1 uses Actor, 0 uses text)", 10, 1, -1, 511);
            field("Portrait variant", 11, 1, 0, 1);
            field("Placement (0 follows Actor, 1 fixed)", 12, 1, 0, 1);
            break;
        case 3:
        case 0x14:
            action.kind = c.opcode == 3 ? SceneActionKind::SetActorPose : SceneActionKind::CreateActor;
            field("Actor slot", 0, 1, c.opcode == 3 ? -1 : 0, 27);
            field("Art bank", 1);
            field("Animation", 2);
            field("Facing", 3);
            field("X", 4, 1000);
            field("Y", 5, 1000);
            field("Z", 6, 1000);
            if (c.opcode == 0x14)
                field("Depth flag", 7, 1, 0, 255);
            field("Variant", c.opcode == 3 ? 7 : 8);
            break;
        case 7:
            if (!c.operands[5] && !c.operands[6] &&
                (c.operands[1] == c.operands[3] || (c.operands[3] == quint32(-1000) && c.operands[4] == quint32(-1000) && c.operands[1] == quint32(-999))) &&
                c.operands[2] == c.operands[4]) {
                action.kind = SceneActionKind::PlaceActor;
                field("Actor slot", 0, 1, 0, 27);
                field("X", 3, 1000); action.fields.last().mirrors = {{0, 1}};
                field("Z", 4, 1000); action.fields.last().mirrors = {{0, 2}};
                break;
            }
            action.kind = SceneActionKind::MoveActor;
            field("Actor slot", 0, 1, 0, 27);
            field("Start X", 1, 1000);
            field("Start Z", 2, 1000);
            field("Target X", 3, 1000);
            field("Target Z", 4, 1000);
            field("Duration (updates)", 5);
            field("Speed", 6);
            break;
        case 0x1b:
            action.kind = SceneActionKind::ScreenFade;
            field("Duration (updates)", 0, 1, 0, 65535);
            field("Red", 1, 1, 0, 255);
            field("Green", 2, 1, 0, 255);
            field("Blue", 3, 1, 0, 255);
            field("Start opacity (-1 keeps current)", 4, 1, -1, 255);
            field("Target opacity", 5, 1, 0, 255);
            break;
        case 0x1d:
        case 0x48:
            action.kind = c.opcode == 0x1d ? SceneActionKind::ScaleActor : SceneActionKind::ActorOpacity;
            field("Actor slot (-1 selects all)", 0, 1, -1, 27);
            field(c.opcode == 0x1d ? "Scale (%)" : "Opacity", 1, 1,
                  c.opcode == 0x1d ? -2147483648LL : 0, c.opcode == 0x1d ? 2147483647LL : 255);
            break;
        case 0x2c:
            action.kind = SceneActionKind::PanCamera;
            field("Translation X", 0, 1000);
            field("Translation Y", 1, 1000);
            field("Scale X", 2, 1000);
            field("Scale Y", 3, 1000);
            field("Duration (updates)", 4, 1, 1, 65535);
            break;
        case 0x35:
        case 0x36:
            action.kind = c.opcode == 0x36 ? SceneActionKind::ActorCamera : SceneActionKind::BackgroundCamera;
            field("Target X", 0, 1000);
            field("Target Y", 1, 1000);
            field("Target Z", 2, 1000);
            field("Eye X", 3, 1000);
            field("Eye Y", 4, 1000);
            field("Eye Z", 5, 1000);
            field("Field of view (degrees)", 6, 1000);
            break;
        default:
            continue;
        }
        if (const int completion = action_detail::actionCompletion(program, i)) {
            action.commandCount = completion;
            action.timing = SceneActionTiming::Completion;
            action.waitsForCompletion = true;
            if (c.opcode == 7 || c.opcode == 3)
                action.fields[0].mirrors = {{4, 2}};
            if (c.opcode == 0x2c)
                action.fields[4].mirrors = {{5, 1}};
        }
        result << action;
        i += choice != choices.end() ? 13 : action.commandCount - 1;
    }
    for (auto &action : result)
        action.name = actionTitle(action.kind);
    return result;
}
std::optional<QPair<int, int>> SceneActions::ribbonSource(const DirectorProgram &program,
                                                          int before, quint32 slot) {
    const auto constructor = ribbonConstructor(program, before, slot);
    if (!constructor)
        return {};
    const auto &args = program.commands[*constructor].operands;
    for (int operand : {1, 2})
        if ((args[operand] & 0xffffff00U) == 0x08880000U || qint32(args[operand]) < 0)
            return {};
    return QPair<int, int>{int(args[1]), int(args[2])};
}
std::optional<int> SceneActions::ribbonConstructor(const DirectorProgram &program, int before,
                                                   quint32 slot) {
    if (slot >= 20)
        return {};
    const auto actions = inspect(program);
    for (int cursor = before; cursor > 0;) {
        const auto previous = std::find_if(actions.begin(), actions.end(), [cursor](const auto &a) {
            return a.command + a.commandCount == cursor;
        });
        if (previous == actions.end())
            return {};
        const auto &c = program.commands[previous->command];
        if (c.opcode == 0x49) {
            if ((c.operands[0] & 0xffffff00U) == 0x08880000U)
                return {}; // This constructor could replace the requested slot.
            if (c.operands[0] == slot)
                return previous->command;
        } else if (c.opcode == 0x4b && c.operands[1] != 1 &&
                   (c.operands[0] == slot || c.operands[0] == quint32(-1) ||
                    (c.operands[0] & 0xffffff00U) == 0x08880000U))
            return {};
        cursor = previous->command;
    }
    return {};
}
DirectorProgram SceneActions::edit(const DirectorProgram &program, int actionCommand, int field,
                                   const QString &value) {
    return edit(program, actionCommand, {{field, value}});
}

DirectorProgram SceneActions::edit(const DirectorProgram &program, int actionCommand,
                                   const QVector<SceneFieldEdit> &edits, int *invalidField) {
    if (invalidField)
        *invalidField = -1;
    for (const auto &action : inspect(program))
        if (action.command == actionCommand) {
            if (edits.isEmpty())
                return program;
            auto result = program;
            QSet<int> seen;
            for (const auto &[field, value] : edits) {
                if (invalidField)
                    *invalidField = field;
                if (seen.contains(field))
                    throw Error("Each action field can be edited only once.");
                seen.insert(field);
                if (field < 0 || field >= action.fields.size())
                    throw Error("Select an action field");
                const auto &f = action.fields[field];
                const auto &source = program.commands[action.command + f.commandOffset];
                if (!f.canonical(source.operands[f.operand]))
                    throw Error("This source encoding requires the Commands inspector");
                auto replacement = f.parse(value);
                if (f.lowHalf) {
                    replacement |= source.operands[f.operand] & 0xffff0000U;
                    if ((replacement & 0xffffff00U) == 0x08880000U)
                        throw Error("This edit would encode a launch value. Use Commands to change "
                                    "the full word.");
                }
                if (action.timing == SceneActionTiming::SharedCounter) {
                    const qint64 target = qint32(source.operands[f.operand]);
                    action_detail::shiftGates(
                        result, action_detail::remainingGates(program, action.command + 4, target),
                        qint64(qint32(replacement)) - target);
                }
                result.commands[action.command + f.commandOffset].operands[f.operand] = replacement;
                for (const auto &[offset, operand] : f.mirrors)
                    result.commands[action.command + offset].operands[operand] = replacement;
                if (field == 0 && (action.kind == SceneActionKind::PlaceSprite ||
                                   action.kind == SceneActionKind::MoveSprite))
                    for (int i = 1; i < action.commandCount; ++i) {
                        auto &slot = result.commands[action.command + i].operands[0];
                        slot = (slot & 0xffff0000U) | (replacement & 0xffff);
                    }
            }
            if (invalidField)
                *invalidField = -1;
            if (action.kind == SceneActionKind::PlaceActor) {
                auto &args = result.commands[action.command].operands;
                args[1] = args[3] == quint32(-1000) && args[4] == quint32(-1000) ? quint32(-999)
                                                                                 : args[3];
                args[2] = args[4];
            }
            if (action.kind == SceneActionKind::Dialogue && action.commandCount == 7) {
                auto migrated = upgradeDialogueExit(result, action.command);
                if (migrated.commands.size() != result.commands.size())
                    return migrated;
            }
            return DirectorProgram::decode(result.encode());
        }
    throw Error("Select a supported scene action");
}
namespace {
QJsonObject loadCatalogClassNames() {
    static const QJsonObject cached = [] {
        initCatalogResource();
        QFile file(":/catalog.json");
        if (!file.open(QIODevice::ReadOnly))
            return QJsonObject{};
        return QJsonDocument::fromJson(file.readAll()).object().value("CLASS_NAMES").toObject();
    }();
    return cached;
}
QString extractCharacterName(const QString &catalogLabel, int portraitId) {
    if (portraitId >= 81 && portraitId <= 83)
        return QStringLiteral("Magnus");
    const auto m = QRegularExpression("\\(([^)]+)\\)").match(catalogLabel);
    if (m.hasMatch()) {
        auto inner = m.captured(1).trimmed();
        if (inner != "Male" && inner != "Female" && inner != "Normal" && inner != "Boss" &&
            !inner.startsWith("in ")) {
            if (inner.endsWith(" day") || inner.endsWith(" night"))
                inner = inner.section(' ', 0, 0);
            return inner;
        }
    }
    return catalogLabel.trimmed();
}
bool notSymbolic(quint32 w) {
    return (w & 0xffffff00U) != 0x08880000U;
}
struct BankPortraitUsage {
    int portraitId = 0;
    int portraitVariant = 0;
    int count = 0;
};
struct BankPortraitMap {
    QMap<QPair<int, int>, int> byBankVariant;
    QMap<QPair<int, int>, int> variantByBankVariant;
    QMap<QPair<int, int>, QVector<BankPortraitUsage>> usagesByBankVariant;
    QMap<int, QVector<int>> byBank;
};
BankPortraitMap loadBankPortraitMap(const Rom &rom) {
    static QMutex mutex;
    static QByteArray cachedKey;
    static BankPortraitMap cachedMap;
    const QByteArray key = rom.bytes().size() >= 64
                               ? rom.bytes().first(64) + QByteArray::number(rom.bytes().size())
                               : QByteArray{};
    {
        QMutexLocker lock(&mutex);
        if (!key.isEmpty() && key == cachedKey)
            return cachedMap;
    }
    BankPortraitMap built;
    try {
        rom.requireSupported();
        const auto directors = Directors::load(rom);
        QMap<QPair<int, int>, QMap<int, int>> counts;
        QMap<QPair<int, int>, QMap<QPair<int, int>, int>> pairCounts;
        auto scanProgram = [&](const DirectorProgram &prog) {
            QMap<int, QPair<int, int>> slotsMap;
            for (const auto &c : prog.commands) {
                const auto &op = c.operands;
                if (c.opcode == 0x14 && op.size() >= 9 && notSymbolic(op[0]) && op[0] < 28 &&
                    notSymbolic(op[1]) && qint32(op[1]) > 0) {
                    const int v = (notSymbolic(op[8]) && qint32(op[8]) >= 0) ? qint32(op[8]) : 0;
                    slotsMap[int(op[0])] = {qint32(op[1]), v};
                } else if (c.opcode == 3 && op.size() >= 8 && notSymbolic(op[0]) && op[0] < 28) {
                    auto cur = slotsMap.value(int(op[0]), {-1, 0});
                    if (notSymbolic(op[1]) && qint32(op[1]) > 0)
                        cur.first = qint32(op[1]);
                    if (notSymbolic(op[7]) && qint32(op[7]) >= 0)
                        cur.second = qint32(op[7]);
                    if (cur.first > 0)
                        slotsMap[int(op[0])] = cur;
                } else if (c.opcode == 0xbf && op.size() >= 13 && notSymbolic(op[3]) && op[3] < 28 &&
                           notSymbolic(op[10]) && qint32(op[10]) > 0 && qint32(op[10]) <= 185) {
                    const auto bv = slotsMap.value(int(op[3]), {-1, 0});
                    if (bv.first > 0) {
                        const int pid = qint32(op[10]);
                        const int pvar =
                            (notSymbolic(op[11]) && qint32(op[11]) >= 0 && qint32(op[11]) <= 1)
                                ? qint32(op[11])
                                : 0;
                        ++counts[bv][pid];
                        ++pairCounts[bv][{pid, pvar}];
                    }
                }
            }
        };
        for (const auto &entry : directors.entries())
            scanProgram(entry.program);
        for (const auto &entry : directors.continuations())
            scanProgram(entry.program);
        for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
            int bestPid = 0, bestCount = 0;
            for (auto pit = it.value().cbegin(); pit != it.value().cend(); ++pit) {
                if (pit.value() > bestCount || (pit.value() == bestCount && pit.key() < bestPid)) {
                    bestPid = pit.key();
                    bestCount = pit.value();
                }
            }
            if (bestPid > 0) {
                built.byBankVariant.insert(it.key(), bestPid);
                const int c0 = pairCounts[it.key()].value({bestPid, 0}, 0);
                const int c1 = pairCounts[it.key()].value({bestPid, 1}, 0);
                built.variantByBankVariant.insert(it.key(), c1 > c0 ? 1 : 0);
                auto &vec = built.byBank[it.key().first];
                if (!vec.contains(bestPid))
                    vec.append(bestPid);
            }
        }
        for (auto it = pairCounts.cbegin(); it != pairCounts.cend(); ++it) {
            QVector<BankPortraitUsage> usages;
            for (auto pit = it.value().cbegin(); pit != it.value().cend(); ++pit)
                usages.append({pit.key().first, pit.key().second, pit.value()});
            std::sort(usages.begin(), usages.end(), [](const auto &a, const auto &b) {
                if (a.count != b.count)
                    return a.count > b.count;
                if (a.portraitId != b.portraitId)
                    return a.portraitId < b.portraitId;
                return a.portraitVariant < b.portraitVariant;
            });
            built.usagesByBankVariant.insert(it.key(), std::move(usages));
        }
        // Pre-shift banks 1..13 that never speak in a retail 0xbf window (e.g. Bank 2 Amazon).
        if (!rom.revision()) {
            constexpr qsizetype at = 0x594280 + 0x1a8e7ae;
            if (quint64(at) + 8 <= quint64(rom.bytes().size())) {
                const quint32 payload = u32(rom.bytes(), at);
                const quint32 decodedSize = u32(rom.bytes(), at + 4);
                if (payload >= 4 && decodedSize > 0 && decodedSize <= 65536 &&
                    quint64(at) + 4 + payload <= quint64(rom.bytes().size())) {
                    const auto decoded =
                        decodeLzss(rom.bytes().mid(at + 8, qsizetype(payload - 4)), decodedSize);
                    QVector<quint16> offsets;
                    for (qsizetype i = 0; i + 1 < decoded.size(); i += 2) {
                        const quint16 off = u16(decoded, i);
                        if (off == 0xffff)
                            break;
                        offsets << off;
                    }
                    for (int b = 1; b <= 13 && b < offsets.size(); ++b) {
                        if (built.byBank.contains(b))
                            continue;
                        const qsizetype start = offsets[b];
                        const qsizetype end =
                            b + 1 < offsets.size() ? qsizetype(offsets[b + 1]) : decoded.size();
                        int varIdx = 0;
                        for (qsizetype v = start; v + 1 < end && v + 1 < decoded.size();
                             v += 2, ++varIdx) {
                            const int pid = int(u16(decoded, v) & 0x01ffU);
                            if (pid > 0) {
                                built.byBankVariant.insert({b, varIdx}, pid);
                                if (!built.byBank[b].contains(pid))
                                    built.byBank[b].append(pid);
                            }
                        }
                    }
                }
            }
        }
    } catch (const std::exception &) {
    }
    if (!key.isEmpty()) {
        QMutexLocker lock(&mutex);
        cachedKey = key;
        cachedMap = built;
    }
    return built;
}
} // namespace
QVector<SceneObjectState> SceneActions::objectStatesBefore(const DirectorProgram &program,
                                                           int beforeCommand) {
    QMap<int, SceneObjectState> actors, sprites;
    const auto choices = SceneActions::choices(program);
    const int limit = qBound(0, beforeCommand, int(program.commands.size()));
    for (int i = 0; i < limit; ++i) {
        bool skipOtherBranch = false;
        for (const auto &ch : choices) {
            if (beforeCommand >= ch.secondBegin && beforeCommand <= ch.secondEnd &&
                i >= ch.firstBegin && i < ch.secondBegin) {
                skipOtherBranch = true;
                break;
            }
            if (beforeCommand >= ch.firstBegin && beforeCommand <= ch.firstEnd &&
                i >= ch.secondBegin && i < ch.end) {
                skipOtherBranch = true;
                break;
            }
        }
        if (skipOtherBranch)
            continue;
        const auto &c = program.commands[i];
        const auto &op = c.operands;
        if (c.opcode == 0x14 && op.size() >= 9 && notSymbolic(op[0]) && op[0] < 28) {
            const int slot = int(op[0]);
            auto &st = actors[slot];
            st.present = true;
            st.sprite = false;
            st.classBody = false;
            st.slot = slot;
            if (notSymbolic(op[1])) st.bank = qint32(op[1]);
            if (notSymbolic(op[2])) st.animation = qint32(op[2]);
            if (notSymbolic(op[3])) st.facing = qint32(op[3]);
            st.x = op[4]; st.y = op[5]; st.z = op[6];
            if (notSymbolic(op[8])) st.variant = qint32(op[8]);
        } else if (c.opcode == 0x2a && op.size() >= 6 && notSymbolic(op[0])) {
            const int slot = qint32(op[0]);
            if (slot >= 0 && slot < 28) {
                auto &st = actors[slot];
                st.present = true;
                st.sprite = false;
                st.classBody = true;
                st.slot = slot;
                if (notSymbolic(op[1]) && qint32(op[1]) >= 0) st.bank = qint32(op[1]);
                if (notSymbolic(op[5]) && qint32(op[5]) >= 0) st.secondaryClass = qint32(op[5]);
                if (notSymbolic(op[2]) && qint32(op[2]) >= 0) st.animation = qint32(op[2]);
                st.variant = ((op[3] & 1) << 1) | (op[4] & 1);
            }
        } else if (c.opcode == 3 && op.size() >= 8 && notSymbolic(op[0])) {
            const int slot = qint32(op[0]);
            if (slot >= 0 && slot < 28) {
                auto &st = actors[slot];
                st.present = true;
                st.sprite = false;
                st.classBody = false;
                st.slot = slot;
                if (notSymbolic(op[1]) && qint32(op[1]) >= 0) st.bank = qint32(op[1]);
                if (notSymbolic(op[2]) && qint32(op[2]) >= 0) st.animation = qint32(op[2]);
                if (notSymbolic(op[3]) && qint32(op[3]) >= 0) st.facing = qint32(op[3]);
                if (qint32(op[4]) != -1000 || qint32(op[5]) != -1000) {
                    st.x = op[4]; st.y = op[5]; st.z = op[6];
                }
                if (notSymbolic(op[7]) && qint32(op[7]) >= 0) st.variant = qint32(op[7]);
            }
        } else if (c.opcode == 7 && op.size() >= 7 && notSymbolic(op[0]) && op[0] < 28) {
            auto &st = actors[int(op[0])];
            st.slot = int(op[0]);
            st.present = true;
            st.x = op[3];
            st.z = op[4];
        } else if (c.opcode == 0x15 && op.size() >= 5 && notSymbolic(op[0]) && op[0] < 28) {
            auto &st = actors[int(op[0])];
            st.slot = int(op[0]);
            if (notSymbolic(op[2])) st.facing = qint32(op[2]);
        } else if (c.opcode == 0x13 && !op.isEmpty() && notSymbolic(op[0])) {
            const int slot = qint32(op[0]);
            if (slot < 0) actors.clear();
            else actors.remove(slot);
        } else if (c.opcode == 0x46 && op.size() >= 9 && notSymbolic(op[0]) && op[0] < 30) {
            const int slot = int(op[0]);
            auto &st = sprites[slot];
            st.present = true;
            st.sprite = true;
            st.slot = slot;
            if (notSymbolic(op[1])) st.bank = qint32(op[1]);
            if (notSymbolic(op[2])) st.animation = qint32(op[2]);
            if (notSymbolic(op[3])) st.facing = qint32(op[3]);
            st.x = op[4]; st.y = op[5];
            if (notSymbolic(op[8])) st.variant = qint32(op[8]);
        } else if (c.opcode == 0x63 && op.size() >= 10 && notSymbolic(op[0]) && op[0] < 30 &&
                   op[9] == quint32(-1)) {
            const int slot = int(op[0]);
            auto &st = sprites[slot];
            st.present = true;
            st.sprite = true;
            st.slot = slot;
            if (notSymbolic(op[1])) st.bank = qint32(op[1]);
            if (notSymbolic(op[2])) st.animation = qint32(op[2]);
            if (notSymbolic(op[3])) st.variant = qint32(op[3]);
            st.x = op[4]; st.y = op[5];
        } else if (c.opcode == 0x64 && op.size() >= 4 && notSymbolic(op[0]) && op[0] < 30) {
            const int slot = int(op[0]);
            auto &st = sprites[slot];
            st.present = true;
            st.sprite = true;
            st.slot = slot;
            if (notSymbolic(op[1]) && qint32(op[1]) >= 0) st.bank = qint32(op[1]);
            if (notSymbolic(op[2]) && qint32(op[2]) >= 0) st.animation = qint32(op[2]);
            if (notSymbolic(op[3])) st.variant = qint32(op[3]);
        } else if (c.opcode == 0x66 && !op.isEmpty() && notSymbolic(op[0])) {
            const int slot = qint32(op[0]);
            if (slot < 0) sprites.clear();
            else sprites.remove(slot);
        }
    }
    QVector<SceneObjectState> out;
    for (const auto &st : actors)
        if (st.present) out << st;
    for (const auto &st : sprites)
        if (st.present) out << st;
    return out;
}
QVector<SceneCastMember> SceneActions::discoverCast(const Rom &rom, const DirectorProgram &program,
                                                    const Dialogues *dialogues) {
    QMap<int, SceneCastMember> members;
    QMap<int, QMap<QString, int>> speakerCounts;
    for (const auto &c : program.commands) {
        const auto &op = c.operands;
        if ((c.opcode == 0x14 || c.opcode == 3 || c.opcode == 0x2a || c.opcode == 7 ||
             c.opcode == 0x15) && !op.isEmpty() && notSymbolic(op[0])) {
            const int slot = qint32(op[0]);
            if (slot < 0 || slot >= 28)
                continue;
            auto &m = members[slot];
            m.slot = slot;
            if (c.opcode == 0x14 && op.size() >= 9) {
                m.classBody = false;
                if (notSymbolic(op[1]) && qint32(op[1]) > 0) m.bank = qint32(op[1]);
                if (notSymbolic(op[8]) && qint32(op[8]) >= 0) m.variant = qint32(op[8]);
            } else if (c.opcode == 3 && op.size() >= 8) {
                if (m.bank < 0 && notSymbolic(op[1]) && qint32(op[1]) > 0) m.bank = qint32(op[1]);
                if (notSymbolic(op[7]) && qint32(op[7]) >= 0) m.variant = qint32(op[7]);
            } else if (c.opcode == 0x2a && op.size() >= 6) {
                m.classBody = true;
                if (notSymbolic(op[1]) && qint32(op[1]) > 0) m.classId = qint32(op[1]);
            }
        } else if (c.opcode == 0xbf && op.size() >= 13 && notSymbolic(op[3]) && op[3] < 28 &&
                   op[12] == 0) {
            const int slot = int(op[3]);
            auto &m = members[slot];
            m.slot = slot;
            if (!m.hasWindowPreset) {
                m.hasWindowPreset = true;
                m.defaultSide = int(op[7]);
                m.defaultMirror = int(op[8]);
                m.defaultPointerEdge = int(op[9]);
                m.defaultVariant = int(op[11]);
            }
            if (m.portraitId <= 0 && notSymbolic(op[10]) && qint32(op[10]) > 0)
                m.portraitId = qint32(op[10]);
            if (dialogues && notSymbolic(op[1]) && notSymbolic(op[2])) {
                const quint16 arc = quint16(op[1]), rawEntry = quint16(op[2]);
                const int group = rawEntry & 0xc000;
                if (group == 0 || group == 0x8000) {
                    const auto tbl = group ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
                    const int idx = rawEntry & 0x3fff;
                    try {
                        if (idx < dialogues->entryCount(tbl, arc)) {
                            const auto sum = Dialogues::summarize(dialogues->entry(tbl, arc, idx));
                            if (!sum.isChoice && !sum.speaker.isEmpty()) {
                                ++speakerCounts[slot][sum.speaker];
                                if (m.speakerName.isEmpty() ||
                                    speakerCounts[slot][sum.speaker] >
                                        speakerCounts[slot][m.speakerName]) {
                                    m.speakerName = sum.speaker;
                                }
                                m.isProtagonist |= sum.playerSpeaker;
                            } else if (sum.isChoice && sum.playerSpeaker) {
                                m.isProtagonist = true;
                                if (m.speakerName.isEmpty())
                                    m.speakerName = QStringLiteral("Magnus");
                            }
                        }
                    } catch (const std::exception &) {
                    }
                }
            }
        }
    }
    const auto classNames = loadCatalogClassNames();
    std::optional<ClassData> classes;
    try {
        classes = ClassData::load(rom);
    } catch (const std::exception &) {
    }
    const auto bankMap = loadBankPortraitMap(rom);
    QVector<SceneCastMember> out;
    for (auto &m : members) {
        if (m.portraitId <= 0) {
            if (m.classBody && m.classId > 0)
                m.portraitId = m.classId;
            else if (!m.classBody && m.bank > 0 && m.variant >= 0) {
                int pid = bankMap.byBankVariant.value({m.bank, m.variant}, 0);
                int pvar = bankMap.variantByBankVariant.value({m.bank, m.variant}, 0);
                if (pid <= 0) {
                    pid = bankMap.byBankVariant.value({m.bank, 0}, 0);
                    pvar = bankMap.variantByBankVariant.value({m.bank, 0}, 0);
                }
                if (pid > 0) {
                    m.portraitId = pid;
                    if (!m.hasWindowPreset)
                        m.defaultVariant = pvar;
                }
            }
        }
        if (m.portraitId >= 81 && m.portraitId <= 83)
            m.isProtagonist = true;
        if (classes && m.portraitId > 0 && m.portraitId <= 185) {
            try {
                m.hasAltPortrait = classes->dialoguePortraitToken(m.portraitId, 1) != 0 &&
                                   classes->dialoguePortraitToken(m.portraitId, 1) !=
                                       classes->dialoguePortraitToken(m.portraitId, 0);
            } catch (const std::exception &) {
            }
        }
        const QString catLabel =
            m.portraitId > 0 ? classNames.value(QString::number(m.portraitId)).toString() : QString{};
        if (m.speakerName.isEmpty() && !catLabel.isEmpty())
            m.speakerName = extractCharacterName(catLabel, m.portraitId);
        if (!m.speakerName.isEmpty())
            m.displayName = QString("%1 (Actor %2)").arg(m.speakerName).arg(m.slot);
        else if (!catLabel.isEmpty())
            m.displayName = QString("%1 (Actor %2)").arg(catLabel).arg(m.slot);
        else
            m.displayName = QString("Actor %1").arg(m.slot);
        out << m;
    }
    return out;
}
QString SceneActions::bankCharacterSummary(const Rom &rom, int bank) {
    if (bank < 1)
        return QString("Bank %1").arg(bank);
    const auto classNames = loadCatalogClassNames();
    const auto bankMap = loadBankPortraitMap(rom);
    QStringList names;
    for (int pid : bankMap.byBank.value(bank)) {
        const QString catLabel = classNames.value(QString::number(pid)).toString();
        const QString label = catLabel.isEmpty() ? QString() : extractCharacterName(catLabel, pid);
        if (!label.isEmpty() && !names.contains(label))
            names << label;
    }
    if (names.isEmpty())
        return QString("Bank %1").arg(bank);
    const QString joined = names.mid(0, 8).join(", ") + (names.size() > 8 ? "…" : "");
    return QString("Bank %1 · %2").arg(bank).arg(joined);
}
QVector<SceneCharacterPreset> SceneActions::characterPresets(const Rom &rom) {
    const auto classNames = loadCatalogClassNames();
    const auto bankMap = loadBankPortraitMap(rom);
    std::optional<ClassData> classes;
    try {
        classes = ClassData::load(rom);
    } catch (const std::exception &) {
    }
    int maxBankCount = 0;
    try {
        maxBankCount = ActorArt::bankCount(rom);
    } catch (const std::exception &) {
    }
    struct BestCandidate {
        SceneCharacterPreset preset;
        int score = -1;
    };
    QMap<int, BestCandidate> byPortrait;
    for (auto it = bankMap.usagesByBankVariant.cbegin(); it != bankMap.usagesByBankVariant.cend();
         ++it) {
        const int bank = it.key().first;
        const int appearance = it.key().second;
        if (bank <= 0 || appearance < 0)
            continue;
        if (maxBankCount > 0 && bank >= maxBankCount)
            continue;
        for (const auto &u : it.value()) {
            const int pid = u.portraitId;
            if (pid <= 0 || pid > 185)
                continue;
            const QString catLabel = classNames.value(QString::number(pid)).toString();
            if (catLabel.isEmpty())
                continue;
            const QString speaker = extractCharacterName(catLabel, pid);
            if (speaker.isEmpty())
                continue;
            int pvar = u.portraitVariant;
            if (pid == 150 && classes) {
                try {
                    if (classes->dialoguePortraitToken(150, 1) != 0 &&
                        classes->dialoguePortraitToken(150, 1) !=
                            classes->dialoguePortraitToken(150, 0))
                        pvar = 1;
                } catch (const std::exception &) {
                }
            }
            const int canonicalKey = (pid >= 81 && pid <= 83) ? 81 : pid;
            int score = u.count * 10;
            if (pid == 81 && bank == 30 && appearance == 0)
                score += 10000;
            if (pid == 112 && bank == 3 && appearance == 2)
                score += 10000;
            if (pid == 150 && bank == 18 && appearance == 0)
                score += 10000;
            auto existing = byPortrait.find(canonicalKey);
            if (existing == byPortrait.end() || score > existing->score) {
                SceneCharacterPreset p;
                p.id = QString("%1_%2_%3").arg(canonicalKey).arg(bank).arg(appearance);
                p.speakerName = speaker;
                p.bank = bank;
                p.appearance = appearance;
                p.portraitId = pid;
                p.portraitVariant = pvar;
                p.playerSpeaker = (pid >= 81 && pid <= 83);
                if (catLabel != speaker && !p.playerSpeaker)
                    p.displayName = QString("%1 — %2").arg(speaker, catLabel);
                else if (p.playerSpeaker)
                    p.displayName = QStringLiteral("Magnus (Player Protagonist)");
                else
                    p.displayName = speaker;
                byPortrait[canonicalKey] = {std::move(p), score};
            }
        }
    }
    for (auto it = bankMap.byBankVariant.cbegin(); it != bankMap.byBankVariant.cend(); ++it) {
        const int bank = it.key().first, appearance = it.key().second, pid = it.value();
        if (bank <= 0 || appearance < 0 || pid <= 0)
            continue;
        if (maxBankCount > 0 && bank >= maxBankCount)
            continue;
        const int canonicalKey = (pid >= 81 && pid <= 83) ? 81 : pid;
        if (byPortrait.contains(canonicalKey))
            continue;
        const QString catLabel = classNames.value(QString::number(pid)).toString();
        if (catLabel.isEmpty())
            continue;
        const QString speaker = extractCharacterName(catLabel, pid);
        SceneCharacterPreset p;
        p.id = QString("%1_%2_%3").arg(canonicalKey).arg(bank).arg(appearance);
        p.speakerName = speaker.isEmpty() ? catLabel : speaker;
        p.displayName = (catLabel != p.speakerName) ? QString("%1 — %2").arg(p.speakerName, catLabel)
                                                    : p.speakerName;
        p.bank = bank;
        p.appearance = appearance;
        p.portraitId = pid;
        p.portraitVariant = bankMap.variantByBankVariant.value(it.key(), 0);
        p.playerSpeaker = (pid >= 81 && pid <= 83);
        byPortrait.insert(canonicalKey, {std::move(p), 1});
    }
    // Seed canonical pairings for split-asset / multi-chapter leads (e.g. Jeal uses Bank 18 Black
    // Knight body on stage + Portrait 150 Variant 1 masked portrait in dialogue).
    auto seedCanonical = [&](int key, const QString &speaker, const QString &display, int bank,
                             int appearance, int portraitId, int portraitVariant,
                             bool playerSpeaker) {
        if (maxBankCount > 0 && bank >= maxBankCount)
            return;
        int pvar = portraitVariant;
        if (pvar == 1 && classes) {
            try {
                if (classes->dialoguePortraitToken(portraitId, 1) == 0)
                    pvar = 0;
            } catch (const std::exception &) {
                pvar = 0;
            }
        }
        SceneCharacterPreset p;
        p.id = QString("%1_%2_%3").arg(key).arg(bank).arg(appearance);
        p.speakerName = speaker;
        p.displayName = display;
        p.bank = bank;
        p.appearance = appearance;
        p.portraitId = portraitId;
        p.portraitVariant = pvar;
        p.playerSpeaker = playerSpeaker;
        byPortrait[key] = {std::move(p), 100000};
    };
    seedCanonical(81, QStringLiteral("Magnus"), QStringLiteral("Magnus (Player Protagonist)"), 30,
                  0, 81, 0, true);
    seedCanonical(112, QStringLiteral("Rhade"),
                  QStringLiteral("Rhade — Superior Knight (Rhade)"), 3, 2, 112, 0, false);
    seedCanonical(150, QStringLiteral("Jeal"), QStringLiteral("Jeal — Black Knight (Jeal)"), 18, 0,
                  150, 1, false);
    static const QVector<int> priorityPortraits = {
        81,  // Magnus
        84,  // Dio
        120, // Liedel
        112, // Rhade
        150, // Jeal
        98,  // Yumil
        125, // Hugo
        126, // Frederick
        97,  // Ankiseth
        88,  // Destin
        89,  // Debonair
        91,  // Aisha
        92,  // Saradin
        90,  // Gilbert
        118, // Asnabel
        117, // Troi
        119, // Katreda
        121, // Sheen
        122, // Meredia
        123, // Paul
        94,  // Europea
        95,  // Biske
        93,  // Vad
        124, // Carth
        103, // Baldwin
        102, // Richard
        101, // Procus
        108, // Godeslas
        109, // Kerikov
        99,  // Amrius
        128, // Mari
        163  // Deneb
    };
    QVector<SceneCharacterPreset> result;
    QSet<int> emitted;
    for (int pid : priorityPortraits) {
        if (byPortrait.contains(pid)) {
            result.append(byPortrait[pid].preset);
            emitted.insert(pid);
        }
    }
    QVector<SceneCharacterPreset> namedRest, genericRest;
    for (auto it = byPortrait.cbegin(); it != byPortrait.cend(); ++it) {
        if (emitted.contains(it.key()))
            continue;
        if (it.key() >= 81)
            namedRest.append(it->preset);
        else
            genericRest.append(it->preset);
    }
    auto byName = [](const SceneCharacterPreset &a, const SceneCharacterPreset &b) {
        return QString::compare(a.displayName, b.displayName, Qt::CaseInsensitive) < 0;
    };
    std::sort(namedRest.begin(), namedRest.end(), byName);
    std::sort(genericRest.begin(), genericRest.end(), byName);
    result += namedRest;
    result += genericRest;
    return result;
}
std::optional<SceneCharacterPreset> SceneActions::characterPresetForActor(const Rom &rom, int bank,
                                                                          int appearance) {
    if (bank <= 0 || appearance < 0)
        return {};
    const auto presets = characterPresets(rom);
    for (const auto &p : presets)
        if (p.bank == bank && p.appearance == appearance)
            return p;
    const auto bankMap = loadBankPortraitMap(rom);
    const int pid = bankMap.byBankVariant.value({bank, appearance}, 0);
    if (pid <= 0)
        return {};
    const auto classNames = loadCatalogClassNames();
    const QString catLabel = classNames.value(QString::number(pid)).toString();
    if (catLabel.isEmpty())
        return {};
    SceneCharacterPreset fallback;
    fallback.id = QString("%1_%2_%3").arg(pid).arg(bank).arg(appearance);
    fallback.speakerName = extractCharacterName(catLabel, pid);
    fallback.displayName = fallback.speakerName;
    fallback.bank = bank;
    fallback.appearance = appearance;
    fallback.portraitId = pid;
    fallback.portraitVariant = bankMap.variantByBankVariant.value({bank, appearance}, 0);
    fallback.playerSpeaker = (pid >= 81 && pid <= 83);
    return fallback;
}
StaggeredActorMark SceneActions::suggestedActorPlacement(const DirectorProgram &program,
                                                         int beforeCommand) {
    int actorCount = 0;
    for (const auto &st : objectStatesBefore(program, beforeCommand))
        if (st.present && !st.sprite)
            ++actorCount;
    switch (actorCount) {
    case 0:
        return {-24.0, 0.0, 12.0, 0};
    case 1:
        return {18.0, 0.0, -10.0, 3};
    case 2:
        return {-6.0, 0.0, 26.0, 0};
    case 3:
        return {26.0, 0.0, 14.0, 3};
    default: {
        const double x = -28.0 + ((actorCount % 3) * 22.0);
        const double z = -18.0 + ((actorCount / 3) * 16.0);
        return {x, 0.0, z, (actorCount % 2 == 0) ? 0 : 3};
    }
    }
}
int SceneActions::leadingSetupEndCommand(const DirectorProgram &program) {
    const auto actions = inspect(program);
    const auto choiceList = choices(program);
    for (const auto &action : actions) {
        if (action.command < 0 || action.command >= program.commands.size())
            break;
        for (const auto &ch : choiceList)
            if (ch.control(action.command) || ch.option(action.command) != 0)
                return action.command;
        const auto &c = program.commands[action.command];
        if (c.opcode == 0xbf || c.opcode == 0x8e || c.opcode == 0x8f || c.opcode == 0x7d ||
            c.opcode == 0x0e || c.opcode == 0x0f || action.timing != SceneActionTiming::None ||
            action.waitsForCompletion)
            return action.command;
    }
    return program.commands.isEmpty() ? 0 : int(program.commands.size() - 1);
}
} // namespace lordly
