#include "engine/project.h"
#include "engine/consumable_tree.h"
#include "engine/project_internal.h"
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <utility>

namespace lordly {
void Project::validateItemReferences() const {
    const int count = int(records(Table::Items).size());
    const int conCount = int(records(Table::Consumables).size());
    auto check = [&](int value, int before, const QString &context) {
        if (value >= count && value != before)
            throw Error(
                context +
                QString(" references item %1, which is absent from this project").arg(value));
    };
    auto checkCon = [&](int value, int before, const QString &context) {
        if (value >= conCount && value != before)
            throw Error(
                context +
                QString(" references consumable %1, which is absent from this project").arg(value));
    };
    for (const auto &r : records(Table::Classes))
        for (int at = 46; at <= 52; at += 2)
            check(u16(r.bytes, at), r.romOffset < 0 ? -1 : u16(r.original, at), "Class equipment");
    if (shops_)
        for (int id = 1; id < shops_->size(); ++id) {
            for (int item : shops_->stock(id).equipment)
                check(item, shops_->originalStock(id).equipment.contains(quint16(item)) ? item : -1,
                      "Shop stock");
            for (int item : shops_->stock(id).consumables)
                checkCon(item,
                         shops_->originalStock(id).consumables.contains(quint16(item)) ? item : -1,
                         "Shop stock");
        }
    if (encounters_) {
        const auto original = CreatureRewards::load(rom_);
        for (int id = 0; id < CreatureRewards::count; ++id)
            for (int slot = 0; slot < 3; ++slot) {
                const int item = encounters_->rewards().row(id).outcomes[slot];
                if (item & 0x8000)
                    check(item & 0x7fff,
                          item == original.row(id).outcomes[slot] ? item & 0x7fff : -1,
                          "Encounter reward");
                else if (item > 0)
                    checkCon(item, item == original.row(id).outcomes[slot] ? item : -1,
                             "Encounter reward");
            }
        for (const auto &s : encounters_->customSquads().profiles()) {
            for (const auto &m : s.members)
                for (int item : m.equipment)
                    check(item, -1, "Custom squad equipment");
            for (int item : s.rewards.outcomes) {
                if (item & 0x8000)
                    check(item & 0x7fff, -1, "Custom squad reward");
                else if (item > 0)
                    checkCon(item, -1, "Custom squad reward");
            }
        }
    }
    if (scenarios_)
        for (const auto &s : scenarios_->entries()) {
            const auto &original = scenarios_->original(s.key);
            for (int row = 0; row < s.squads.size(); ++row) {
                int prior = -1;
                for (int i = 0; i < original.layout.deployments.size(); ++i)
                    if ((u8(original.layout.deployments[i], 0) & 127) ==
                        (u8(s.layout.deployments[row], 0) & 127))
                        prior = i;
                for (const int at : {2, 4, 9, 11, 18, 20})
                    check(u16(s.squads[row], at), prior < 0 ? -1 : u16(original.squads[prior], at),
                          "Scenario equipment");
                const auto &d = s.layout.deployments[row];
                const int value = u16(d, 11);
                if (u8(d, 10) || (value & 0x8000))
                    check(value & 0x7fff,
                          prior < 0 ? -1 : u16(original.layout.deployments[prior], 11) & 0x7fff,
                          "Scenario reward");
                else if (value > 0)
                    checkCon(value,
                             prior < 0 ? -1 : u16(original.layout.deployments[prior], 11),
                             "Scenario reward");
            }
        }
    if (world_) {
        const auto plan = world_->plan();
        for (auto it = plan.treasures.begin(); it != plan.treasures.end(); ++it) {
            const auto &original = world_->original(it.key()).treasures;
            for (int row = 0; row < ScenarioWorld::treasureCount(it.value()); ++row) {
                const auto r = ScenarioWorld::treasureRecord(it.value(), row);
                const int kind = u8(r, 3);
                if (kind != 1 && kind != 0)
                    continue;
                int before = -1;
                for (int old = 0; old < ScenarioWorld::treasureCount(original); ++old) {
                    const auto previous = ScenarioWorld::treasureRecord(original, old);
                    if (u8(previous, 0) == u8(r, 0) && u8(previous, 3) == kind)
                        before = u16(previous, 4);
                }
                if (kind == 1)
                    check(u16(r, 4), before, "Treasure");
                else if (u16(r, 4) > 0)
                    checkCon(u16(r, 4), before, "Treasure");
            }
        }
    }
    if (animationRoutes_)
        for (auto it = animationRoutes_->edits().begin(); it != animationRoutes_->edits().end();
             ++it)
            check(it->equipmentArt, -1, "Class artwork");
    if (graduationOath_ && graduationOath_->available() && hasClassData()) {
        QSet<int> deletedClasses, deletedItems;
        for (const auto &v : deletedContent_.value("classes").toArray())
            deletedClasses.insert(v.toInt());
        for (const auto &v : deletedContent_.value("items").toArray())
            deletedItems.insert(v.toInt());
        graduationOath_->validate(classData(), count, deletedClasses, deletedItems);
    }
}
ItemNameFont itemNameFont(const QByteArray &name) {
    return name.contains(char(0x0e)) ? ItemNameFont::Small : ItemNameFont::Normal;
}
QByteArray encodeItemName(const QString &name, ItemNameFont font) {
    const auto lines = name.split('\n');
    if (lines.size() > (font == ItemNameFont::Small ? 2 : 1))
        throw Error("Normal font uses one line; Small supports up to two lines");
    if (name.size() - (lines.size() - 1) > 32)
        throw Error("Enter an item name of at most 32 characters");
    for (const auto &line : lines) {
        if (line.trimmed().isEmpty()) throw Error("Item name lines cannot be empty");
        for (auto c : line)
            if (c.unicode() < 32 || c.unicode() > 126)
                throw Error("Use printable game characters for item names");
    }
    if (font == ItemNameFont::Normal) return name.toLatin1();
    // Native small-font span. Retail two-line names indent the second line by 12 pixels.
    return QByteArray(1, 0x0e) + lines.join(QString::fromLatin1("\x10" "c")).toLatin1() +
           QByteArray(1, 0x0f);
}
QByteArray Project::itemNameBytes(int row) const {
    record(Table::Items, row);
    if (!originalItems_)
        throw Error("Item names require a supported source layout");
    const int count = int(originalItems_->entries().size());
    return itemNames_.value(row, row < count ? originalItems_->entries()[row].name
                                             : addedItems_[row - count].name);
}
ItemData Project::itemData() const {
    if (!originalItems_) {
        if (rom_.revision() == 1) {
            QVector<QByteArray> recs;
            const auto &rows = tables_.at(Table::Items);
            recs.reserve(rows.size());
            for (const auto &r : rows)
                recs.push_back(r.bytes);
            return ItemData::fromRecords(recs);
        }
        throw Error("Expandable items require a supported source layout");
    }
    auto result = *originalItems_;
    for (const auto &a : addedItems_) {
        const int id = result.append(1, a.name);
        result.set(id, a);
    }
    for (int id = 0; id < records(Table::Items).size(); ++id)
        result.set(id, {record(Table::Items, id).bytes, itemNameBytes(id)});
    result.setWeaponTypes(weaponTypes_);
    return result;
}
void Project::setWeaponTypes(const QJsonObject &names) {
    if (!originalItems_) throw Error("Custom weapon types require a supported US revision 0 ROM");
    auto next = weaponTypes_;
    next.setNames(names);
    auto labels = catalog_["EQUIP_TYPES"].toObject();
    for (auto it = labels.begin(); it != labels.end();)
        if (WeaponTypes::customId(it.key().toInt())) it = labels.erase(it);
        else ++it;
    for (auto it = names.begin(); it != names.end(); ++it) labels[it.key()] = it.value();
    weaponTypes_ = std::move(next);
    catalog_["EQUIP_TYPES"] = labels;
}
int Project::createWeaponType(const QString &name) {
    const auto trimmed = name.trimmed();
    const auto labels = catalog_["EQUIP_TYPES"].toObject();
    for (const auto &label : labels)
        if (label.toString().compare(trimmed, Qt::CaseInsensitive) == 0)
            throw Error("An equipment type already uses this name");
    QSet<int> used;
    for (const auto &record : records(Table::Items))
        if (!contentDeleted("items",record.id)) used.insert(u8(record.bytes, 4));
    auto next = weaponTypes_;
    const auto id = next.create(trimmed, used);
    setWeaponTypes(next.names());
    return id;
}
void Project::setItemNameBytes(int row, const QByteArray &name) {
    auto data = itemData();
    auto a = data.entries().at(row);
    a.name = name;
    data.set(row, a);
    const int count = int(originalItems_->entries().size());
    const auto original =
        row < count ? originalItems_->entries()[row].name : addedItems_[row - count].name;
    if (name == original)
        itemNames_.remove(row);
    else
        itemNames_[row] = name;
    tables_.at(Table::Items)[row].name = decodeText(name);
    auto names = catalog_["ITEM_NAMES"].toObject();
    names[QString::number(row)] = decodeText(name);
    catalog_["ITEM_NAMES"] = names;
}
int Project::appendItemAsset(const ItemAsset &a, const QByteArray &description) {
    auto data = itemData();
    const int id = nextContentId("items", int(data.entries().size()));
    if (id==data.entries().size()) data.append(1,a.name);
    data.set(id, a);
    loadTexts();
    if (id < records(Table::Items).size()) {
        auto record=a.record;record.replace(0,4,this->record(Table::Items,id).original.first(4));
        replaceBytes(Table::Items,id,record);setItemNameBytes(id,a.name);
        texts_["items"].entries[id].bytes=description;markContentDeleted("items",id,false);return id;
    }
    if (texts_["items"].entries.size() != id || description.contains("\r\n"))
        throw Error("Item descriptions disagree with the item table");
    addedItems_ << a;
    tables_.at(Table::Items).push_back({id, decodeText(a.name), a.record, a.record, -1});
    texts_["items"].entries.push_back({description, description});
    auto names = catalog_["ITEM_NAMES"].toObject();
    names[QString::number(id)] = decodeText(a.name);
    catalog_["ITEM_NAMES"] = names;
    return id;
}
int Project::appendItem(int source, const QString &name) {
    auto next = *this;
    next.loadTexts();
    next.loadIconArtwork();
    next.loadAnimationRoutes();
    auto data = next.itemData();
    auto asset=data.entries()[source];asset.name=encodeItemName(name);
    const int id=next.appendItemAsset(asset,next.texts_["items"].entries[source].bytes);
    if (next.icons_->equipmentCount()+1==id) next.icons_->appendEquipment(source);
    else next.icons_->setWords(quint16(id),next.icons_->words(quint16(source)));
    next.animationRoutes_->cloneEquipment(source, id);
    *this = std::move(next);
    return id;
}
int Project::createItem(const QString &name) {
    auto next = *this;
    next.loadTexts();
    next.loadIconArtwork();
    next.loadAnimationRoutes();
    ItemAsset asset{QByteArray(32, 0), encodeItemName(name)};
    // An uneventful accessory: no inherited stats, effects, description or artwork.
    put8(asset.record, 4, 25);
    put8(asset.record, 6, 1);    // Zero prevents selection in the game's Equip menu.
    put16(asset.record, 8, 100); // Zero triggers divide-by-zero if stocked in a shop.
    const int id = next.appendItemAsset(asset, {});
    if (next.icons_->equipmentCount()+1==id) next.icons_->appendEquipment(1);
    QImage blank(16, 16, QImage::Format_RGBA8888);
    blank.fill(Qt::transparent);
    next.icons_->setWords(quint16(id), next.icons_->mapImage(quint16(id), blank));
    next.animationRoutes_->newEquipment(id);
    *this = std::move(next);
    return id;
}
QByteArray Project::consumableNameBytes(int row) const {
    record(Table::Consumables, row);
    if (!originalConsumables_)
        throw Error("Consumable names require a supported source layout");
    const int count = int(originalConsumables_->entries().size());
    if (consumableNames_.contains(row))
        return consumableNames_.value(row);
    if (row >= 1 && row < 45 && nameTables_) {
        const QString nt = nameTables_->consumableName(row);
        if (nt != decodeText(originalConsumables_->entries()[row].name))
            return encodeItemName(nt, itemNameFont(originalConsumables_->entries()[row].name));
    }
    return row < count ? originalConsumables_->entries()[row].name
                       : addedConsumables_[row - count].name;
}
ConsumableData Project::consumableData() const {
    if (!originalConsumables_) {
        if (rom_.revision() == 1) {
            QVector<QByteArray> recs;
            const auto &rows = tables_.at(Table::Consumables);
            recs.reserve(rows.size());
            for (const auto &r : rows)
                recs.push_back(r.bytes);
            return ConsumableData::fromRecords(recs);
        }
        throw Error("Expandable consumables require a supported source layout");
    }
    auto result = *originalConsumables_;
    for (const auto &a : addedConsumables_) {
        const int id = result.append(1, a.name);
        result.set(id, a);
    }
    for (int id = 0; id < records(Table::Consumables).size(); ++id)
        result.set(id, {record(Table::Consumables, id).bytes, consumableNameBytes(id)});
    return result;
}
void Project::setConsumableNameBytes(int row, const QByteArray &name) {
    auto data = consumableData();
    auto a = data.entries().at(row);
    a.name = name;
    data.set(row, a);
    const int count = int(originalConsumables_->entries().size());
    const auto original =
        row < count ? originalConsumables_->entries()[row].name : addedConsumables_[row - count].name;
    if (name == original)
        consumableNames_.remove(row);
    else
        consumableNames_[row] = name;
    tables_.at(Table::Consumables)[row].name = decodeText(name);
    auto names = catalog_["CONSUMABLE_NAMES"].toObject();
    names[QString::number(row)] = decodeText(name);
    catalog_["CONSUMABLE_NAMES"] = names;
}
int Project::appendConsumableAsset(const ConsumableAsset &a, const QByteArray &description) {
    auto data = consumableData();
    const int id = nextContentId("consumables", int(data.entries().size()));
    if (id == data.entries().size())
        data.append(1, a.name);
    data.set(id, a);
    loadTexts();
    if (description.contains("\r\n"))
        throw Error("Consumable descriptions cannot contain a description delimiter");
    auto &bank = texts_["consumables"];
    if (id < records(Table::Consumables).size()) {
        auto rec = a.record;
        rec.replace(0, 4, this->record(Table::Consumables, id).original.first(4));
        replaceBytes(Table::Consumables, id, rec);
        setConsumableNameBytes(id, a.name);
        bank.entries[id].bytes = description;
        markContentDeleted("consumables", id, false);
        return id;
    }
    if (id > bank.entries.size())
        throw Error("Consumable descriptions disagree with the consumable table");
    addedConsumables_ << a;
    tables_.at(Table::Consumables).push_back({id, decodeText(a.name), a.record, a.record, -1});
    // TextBank 3 has 50 retail entries (0..44 consumables + 45..49 unused "Treasure." slots).
    // Overwrite 45..49 in place; append for 50..254 so bank.entries[id] maps 1:1 with consumable ID.
    if (id < bank.entries.size())
        bank.entries[id].bytes = description;
    else
        bank.entries.push_back({description, description});
    auto names = catalog_["CONSUMABLE_NAMES"].toObject();
    names[QString::number(id)] = decodeText(a.name);
    catalog_["CONSUMABLE_NAMES"] = names;
    return id;
}
int Project::appendConsumable(int source, const QString &name) {
    if (source < 1 || source >= records(Table::Consumables).size() ||
        contentDeleted("consumables", source))
        throw Error("Choose an existing nonempty consumable as the template");
    auto next = *this;
    next.loadTexts();
    next.loadIconArtwork();
    next.loadConsumableEffects();
    auto data = next.consumableData();
    auto asset = data.entries()[source];
    asset.name = encodeItemName(name);
    const QByteArray desc = source < next.texts_["consumables"].entries.size()
                                ? next.texts_["consumables"].entries[source].bytes
                                : QByteArray{};
    const int id = next.appendConsumableAsset(asset, desc);
    if (next.icons_->consumableCount() + 1 == id)
        next.icons_->appendConsumable(source);
    else
        next.icons_->setWords(quint16(0x200 | id), next.icons_->words(quint16(0x200 | source)));
    if (next.consumableEffects_) {
        if (ConsumableTree::supported(source)) {
            const auto tree = next.consumableEffects_->tree(source);
            if (!tree.isEmpty())
                next.consumableEffects_->setTree(id, tree);
        }
        const QString srcKey = QString::number(source);
        if (next.consumableEffects_->visuals().contains(srcKey))
            next.consumableEffects_->setVisual(id, next.consumableEffects_->visuals()[srcKey].toObject());
    }
    *this = std::move(next);
    return id;
}
int Project::createConsumable(const QString &name) {
    auto next = *this;
    next.loadTexts();
    next.loadIconArtwork();
    next.loadConsumableEffects();
    ConsumableAsset asset{QByteArray(12, 0), encodeItemName(name)};
    put8(asset.record, 4, 0);    // Category: Curative
    put8(asset.record, 5, 0);    // Carryable in squad pack
    put16(asset.record, 6, 100); // Nonzero price avoids divide-by-zero in shops
    put8(asset.record, 8, 1);    // Target mode: Character
    put8(asset.record, 9, 1);    // Use flags: Usable in Army menu
    const int id = next.appendConsumableAsset(asset, {});
    if (next.icons_->consumableCount() + 1 == id)
        next.icons_->appendConsumable(1);
    else
        next.icons_->setWords(quint16(0x200 | id), next.icons_->words(quint16(0x200 | 1)));
    if (next.consumableEffects_) {
        const QJsonArray starter{QJsonObject{
            {"type", "if"},
            {"condition", QJsonObject{{"type", "alive"}, {"value", 1}, {"not", false}}},
            {"then", QJsonArray{QJsonObject{{"type", "heal"}, {"minimum", 100}, {"maximum", 100}}}},
            {"else", QJsonArray{}}}};
        next.consumableEffects_->setTree(id, starter);
    }
    *this = std::move(next);
    return id;
}
QByteArray encodeClassName(const QString &name) {
    if (name.trimmed().isEmpty())
        throw Error("Enter a class name");
    const auto lines = name.split('\n');
    if (lines.size() > 2)
        throw Error("Class names support at most two lines");
    QVector<QByteArray> encoded;
    for (const auto &line : lines) {
        if (line.trimmed().isEmpty())
            throw Error("Class name lines cannot be empty");
        QByteArray bytes;
        for (const auto character : line) {
            if (character.unicode() < 32 || character.unicode() > 126)
                throw Error("Use printable game characters in class names");
            bytes.append(char(character.unicode()));
        }
        encoded.push_back(bytes);
    }
    // All seven two-line retail names use this native name framing.
    return encoded.size() == 1 ? encoded[0]
                               : QByteArray(1, 0x0e) + encoded[0] + QByteArray::fromHex("1063") +
                                     encoded[1] + QByteArray(1, 0x0f);
}
const ClassAsset &Project::classAsset(int row) const {
    record(Table::Classes, row);
    if (!originalClasses_)
        throw Error("This ROM's class names need a supported source layout before editing");
    if (replacedClassAssets_.contains(row)) return replacedClassAssets_.constFind(row).value();
    const auto originalCount = originalClasses_->entries().size();
    return row < originalCount ? originalClasses_->entries()[row]
                               : addedClasses_[row - originalCount];
}
QByteArray Project::classNameBytes(int row) const {
    return classNames_.value(row, classAsset(row).name);
}
void Project::setClassNameBytes(int row, const QByteArray &name) {
    classNameBytes(row);
    auto candidate = classData();
    auto entry = candidate.entries()[row];
    entry.name = name;
    candidate.set(row, entry);
    if (name == classAsset(row).name)
        classNames_.remove(row);
    else
        classNames_[row] = name;
    tables_.at(Table::Classes)[row].name =
        project_detail::classLabel(catalog_["CLASS_LABELS"].toObject(), row, decodeText(name));
    auto names = catalog_["CLASS_NAMES"].toObject();
    names[QString::number(row)] = tables_.at(Table::Classes)[row].name;
    catalog_["CLASS_NAMES"] = names;
}
PersonalNames Project::personalNames() const {
    if (!originalClasses_) throw Error("Personal names require a supported class table");
    return personalNames_.value_or(originalClasses_->personalNames());
}
void Project::loadNameTables() {if(!nameTables_)nameTables_.emplace(rom_);}
void Project::setNameTables(const QJsonObject &object) {
    loadNameTables();auto next=*nameTables_;next.apply(object);
    for(int id=1;id<45;++id)if(!consumableNameModified(id))tables_.at(Table::Consumables)[id].name=next.consumableName(id);
    auto labels=catalog_["CONSUMABLE_NAMES"].toObject();
    for(int id=1;id<45;++id)if(!consumableNameModified(id))labels[QString::number(id)]=next.consumableName(id);
    catalog_["CONSUMABLE_NAMES"]=labels;nameTables_=std::move(next);
}
void Project::setPersonalNames(const QJsonObject &value) {
    auto next = personalNames(); next.apply(value);
    if (next.json() == originalClasses_->personalNames().json()) personalNames_.reset();
    else personalNames_ = std::move(next);
}
ClassData Project::classData() const {
    if (!originalClasses_) {
        if (rom_.revision() == 1) {
            QVector<QByteArray> recs;
            const auto &rows = tables_.at(Table::Classes);
            recs.reserve(rows.size());
            for (const auto &r : rows)
                recs.push_back(r.bytes);
            return ClassData::fromRecords(recs, rom_.bytes().mid(0x5cedc, 7));
        }
        throw Error("Class data requires a supported source layout");
    }
    auto result = *originalClasses_;
    result.setPersonalNames(personalNames());
    for (const auto &asset : addedClasses_) {
        const auto id = result.append(0, asset.name);
        result.set(id, asset);
    }
    const auto &records = tables_.at(Table::Classes);
    if (records.size() != result.entries().size())
        throw Error("Class record and asset counts disagree");
    for (int id = 0; id < records.size(); ++id) {
        auto entry = classAsset(id);
        entry.record = records[id].bytes;
        entry.name = classNameBytes(id);
        result.set(id, entry);
    }
    if (army_)
        army_->applyRoutes(result);
    result.setMovementPriority(movementTypes_.priorityBytes());
    return result;
}
int Project::classDescriptionIndex(int classId) {
    if (classId < 0 || classId > 255)
        throw Error("Class ID is outside its byte-sized representation");
    return classId < 165 ? classId : classId + 60;
}
int Project::appendClassAsset(const ClassAsset &asset, const QByteArray &description,
                              int promotionTemplate) {
    auto classes = classData();
    const auto id = nextContentId("classes", int(classes.entries().size()));
    if (id==classes.entries().size()) classes.append(0,asset.name);
    classes.set(id, asset);
    if (description.contains("\r\n"))
        throw Error("Class descriptions cannot contain a description delimiter");
    loadTexts();
    loadPromotion();
    auto &bank = texts_["classes"];
    if (id < records(Table::Classes).size()) {
        auto replacement=asset;replacement.record.replace(0,4,record(Table::Classes,id).original.first(4));
        replacedClassAssets_[id]=replacement;
        replaceBytes(Table::Classes,id,replacement.record);setClassNameBytes(id,asset.name);
        bank.entries[classDescriptionIndex(id)].bytes=description;
        promotion_->growToClassCount(int(records(Table::Classes).size()));
        promotion_->gates.replace(id*8,8,promotion_->gates.mid(promotionTemplate*8,8));
        promotion_->masks[id]=promotion_->masks[promotionTemplate];
        promotion_->flags[id]=promotion_->flags[promotionTemplate];
        auto assignments=promotion_->families["assignments"].toArray();assignments[id]=assignments[promotionTemplate];
        promotion_->families["assignments"]=assignments;
        auto names=personalNames();names.assign(id,-1);setPersonalNames(names.json());
        markContentDeleted("classes",id,false);
        return id;
    }
    if (bank.entries.size() != classDescriptionIndex(id) ||
        (promotion_->classCount() != 81 && promotion_->classCount() != id))
        throw Error("Class, description and promotion counts disagree");
    if (promotion_->appendClass(promotionTemplate) != id)
        throw Error("Promotion append produced a different class ID");
    addedClasses_.push_back(asset);
    bank.entries.push_back({description, description});
    auto &rows = tables_.at(Table::Classes);
    rows.push_back({id, decodeText(asset.name), asset.record, asset.record, -1});
    auto names = catalog_["CLASS_NAMES"].toObject();
    names[QString::number(id)] = rows.last().name;
    catalog_["CLASS_NAMES"] = names;
    return id;
}
int Project::appendClass(int templateId, const QString &name, bool promotable,
                         std::optional<bool> equipmentSetListed) {
    if (templateId < 1 || templateId >= records(Table::Classes).size() || contentDeleted("classes", templateId))
        throw Error("Choose an existing nonempty class as the template");
    auto candidate = *this;
    candidate.loadTexts();
    auto classes = candidate.classData();
    const int id = candidate.nextContentId("classes", int(classes.entries().size()));
    auto asset=classes.entries()[templateId];asset.name=encodeClassName(name);
    if (!u8(asset.record,69) && (templateId==10 || templateId==25 || templateId==123)) put8(asset.record,69,quint8(templateId));
    const auto sourceText = classDescriptionIndex(templateId);
    const auto &bank = candidate.texts_["classes"];
    if (sourceText >= bank.entries.size())
        throw Error("The template class description is missing");
    candidate.appendClassAsset(asset, bank.entries[sourceText].bytes, templateId);
    if (!promotable) {
        candidate.promotion_->assign(id, 0);
        candidate.promotion_->setMask(id, 0);
        candidate.promotion_->setEquipmentSetListed(id, equipmentSetListed.value_or(false));
    } else if (equipmentSetListed.has_value()) {
        candidate.promotion_->setEquipmentSetListed(id, *equipmentSetListed);
    }
    candidate.copyClassVisuals(templateId, id);
    auto names = candidate.personalNames();
    names.assign(id, names.assignment(templateId));
    candidate.setPersonalNames(names.json());
    candidate.loadTools();
    candidate.tools_->copyClassAffinity(templateId, id);
    candidate.loadEncounters();
    candidate.encounters_->copyClassPersuasion(templateId, id);
    *this = std::move(candidate);
    return id;
}
int Project::createClass(const QString &name) {
    auto candidate = *this;
    const int id = candidate.nextContentId("classes", int(candidate.records(Table::Classes).size()));
    // The starter uses existing visuals, but no existing class's gameplay record.
    ClassAsset asset{QByteArray(72, 0), candidate.classData().entries()[5].appearance,
                     encodeClassName(name), 0, candidate.classAsset(5).fieldSpriteSlot, 0x30};
    put8(asset.record, ClassData::unitSizeOffset, 1);
    put16(asset.record, 8, 1); // Nonzero starting HP and six base stats.
    for (int offset = 12; offset <= 32; offset += 4)
        put16(asset.record, offset, 1);
    put8(asset.record, 35, 50);
    put8(asset.record, 36, 50);
    put8(asset.record, 44, 2); // Plain movement.
    put8(asset.record, 65, quint8(id));
    put8(asset.record, 66, 255); // No automatic growth-class transitions.
    put8(asset.record, 67, quint8(id));
    put8(asset.record, 68, 255);
    put8(asset.record, 70, 255); // Random / no fixed element.
    candidate.appendClassAsset(asset, {}, 0);
    for (int field = 0; field < 8; ++field)
        candidate.promotion_->setGate(id, field, field == 7 ? 100 : 0);
    candidate.promotion_->assign(id, 0);
    candidate.promotion_->setMask(id, 0); // None until explicitly assigned.
    candidate.promotion_->flags[id] = 0;
    candidate.copyClassVisuals(5, id);
    *this = std::move(candidate);
    return id;
}
void Project::copyClassVisuals(int sourceId, int targetId) {
    loadAnimationRoutes();
    animationRoutes_->cloneClass(sourceId, targetId);
    animationSequences_->cloneClass(sourceId, targetId);
    loadAnimationOverrides();
    if(animationOverrides_->available()) {
        QJsonArray entries;
        for (const auto &v:animationOverrides_->entries()) if (v.toObject()["classId"].toInt()!=targetId) entries.append(v);
        for(const auto &value:animationOverrides_->entries()) {
            auto row=value.toObject();
            if(row["classId"].toInt()==sourceId){row["classId"]=targetId;entries<<row;}
        }
        if(entries!=animationOverrides_->entries())animationOverrides_->setEntries(entries,rom_,classData(),*animationRoutes_);
    } else {
        for(const auto &row:animationOverrides_->image().rows())
            if(row[0]==sourceId)throw Error("This template has advanced animation overrides that cannot be copied to a new class; choose a template with an editable animation assignment");
    }
    if (replacedClassAssets_.contains(targetId)) {
        loadArmyArtwork();loadAvatarArtwork();
        if (army_->routes().contains(targetId)) {
            auto data=classData();
            const auto source=data.entries()[sourceId];
            army_->setRoute(data,targetId,ArmyArtwork::classLane(source),ArmyArtwork::classModel(source));
        }
    }
    if (army_ && army_->routes().contains(sourceId)) {
        const auto route = army_->routes()[sourceId];
        army_->setRoute(classData(), targetId, route.lane, route.model);
    }
    if (avatars_) {
        const auto current = classData();
        for (int selector = 0; selector < 2; ++selector) {
            const auto words = avatars_->words(current, sourceId, selector);
            avatars_->restore(targetId, selector);
            if (!words.isEmpty())
                avatars_->setWords(current, targetId, selector, words);
        }
    }
}
} // namespace lordly
