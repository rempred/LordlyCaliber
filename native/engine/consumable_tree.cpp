#include "engine/consumable_tree.h"
#include "engine/consumable_effects.h"
#include <QJsonDocument>
#include <algorithm>
#include <functional>

namespace lordly {
namespace {

const QStringList &effectIds() {
    static const QStringList ids{
        // 1..14 (existing opcodes, order preserved for 100% compatibility)
        "heal", "fatigue", "cure", "revive", "level", "maxHp",
        "strength", "vitality", "intelligence", "mentality", "agility", "dexterity",
        "alignment", "luck",
        // 15..32 (18 new 4 MiB-safe effects)
        "fullRestore", "drainHp", "addFatigue", "grantXp", "levelDown",
        "setElement", "changeClass", "allStats", "setAlignment", "setLuck",
        "changeGoth", "changeChaos", "setStoryFlag", "grantItem",
        "recruitSoldiers", "refillSoldiers", "changeUnity", "changeTime",
    };
    return ids;
}

const QStringList &conditionIds() {
    static const QStringList ids{
        // 0..13 (existing predicates, order preserved for 100% compatibility)
        "retail", "alive", "dead", "injured", "petrified", "ordinary", "soldier",
        "hpPercent", "class", "fatigue", "alignment", "luck", "army", "map",
        // 14..22 (9 new IF conditions)
        "randomChance", "level", "element", "gender", "leader", "undead",
        "storyFlag", "chaosFrame", "isNight",
    };
    return ids;
}

int integer(const QJsonObject &o, const QString &key, int low, int high, int fallback = 0) {
    const auto v = o.value(key);
    if (v.isUndefined())
        return fallback;
    if (!v.isDouble() || v.toDouble() != v.toInt() || v.toInt() < low || v.toInt() > high)
        throw Error("Invalid consumable tree value: " + key);
    return v.toInt();
}

bool supportsPercentType(const QString &type) {
    return type == "heal" || type == "revive" || type == "drainHp";
}

bool isNoAmountType(const QString &type) {
    return type == "cure" || type == "fullRestore" || type == "refillSoldiers";
}

bool isChoiceEffectType(const QString &type) {
    return type == "setElement" || type == "changeClass" || type == "setStoryFlag" ||
           type == "grantItem";
}

bool isFixedSingleEffectType(const QString &type) {
    return isChoiceEffectType(type) || type == "changeTime";
}

bool isSoldierSupported(const QString &type) {
    return type == "heal" || type == "cure" || type == "fullRestore" || type == "drainHp" ||
           type == "changeGoth" || type == "changeChaos" || type == "setStoryFlag" ||
           type == "grantItem" || type == "recruitSoldiers" || type == "refillSoldiers" ||
           type == "changeUnity" || type == "changeTime";
}

QString formatRange(int lo, int hi, const QString &suffix = {}) {
    QString s = QString::number(lo);
    if (hi != lo)
        s += " to " + QString::number(hi);
    return s + suffix;
}

bool evalRetailPreview(int item, bool mapContext, const ConsumablePreviewTarget &t) {
    if (item <= 3)
        return t.hp > 0 && t.hp < t.limitHp && (!mapContext || !t.petrified);
    if (item == 6)
        return t.hp > 0 && t.petrified;
    if (item == 7)
        return !t.soldier && t.hp == 0;
    if (t.soldier)
        return mapContext && (item == 4 || item == 5);
    if (item == 9)
        return t.level < 99;
    if (item >= 10 && item <= 16)
        return true;
    if (item == 17)
        return t.alignment < 100;
    if (item == 18)
        return t.alignment > 0;
    return true;
}

bool evalCondPreview(const QJsonObject &c, bool mapContext, const ConsumablePreviewTarget &t) {
    const QString type = c["type"].toString();
    const int v = c["value"].toInt(1);
    bool res = false;
    if (type == "retail") res = evalRetailPreview(v, mapContext, t);
    else if (type == "alive") res = t.hp > 0;
    else if (type == "dead") res = t.hp == 0;
    else if (type == "injured") res = t.hp < t.limitHp;
    else if (type == "petrified") res = t.petrified;
    else if (type == "ordinary") res = !t.soldier;
    else if (type == "soldier") res = t.soldier;
    else if (type == "hpPercent") res = t.hp * 100 < t.maxHp * v;
    else if (type == "class") res = !t.soldier && t.classId == v;
    else if (type == "fatigue") res = !t.soldier && t.fatigue >= v;
    else if (type == "alignment") res = !t.soldier && t.alignment >= v;
    else if (type == "luck") res = !t.soldier && t.luck >= v;
    else if (type == "army") res = !mapContext;
    else if (type == "map") res = mapContext;
    else if (type == "randomChance") res = v > 0;
    else if (type == "level") res = !t.soldier && t.level >= v;
    else if (type == "element") res = !t.soldier && t.element == v;
    else if (type == "gender") res = !t.soldier && ((v != 0) == t.female);
    else if (type == "leader") res = !t.soldier && t.leader;
    else if (type == "undead") res = !t.soldier && t.undead;
    else if (type == "storyFlag") res = false;
    else if (type == "chaosFrame") res = t.chaosFrame >= v;
    else if (type == "isNight") res = t.isNight;
    return c["not"].toBool() ? !res : res;
}

bool possiblePreview(const QJsonObject &n, const ConsumablePreviewTarget &t) {
    const QString type = n["type"].toString();
    const int lo = n["minimum"].toInt(1);
    const int hi = n["maximum"].toInt(lo);
    if (t.soldier && !isSoldierSupported(type))
        return false;
    if (type == "heal")
        return t.hp > 0 && ((hi > 0 && t.hp < t.limitHp) || (lo < 0 && t.hp > 1));
    if (type == "cure")
        return t.petrified;
    if (type == "fullRestore")
        return t.hp > 0 && (t.hp < t.limitHp || t.petrified || (!t.soldier && t.fatigue > 0));
    if (type == "drainHp")
        return t.hp > 1 && hi > 0;
    if (type == "refillSoldiers")
        return t.soldier && t.hp > 0 && t.hp < t.maxHp;
    if (type == "changeGoth" || type == "changeChaos" || type == "setStoryFlag" ||
        type == "grantItem" || type == "recruitSoldiers" || type == "changeUnity" ||
        type == "changeTime")
        return true;
    if (t.soldier)
        return false;
    if (type == "fatigue")
        return (hi > 0 && t.fatigue > 0) || (lo < 0 && t.fatigue < 100);
    if (type == "addFatigue")
        return t.fatigue < 100 && hi > 0;
    if (type == "revive")
        return t.hp == 0;
    if (type == "level" || type == "grantXp")
        return t.level < 99 && hi > 0;
    if (type == "levelDown")
        return t.level > 1 && hi > 0;
    if (type == "setElement")
        return t.element != lo;
    if (type == "changeClass")
        return t.classId != lo;
    if (type == "setAlignment")
        return t.alignment != lo;
    if (type == "setLuck")
        return t.luck != lo;
    return lo != 0 || hi != 0;
}

} // namespace

bool ConsumableTree::supported(int item) {
    return (item >= 1 && item <= 19 && item != 8) || (item >= 45 && item <= 254);
}

QString ConsumableTree::targetSummary(int mode, int flags) {
    if (mode != 1 && mode != 2)
        return QString("Nonstandard target mode %1. Army %2. Battlefield selection and application may differ.")
            .arg(mode)
            .arg((flags & 1) ? "uses the squad" : "use disabled");
    const QString target = mode == 1 ? "Selected member" : "Squad members";
    return (flags & 1) ? target : "Battlefield map only · " + target;
}

QStringList ConsumableTree::elementNames() {
    return {"Physical", "Wind", "Flame", "Earth", "Water", "Virtue", "Bane"};
}

QStringList ConsumableTree::genderNames() {
    return {"Male", "Female"};
}

QVector<ConsumableEffectMeta> ConsumableTree::effectCatalog() {
    return {
        // Recovery & Healing
        {"heal", "Restore HP", "Recovery & Healing",
         "Heals a living target up to its HP limit (negative values act as an HP drawback down to 1 HP).", true, true, false, false},
        {"fullRestore", "Full Restore (HP, Fatigue, Petrify)", "Recovery & Healing",
         "Restores a living target to full HP, resets Fatigue to 0, and cures Petrification in one step.", false, false, false, true},
        {"fatigue", "Reduce fatigue", "Recovery & Healing",
         "Lowers Fatigue (clamped 0 to 100). Negative values add Fatigue as a drawback.", false, true, false, false},
        {"addFatigue", "Add fatigue (drawback)", "Recovery & Healing",
         "Increases Fatigue by the given amount (clamped at 100). Ideal for cursed or high-power elixirs.", false, true, false, false},
        {"drainHp", "Drain HP (drawback)", "Recovery & Healing",
         "Reduces a living target's HP down to a minimum of 1 HP (never kills the target).", true, true, false, false},
        {"cure", "Remove petrification", "Recovery & Healing",
         "Clears Petrification status from characters or Soldier groups.", false, false, false, true},
        {"revive", "Revive and remove petrification", "Recovery & Healing",
         "Revives a fallen (0 HP) character and clears Petrification.", true, true, false, false},
        // Growth & Class
        {"grantXp", "Grant Experience (XP)", "Growth & Class",
         "Adds XP directly to the character's bar and triggers native class level-ups at every 100 XP.", false, true, false, false},
        {"level", "Level up", "Growth & Class",
         "Raises level using the character's current class growth table, up to level 99.", false, true, false, false},
        {"levelDown", "Level down", "Growth & Class",
         "Lowers level down to 1 and subtracts the current class's per-level growth (clamped >= 1).", false, true, false, false},
        {"changeClass", "Change character class", "Growth & Class",
         "Safely changes the character's active class and updates default equipment stock (preserves unique portraits).", false, false, true, false},
        {"setElement", "Change element", "Growth & Class",
         "Changes the character's elemental affinity (Physical, Wind, Flame, Earth, Water, Virtue, Bane).", false, false, true, false},
        // Permanent Stats
        {"allStats", "Change all 6 core stats", "Permanent Stats",
         "Raises or lowers STR, VIT, INT, MEN, AGI, and DEX together (clamped 0 to 999).", false, true, false, false},
        {"maxHp", "Change maximum HP", "Permanent Stats",
         "Permanently raises or lowers maximum HP (clamped 1 to 999).", false, true, false, false},
        {"strength", "Change strength", "Permanent Stats", "Permanently modifies STR (0 to 999).", false, true, false, false},
        {"vitality", "Change vitality", "Permanent Stats", "Permanently modifies VIT (0 to 999).", false, true, false, false},
        {"intelligence", "Change intelligence", "Permanent Stats", "Permanently modifies INT (0 to 999).", false, true, false, false},
        {"mentality", "Change mentality", "Permanent Stats", "Permanently modifies MEN (0 to 999).", false, true, false, false},
        {"agility", "Change agility", "Permanent Stats", "Permanently modifies AGI (0 to 999).", false, true, false, false},
        {"dexterity", "Change dexterity", "Permanent Stats", "Permanently modifies DEX (0 to 999).", false, true, false, false},
        // Alignment & Luck
        {"alignment", "Change alignment", "Alignment & Luck", "Adds or subtracts Alignment (clamped 0 to 100).", false, true, false, false},
        {"setAlignment", "Set alignment to exact value", "Alignment & Luck", "Sets Alignment directly to 0..100.", false, false, false, false},
        {"luck", "Change luck", "Alignment & Luck", "Adds or subtracts Luck (clamped 0 to 100).", false, true, false, false},
        {"setLuck", "Set luck to exact value", "Alignment & Luck", "Sets Luck directly to 0..100.", false, false, false, false},
        // Campaign & Inventory
        {"changeGoth", "Give / take War Funds (Goth)", "Campaign & Inventory",
         "Adds or subtracts Goth in the player wallet (clamped 0 to 9,999,999).", false, true, false, false},
        {"changeChaos", "Change Chaos Frame", "Campaign & Inventory",
         "Raises or lowers the campaign Chaos Frame (clamped 0 to 100).", false, true, false, false},
        {"setStoryFlag", "Set / clear story flag", "Campaign & Inventory",
         "Sets ON or clears OFF a retail (0 to 255) or custom (256 to 767) story flag.", false, false, true, false},
        {"grantItem", "Grant consumable item", "Campaign & Inventory",
         "Adds copies of another consumable item (1 to 254) into the player's inventory.", false, false, true, false},
        // Army & Squad
        {"recruitSoldiers", "Recruit / dismiss reserve Soldiers", "Army & Squad",
         "Adds or removes Soldiers in the Soldier reserve pool (capped at 200).", false, true, false, false},
        {"refillSoldiers", "Refill Soldier group to 3/3", "Army & Squad",
         "Restores a living Soldier group back to full 3/3 headcount and full HP.", false, false, false, true},
        {"changeUnity", "Change squad Unity", "Army & Squad",
         "Raises or lowers the target squad's Unity (0 to 100) in both Army Management and Stage Map.", false, true, false, false},
        {"changeTime", "Set / advance stage clock time", "Army & Squad",
         "Sets the mission clock to a specific hour (0 to 23) or advances it by 1 to 23 hours.", false, false, false, false},
    };
}

QVector<ConsumableConditionMeta> ConsumableTree::conditionCatalog() {
    return {
        // Target State
        {"alive", "Target is alive", "Target State", "True when current HP > 0.", false, false, 0, 0},
        {"dead", "Target is dead", "Target State", "True when current HP == 0.", false, false, 0, 0},
        {"injured", "HP is below its limit", "Target State", "True when HP < max HP (or surviving Soldier limit).", false, false, 0, 0},
        {"hpPercent", "HP percentage is below", "Target State", "True when HP% is strictly below the threshold.", true, false, 1, 100},
        {"petrified", "Target is petrified", "Target State", "True when Petrification status bit is set.", false, false, 0, 0},
        {"fatigue", "Fatigue is at least", "Target State", "True when character Fatigue >= threshold (0 to 100).", true, false, 0, 100},
        // Target Identity & Stats
        {"ordinary", "Target is a character", "Target Identity & Stats", "True for characters (slots 1 to 99); false for Soldier groups.", false, false, 0, 0},
        {"soldier", "Target is a Soldier group", "Target Identity & Stats", "True for Soldier groups (slots 100+).", false, false, 0, 0},
        {"class", "Current class is", "Target Identity & Stats", "Matches the character's current (secondary) class ID.", true, true, 1, 255},
        {"level", "Level is at least", "Target Identity & Stats", "True when character Level >= threshold (1 to 99).", true, false, 1, 99},
        {"element", "Element is", "Target Identity & Stats", "Matches the character's element (Physical..Bane).", true, true, 0, 6},
        {"gender", "Body type is", "Target Identity & Stats", "Matches Male (0) or Female (1) body type.", true, true, 0, 1},
        {"leader", "Target is a squad leader", "Target Identity & Stats", "True when the character leads a squad.", false, false, 0, 0},
        {"undead", "Target is Undead", "Target Identity & Stats", "True for Zombie, Skeleton, or Ghost classes.", false, false, 0, 0},
        {"alignment", "Alignment is at least", "Target Identity & Stats", "True when character Alignment >= threshold.", true, false, 0, 100},
        {"luck", "Luck is at least", "Target Identity & Stats", "True when character Luck >= threshold.", true, false, 0, 100},
        // Campaign & World
        {"storyFlag", "Story flag is ON", "Campaign & World", "True when the chosen retail (0 to 255) or custom (256 to 767) flag is ON.", true, true, 0, 767},
        {"chaosFrame", "Chaos Frame is at least", "Campaign & World", "True when campaign Chaos Frame >= threshold (0 to 100).", true, false, 0, 100},
        {"isNight", "Time of day is Night", "Campaign & World", "True between 18:00 and 05:59 on the mission clock.", false, false, 0, 0},
        // Context & Chance
        {"randomChance", "Random chance (%)", "Context & Chance", "Rolls once on item use: THEN runs with this % probability, ELSE otherwise.", true, false, 1, 100},
        {"army", "Used in Army Management", "Context & Chance", "True only when used from the Army Management screen.", false, false, 0, 0},
        {"map", "Used on the battlefield map", "Context & Chance", "True only when used during a stage on the battlefield map.", false, false, 0, 0},
        {"retail", "Original item use conditions", "Context & Chance", "Reuses a retail consumable's built-in eligibility test.", true, true, 1, 19},
    };
}

QVector<ConsumableTemplateMeta> ConsumableTree::templates() {
    return {
        {"elixir-full", "Elixir of Full Restoration", "Recovery",
         "Restores full HP, clears Fatigue, and cures Petrification for any living target.",
         QJsonArray{QJsonObject{
             {"type", "if"},
             {"condition", QJsonObject{{"type", "alive"}, {"value", 1}, {"not", false}}},
             {"then", QJsonArray{QJsonObject{{"type", "fullRestore"}, {"minimum", 1}, {"maximum", 1}}}},
             {"else", QJsonArray{}}}}},
        {"phoenix-revive", "Phoenix Tear (Revive + Full Heal)", "Recovery",
         "If fallen, revives at 100% HP; if already alive, fully restores HP, Fatigue, and Petrification.",
         QJsonArray{QJsonObject{
             {"type", "if"},
             {"condition", QJsonObject{{"type", "dead"}, {"value", 1}, {"not", false}}},
             {"then", QJsonArray{QJsonObject{{"type", "revive"}, {"minimum", 100}, {"maximum", 100}, {"percent", true}}}},
             {"else", QJsonArray{QJsonObject{{"type", "fullRestore"}, {"minimum", 1}, {"maximum", 1}}}}}}},
        {"berserk-tonic", "Cursed Power Draught (+All Stats, Fatigue + HP Cost)", "Risk & Reward",
         "Grants +5 to all 6 core stats, at the cost of 35% HP and +25 Fatigue.",
         QJsonArray{QJsonObject{
             {"type", "if"},
             {"condition", QJsonObject{{"type", "ordinary"}, {"value", 1}, {"not", false}}},
             {"then", QJsonArray{
                 QJsonObject{{"type", "allStats"}, {"minimum", 5}, {"maximum", 5}},
                 QJsonObject{{"type", "drainHp"}, {"minimum", 35}, {"maximum", 35}, {"percent", true}},
                 QJsonObject{{"type", "addFatigue"}, {"minimum", 25}, {"maximum", 25}}}},
             {"else", QJsonArray{}}}}},
        {"xp-tome", "Tome of Experience (+50 XP)", "Growth & Class",
         "Grants 50 XP to a character below level 99, leveling them up if they cross 100 XP.",
         QJsonArray{QJsonObject{
             {"type", "if"},
             {"condition", QJsonObject{{"type", "ordinary"}, {"value", 1}, {"not", false}}},
             {"then", QJsonArray{QJsonObject{{"type", "grantXp"}, {"minimum", 50}, {"maximum", 50}}}},
             {"else", QJsonArray{}}}}},
        {"gamble-potion", "Gambler's Elixir (50% Full Restore / 50% Drain)", "Risk & Reward",
         "50% chance to fully restore the target; 50% chance to drain 25% HP and add 20 Fatigue.",
         QJsonArray{QJsonObject{
             {"type", "if"},
             {"condition", QJsonObject{{"type", "randomChance"}, {"value", 50}, {"not", false}}},
             {"then", QJsonArray{QJsonObject{{"type", "fullRestore"}, {"minimum", 1}, {"maximum", 1}}}},
             {"else", QJsonArray{
                 QJsonObject{{"type", "drainHp"}, {"minimum", 25}, {"maximum", 25}, {"percent", true}},
                 QJsonObject{{"type", "addFatigue"}, {"minimum", 20}, {"maximum", 20}}}}}}},
        {"reinforce-horn", "Horn of Reinforcements (Refill Soldiers + Recruit)", "Army & Squad",
         "On a Soldier group, refills it to 3/3; on a character, recruits 3 reserve Soldiers and boosts Unity by +5.",
         QJsonArray{QJsonObject{
             {"type", "if"},
             {"condition", QJsonObject{{"type", "soldier"}, {"value", 1}, {"not", false}}},
             {"then", QJsonArray{QJsonObject{{"type", "refillSoldiers"}, {"minimum", 1}, {"maximum", 1}}}},
             {"else", QJsonArray{
                 QJsonObject{{"type", "recruitSoldiers"}, {"minimum", 3}, {"maximum", 3}},
                 QJsonObject{{"type", "changeUnity"}, {"minimum", 5}, {"maximum", 5}}}}}}},
        {"sun-moon-stone", "Sundial Stone (Toggle Day / Night)", "Campaign & Map",
         "If it is Night, sets the stage clock to Morning (06:00); if it is Day, sets the clock to Night (18:00).",
         QJsonArray{QJsonObject{
             {"type", "if"},
             {"condition", QJsonObject{{"type", "isNight"}, {"value", 0}, {"not", false}}},
             {"then", QJsonArray{QJsonObject{{"type", "changeTime"}, {"minimum", 6}, {"maximum", 6}, {"advance", false}}}},
             {"else", QJsonArray{QJsonObject{{"type", "changeTime"}, {"minimum", 18}, {"maximum", 18}, {"advance", false}}}}}}},
        {"treasure-pouch", "War Chest (+2500 to 5000 Goth)", "Campaign & Map",
         "Adds a random 2,500 to 5,000 Goth directly to your War Funds.",
         QJsonArray{QJsonObject{{"type", "changeGoth"}, {"minimum", 2500}, {"maximum", 5000}}}},
    };
}

QMap<QString, QString> ConsumableTree::actions() {
    QMap<QString, QString> map;
    for (const auto &m : effectCatalog())
        map[m.type] = m.name;
    return map;
}

QMap<QString, QString> ConsumableTree::conditions() {
    QMap<QString, QString> map;
    for (const auto &m : conditionCatalog())
        map[m.type] = m.name;
    return map;
}

QJsonObject ConsumableTree::action(const QString &type) {
    if (type == "heal") return {{"type", type}, {"minimum", 100}, {"maximum", 100}};
    if (type == "fullRestore" || type == "cure" || type == "refillSoldiers")
        return {{"type", type}, {"minimum", 1}, {"maximum", 1}};
    if (type == "drainHp") return {{"type", type}, {"minimum", 50}, {"maximum", 50}};
    if (type == "addFatigue") return {{"type", type}, {"minimum", 20}, {"maximum", 20}};
    if (type == "grantXp") return {{"type", type}, {"minimum", 50}, {"maximum", 50}};
    if (type == "setElement") return {{"type", type}, {"minimum", 2}, {"maximum", 2}};
    if (type == "changeClass") return {{"type", type}, {"minimum", 4}, {"maximum", 4}};
    if (type == "allStats") return {{"type", type}, {"minimum", 2}, {"maximum", 2}};
    if (type == "setAlignment" || type == "setLuck")
        return {{"type", type}, {"minimum", 50}, {"maximum", 50}};
    if (type == "changeGoth") return {{"type", type}, {"minimum", 1000}, {"maximum", 1000}};
    if (type == "changeChaos") return {{"type", type}, {"minimum", 5}, {"maximum", 5}};
    if (type == "setStoryFlag")
        return {{"type", type}, {"minimum", 200}, {"maximum", 200}, {"flagValue", 1}};
    if (type == "grantItem")
        return {{"type", type}, {"minimum", 1}, {"maximum", 1}, {"count", 1}};
    if (type == "recruitSoldiers") return {{"type", type}, {"minimum", 3}, {"maximum", 3}};
    if (type == "changeUnity") return {{"type", type}, {"minimum", 10}, {"maximum", 10}};
    if (type == "changeTime")
        return {{"type", type}, {"minimum", 6}, {"maximum", 6}, {"advance", false}};
    return {{"type", type}, {"minimum", 1}, {"maximum", 1}};
}

QPair<int, int> ConsumableTree::amountRange(const QString &type, bool percent) {
    if (percent)
        return {1, 100};
    if (type == "heal") return {-999, 999};
    if (type == "fatigue") return {-100, 100};
    if (type == "revive" || type == "drainHp" || type == "grantXp") return {1, 999};
    if (type == "addFatigue") return {1, 100};
    if (type == "level" || type == "levelDown") return {1, 98};
    if (type == "alignment" || type == "luck" || type == "allStats" ||
        type == "changeChaos" || type == "changeUnity")
        return {-100, 100};
    if (type == "setAlignment" || type == "setLuck") return {0, 100};
    if (type == "setElement") return {0, 6};
    if (type == "changeClass") return {1, 255};
    if (type == "changeGoth") return {-30000, 30000};
    if (type == "setStoryFlag") return {0, 767};
    if (type == "grantItem") return {1, 254};
    if (type == "recruitSoldiers") return {-200, 200};
    if (type == "changeTime") return {0, 23};
    if (isNoAmountType(type)) return {0, 999};
    const int idx = effectIds().indexOf(type);
    if (idx >= 5 && idx <= 11)
        return {-999, 999};
    return {0, 999};
}

QJsonObject ConsumableTree::condition(const QString &type) {
    int def = 1;
    if (type == "hpPercent" || type == "randomChance" || type == "chaosFrame") def = 50;
    else if (type == "level") def = 10;
    else if (type == "element") def = 2;
    else if (type == "gender") def = 0;
    else if (type == "storyFlag") def = 200;
    else if (type == "leader" || type == "undead" || type == "isNight") def = 0;
    return {{"type", type}, {"value", def}, {"not", false}};
}

QString ConsumableTree::retailUse(int id) {
    if (id >= 1 && id <= 3)
        return "Target is alive and injured. Soldier groups can heal only their surviving members. On the battlefield map, petrified targets are excluded.";
    if (id == 4 || id == 5)
        return "Target is a character, or a Soldier group on the battlefield map.";
    if (id == 6) return "Target is alive and petrified (character or Soldier group).";
    if (id == 7) return "Target is a dead character.";
    if (id == 9) return "Target is a character below level 99.";
    static const QStringList statNames = {"maximum HP", "strength", "vitality", "intelligence",
                                          "mentality", "agility", "dexterity"};
    if (id >= 10 && id <= 16)
        return "Target is a character with " + statNames.at(id - 10) + " below 999.";
    if (id == 17) return "Target is a character with alignment below 100.";
    if (id == 18) return "Target is a character with alignment above 0.";
    if (id == 19) return "Target is a character.";
    return QString("Original use condition for item %1").arg(id);
}

QJsonArray ConsumableTree::retail(int item, const ConsumableEffects &effects) {
    if (item < 1 || item > 19 || item == 8) return {};
    QString type;
    QJsonObject values;
    for (const auto &v : ConsumableEffects::definitions()) {
        const auto d = v.toObject();
        if (d["itemIds"].toArray().contains(item))
            values = effects.models()[d["key"].toString()].toObject();
    }
    if (item <= 3) type = "heal";
    else if (item <= 5) type = "fatigue";
    else if (item == 6) type = "cure";
    else if (item == 7) type = "revive";
    else if (item == 9) type = "level";
    else if (item == 10) type = "maxHp";
    else if (item <= 16 && item >= 11) type = effectIds()[item - 5];
    else if (item == 17 || item == 18) type = "alignment";
    else if (item == 19) type = "luck";
    if (type.isEmpty()) return {};
    auto a = action(type);
    a["minimum"] = values.contains("magnitude") ? values["magnitude"].toInt()
                                                : values.value("minimum").toInt(type == "revive" ? 100 : 1);
    a["maximum"] = values.contains("magnitude") ? values["magnitude"].toInt()
                                                : values.value("maximum").toInt(type == "revive" ? 100 : 1);
    if (type == "revive") a["percent"] = true;
    return {QJsonObject{{"type", "if"},
                        {"condition", QJsonObject{{"type", "retail"}, {"value", item}, {"not", false}}},
                        {"then", QJsonArray{a}},
                        {"else", QJsonArray{}}}};
}

QString ConsumableTree::label(const QJsonObject &node) {
    const auto type = node["type"].toString();
    if (type == "if") {
        const auto condition = node["condition"].toObject();
        const auto test = condition["type"].toString();
        const int value = condition["value"].toInt(1);
        auto text = conditions().value(test, "Unknown condition");
        if (test == "retail")
            text = retailUse(value);
        else if (test == "element")
            text += " " + elementNames().value(value, QString::number(value));
        else if (test == "gender")
            text += " " + genderNames().value(value ? 1 : 0);
        else if (test == "storyFlag")
            text = QString("Story flag %1 is ON").arg(value);
        else if (test == "randomChance")
            text = QString("Random chance %1%").arg(value);
        else if (QStringList{"hpPercent", "class", "fatigue", "alignment", "luck", "level", "chaosFrame"}
                     .contains(test))
            text += " " + QString::number(value) + (test == "hpPercent" ? "%" : "");
        return condition["not"].toBool() ? "IF NOT (" + text + ")" : "IF " + text;
    }

    const auto name = actions().value(type, "Unknown effect");
    if (isNoAmountType(type))
        return name;
    const int low = node["minimum"].toInt(1);
    const int high = node["maximum"].toInt(low);
    if (type == "setElement")
        return "Change element to " + elementNames().value(low, QString::number(low));
    if (type == "changeClass")
        return QString("Change class to ID %1").arg(low);
    if (type == "setStoryFlag") {
        const bool on = node.contains("flagValue") ? node["flagValue"].toInt(1) != 0 : true;
        return QString("%1 Story flag %2").arg(on ? "Set ON" : "Clear OFF").arg(low);
    }
    if (type == "grantItem") {
        const int qty = node["count"].toInt(1);
        return QString("Grant %1x Consumable %2").arg(qty).arg(low);
    }
    if (type == "changeTime") {
        if (node["advance"].toBool())
            return QString("Advance mission clock by +%1 hour%2").arg(low).arg(low == 1 ? "" : "s");
        return QString("Set mission clock to %1:00").arg(low, 2, 10, QChar('0'));
    }
    if (type == "setAlignment")
        return QString("Set alignment to %1").arg(low);
    if (type == "setLuck")
        return QString("Set luck to %1").arg(low);
    auto amount = formatRange(low, high);
    if (node["percent"].toBool())
        amount += "% of maximum HP";
    if (type == "grantXp")
        return QString("Grant %1 XP").arg(amount);
    if (type == "levelDown")
        return QString("Level down by %1").arg(amount);
    if (type == "drainHp")
        return QString("Drain %1 HP").arg(node["percent"].toBool() ? formatRange(low, high, "% of max") : amount);
    if (type == "addFatigue")
        return QString("Add %1 fatigue").arg(amount);
    if (type == "changeGoth")
        return QString("Change Goth by %1").arg(amount);
    if (type == "changeChaos")
        return QString("Change Chaos Frame by %1").arg(amount);
    if (type == "recruitSoldiers")
        return QString("Change reserve Soldiers by %1").arg(amount);
    if (type == "changeUnity")
        return QString("Change squad Unity by %1").arg(amount);
    if (type == "allStats")
        return QString("Change all 6 stats by %1").arg(amount);
    return name + (name.startsWith("Change ") || type == "fatigue" ? " by " : " · ") + amount;
}

bool ConsumableTree::usesCustomStoryFlags(const QJsonArray &tree) {
    for (int id : referencedStoryFlags(tree))
        if (id >= 256)
            return true;
    return false;
}

QVector<int> ConsumableTree::referencedStoryFlags(const QJsonArray &tree) {
    QVector<int> flags;
    std::function<void(const QJsonArray &)> scan = [&](const QJsonArray &nodes) {
        for (const auto &v : nodes) {
            const auto o = v.toObject();
            const auto t = o["type"].toString();
            if (t == "if") {
                const auto c = o["condition"].toObject();
                if (c["type"] == "storyFlag")
                    flags.append(c["value"].toInt());
                scan(o["then"].toArray());
                scan(o["else"].toArray());
            } else if (t == "setStoryFlag") {
                flags.append(o["minimum"].toInt());
            }
        }
    };
    scan(tree);
    return flags;
}

ConsumablePreviewOutcome ConsumableTree::simulate(const QJsonArray &tree, bool mapContext,
                                                  const ConsumablePreviewTarget &target) {
    QStringList effects;
    bool usable = false;
    std::function<void(const QJsonArray &, int, const QString &)> run =
        [&](const QJsonArray &nodes, int depth, const QString &prefix) {
            if (depth > 8)
                return;
            for (const auto &v : nodes) {
                const auto o = v.toObject();
                const auto t = o["type"].toString();
                if (t == "if") {
                    const auto c = o["condition"].toObject();
                    const auto ct = c["type"].toString();
                    if (ct == "randomChance") {
                        const int pct = std::clamp(c["value"].toInt(50), 1, 100);
                        const bool inv = c["not"].toBool();
                        const int thenPct = inv ? (100 - pct) : pct;
                        const int elsePct = 100 - thenPct;
                        if (thenPct > 0)
                            run(o["then"].toArray(), depth + 1,
                                prefix + QString("[%1%] ").arg(thenPct));
                        if (elsePct > 0)
                            run(o["else"].toArray(), depth + 1,
                                prefix + QString("[%1%] ").arg(elsePct));
                    } else if (evalCondPreview(c, mapContext, target)) {
                        run(o["then"].toArray(), depth + 1, prefix);
                    } else {
                        run(o["else"].toArray(), depth + 1, prefix);
                    }
                    continue;
                }
                if (possiblePreview(o, target)) {
                    usable = true;
                    effects << (prefix + label(o));
                }
            }
        };
    run(tree, 0, {});
    if (!usable)
        return {false, "Not usable (no matching effect applies)"};
    return {true, effects.join("; ")};
}

QByteArray ConsumableTree::compile(const QJsonArray &tree) {
    QByteArray out;
    int count = 0, actionsCount = 0;
    std::function<void(const QJsonArray &, int)> writeNodes = [&](const QJsonArray &nodes, int depth) {
        if (depth > 8)
            throw Error("Item effects support up to eight nested conditions");
        for (const auto &v : nodes) {
            if (!v.isObject() || ++count > 64)
                throw Error("An item effect supports up to 64 steps");
            const auto n = v.toObject();
            const auto type = n["type"].toString();
            const int at = out.size();
            out += QByteArray(16, 0);
            if (type == "if") {
                if (!n["condition"].isObject() || !n["then"].isArray() || !n["else"].isArray())
                    throw Error("IF requires a condition, THEN and ELSE");
                const auto c = n["condition"].toObject();
                const auto ct = c["type"].toString();
                const int op = conditionIds().indexOf(ct);
                if (op < 0)
                    throw Error("Unsupported item condition");
                out[at] = char(128 + op);
                out[at + 1] = char(c["not"].toBool());
                int loVal = 0, hiVal = 100;
                if (ct == "class") hiVal = 255;
                else if (ct == "retail") { loVal = 1; hiVal = 19; }
                else if (ct == "storyFlag") hiVal = 767;
                else if (ct == "element") hiVal = 6;
                else if (ct == "gender") hiVal = 1;
                else if (ct == "level") { loVal = 1; hiVal = 99; }
                else if (ct == "randomChance") { loVal = 1; hiVal = 100; }
                put16(out, at + 2, quint16(integer(c, "value", loVal, hiVal, 1)));
                if (ct == "retail" && !supported(c["value"].toInt()))
                    throw Error("Choose a supported original item condition");
                writeNodes(n["then"].toArray(), depth + 1);
                const int jump = out.size();
                out += QByteArray(16, 0);
                out[jump] = 127;
                put16(out, at + 4, quint16(out.size() / 16));
                writeNodes(n["else"].toArray(), depth + 1);
                put16(out, jump + 4, quint16(out.size() / 16));
            } else {
                if (++actionsCount > 16)
                    throw Error("An item effect supports up to sixteen actions");
                const int op = effectIds().indexOf(type);
                if (op < 0)
                    throw Error("Unsupported item effect");
                out[at] = char(op + 1);
                const bool pct = n["percent"].toBool();
                if (pct && !supportsPercentType(type))
                    throw Error("Percentages apply to HP effects only");
                const auto [low, high] = amountRange(type, pct);
                const int lo = integer(n, "minimum", low, high, isNoAmountType(type) ? 1 : low);
                const int hi = isFixedSingleEffectType(type) ? lo : integer(n, "maximum", low, high, lo);
                if (lo > hi)
                    throw Error("Effect minimum cannot exceed maximum");
                put16(out, at + 2, quint16(lo));
                put16(out, at + 4, quint16(hi));
                if (type == "setStoryFlag") {
                    const int fv = integer(n, "flagValue", 0, 1, 1);
                    out[at + 1] = char(fv);
                } else if (type == "grantItem") {
                    const int qty = integer(n, "count", 1, 99, 1);
                    out[at + 1] = char(qty);
                } else if (type == "changeTime") {
                    const bool adv = n["advance"].toBool();
                    if (adv && (lo < 1 || lo > 23))
                        throw Error("Clock advance must be between 1 and 23 hours");
                    out[at + 1] = char(adv ? 1 : 0);
                } else {
                    out[at + 1] = char(pct ? 1 : 0);
                }
            }
        }
    };
    writeNodes(tree, 0);
    out += QByteArray(16, 0);
    return out;
}

void ConsumableTree::validate(const QJsonArray &tree) { compile(tree); }

} // namespace lordly
