#pragma once
#include "engine/director.h"
#include <optional>
#include <QMap>
#include <QSet>
namespace lordly {
class Dialogues;
struct SceneActionField {
    QString name;
    int commandOffset = 0, operand = 0, scale = 1;
    qint64 minimum = -2147483648LL, maximum = 2147483647LL;
    qint64 bias = 0;
    QVector<QPair<int, int>> mirrors;
    QVector<qint64> choices;
    bool lowHalf = false;
    QString text(quint32 word) const;
    quint32 parse(const QString &) const;
    bool canonical(quint32 word) const;
};
enum class SceneActionTiming { None, Counter, SharedCounter, Completion };
enum class SceneActionKind {
    MoveSprite,
    PlaceSprite,
    SetStoryFlag,
    WaitForStoryFlag,
    WaitForSpriteMovement,
    WaitForImageTransition,
    SkippableWait,
    Wait,
    SkippableSharedWait,
    SharedWait,
    CreateClassActor,
    ConstructSceneImage,
    ImageTransition,
    PanImage,
    CreatePathRibbon,
    SetPathRibbonEndpoint,
    ReleasePathRibbon,
    CreateSceneSprite,
    CreatePathSprite,
    CreateRotatedSceneSprite,
    OrientSprite,
    RotateSceneSprite,
    SetSceneSpritePose,
    ReleaseSceneSprite,
    CheckActorGenderAndAlignment,
    CheckActorRosterSource,
    ReplaceArmyHelpText,
    FadeInTheChapterTitle,
    RevealChapterLettering,
    CheckChapterRevealProgress,
    StartBriefingActors,
    SetActorClassPose,
    ReleaseActor,
    TurnActor,
    RoomActorChannel,
    DialogueWindow,
    Choice,
    Dialogue,
    SetActorPose,
    CreateActor,
    PlaceActor,
    MoveActor,
    ScreenFade,
    ScaleActor,
    ActorOpacity,
    PanCamera,
    ActorCamera,
    BackgroundCamera
};
struct SceneFieldEdit {
    int field;
    QString value;
};
struct SceneAction {
    int command = 0, commandCount = 1;
    QString name;
    QVector<SceneActionField> fields;
    int actorOperand = -1;
    SceneActionTiming timing = SceneActionTiming::None;
    bool waitsForCompletion = false;
    SceneActionKind kind{};
};
struct SceneActionPosition {
    int command = 0;
    QString label;
    bool canWait = false;
    QString waitReason;
    bool canDialogue = false;
};
struct SceneChoice {
    int command = 0;
    int firstBegin = 0, firstEnd = 0, secondBegin = 0, secondEnd = 0, end = 0;
    int option(int index) const {
        return index >= secondBegin && index <= secondEnd ? 2
               : index >= firstBegin && index <= firstEnd ? 1
                                                          : 0;
    }
    bool control(int index) const {
        return (index >= command && index < firstBegin) ||
               (index >= firstEnd && index < secondBegin) || (index >= secondEnd && index < end);
    }
};
struct SceneObjectState {
    bool present = false;
    bool sprite = false;
    bool classBody = false;
    int slot = -1;
    int bank = -1;
    int secondaryClass = -1;
    int variant = 0;
    int animation = 0;
    int facing = 0;
    quint32 x = 0, y = 0, z = 0;
};
struct SceneCastMember {
    int slot = -1;
    bool classBody = false;
    int bank = -1;
    int variant = 0;
    int classId = -1;
    int portraitId = 0;
    bool hasAltPortrait = false;
    int defaultSide = 0;
    int defaultMirror = 0;
    int defaultPointerEdge = 0;
    int defaultVariant = 0;
    bool hasWindowPreset = false;
    bool isProtagonist = false;
    QString speakerName;
    QString displayName;
};
struct SceneCharacterPreset {
    QString id;
    QString displayName;
    QString speakerName;
    int bank = 0;
    int appearance = 0;
    int portraitId = 0;
    int portraitVariant = 0;
    bool playerSpeaker = false;
};
struct StaggeredActorMark {
    double x = 0.0, y = 0.0, z = 0.0;
    int facing = 0;
};
class SceneActions {
  public:
    // Authoring choice; encodes the reuse form of Director 0x63.
    static constexpr quint32 RotateSprite = 0x10063;
    static constexpr quint32 CreatePathSprite = 0x20063, OrientSprite = 0x30063;
    static constexpr quint32 Choice = 0x100bf;
    static constexpr quint32 SetStoryFlag = 0x1008e, WaitStoryFlag = 0x1008f;
    static constexpr quint32 PlaceSprite = 0x1008d, MoveSprite = 0x2008e, WaitSprite = 0x2008f;
    static constexpr quint32 storyFlagTag = 0x4c430000U;
    static QVector<SceneChoice> choices(const DirectorProgram &);
    static QByteArray choiceText(const QString &first, const QString &second);
    static std::optional<QPair<QString, QString>> choiceOptions(const QByteArray &);
    static QVector<SceneAction> inspect(const DirectorProgram &);
    static QVector<SceneObjectState> objectStatesBefore(const DirectorProgram &, int beforeCommand);
    static QVector<SceneCastMember> discoverCast(const Rom &, const DirectorProgram &,
                                                 const Dialogues *dialogues = nullptr);
    static QString bankCharacterSummary(const Rom &, int bank);
    static QVector<SceneCharacterPreset> characterPresets(const Rom &);
    static std::optional<SceneCharacterPreset> characterPresetForActor(const Rom &, int bank,
                                                                       int appearance);
    static StaggeredActorMark suggestedActorPlacement(const DirectorProgram &, int beforeCommand);
    static int leadingSetupEndCommand(const DirectorProgram &);
    static quint32 actorSlotWord(const DirectorCommand &, int operand);
    static int unusedObjectSlot(const DirectorProgram &, bool sprite, QSet<quint32> occupied = {});
    static QVector<SceneActionPosition> positions(const DirectorProgram &);
    static QMap<quint32, QString> kinds();
    // Upgrade the older generated line that closes immediately before scene release.
    static DirectorProgram upgradeDialogueExit(const DirectorProgram &, int command = -1);
    static DirectorProgram insert(const DirectorProgram &, int before, quint32 kind,
                                  int ticks = 30);
    static DirectorProgram move(const DirectorProgram &, int actionCommand, int before);
    static DirectorProgram remove(const DirectorProgram &, int actionCommand);
    static DirectorProgram setCompletion(const DirectorProgram &, int actionCommand, bool wait);
    static DirectorProgram edit(const DirectorProgram &, int actionCommand,
                                const QVector<SceneFieldEdit> &edits, int *invalidField = nullptr);
    static DirectorProgram edit(const DirectorProgram &, int actionCommand, int field,
                                const QString &value);
    // Resource group/entry from an unambiguous preceding constructor in the
    // same linear action section. Unknown control flow returns no inference.
    static std::optional<QPair<int, int>> ribbonSource(const DirectorProgram &, int before,
                                                       quint32 slot);
    static std::optional<int> ribbonConstructor(const DirectorProgram &, int before, quint32 slot);
};
} // namespace lordly
