#include "engine/tool_settings.h"
#include "engine/animation_override_image.h"
#include "engine/capacity_placement.h"
#include "engine/shiftable_manifest.h"
#include "engine/user_extension.h"
#include <QFile>
#include <QJsonDocument>
#include <bit>
#include <cmath>
namespace lordly {
namespace {
quint32 scaleBits(int percent) {
    return std::bit_cast<quint32>(float(double(percent) / 100.));
}
QByteArray canonical(QByteArray bytes, int part) {
    if (!part) {
        put16(bytes, 2, 0x3f80);
        put16(bytes, 6, 0);
    }
    return bytes;
}
bool matches(const QByteArray &bytes, const QJsonObject &site, const char *hash) {
    return bytes.size() == site["size"].toInt() &&
           sha256(bytes) == site[hash].toString().toLatin1();
}
int readTrackId(const QJsonObject &o, const QString &key, int fallback) {
    if (!o.contains(key))
        return fallback;
    const auto v = o.value(key);
    const double n = v.toDouble(-1);
    if (!v.isDouble() || !std::isfinite(n) || n != std::floor(n) || n < 0 || n > 127)
        throw Error("Music track ID must be between 0 and 127");
    return int(n);
}
} // namespace
QJsonObject BattleBgmSettings::json() const {
    return {{"normal", normal},
            {"legion", legion},
            {"bossFallback", bossFallback},
            {"bossGroupA", bossGroupA},
            {"bossGroupB", bossGroupB},
            {"finalBoss", finalBoss}};
}
BattleBgmSettings BattleBgmSettings::fromJson(const QJsonObject &o) {
    static const QSet<QString> allowed{"normal", "legion", "bossFallback",
                                       "bossGroupA", "bossGroupB", "finalBoss"};
    for (auto it = o.begin(); it != o.end(); ++it)
        if (!allowed.contains(it.key()))
            throw Error("Unknown battle music field: " + it.key());
    BattleBgmSettings out;
    out.normal = readTrackId(o, "normal", defaultNormal);
    out.legion = readTrackId(o, "legion", defaultLegion);
    out.bossFallback = readTrackId(o, "bossFallback", defaultBossFallback);
    out.bossGroupA = readTrackId(o, "bossGroupA", defaultBossGroupA);
    out.bossGroupB = readTrackId(o, "bossGroupB", defaultBossGroupB);
    out.finalBoss = readTrackId(o, "finalBoss", defaultFinalBoss);
    return out;
}
QJsonObject SituationBgmSettings::json() const {
    return {{"introLogo", introLogo},
            {"titleScreen", titleScreen},
            {"prologue", prologue},
            {"newGameMenu", newGameMenu},
            {"saveLoadMenu", saveLoadMenu},
            {"worldMap", worldMap},
            {"organizeAndReport", organizeAndReport},
            {"shopAndChurch", shopAndChurch},
            {"classDemo", classDemo},
            {"chapterCard", chapterCard},
            {"stageVictory", stageVictory},
            {"stageDefeat", stageDefeat},
            {"battleVictory", battleVictory},
            {"battleDefeat", battleDefeat}};
}
SituationBgmSettings SituationBgmSettings::fromJson(const QJsonObject &o) {
    static const QSet<QString> allowed{
        "introLogo",       "titleScreen",  "prologue",         "newGameMenu",
        "saveLoadMenu",    "worldMap",     "organizeAndReport", "shopAndChurch",
        "classDemo",       "chapterCard",  "stageVictory",     "stageDefeat",
        "battleVictory",   "battleDefeat"};
    for (auto it = o.begin(); it != o.end(); ++it)
        if (!allowed.contains(it.key()))
            throw Error("Unknown situation music field: " + it.key());
    SituationBgmSettings out;
    out.introLogo = readTrackId(o, "introLogo", defaultIntroLogo);
    out.titleScreen = readTrackId(o, "titleScreen", defaultTitleScreen);
    out.prologue = readTrackId(o, "prologue", defaultPrologue);
    out.newGameMenu = readTrackId(o, "newGameMenu", defaultNewGameMenu);
    out.saveLoadMenu = readTrackId(o, "saveLoadMenu", defaultSaveLoadMenu);
    out.worldMap = readTrackId(o, "worldMap", defaultWorldMap);
    out.organizeAndReport = readTrackId(o, "organizeAndReport", defaultOrganizeAndReport);
    out.shopAndChurch = readTrackId(o, "shopAndChurch", defaultShopAndChurch);
    out.classDemo = readTrackId(o, "classDemo", defaultClassDemo);
    out.chapterCard = readTrackId(o, "chapterCard", defaultChapterCard);
    out.stageVictory = readTrackId(o, "stageVictory", defaultStageVictory);
    out.stageDefeat = readTrackId(o, "stageDefeat", defaultStageDefeat);
    out.battleVictory = readTrackId(o, "battleVictory", defaultBattleVictory);
    out.battleDefeat = readTrackId(o, "battleDefeat", defaultBattleDefeat);
    return out;
}
QJsonArray ToolSettings::experienceSites() {
    QFile file(":/game/tools/experience.json");
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing experience source catalog");
    const auto sites = QJsonDocument::fromJson(file.readAll()).object()["sites"].toArray();
    if (sites.size() != 3)
        throw Error("Invalid experience source catalog");
    return sites;
}
QByteArray ToolSettings::compiledExperienceSha256() {
    return QByteArrayLiteral("773b5588eaccd6dd54a11681d45a853e5911d8dee7ea51ec22b9ec82b57a2e07");
}
QByteArray ToolSettings::wrapCompiledExperience(const QByteArray &compiledCode, int percent,
                                                int trainingBonus) {
    if (compiledCode.isEmpty() || compiledCode.size() > experienceFooterOffset)
        throw Error("Compiled experience C exceeds its original code owner");
    if (percent < 0 || percent > 300 || trainingBonus < 0 || trainingBonus > 100)
        throw Error("Experience settings are outside supported ranges");
    QByteArray out(experienceOwnerSize, 0);
    out.replace(0, compiledCode.size(), compiledCode);
    out.replace(experienceFooterOffset, 4, "LCXP");
    put32(out, experienceFooterOffset + 4, scaleBits(percent));
    put16(out, experienceFooterOffset + 8, quint16(percent));
    put8(out, experienceFooterOffset + 10, quint8(trainingBonus));
    put8(out, experienceFooterOffset + 11, 0);
    return out;
}
std::optional<QPair<int, int>> ToolSettings::readCompiledExperience(const Rom &rom) {
    if (rom.revision() || rom.bytes().size() < experienceOwnerOffset + experienceOwnerSize)
        return {};
    const auto owner = rom.bytes().mid(experienceOwnerOffset, experienceOwnerSize);
    if (owner.mid(experienceFooterOffset, 4) != "LCXP")
        return {};
    if (sha256(owner.first(experienceFooterOffset)) != compiledExperienceSha256())
        throw Error("Experience code is unrecognized; its existing bytes will be preserved");
    const int percent = u16(owner, experienceFooterOffset + 8);
    const int bonus = u8(owner, experienceFooterOffset + 10);
    if (percent > 300 || bonus > 100 || u8(owner, experienceFooterOffset + 11) != 0 ||
        u32(owner, experienceFooterOffset + 4) != scaleBits(percent))
        throw Error("Experience settings are outside the supported range");
    return QPair<int, int>{percent, bonus};
}
ToolSettings ToolSettings::load(const Rom &rom) {
    ToolSettings result;
    result.chaos_ = ChaosCounter::load(rom);
    result.luck_ = DisplayTool::load(rom, ToolLabel::Luck);
    result.alignment_ = DisplayTool::load(rom, ToolLabel::Alignment);
    result.highAttack_ = HighAttack::load(rom);
    result.rules_ = GameRules::load(rom);
    result.affinity_ = LeaderAffinity::load(rom);
    result.bugfixes_ = BugfixPack::load(rom);
    result.shiftableToolsAvailable_ = (rom.revision() == 0);
    bool manifestHasHardwareTarget = false;
    if (rom.revision() == 0) {
        if (const auto manifest = ShiftableManifest::read(rom)) {
            if (manifest->fatigueTierHud.has_value())
                result.fatigueTierHud_ = result.loadedFatigueTierHud_ = *manifest->fatigueTierHud;
            if (!manifest->battleBgm.isEmpty())
                result.battleBgm_ = result.loadedBattleBgm_ = BattleBgmSettings::fromJson(manifest->battleBgm);
            if (!manifest->situationBgm.isEmpty())
                result.situationBgm_ = result.loadedSituationBgm_ =
                    SituationBgmSettings::fromJson(manifest->situationBgm);
            if (manifest->hardwareTarget.has_value()) {
                result.hardwareTarget_ = result.loadedHardwareTarget_ =
                    (*manifest->hardwareTarget == "8mb") ? HardwareTarget::ExpansionPak8MiB
                                                         : HardwareTarget::Stock4MiB;
                result.hardwareTargetExplicit_ = true;
                manifestHasHardwareTarget = true;
            }
        }
        if (!manifestHasHardwareTarget) {
            bool has8mbFeature = result.chaos_.enabled() || result.luck_.enabled() ||
                                 result.alignment_.enabled() || result.rules_.value("reserveXp") > 0 ||
                                 result.highAttack_.isLegacyV23() ||
                                 CapacityPlacement::read(rom).has_value() ||
                                 UserExtensionPlacement::read(rom).has_value();
            if (!has8mbFeature) {
                try {
                    const auto img = AnimationOverrideImage::inspect(rom);
                    if (img.recognized() && img.version() > 0 && !img.rows().isEmpty())
                        has8mbFeature = true;
                } catch (const Error &) {
                }
            }
            if (has8mbFeature)
                result.hardwareTarget_ = result.loadedHardwareTarget_ = HardwareTarget::ExpansionPak8MiB;
        }
    }
    try {
        rom.requireSupported();
        if (rom.revision())
            throw Error("Experience editing currently requires US revision zero");
        if (const auto manifest = ShiftableManifest::read(rom)) {
            if (manifest->experiencePercent.has_value()) {
                result.percent_ = result.original_ = *manifest->experiencePercent;
                return result;
            }
            if (manifest->shiftedScopes.contains("slab:resource-loader-00213b10")) {
                result.percent_ = result.original_ = 100;
                return result;
            }
        }
        if (const auto modern = readCompiledExperience(rom)) {
            result.percent_ = result.original_ = modern->first;
        } else {
            const auto sites = experienceSites();
            bool retail = true, patched = true;
            for (int i = 0; i < sites.size(); ++i) {
                const auto site = sites[i].toObject();
                const auto bytes = rom.bytes().mid(site["rom"].toInt(), site["size"].toInt());
                retail &= matches(bytes, site, "retailSha256");
                patched &= matches(canonical(bytes, i), site, "patchedSha256");
            }
            if (!retail) {
                if (!patched)
                    throw Error(
                        "Experience code is unrecognized; its existing bytes will be preserved");
                const auto at = sites[0].toObject()["rom"].toInt();
                const auto bits = quint32(u16(rom.bytes(), at + 2)) << 16 | u16(rom.bytes(), at + 6);
                const auto value = std::bit_cast<float>(bits);
                if (!std::isfinite(value) || value < 0 || value > 3)
                    throw Error("Experience multiplier is outside the supported range");
                const int percent = int(std::round(double(value) * 100));
                if (scaleBits(percent) != bits)
                    throw Error("Experience multiplier does not use an integer percentage");
                result.percent_ = result.original_ = percent;
            }
        }
    } catch (const Error &e) {
        result.unavailable_ = QString::fromUtf8(e.what());
    }
    return result;
}
void ToolSettings::setExperiencePercent(int value) {
    if (!available())
        throw Error(unavailable_);
    if (value < 0 || value > 300)
        throw Error("Experience scale must be between 0% and 300%");
    percent_ = value;
}
void ToolSettings::validateExport(const ToolSettings &actual) const {
    auto require = [](bool valid, const QString &name) {
        if (!valid) throw Error("Export changed or invalidated " + name + "; no ROM was saved");
    };
    if (available())
        require(actual.available() && actual.percent_ == percent_, "experience settings");
    auto toggle = [&](const auto &expected, const auto &found, const QString &name) {
        if (expected.available())
            require(found.available() && found.enabled() == expected.enabled(), name);
    };
    toggle(chaos_, actual.chaos_, "the Chaos Frame counter");
    toggle(highAttack_, actual.highAttack_, "High Attack");
    for (auto kind : {ToolLabel::Luck, ToolLabel::Alignment}) {
        const auto &expected = displayTool(kind), &found = actual.displayTool(kind);
        toggle(expected, found, kind == ToolLabel::Luck ? "the Luck display" : "the Alignment display");
    }
    for (const auto &rule : GameRules::definitions())
        if (rules_.unavailable(rule.group).isEmpty())
            require(actual.rules_.unavailable(rule.group).isEmpty() &&
                    actual.rules_.value(rule.key) == rules_.value(rule.key), rule.label);
    if (affinity_.unavailable().isEmpty())
        require(actual.affinity_.unavailable().isEmpty() && actual.affinity_.json() == affinity_.json(),
                "leader affinity");
    if (bugfixes_.available())
        require(actual.bugfixes_.available() && actual.bugfixes_.enabled() == bugfixes_.enabled(),
                "vanilla bugfixes");
    if (shiftableToolsAvailable_) {
        require(actual.shiftableToolsAvailable_ && actual.fatigueTierHud_ == fatigueTierHud_,
                "the fatigue tier indicator");
        require(actual.shiftableToolsAvailable_ && actual.battleBgm_ == battleBgm_,
                "battle music assignments");
        require(actual.shiftableToolsAvailable_ && actual.situationBgm_ == situationBgm_,
                "global situation music assignments");
    }
}
void ToolSettings::apply(const QJsonObject &input) {
    auto object = input;
    const bool hasHardwareTarget = object.contains("hardwareTarget");
    HardwareTarget hwTargetVal = hardwareTarget_;
    if (hasHardwareTarget) {
        const auto s = object.take("hardwareTarget").toString();
        if (s == "4mb")
            hwTargetVal = HardwareTarget::Stock4MiB;
        else if (s == "8mb")
            hwTargetVal = HardwareTarget::ExpansionPak8MiB;
        else
            throw Error("Invalid hardware target setting; expected \"4mb\" or \"8mb\"");
    }
    const bool hasSituationBgm = object.contains("situationBgm");
    if (hasSituationBgm && !object["situationBgm"].isObject())
        throw Error("Invalid global situation music settings");
    const auto situationBgmObj = hasSituationBgm ? object.take("situationBgm").toObject() : QJsonObject{};
    const bool hasFatigueHud = object.contains("fatigueTierHud");
    const bool hasBattleBgm = object.contains("battleBgm");
    if ((object["version"] == 8 && (!hasFatigueHud || !hasBattleBgm)) ||
        (hasFatigueHud && !object["fatigueTierHud"].isBool()) ||
        (hasBattleBgm && !object["battleBgm"].isObject()))
        throw Error("Invalid display or battle music settings");
    const bool fatigueHudVal = hasFatigueHud ? object.take("fatigueTierHud").toBool() : fatigueTierHud_;
    const auto battleBgmObj = hasBattleBgm ? object.take("battleBgm").toObject() : QJsonObject{};
    if (object["version"] == 8) object["version"] = 7;
    const bool hasBugfixes = object.contains("bugfixes");
    if ((object["version"] == 7 && !hasBugfixes) ||
        (hasBugfixes && !object["bugfixes"].isArray()))
        throw Error("Invalid bugfix settings");
    const auto bugfixes = object.take("bugfixes").toArray();
    if (object["version"] == 7) object["version"] = 6;
    const bool hasAffinity = object.contains("leaderAffinity");
    if ((object["version"] == 6 && !hasAffinity) ||
        (hasAffinity && !object["leaderAffinity"].isObject()))
        throw Error("Invalid leader-affinity settings");
    const auto affinity = object.take("leaderAffinity").toObject();
    if (object["version"] == 6) object["version"] = 5;
    const bool hasRules = object.contains("gameRules");
    if ((object["version"] == 5 && !hasRules) ||
        (hasRules && !object["gameRules"].isObject()))
        throw Error("Invalid game rules settings");
    const auto rules = object.take("gameRules").toObject();
    if (object["version"] == 5) object["version"] = 4;
    const auto value = object["experienceScalePercent"];
    const auto number = value.toDouble(-1);
    const bool old = object["version"] == 1 && object.size() == 2;
    const bool counter =
        object["version"] == 2 && object.size() == 3 && object["chaosFrameCounter"].isBool();
    const bool current =
        object["version"] == 4 && object.size() == 6 && object["highAttackStreamSplit"].isBool();
    const bool displays = ((object["version"] == 3 && object.size() == 5) || current) &&
                          object["chaosFrameCounter"].isBool() &&
                          object["characterCardLuck"].isBool() &&
                          object["squadMenuAlignment"].isBool();
    if ((!old && !counter && !displays) || !value.isDouble() || !std::isfinite(number) ||
        number != std::floor(number) || number < 0 || number > 300)
        throw Error("Invalid Tools project settings");
    auto candidate = *this;
    if (hasHardwareTarget) {
        candidate.hardwareTarget_ = hwTargetVal;
        candidate.hardwareTargetExplicit_ = true;
    }
    if (hasFatigueHud) {
        if (fatigueHudVal != candidate.fatigueTierHud_ && !candidate.shiftableToolsAvailable_)
            throw Error("Fatigue tier indicator requires US revision zero");
        candidate.fatigueTierHud_ = fatigueHudVal;
    }
    if (hasBattleBgm) {
        const auto parsedBgm = BattleBgmSettings::fromJson(battleBgmObj);
        if (parsedBgm != candidate.battleBgm_ && !candidate.shiftableToolsAvailable_)
            throw Error("Battle music customization requires US revision zero");
        candidate.battleBgm_ = parsedBgm;
    }
    if (hasSituationBgm) {
        const auto parsedSit = SituationBgmSettings::fromJson(situationBgmObj);
        if (parsedSit != candidate.situationBgm_ && !candidate.shiftableToolsAvailable_)
            throw Error("Global music customization requires US revision zero");
        candidate.situationBgm_ = parsedSit;
    } else if (hasBattleBgm) {
        candidate.situationBgm_ = SituationBgmSettings{};
    }
    if (hasBugfixes) candidate.bugfixes_.apply(bugfixes);
    if (hasAffinity) candidate.affinity_.apply(affinity);
    if (hasRules) candidate.rules_.apply(rules);
    if (candidate.percent_ != int(number))
        candidate.setExperiencePercent(int(number));
    if ((counter || displays) && object["chaosFrameCounter"].toBool() != candidate.chaos_.enabled())
        candidate.chaos_.setEnabled(object["chaosFrameCounter"].toBool());
    if (displays && object["characterCardLuck"].toBool() != candidate.luck_.enabled())
        candidate.luck_.setEnabled(object["characterCardLuck"].toBool());
    if (displays && object["squadMenuAlignment"].toBool() != candidate.alignment_.enabled())
        candidate.alignment_.setEnabled(object["squadMenuAlignment"].toBool());
    if (current && object["highAttackStreamSplit"].toBool() != candidate.highAttack_.enabled())
        candidate.highAttack_.setEnabled(object["highAttackStreamSplit"].toBool());
    *this = candidate;
}
QByteArray ToolSettings::assemblyDefinitions(int part) const {
    if (!available() || part < 0 || part > 2)
        throw Error("Unavailable experience source region");
    const auto bits = scaleBits(percent_);
    return QString(".set XP_SETUP,%1\n.set XP_MINIMUM,%2\n.set XP_RETAIL,%3\n.set XP_HI,%4\n.set "
                   "XP_LO,%5\n")
        .arg(part == 0 ? 1 : 0)
        .arg(part == 1 ? 1 : 0)
        .arg(percent_ == 100 ? 1 : 0)
        .arg(bits >> 16)
        .arg(bits & 65535)
        .toLatin1();
}
void ToolSettings::validateCompiled(int part, const QByteArray &bytes) const {
    const auto sites = experienceSites();
    if (part < 0 || part >= sites.size())
        throw Error("Unknown experience source region");
    const auto site = sites[part].toObject();
    if (!matches(percent_ == 100 ? bytes : canonical(bytes, part), site,
                 percent_ == 100 ? "retailSha256" : "patchedSha256"))
        throw Error("Compiled experience code differs outside its authored parameter");
    if (!part && percent_ != 100 &&
        ((quint32(u16(bytes, 2)) << 16) | u16(bytes, 6)) != scaleBits(percent_))
        throw Error("Compiled experience multiplier differs from the selected value");
}
} // namespace lordly
