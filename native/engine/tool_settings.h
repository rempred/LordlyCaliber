#pragma once
#include "engine/bugfix_pack.h"
#include "engine/chaos_counter.h"
#include "engine/display_tool.h"
#include "engine/high_attack.h"
#include "engine/game_rules.h"
#include "engine/leader_affinity.h"
#include "engine/rom.h"
#include <QJsonArray>
#include <QJsonObject>
namespace lordly {
enum class HardwareTarget { Stock4MiB, ExpansionPak8MiB };
struct BattleBgmSettings {
    static constexpr int defaultNormal = 26;
    static constexpr int defaultLegion = 27;
    static constexpr int defaultBossFallback = 28;
    static constexpr int defaultBossGroupA = 29;
    static constexpr int defaultBossGroupB = 30;
    static constexpr int defaultFinalBoss = 31;
    int normal = defaultNormal;
    int legion = defaultLegion;
    int bossFallback = defaultBossFallback;
    int bossGroupA = defaultBossGroupA;
    int bossGroupB = defaultBossGroupB;
    int finalBoss = defaultFinalBoss;
    bool isDefault() const {
        return normal == defaultNormal && legion == defaultLegion &&
               bossFallback == defaultBossFallback && bossGroupA == defaultBossGroupA &&
               bossGroupB == defaultBossGroupB && finalBoss == defaultFinalBoss;
    }
    bool operator==(const BattleBgmSettings &) const = default;
    QJsonObject json() const;
    static BattleBgmSettings fromJson(const QJsonObject &);
};
struct SituationBgmSettings {
    static constexpr int defaultIntroLogo = 52;
    static constexpr int defaultTitleScreen = 0;
    static constexpr int defaultPrologue = 53;
    static constexpr int defaultNewGameMenu = 3;
    static constexpr int defaultSaveLoadMenu = 4;
    static constexpr int defaultWorldMap = 6;
    static constexpr int defaultOrganizeAndReport = 7;
    static constexpr int defaultShopAndChurch = 55;
    static constexpr int defaultClassDemo = 2;
    static constexpr int defaultChapterCard = 16;
    static constexpr int defaultStageVictory = 10;
    static constexpr int defaultStageDefeat = 11;
    static constexpr int defaultBattleVictory = 33;
    static constexpr int defaultBattleDefeat = 32;

    int introLogo = defaultIntroLogo;
    int titleScreen = defaultTitleScreen;
    int prologue = defaultPrologue;
    int newGameMenu = defaultNewGameMenu;
    int saveLoadMenu = defaultSaveLoadMenu;
    int worldMap = defaultWorldMap;
    int organizeAndReport = defaultOrganizeAndReport;
    int shopAndChurch = defaultShopAndChurch;
    int classDemo = defaultClassDemo;
    int chapterCard = defaultChapterCard;
    int stageVictory = defaultStageVictory;
    int stageDefeat = defaultStageDefeat;
    int battleVictory = defaultBattleVictory;
    int battleDefeat = defaultBattleDefeat;

    bool isDefault() const {
        return introLogo == defaultIntroLogo && titleScreen == defaultTitleScreen &&
               prologue == defaultPrologue && newGameMenu == defaultNewGameMenu &&
               saveLoadMenu == defaultSaveLoadMenu && worldMap == defaultWorldMap &&
               organizeAndReport == defaultOrganizeAndReport &&
               shopAndChurch == defaultShopAndChurch && classDemo == defaultClassDemo &&
               chapterCard == defaultChapterCard && stageVictory == defaultStageVictory &&
               stageDefeat == defaultStageDefeat && battleVictory == defaultBattleVictory &&
               battleDefeat == defaultBattleDefeat;
    }
    bool operator==(const SituationBgmSettings &) const = default;
    QJsonObject json() const;
    static SituationBgmSettings fromJson(const QJsonObject &);
};
class ToolSettings {
  public:
    static ToolSettings load(const Rom &);
    static QJsonArray experienceSites();
    static constexpr int experienceOwnerOffset = 0x2190ac, experienceOwnerSize = 964,
                         experienceFooterOffset = 952;
    static constexpr quint32 experienceOwnerAddress = 0x801d5ddc;
    static QByteArray compiledExperienceSha256();
    static QByteArray wrapCompiledExperience(const QByteArray &compiledCode, int percent, int trainingBonus);
    static std::optional<QPair<int, int>> readCompiledExperience(const Rom &rom);
    bool available() const {
        return unavailable_.isEmpty();
    }
    QString unavailableReason() const {
        return unavailable_;
    }
    int experiencePercent() const {
        return percent_;
    }
    int loadedExperiencePercent() const {
        return original_;
    }
    bool modified() const {
        return experienceModified() || chaos_.modified() || luck_.modified() ||
               alignment_.modified() || highAttack_.modified() || rules_.modified() ||
               affinity_.modified() || bugfixes_.modified() ||
               fatigueTierHud_ != loadedFatigueTierHud_ || battleBgm_ != loadedBattleBgm_ ||
               situationBgm_ != loadedSituationBgm_ ||
               hardwareTarget_ != loadedHardwareTarget_;
    }
    bool experienceModified() const {
        return percent_ != original_;
    }
    const ChaosCounter &chaosCounter() const {
        return chaos_;
    }
    const DisplayTool &displayTool(ToolLabel kind) const {
        return kind == ToolLabel::Alignment ? alignment_ : luck_;
    }
    const HighAttack &highAttack() const {
        return highAttack_;
    }
    const GameRules &gameRules() const { return rules_; }
    const LeaderAffinity &leaderAffinity() const { return affinity_; }
    const BugfixPack &bugfixes() const { return bugfixes_; }
    bool fatigueTierHudAvailable() const { return shiftableToolsAvailable_; }
    bool fatigueTierHud() const { return fatigueTierHud_; }
    bool loadedFatigueTierHud() const { return loadedFatigueTierHud_; }
    bool battleBgmAvailable() const { return shiftableToolsAvailable_; }
    const BattleBgmSettings &battleBgm() const { return battleBgm_; }
    const BattleBgmSettings &loadedBattleBgm() const { return loadedBattleBgm_; }
    bool situationBgmAvailable() const { return shiftableToolsAvailable_; }
    const SituationBgmSettings &situationBgm() const { return situationBgm_; }
    const SituationBgmSettings &loadedSituationBgm() const { return loadedSituationBgm_; }
    HardwareTarget hardwareTarget() const { return hardwareTarget_; }
    HardwareTarget loadedHardwareTarget() const { return loadedHardwareTarget_; }
    bool hardwareTargetExplicit() const { return hardwareTargetExplicit_; }
    void setHardwareTarget(HardwareTarget target) {
        hardwareTarget_ = target;
        hardwareTargetExplicit_ = true;
    }
    void copyClassAffinity(int source, int target) { affinity_.copyClass(source, target); }
    void setExperiencePercent(int);
    QJsonObject json() const {
        QJsonObject out{{"version", 8},
                        {"fatigueTierHud", fatigueTierHud_},
                        {"battleBgm", battleBgm_.json()},
                        {"bugfixes", bugfixes_.json()},
                        {"leaderAffinity", affinity_.json()},
                        {"gameRules", rules_.json()},
                        {"experienceScalePercent", percent_},
                        {"chaosFrameCounter", chaos_.enabled()},
                        {"characterCardLuck", luck_.enabled()},
                        {"squadMenuAlignment", alignment_.enabled()},
                        {"highAttackStreamSplit", highAttack_.enabled()}};
        if (!situationBgm_.isDefault())
            out["situationBgm"] = situationBgm_.json();
        if (hardwareTargetExplicit_)
            out["hardwareTarget"] = hardwareTarget_ == HardwareTarget::ExpansionPak8MiB ? "8mb" : "4mb";
        return out;
    }
    void apply(const QJsonObject &);
    QByteArray assemblyDefinitions(int part) const;
    void validateCompiled(int part, const QByteArray &) const;
    // Run after every exporter, including late hooks. A previously recognized
    // setting becoming unreadable is a failure, even if it defaults to the same value.
    void validateExport(const ToolSettings &actual) const;

  private:
    int percent_ = 100, original_ = 100;
    QString unavailable_;
    ChaosCounter chaos_;
    DisplayTool luck_, alignment_;
    HighAttack highAttack_;
    GameRules rules_;
    LeaderAffinity affinity_;
    BugfixPack bugfixes_;
    bool shiftableToolsAvailable_ = false;
    bool fatigueTierHud_ = false, loadedFatigueTierHud_ = false;
    BattleBgmSettings battleBgm_, loadedBattleBgm_;
    SituationBgmSettings situationBgm_, loadedSituationBgm_;
    HardwareTarget hardwareTarget_ = HardwareTarget::Stock4MiB;
    HardwareTarget loadedHardwareTarget_ = HardwareTarget::Stock4MiB;
    bool hardwareTargetExplicit_ = false;
};
} // namespace lordly
