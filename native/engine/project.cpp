#include "engine/project.h"
#include "engine/shiftable_manifest.h"
#include "engine/project_internal.h"
#include "engine/body_selection.h"
#include "engine/body_visual_policy.h"
#include "engine/animation_override_image.h"
#include "engine/capacity_placement.h"
#include "engine/cursor_boundary.h"
#include "engine/user_extension.h"
#include "engine/deleted_content.h"
#include "engine/effect_resources.h"
#include "engine/movement_runtime.h"
#include "engine/new_campaign.h"
#include "engine/pose_runtime.h"
#include "engine/rom_writer.h"
#include "engine/scenario_battlefields.h"
#include "rebuild/user_patches.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <memory>
#include <utility>

namespace lordly {
ProjectCapabilities Project::capabilities() const {
    const bool rev0 = rom_.isUsRev0();
    return {
        rev0,
        rev0,
        rev0,
        rev0,
        rom_.supportsBatterySaveEditing(),
        rev0,
        rev0,
        true,
    };
}
bool Project::expandedArmies() const {
    if(runtimeRom_ && CapacityPlacement::read(*runtimeRom_))return true;
    if(scenarios_)for(const auto &scenario:scenarios_->entries()) {
        int members=0;
        for(int i=0;i<scenario.squads.size();++i) {
            const auto source=u8(scenario.layout.deployments[i],0)&127;
            if(source>=50)return true;
            if(source>=30)members+=Scenarios::memberCount(scenario.squads[i]);
        }
        if(members>98)return true;
    }
    return false;
}
QStringList Project::expansionPakRequirements() const {
    QStringList reqs;
    if (rom_.revision() != 0)
        return reqs;
    if (hasEnabledExpansionPakPatches(codePatches()) ||
        (!retained_.contains("codePatches") && UserExtensionPlacement::read(rom_).has_value()))
        reqs << "User Expansion Pak code patches";
    return reqs;
}
Project Project::fromRawRom(Rom rom, const QJsonObject &catalog) {
    rom.requireSupported();
    Project p;
    p.rom_ = std::move(rom);
    p.catalog_ = catalog;
    return p;
}
Project Project::fromRom(Rom rom, const QJsonObject &catalog) {
    rom.requireSupported();
    Project p;
    RomWriter restoration(rom.bytes());
    restoration.derived({{0x10,0x18}});
    if (!rom.revision()) {
        if (const auto cursor = CursorBoundary::read(rom)) {
            p.runtimeRom_ = rom;
            restoration.apply("remove-cursor-runtime",cursor->canonical(rom));
            rom = Rom::fromBytes(restoration.bytes());
        }
        p.movementTypes_ = MovementTypes::load(rom);
        if (const auto movement = MovementPlacement::read(rom)) {
            if (!p.runtimeRom_) p.runtimeRom_ = rom;
            restoration.apply("remove-movement-runtime",movement->canonical(rom));
            rom = Rom::fromBytes(restoration.bytes());
        }
    }
    if (const auto capacity=CapacityPlacement::read(rom)) {
        if (!p.runtimeRom_) p.runtimeRom_=rom;
        // Movement saved the capacity version of each shared instruction.
        // Restore capacity only at its authenticated recorded patch spans.
        RomWriter::Ranges shared;
        for(const auto &patch:capacity->patches)
            shared.append({patch.site,patch.site+patch.after.size()});
        restoration.allow("remove-capacity-runtime","remove-movement-runtime",shared);
        const auto canonical=capacity->canonical(rom);
        restoration.apply("remove-capacity-runtime",canonical.bytes());
        rom=Rom::fromBytes(restoration.bytes(),canonical.sourcePath());
    }
    p.rom_ = std::move(rom);
    if (!p.rom_.revision()) {
        p.scenarioBattlefields_ = readScenarioBattlefields(p.rom_);
        p.originalScenarioBattlefields_ = p.scenarioBattlefields_;
        if (const auto shift = ShiftableManifest::read(p.rom_);
            shift && !shift->dayNightTransforms.isEmpty()) {
            p.dayNightTransforms_ = DayNightTransforms::fromJson(shift->dayNightTransforms, 256);
        }
    }
    p.catalog_ = catalog;
    if (!p.rom_.revision()) p.catalog_["MOVEMENT_TYPES"] = p.movementTypes_.labels();
    p.catalog_["CLASS_LABELS"] = catalog.contains("CLASS_LABELS")
                                     ? catalog["CLASS_LABELS"] : catalog["CLASS_NAMES"];
    const auto classPlacement = ClassPlacement::read(p.rom_);
    if (!p.rom_.revision()) {
        try {
            p.originalItems_ = ItemData::load(p.rom_);
            p.weaponTypes_ = p.originalItems_->weaponTypes();
            p.setWeaponTypes(p.weaponTypes_.names());
        } catch (const Error &) {
            if (classPlacement && classPlacement->layout.items)
                throw;
        }
        try {
            p.originalConsumables_ = ConsumableData::load(p.rom_);
        } catch (const Error &) {
            if (classPlacement && classPlacement->layout.consumables)
                throw;
        }
    }
    if (classPlacement)
        p.originalClasses_ = ClassData::load(p.rom_);
    else if (p.rom_.revision() == 0) {
        // Numeric records remain inspectable in ROM variants whose relocated
        // strings need a separate owner. Such names are not offered for editing.
        try {
            p.originalClasses_ = ClassData::loadRetail(p.rom_);
        } catch (const Error &) {
        }
    }
    for (auto table : {Table::Classes, Table::Items, Table::Consumables}) {
        auto &records = p.tables_[table];
        bool cls = table == Table::Classes;
        int count = cls ? 165 : 278, stride = cls ? 72 : 32;
        qsizetype base = cls ? 0x5dad8 + 72 - 12 : 0x62310 - 4;
        if (table == Table::Consumables) {
            count = 45;
            stride = 12;
            base = 0x645cc;
        }
        if (p.rom_.revision() == 1)
            base += 0x20;
        if (cls && classPlacement) {
            count = classPlacement->layout.count;
            base = classPlacement->dataRomOffset + classPlacement->layout.records -
                   classPlacement->layout.indexBase;
        }
        if (table == Table::Items && classPlacement && classPlacement->layout.items) {
            count = classPlacement->layout.itemCount;
            base = classPlacement->dataRomOffset + classPlacement->layout.items + 12 -
                   classPlacement->layout.indexBase;
        }
        if (table == Table::Consumables && classPlacement && classPlacement->layout.consumables) {
            count = classPlacement->layout.consumableCount;
            base = classPlacement->dataRomOffset + classPlacement->layout.consumables -
                   classPlacement->layout.indexBase;
        }
        auto names = catalog
                         .value(cls                     ? "CLASS_NAMES"
                                : table == Table::Items ? "ITEM_NAMES"
                                                        : "CONSUMABLE_NAMES")
                         .toObject();
        if (cls || table == Table::Items || table == Table::Consumables)
            for (auto it = names.begin(); it != names.end();) {
                bool valid = false;
                const auto id = it.key().toInt(&valid);
                if (valid && id >= count)
                    it = names.erase(it);
                else
                    ++it;
            }
        for (int id = 0; id < count; ++id) {
            Record r;
            r.id = id;
            r.romOffset = base + id * stride;
            r.name = names.value(QString::number(id))
                         .toString(QString("%1 %2").arg(cls ? "Class" : table == Table::Items ? "Item" : "Consumable").arg(id));
            if (cls && p.originalClasses_)
                r.name = project_detail::classLabel(p.catalog_["CLASS_LABELS"].toObject(), id,
                                                    decodeText(p.originalClasses_->entries()[id].name));
            if (table == Table::Items && p.originalItems_)
                r.name = decodeText(p.originalItems_->entries()[id].name);
            if (cls || table == Table::Items)
                names[QString::number(id)] = r.name;
            r.original = p.rom_.bytes().mid(r.romOffset, stride);
            r.bytes = r.original;
            if (r.bytes.size() != stride)
                throw Error("Truncated record table");
            if (table == Table::Consumables) {
                if (p.originalConsumables_) {
                    r.name = decodeText(p.originalConsumables_->entries()[id].name);
                } else {
                    const auto pointer = u32(r.bytes, 0);
                    const auto stringOffset = qint64(pointer) - 0x8012a100;
                    const auto shift = p.rom_.revision() == 1 ? 0x20 : 0;
                    if (stringOffset >= 0x66280 + shift && stringOffset < 0x665c4 + shift) {
                        const auto end = p.rom_.bytes().indexOf(char(0), stringOffset);
                        if (end >= stringOffset && end < 0x665c4 + shift)
                            r.name = decodeText(p.rom_.bytes().mid(stringOffset, end - stringOffset));
                    }
                }
                names[QString::number(id)] = r.name;
            }
            records.push_back(std::move(r));
        }
        if (cls)
            p.catalog_["CLASS_NAMES"] = names;
        if (table == Table::Items)
            p.catalog_["ITEM_NAMES"] = names;
        if (table == Table::Consumables)
            p.catalog_["CONSUMABLE_NAMES"] = names;
    }
    p.catalog_["CONSUMABLE_CATEGORIES"] = QJsonObject{
        {"0", "Curative"}, {"1", "Supplement"}, {"2", "Other"},
        {"3", "Portable"}, {"4", "Treasure"},   {"255", "None"}};
    p.catalog_["CONSUMABLE_TARGETS"] = QJsonObject{
        {"0", "None"}, {"1", "Character"}, {"2", "Friendly squad"}, {"3", "Enemy squad"}};
    if (!p.rom_.revision() && AttackPlacement::read(p.rom_)) p.loadAttacks();
    p.setDeletedContent(readDeletedContent(p.rom_));
    return p;
}
const Record &Project::record(Table t, int row) const {
    const auto &records = tables_.at(t);
    if (row < 0 || row >= records.size())
        throw Error("Record index outside table");
    return records[row];
}
int Project::value(Table t, int row, int column) const {
    if (column < 0 || column >= fields(t).size())
        throw Error("Field index outside table");
    const auto &f = fields(t)[column];
    const auto &bytes = record(t, row).bytes;
    auto value = f.width == 2 ? int(u16(bytes, f.offset)) : int(u8(bytes, f.offset));
    if (f.bits < 8)
        value = (value >> f.shift) & f.maximum();
    return f.signedValue && value >= 128 ? value - 256 : value;
}
void Project::setValue(Table t, int row, int column, int value) {
    if (column < 0 || column >= fields(t).size())
        throw Error("Field index outside table");
    const auto &f = fields(t)[column];
    const auto kind = f.choices == "CLASS_NAMES"        ? QString("classes")
                      : f.choices == "ITEM_NAMES"       ? QString("items")
                      : f.choices == "CONSUMABLE_NAMES" ? QString("consumables")
                      : f.choices == "ACTION_NAMES"     ? QString("attacks")
                                                        : QString();
    if(!kind.isEmpty() && contentDeleted(kind,value))throw Error("This entry was deleted; choose an existing entry");
    if (value < f.minimum() || value > f.maximum())
        throw Error("Field value outside its stored range");
    auto bytes = record(t, row).bytes;
    if (f.width == 2)
        put16(bytes, f.offset, quint16(value));
    else if (f.bits < 8)
        put8(bytes, f.offset,
             quint8((u8(bytes, f.offset) & ~(f.maximum() << f.shift)) | (value << f.shift)));
    else
        put8(bytes, f.offset, quint8(value));
    replaceBytes(t, row, bytes);
}
void Project::loadAttacks() {
    if (!attacks_) {
        attacks_ = AttackData::load(rom_);
        setAttacks(attacks_->json());
    }
}
void Project::syncActionDescriptions() {
    if (rom_.revision() != 0 || !attacks_ || !texts_.contains("actions"))
        return;
    auto &bank = texts_["actions"];
    const int target = qMax(bank.spec.count, int(attacks_->entries().size()));
    while (bank.entries.size() < target)
        bank.entries.push_back({{}, {}});
    while (bank.entries.size() > target)
        bank.entries.removeLast();
}
void Project::setAttacks(const QJsonObject &value) {
    auto next = attacks_ ? *attacks_ : AttackData::load(rom_);
    next.apply(value);
    for (const auto &attack : next.entries()) validateEffectArtwork(rom_, attack.visual);
    QJsonObject names;
    names["0"] = "None";
    for (int id = 1; id < next.entries().size(); ++id)
        if (!contentDeleted("attacks",id)) names[QString::number(id)] = AttackData::displayName(next.entry(id));
    catalog_["ACTION_NAMES"] = names;
    attacks_ = std::move(next);
    syncActionDescriptions();
}
void Project::replaceBytes(Table t, int row, const QByteArray &bytes) {
    if (bytes.size() != record(t, row).bytes.size())
        throw Error("Record size changed unexpectedly");
    if (t == Table::Classes && originalClasses_ &&
        bytes.first(4) != record(t, row).original.first(4))
        throw Error("Class name pointers are allocated during rebuild; edit the name instead");
    if (t == Table::Items && originalItems_ && bytes.first(4) != record(t, row).original.first(4))
        throw Error("Item name pointers are allocated during rebuild; edit the name instead");
    if (t == Table::Consumables && originalConsumables_ &&
        bytes.first(4) != record(t, row).original.first(4))
        throw Error("Consumable name pointers are allocated during rebuild; edit the name instead");
    if (t == Table::Consumables && !originalConsumables_ &&
        bytes.first(4) != record(t, row).original.first(4))
        throw Error("Consumable name pointers must retain their loaded allocation");
    tables_.at(t)[row].bytes = bytes;
}
int Project::changedRecords() const {
    int count =
        int(classNames_.size() + addedClasses_.size() + itemNames_.size() + addedItems_.size() +
            consumableNames_.size() + addedConsumables_.size()) +
        int(personalNames_.has_value()) + int(replacedClassAssets_.size()) +
        (deletedContent_ != readDeletedContent(rom_));
    count += int(codePatches().size());
    if (originalItems_ && weaponTypes_.names() != originalItems_->weaponTypes().names()) ++count;
    if (!rom_.revision() && movementTypes_.modified()) ++count;
    if (attacks_ && attacks_->modified()) ++count;
    if (nameTables_ && nameTables_->modified()) ++count;
    for (const auto &[table, records] : tables_)
        for (const auto &r : records)
            if (r.original != r.bytes)
                ++count;
    for (const auto &bank : texts_)
        for (const auto &entry : bank.entries)
            if (entry.bytes != entry.original)
                ++count;
    if (promotion_ && promotion_->modified())
        ++count;
    if (shops_)
        count += shops_->changedShops();
    if (consumableEffects_ && consumableEffects_->modified())
        ++count;
    if (tools_ && tools_->modified())
        ++count;
    if (icons_ && icons_->modified())
        ++count;
    if (avatars_ && avatars_->modified())
        ++count;
    if (army_ && army_->modified())
        ++count;
    if (combat_ && combat_->modified()) ++count;
    if (animationRoutes_ && animationRoutes_->modified() &&
        (!animationSequences_ || animationRoutes_->json()!=animationSequences_->baseRoutes(AnimationRoutes::load(rom_)).json())) ++count;
    if (animationOverrides_ && animationOverrides_->modified()) ++count;
    if (animationSequences_ && animationSequences_->modified()) ++count;
    if (encounters_)
        count += encounters_->changedRows();
    if (training_ && training_->modified()) ++count;
    if (scenarios_)
        count += scenarios_->changedScenarios();
    if (scenarioBattlefields_ != originalScenarioBattlefields_) count += int(scenarioBattlefields_.size());
    if (world_)
        count += world_->changedEntries();
    if (campaignMap_) count += campaignMap_->changedNodes();
    if (mapEdits_) count += mapEdits_->changedMaps();
    if (dialogues_)
        count += dialogues_->changedEntries();
    if (scenePrograms_)
        count += scenePrograms_->changedPrograms();
    if (sceneEvents_)
        count += sceneEvents_->changedSites();
    if (graduationOath_ && graduationOath_->modified())
        ++count;
    return count;
}
void Project::loadTexts() {
    if (texts_.isEmpty())
        texts_ = TextBank::load(rom_);
    syncActionDescriptions();
}
void Project::loadPromotion() {
    if (!promotion_)
        promotion_ = Promotion::load(rom_);
}
void Project::loadShops() {
    if (!shops_)
        shops_ = Shops::load(rom_);
}
void Project::setShops(const QJsonObject &value) {
    loadShops();
    shops_->apply(value);
}
void Project::loadConsumableEffects() {
    if (!consumableEffects_)
        consumableEffects_ = ConsumableEffects::load(rom_);
}
void Project::loadTools() {
    if (!tools_)
        tools_ = ToolSettings::load(rom_);
}
void Project::setTools(const QJsonObject &value) {
    loadTools();
    tools_->apply(value);
}
void Project::loadEncounters() {
    if (!encounters_)
        encounters_ = Encounters::load(rom_, int(records(Table::Classes).size()));
}
void Project::setEncounters(const QJsonObject &value) {
    loadEncounters();
    encounters_->apply(value, int(records(Table::Classes).size()));
}
std::shared_ptr<const StoryRoutes> Project::storyRoutes() const {
    if (!storyRoutes_)
        storyRoutes_ = std::make_shared<const StoryRoutes>(rom_);
    return storyRoutes_;
}
void Project::loadTraining() {
    if (!training_)
        training_ = Training::load(rom_, storyRoutes().get());
}
void Project::setTraining(const QJsonObject &value) {
    loadTraining(); training_->apply(value,classData(),int(records(Table::Items).size()));
}
void Project::loadScenarios() {
    if (!scenarios_) {
        scenarios_ = Scenarios::load(rom(), battlefieldRom_.has_value());
        for (const auto &value : scenarioBattlefields_) {
            const auto row = value.toObject();
            scenarios_->setAuthoredScenario(row["key"].toInt(), row["name"].toString());
        }
    }
    if(sceneEvents_)scenarios_->setNewCampaign(!NewCampaign::settings(*sceneEvents_).isEmpty());
}
void Project::loadWorld() {
    if (!world_)
        world_ = ScenarioWorld::load(rom());
    QSet<int> editableKeys;
    if (rom().revision() == 0) {
        for (int key = 1; key < MissionTables::keyCount; ++key) {
            if (key == 54 || !MissionTables::hasScenario(rom(), key))
                continue;
            const int model = u8(MissionTables::row(rom(), MissionTables::Scenario, key), 3);
            if (model >= 4)
                editableKeys.insert(key);
        }
    }
    for (const auto &value : scenarioBattlefields_)
        editableKeys.insert(value.toObject()["key"].toInt());
    world_->setEditableSiteKeys(editableKeys);
}
void Project::loadCampaignMap() {
    if (!campaignMap_)
        campaignMap_.emplace(rom_, storyRoutes().get());
}
void Project::setCampaignMap(const QJsonObject &value) { loadCampaignMap(); campaignMap_->apply(value); }
void Project::loadMapEdits() {if(!mapEdits_)mapEdits_=MapEdits::load(rom());}
void Project::setMapEdits(const QJsonObject &value){loadMapEdits();mapEdits_->apply(value);}
void Project::applyMapDelta(const FieldEditDelta &delta, bool forward) {
    loadMapEdits(); mapEdits_->applyDelta(delta, forward);
}
void Project::setWorld(const QJsonObject &value) {
    loadWorld();
    world_->apply(value);
}
void Project::setScenarios(const QJsonObject &value) {
    loadScenarios();
    scenarios_->apply(value, classData());
}
void Project::loadPortalSpawner() {
    if (!portalSpawner_ && rom_.revision() == 0)
        portalSpawner_ = PortalSpawner::load(rom());
}
void Project::setPortalSpawner(const QJsonObject &value) {
    loadPortalSpawner();
    if (portalSpawner_)
        portalSpawner_->apply(value, classData());
}
void Project::loadCustomMusic() {
    if (!customMusic_ && rom_.revision() == 0)
        customMusic_ = CustomMusicLibrary::load(rom());
}
void Project::setCustomMusic(const QJsonObject &value) {
    loadCustomMusic();
    if (customMusic_)
        customMusic_->apply(value);
}
void Project::loadGraduationOath() {
    if (!graduationOath_ && rom_.revision() == 0)
        graduationOath_ = GraduationOath::load(rom());
}
void Project::setGraduationOath(const QJsonObject &value) {
    loadGraduationOath();
    if (graduationOath_)
        graduationOath_->apply(value);
}
void Project::setConsumableEffects(const QJsonObject &value) {
    loadConsumableEffects();
    consumableEffects_->apply(value);
}
void Project::editConsumableEffect(const QString &key, const QJsonObject &value,
                                   bool updateHealingDescription) {
    auto next = *this;
    next.loadConsumableEffects();
    next.consumableEffects_->setModel(key, value);
    const int id = key == "healLeaf" ? 1 : key == "healSeed" ? 2 : key == "healPack" ? 3 : 0;
    if (id && updateHealingDescription) {
        next.loadTexts();
        auto &bank = next.texts_["consumables"];
        auto &bytes = bank.entries[id].bytes;
        const auto text = QString::fromLatin1(bytes);
        const QRegularExpression amount("(?<![0-9])[0-9]{1,3}(?=HP\\b)");
        auto matches = amount.globalMatch(text);
        if (!matches.hasNext())
            throw Error("Description has no HP amount to update. Edit the description or disable "
                        "automatic description updates.");
        const auto match = matches.next();
        if (matches.hasNext())
            throw Error("Description has multiple HP amounts. Edit it directly or disable "
                        "automatic description updates.");
        bytes.replace(match.capturedStart(), match.capturedLength(),
                      QByteArray::number(value["magnitude"].toInt()).rightJustified(3, '0'));
        bank.validateRuntimeSize();
    }
    *this = std::move(next);
}
void Project::setPromotion(const QJsonObject &value) {
    loadPromotion();
    promotion_->apply(value);
}
void Project::setDayNightTransforms(const QJsonObject &value) {
    dayNightTransforms_ = DayNightTransforms::fromJson(value, int(records(Table::Classes).size()));
}
void Project::setDayNightTransforms(const DayNightTransforms &value) {
    value.validate(int(records(Table::Classes).size()));
    dayNightTransforms_ = value;
}
void Project::setText(const QString &kind, int id, const QString &text) {
    loadTexts();
    if (!texts_.contains(kind))
        throw Error("Unknown description bank");
    texts_[kind].setText(id, text);
}
void Project::replaceTextBytes(const QString &kind, int id, const QByteArray &bytes) {
    loadTexts();
    if (!texts_.contains(kind) || id < 0 || id >= texts_[kind].entries.size() ||
        bytes.contains("\r\n"))
        throw Error("Invalid description record");
    texts_[kind].entries[id].bytes = bytes;
}
BodyAnimationData::Pointer Project::bodyAnimationData() {
    loadAnimationRoutes(); loadAnimationOverrides();
    validateAnimationAssignments();
    QMap<int,AnimationDescriptor> descriptors;
    for(auto it=animationSequences_->groups().cbegin();it!=animationSequences_->groups().cend();++it)descriptors[it.key()]=it->descriptor;
    auto routes = *animationRoutes_;
    routes.setPrivatePoses(privatePoseMappings());
    QMap<int,int> aliases;
    if(attacks_) for(int id=159;id<attacks_->entries().size();++id) aliases[id]=attacks_->entry(id).animation;
    return std::make_shared<const BodyAnimationData>(
        classData(), std::move(routes), *animationOverrides_, std::move(descriptors), itemData(), aliases);
}
void Project::loadAnimationSequences() {
    if(!animationSequences_)animationSequences_=AnimationSequences::load(rom_);
}
void Project::setAnimationSequences(const QJsonObject &object) {
    loadAnimationOverrides();
    setPrivateAnimationState(object, animationOverrides_->json());
}
void Project::loadAnimationRoutes() {
    if (!animationRoutes_) {
        loadAnimationSequences();
        const auto routes = AnimationRoutes::load(rom_);
        BodyVisualPolicyImage::validate(rom_, routes);
        BodySelectionImage::validate(rom_, routes.privatePoses());
        PoseRuntimeImage::validate(rom_, routes.privatePoses(), animationSequences_->sourceRequiresWideStates(), routes.hasBodyPolicies());
        animationRoutes_ = animationSequences_->baseRoutes(routes);
    }
}
void Project::setAnimationRoutes(const QJsonObject &object) {
    loadAnimationRoutes();
    auto next = *animationRoutes_;
    next.apply(object);
    const int count = int(records(Table::Classes).size());
    for (auto it = next.edits().cbegin(); it != next.edits().cend(); ++it)
        if (it.key() >= count)
            throw Error("Animation assignment selects a class outside this project");
    for (int id : next.pending())
        if (id >= count)
            throw Error("Pending animation class is outside this project");
    for (int id = originalClasses_ ? int(originalClasses_->entries().size()) : count; id < count;
         ++id)
        if (!next.pending().contains(id))
            next.entry(id);
    animationSequences_->validate(next, count);
    animationRoutes_ = std::move(next);
}
void Project::loadAnimationOverrides() {
    if(!animationOverrides_)
        animationOverrides_=AnimationOverrides::load(rom_,originalClasses_.value_or(ClassData{}),AnimationRoutes::load(rom_));
}
void Project::setAnimationOverrides(const QJsonObject &object) {
    loadAnimationRoutes();
    setPrivateAnimationState(animationSequences_->json(), object);
}
void Project::loadCombatArtwork() {
    if (!combat_)
        combat_ = CombatArtwork::load(rom_);
}
void Project::setCombatArtwork(const QJsonObject &value) {
    loadCombatArtwork();
    combat_->apply(value);
}
void Project::loadArmyArtwork() {
    if(!army_)army_=ArmyArtwork::load(rom_);
}
void Project::setArmyArtwork(const QJsonObject &value) {
    loadArmyArtwork();
    auto next = *army_;
    next.apply(value);
    auto classes = classData();
    next.applyRoutes(classes);
    army_ = std::move(next);
}
void Project::loadAvatarArtwork() {
    if(!avatars_)avatars_=AvatarArtwork::load(rom_);
}
void Project::setAvatarArtwork(const QJsonObject &value) {
    loadAvatarArtwork();avatars_->apply(classData(),value);
}
void Project::loadCategoryIcons() {
    if (!categoryIcons_)
        categoryIcons_ = CategoryIcons::load(rom_);
}
void Project::setCategoryIcons(const QJsonObject &value) {
    loadCategoryIcons();
    categoryIcons_->apply(value);
}
void Project::loadIconArtwork() {
    if(!icons_)icons_=IconArtwork::load(rom_);
}
void Project::setIconArtwork(const QJsonObject &value) {
    loadIconArtwork();icons_->apply(value);
}
void Project::loadScenePrograms() {
    if (!scenePrograms_)
        scenePrograms_ = ScenePrograms::load(rom_);
}
void Project::setScenePrograms(const QJsonObject &value) {
    loadScenePrograms();
    auto next = *scenePrograms_;
    next.apply(value);
    bool removed = false;
    for (const auto &scene : scenePrograms_->authoredScenes())
        removed |= !next.authoredScenes().contains(scene.id);
    if (removed && !sceneEvents_)
        sceneEvents_ = SceneEvents::load(rom_);
    if (sceneEvents_)
        sceneEvents_->validate(next);
    scenePrograms_ = std::move(next);
}
void Project::loadSceneEvents() {
    loadScenePrograms();
    if (!sceneEvents_)
        sceneEvents_ = SceneEvents::load(rom_);
    if(scenarios_)scenarios_->setNewCampaign(!NewCampaign::settings(*sceneEvents_).isEmpty());
}
void Project::setSceneEvents(const QJsonObject &value) {
    loadSceneEvents();
    sceneEvents_->apply(value, *scenePrograms_);
    if(scenarios_)scenarios_->setNewCampaign(!NewCampaign::settings(*sceneEvents_).isEmpty());
}
void Project::loadDialogues() {
    if (!dialogues_)
        dialogues_ = Dialogues::load(rom_);
}
void Project::setDialogues(const QJsonObject &value) {
    loadDialogues();
    dialogues_->apply(value);
}
void Project::setCodePatches(const QJsonArray &patches) {
    validateUserPatches(patches);
    if (patches.isEmpty()) retained_.remove("codePatches");
    else retained_["codePatches"] = patches;
}
void Project::setAgentActivity(const QJsonArray &activity) {
    if (activity.isEmpty())
        retained_.remove("agentActivity");
    else
        retained_["agentActivity"] = activity;
}
QByteArray Project::rebuildRecords() const {
    auto out = rom().bytes();
    for (const auto &[table, records] : tables_)
        for (const auto &r : records) {
            if (r.romOffset < 0 || r.romOffset + r.bytes.size() > out.size())
                throw Error("Record allocation exceeds ROM");
            out.replace(r.romOffset, r.bytes.size(), r.bytes);
        }
    return out;
}
} // namespace lordly
