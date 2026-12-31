#include "engine/project.h"
#include "engine/agent_activity.h"
#include "engine/deleted_content.h"
#include "engine/project_archive.h"
#include "engine/scene_import.h"
#include "rebuild/user_patches.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QVersionNumber>
#include <QtZlib/zlib.h>
#include <optional>
#include <utility>

namespace lordly {
QJsonObject Project::manifest() const {
    auto result = retained_;
    result["format"] = "LordlyCaliberProject";
    result["version"] = 1;
    result["editorVersion"] = QStringLiteral(LORDLY_VERSION);
    result["sourceSha256"] = QString::fromLatin1(runtimeRom().sha256Hex());
    result["sourcePath"] = rom_.sourcePath();
    QJsonObject edits;
    for (const auto &[table, records] : tables_) {
        QJsonObject rows;
        for (const auto &r : records)
            if (r.original != r.bytes)
                rows[QString::number(r.id)] = QString::fromLatin1(r.bytes.toHex());
        edits[tableKey(table)] = rows;
    }
    result["records"] = edits;
    if (attacks_ && attacks_->modified()) result["attacks"] = attacks_->json();
    else result.remove("attacks");
    if (!rom_.revision() && movementTypes_.modified()) result["movementTypes"] = movementTypes_.json();
    else result.remove("movementTypes");
    if (originalItems_ && weaponTypes_.names() != originalItems_->weaponTypes().names())
        result["weaponTypes"] = weaponTypes_.names();
    else result.remove("weaponTypes");
    result["spriteLibrary"] = sprites_.json();
    if (categoryIcons_ && categoryIcons_->modified())
        result["categoryIcons"] = categoryIcons_->json();
    else
        result.remove("categoryIcons");
    if(icons_ && (icons_->modified() || legacy_["patches"].toObject()["art"].toObject().contains("icons")))
        result["iconArtwork"]=icons_->json();
    else result.remove("iconArtwork");
    if(avatars_ && (avatars_->modified() || legacy_["patches"].toObject()["art"].toObject().contains("avatars")))
        result["avatarArtwork"]=avatars_->json();
    else result.remove("avatarArtwork");
    if(army_ && (army_->modified() || legacy_["patches"].toObject()["art"].toObject().contains("armySprites")))
        result["armyArtwork"]=army_->json();
    else result.remove("armyArtwork");
    if (combat_ && (combat_->modified() || legacy_["patches"].toObject()["art"].toObject().contains("animations")))
        result["combatArtwork"] = combat_->json();
    else result.remove("combatArtwork");
    if (animationRoutes_ && (animationRoutes_->modified() || !addedClasses_.isEmpty())) result["animationRoutes"]=animationRoutes_->json();
    else result.remove("animationRoutes");
    if(animationOverrides_&&(animationOverrides_->modified()||legacy_["patches"].toObject().contains("combatAnimationOverrides")))result["animationOverrides"]=animationOverrides_->json();
    else result.remove("animationOverrides");
    if(animationSequences_&&(animationSequences_->modified()||legacyAnimationSequencesImported_))result["animationSequences"]=animationSequences_->json();
    else result.remove("animationSequences");
    QJsonArray newItems;
    for (int i = 0; i < addedItems_.size(); ++i) {
        const auto &a = addedItems_[i];
        const int id = int(originalItems_->entries().size()) + i;
        newItems << QJsonObject{
            {"record", QString::fromLatin1(a.record.toHex())},
            {"name", QString::fromLatin1(a.name.toHex())},
            {"description", QString::fromLatin1(texts_["items"].entries[id].original.toHex())}};
    }
    if (newItems.isEmpty())
        result.remove("addedItems");
    else
        result["addedItems"] = newItems;
    QJsonObject itemNames;
    for (auto it = itemNames_.begin(); it != itemNames_.end(); ++it)
        itemNames[QString::number(it.key())] = QString::fromLatin1(it.value().toHex());
    if (itemNames.isEmpty())
        result.remove("itemNames");
    else
        result["itemNames"] = itemNames;
    QJsonArray newConsumables;
    for (int i = 0; i < addedConsumables_.size(); ++i) {
        const auto &a = addedConsumables_[i];
        const int id = int(originalConsumables_->entries().size()) + i;
        const QByteArray desc =
            (texts_.contains("consumables") && id < texts_["consumables"].entries.size())
                ? (id < 50 ? texts_["consumables"].entries[id].bytes
                           : texts_["consumables"].entries[id].original)
                : QByteArray{};
        newConsumables << QJsonObject{
            {"record", QString::fromLatin1(a.record.toHex())},
            {"name", QString::fromLatin1(a.name.toHex())},
            {"description", QString::fromLatin1(desc.toHex())}};
    }
    if (newConsumables.isEmpty())
        result.remove("addedConsumables");
    else
        result["addedConsumables"] = newConsumables;
    QJsonObject consumableNames;
    for (auto it = consumableNames_.begin(); it != consumableNames_.end(); ++it)
        consumableNames[QString::number(it.key())] = QString::fromLatin1(it.value().toHex());
    if (consumableNames.isEmpty())
        result.remove("consumableNames");
    else
        result["consumableNames"] = consumableNames;
    QJsonArray additions;
    for (int i = 0; i < addedClasses_.size(); ++i) {
        const auto &asset = addedClasses_[i];
        const auto id = int(originalClasses_->entries().size()) + i;
        additions << QJsonObject{
            {"record", QString::fromLatin1(asset.record.toHex())},
            {"appearance", QString::fromLatin1(asset.appearance.toHex())},
            {"fieldSpriteSlot", asset.fieldSpriteSlot},
            {"namedAlias", asset.namedAlias},
            {"classFlags", asset.classFlags},
            {"name", QString::fromLatin1(asset.name.toHex())},
            {"description",
             QString::fromLatin1(
                 texts_["classes"].entries[classDescriptionIndex(id)].original.toHex())}};
    }
    if (additions.isEmpty())
        result.remove("addedClasses");
    else
        result["addedClasses"] = additions;
    if (deletedContent_.isEmpty() && readDeletedContent(rom_).isEmpty()) result.remove("deletedContent");
    else result["deletedContent"]=deletedContent_;
    QJsonObject replaced;
    for (auto it=replacedClassAssets_.begin();it!=replacedClassAssets_.end();++it)
        replaced[QString::number(it.key())]=QJsonObject{{"name",QString::fromLatin1(it->name.toHex())},{"appearance",QString::fromLatin1(it->appearance.toHex())},{"fieldSpriteSlot",it->fieldSpriteSlot},{"namedAlias",it->namedAlias},{"classFlags",it->classFlags}};
    if (replaced.isEmpty()) result.remove("replacedClassAssets");else result["replacedClassAssets"]=replaced;
    if (personalNames_) result["personalNames"] = personalNames_->json();
    else result.remove("personalNames");
    if (nameTables_ && nameTables_->modified()) result["nameTables"]=nameTables_->json();
    else result.remove("nameTables");
    QJsonObject names;
    for (auto it = classNames_.begin(); it != classNames_.end(); ++it)
        names[QString::number(it.key())] = QString::fromLatin1(it.value().toHex());
    if (names.isEmpty())
        result.remove("classNames");
    else
        result["classNames"] = names;
    QJsonObject descriptions;
    for (auto bank = texts_.begin(); bank != texts_.end(); ++bank) {
        QJsonObject rows;
        for (int i = 0; i < bank->entries.size(); ++i)
            if (bank->entries[i].bytes != bank->entries[i].original)
                rows[QString::number(i)] = QString::fromLatin1(bank->entries[i].bytes.toHex());
        if (!rows.isEmpty())
            descriptions[bank.key()] = rows;
    }
    result["descriptions"] = descriptions;
    if (promotion_ && promotion_->modified())
        result["promotion"] = promotion_->json();
    else
        result.remove("promotion");
    if (dayNightTransforms_.modified())
        result["dayNightTransforms"] = dayNightTransforms_.json();
    else
        result.remove("dayNightTransforms");
    if (!legacy_.isEmpty()) {
        auto legacy = legacy_;
        auto patches = legacy["patches"].toObject();
        // The canonical library carries these pixels, including deletion intent.
        // Retaining a second raw-RGBA copy can exceed the project size budget.
        patches.remove("spriteLibrary");
        legacy["patches"] = patches;
        result["legacyImport"] = legacy;
    }
    if (shops_ &&
        (shops_->modified() || !legacy_["patches"].toObject()["shops"].toObject().isEmpty() ||
         legacy_["rebuild_owners"].toObject()["shop_memberships"].toBool()))
        result["shops"] = shops_->json();
    else
        result.remove("shops");
    if (tools_ &&
        (tools_->modified() ||
         legacy_["patches"].toObject()["tools"].toObject().contains("experience-size-scale") ||
         legacy_["rebuild_owners"].toObject().contains("experience_scale_percent") ||
         legacy_["patches"].toObject()["tools"].toObject().contains("cf-army-counter") ||
         legacy_["rebuild_owners"].toObject().contains("chaos_frame_counter") ||
         legacy_["patches"].toObject()["tools"].toObject().contains("character-card-luck") ||
         legacy_["patches"].toObject()["tools"].toObject().contains("squad-menu-alignment") ||
         legacy_["rebuild_owners"].toObject().contains("character_card_luck") ||
         legacy_["rebuild_owners"].toObject().contains("squad_menu_alignment") ||
         legacy_["patches"].toObject()["tools"].toObject().contains("high-attack-streamsplit") ||
         legacy_["rebuild_owners"].toObject().contains("high_attack_streamsplit")))
        result["tools"] = tools_->json();
    else
        result.remove("tools");
    if (consumableEffects_ &&
        (consumableEffects_->modified() ||
         !legacy_["patches"].toObject()["consumableEffects"].toObject().isEmpty()))
        result["consumableEffects"] = consumableEffects_->json();
    else
        result.remove("consumableEffects");
    if (encounters_ && (encounters_->modified() ||
                        !legacy_["patches"].toObject()["creatureDrops"].toObject().isEmpty() ||
                        !legacy_["patches"].toObject()["neutral_encounters"].toObject().isEmpty() ||
                        !legacy_["patches"].toObject()["neutral_global_rate"].toObject().isEmpty()))
        result["encounters"] = encounters_->json();
    else
        result.remove("encounters");
    const auto oldPatches = legacy_["patches"].toObject();
    if (scenarios_ &&
        (scenarios_->modified() || oldPatches["scenario"].isObject() ||
         oldPatches["squadOverrides"].isObject() || oldPatches["squad_overrides"].isObject()))
        result["scenarios"] = scenarios_->json();
    else
        result.remove("scenarios");
    if (portalSpawner_ && portalSpawner_->modified())
        result["portalSpawner"] = portalSpawner_->json();
    else
        result.remove("portalSpawner");
    if (customMusic_ && (customMusic_->modified() || !customMusic_->isEmpty()))
        result["customMusic"] = customMusic_->json();
    else
        result.remove("customMusic");
    if (graduationOath_ && graduationOath_->modified())
        result["graduationOath"] = graduationOath_->json();
    else
        result.remove("graduationOath");
    if (scenarioBattlefields_.isEmpty()) result.remove("scenarioBattlefields");
    else result["scenarioBattlefields"] = scenarioBattlefields_;
    if(training_ && training_->modified()) result["training"]=training_->json();
    else result.remove("training");
    if (world_ && (world_->modified() || oldPatches["scenario"].isObject()))
        result["world"] = world_->json();
    else
        result.remove("world");
    if(campaignMap_ && campaignMap_->changedNodes()) result["campaignMap"]=campaignMap_->json();
    else result.remove("campaignMap");
    if(mapEdits_ && mapEdits_->modified())result["mapEdits"]=mapEdits_->json();
    else result.remove("mapEdits");
    if (dialogues_ && (dialogues_->modified() || legacyScenesImported_))
        result["dialogues"] = dialogues_->json();
    else
        result.remove("dialogues");
    if (scenePrograms_ && (scenePrograms_->modified() || legacyScenesImported_))
        result["scenePrograms"] = scenePrograms_->json();
    else
        result.remove("scenePrograms");
    if (sceneEvents_ && (sceneEvents_->modified() || legacyScenesImported_))
        result["sceneEvents"] = sceneEvents_->json();
    else
        result.remove("sceneEvents");
    if (legacyScenesImported_)
        result["legacySceneImportVersion"] = 1;
    else
        result.remove("legacySceneImportVersion");
    return result;
}
void Project::applyManifest(const QJsonObject &object, SourcePolicy sourcePolicy) {
    rejectBrowserScenes(object);
    if (object.contains("agentActivity"))
        validateAgentActivity(object["agentActivity"]);
    if (object.contains("codePatches")) validateUserPatches(object["codePatches"]);
    const QString savedEditorVersion = object.value("editorVersion").toString().trimmed();
    if (object.value("format") != "LordlyCaliberProject")
        throw Error("Unsupported native project format");
    const int formatVersion = object.value("version").toInt();
    if (formatVersion != 1) {
        if (formatVersion > 1) {
            const QString savedBy =
                savedEditorVersion.isEmpty()
                    ? QString()
                    : QString(" (saved by Lordly Caliber %1)").arg(savedEditorVersion);
            throw Error(
                QString("This project uses format version %1%2, which is newer than this build (%3). "
                        "Update Lordly Caliber to open it.")
                    .arg(formatVersion)
                    .arg(savedBy, QStringLiteral(LORDLY_VERSION)));
        }
        throw Error("Unsupported native project format");
    }
    const auto sourceHash = object.value("sourceSha256").toString().toLatin1().toLower();
    if (sourceHash.size() != 64 || QByteArray::fromHex(sourceHash).toHex() != sourceHash)
        throw Error("Invalid project source ROM fingerprint");
    // An explicit import changes only source identity policy. All data validation
    // still runs on a candidate, so a failed import cannot replace the open project.
    if (sourcePolicy == SourcePolicy::RequireMatch && sourceHash != runtimeRom().sha256Hex())
        throw Error("Project requires a different source ROM");
    if (!object.value("records").isObject())
        throw Error("Project records must be an object");
    auto candidate = Project::fromRom(runtimeRom(), catalog_);
    if (!savedEditorVersion.isEmpty()) {
        const auto savedVer = QVersionNumber::fromString(savedEditorVersion);
        const auto currentVer = QVersionNumber::fromString(QStringLiteral(LORDLY_VERSION));
        if (!savedVer.isNull() && !currentVer.isNull() &&
            QVersionNumber::compare(savedVer, currentVer) > 0) {
            candidate.importWarnings_
                << QString("This project was saved by Lordly Caliber %1, which is newer than this "
                           "build (%2). Update to the latest release to avoid missing features or "
                           "incompatibilities.")
                       .arg(savedEditorVersion, QStringLiteral(LORDLY_VERSION));
        }
    }
    if (object.contains("scenarioBattlefields")) {
        if (!object["scenarioBattlefields"].isArray()) throw Error("Invalid custom battlefield directory");
        candidate.setScenarioBattlefields(object["scenarioBattlefields"].toArray());
    }
    const auto inheritedDeleted=candidate.deletedContent_;candidate.deletedContent_={};
    if (attacks_) candidate.loadAttacks();
    if (object.contains("attacks")) {
        if (!object["attacks"].isObject()) throw Error("Attacks must be an object");
        candidate.setAttacks(object["attacks"].toObject());
    }
    if (object.contains("movementTypes")) {
        if (!object["movementTypes"].isObject()) throw Error("Movement types must be an object");
        candidate.setMovementTypes(object["movementTypes"].toObject());
    }
    if (object.contains("weaponTypes")) {
        if (!object["weaponTypes"].isObject()) throw Error("Weapon types must be an object");
        candidate.setWeaponTypes(object["weaponTypes"].toObject());
    }
    if (!texts_.isEmpty())
        candidate.loadTexts();
    if (promotion_)
        candidate.loadPromotion();
    if (shops_)
        candidate.loadShops();
    if (consumableEffects_)
        candidate.loadConsumableEffects();
    if (tools_)
        candidate.loadTools();
    if(icons_)candidate.loadIconArtwork();
    if (categoryIcons_)
        candidate.loadCategoryIcons();
    if(avatars_)candidate.loadAvatarArtwork();
    if(army_)candidate.loadArmyArtwork();
    if (encounters_)
        candidate.loadEncounters();
    if (scenarios_)
        candidate.loadScenarios();
    if(training_) candidate.loadTraining();
    if (world_)
        candidate.loadWorld();
    if(mapEdits_)candidate.loadMapEdits();
    if (dialogues_)
        candidate.loadDialogues();
    if (scenePrograms_)
        candidate.loadScenePrograms();
    if (object.contains("addedClasses") && !object["addedClasses"].isArray())
        throw Error("Added classes must be an array");
    QMap<int,int> legacyClassTemplates;
    const auto restoreClassLookups = [&](const QJsonObject &row, ClassAsset &asset, int id,
                                         bool reused) {
        legacyClassTemplates.remove(id);
        const int alias = row.value("namedAlias").toInt(0);
        if (row.contains("namedAlias") && (row["namedAlias"].toInt(-1) < 0 || alias > 255))
            throw Error("Invalid saved promotion class alias");
        asset.namedAlias = quint8(alias);
        const bool hasSavedFlags = row.contains("classFlags");
        if (hasSavedFlags) {
            const int fl = row["classFlags"].toInt(-1);
            if (fl < 0 || fl > 255)
                throw Error("Invalid saved class flags");
            asset.classFlags = quint8(fl);
        }
        if (row.contains("fieldSpriteSlot")) {
            const int slot = row["fieldSpriteSlot"].toInt(-1);
            if (slot < 0 || slot > 80)
                throw Error("Invalid saved squad leader sprite slot");
            asset.fieldSpriteSlot = quint8(slot);
            if (!hasSavedFlags && asset.record.size() == 72) {
                const auto &originals = candidate.originalClasses_->entries();
                const int related = u8(asset.record, 69);
                if (related >= 1 && related < originals.size())
                    asset.classFlags = originals[related].classFlags;
                else
                    asset.classFlags = 0x30;
            }
            return;
        }
        // Older copies retained the template's original name pointer, including
        // when the user edited the clone's displayed name or gameplay fields.
        if (asset.record.size() != 72) return; // The class validator reports the malformed record.
        const auto &originals = candidate.originalClasses_->entries();
        const auto pointer = u32(asset.record, 0);
        if (!reused && !pointer && asset.appearance == originals[5].appearance) {
            asset.fieldSpriteSlot = originals[5].fieldSpriteSlot; // Blank-class starter visuals.
            return;
        }
        QSet<int> spriteSlots;
        QVector<int> matches;
        int best = 0;
        for (int sourceId = 1; sourceId < originals.size(); ++sourceId) {
            const auto &source = originals[sourceId];
            // Reusing an ID retained its former name pointer. Only the
            // remaining record bytes identify the replacement's template.
            const bool sameRecord = source.record.sliced(4) == asset.record.sliced(4);
            if (reused ? !sameRecord : u32(source.record, 0) != pointer) continue;
            const int rank = 1 + int(source.appearance == asset.appearance) +
                             2 * int(sameRecord);
            if (rank < best) continue;
            if (rank > best) {
                matches.clear();
                spriteSlots.clear();
                best = rank;
            }
            matches.append(sourceId);
            spriteSlots.insert(source.fieldSpriteSlot);
        }
        if (matches.size() == 1) {
            legacyClassTemplates[id] = matches.first();
            if (!row.contains("namedAlias")) asset.namedAlias = originals[matches.first()].namedAlias;
            if (!hasSavedFlags) asset.classFlags = originals[matches.first()].classFlags;
        } else if (!hasSavedFlags) {
            const int related = u8(asset.record, 69);
            asset.classFlags = (related >= 1 && related < originals.size())
                                   ? originals[related].classFlags
                                   : quint8(0x30);
        }
        if (spriteSlots.size() == 1)
            asset.fieldSpriteSlot = quint8(*spriteSlots.begin());
        else
            candidate.importWarnings_ << QString("Could not identify the original field sprite for %1 in this older project.").arg(decodeText(asset.name));
    };
    for (const auto &value : object["addedClasses"].toArray()) {
        if (!value.isObject())
            throw Error("Invalid added class");
        const auto row = value.toObject();
        auto raw = [&](const QString &field) {
            const auto hex = row[field].toString().toLatin1();
            const auto bytes = QByteArray::fromHex(hex);
            if (!row[field].isString() || bytes.toHex() != hex.toLower())
                throw Error("Invalid added class " + field);
            return bytes;
        };
        ClassAsset asset{raw("record"), raw("appearance"), raw("name"), 0};
        restoreClassLookups(row, asset, int(candidate.records(Table::Classes).size()), false);
        candidate.appendClassAsset(asset, raw("description"), 0);
    }
    if (object.contains("addedItems") && !object["addedItems"].isArray())
        throw Error("Added items must be an array");
    for (const auto &value : object["addedItems"].toArray()) {
        const auto row = value.toObject();
        auto raw = [&](const QString &key) {
            const auto hex = row[key].toString().toLatin1(), bytes = QByteArray::fromHex(hex);
            if (!row[key].isString() || bytes.toHex() != hex.toLower())
                throw Error("Invalid added item " + key);
            return bytes;
        };
        candidate.appendItemAsset({raw("record"), raw("name")}, raw("description"));
    }
    if (object.contains("itemNames") && !object["itemNames"].isObject())
        throw Error("Item names must be an object");
    const auto itemNames = object["itemNames"].toObject();
    for (auto it = itemNames.begin(); it != itemNames.end(); ++it) {
        bool ok = false;
        const int id = it.key().toInt(&ok);
        const auto hex = it.value().toString().toLatin1(), bytes = QByteArray::fromHex(hex);
        if (!ok || !it.value().isString() || bytes.toHex() != hex.toLower())
            throw Error("Invalid item name");
        candidate.setItemNameBytes(id, bytes);
    }
    if (object.contains("addedConsumables") && !object["addedConsumables"].isArray())
        throw Error("Added consumables must be an array");
    for (const auto &value : object["addedConsumables"].toArray()) {
        const auto row = value.toObject();
        auto raw = [&](const QString &key) {
            const auto hex = row[key].toString().toLatin1(), bytes = QByteArray::fromHex(hex);
            if (!row[key].isString() || bytes.toHex() != hex.toLower())
                throw Error("Invalid added consumable " + key);
            return bytes;
        };
        candidate.appendConsumableAsset({raw("record"), raw("name")}, raw("description"));
    }
    if (object.contains("consumableNames") && !object["consumableNames"].isObject())
        throw Error("Consumable names must be an object");
    const auto consumableNames = object["consumableNames"].toObject();
    for (auto it = consumableNames.begin(); it != consumableNames.end(); ++it) {
        bool ok = false;
        const int id = it.key().toInt(&ok);
        const auto hex = it.value().toString().toLatin1(), bytes = QByteArray::fromHex(hex);
        if (!ok || !it.value().isString() || bytes.toHex() != hex.toLower())
            throw Error("Invalid consumable name");
        candidate.setConsumableNameBytes(id, bytes);
    }
    auto edits = object.value("records").toObject();
    for (auto it = edits.begin(); it != edits.end(); ++it) {
        Table table;
        if (it.key() == "classes")
            table = Table::Classes;
        else if (it.key() == "items")
            table = Table::Items;
        else if (it.key() == "consumables")
            table = Table::Consumables;
        else
            throw Error("Unsupported project record type: " + it.key());
        if (!it.value().isObject())
            throw Error("Project record table must be an object");
        const auto rows = it.value().toObject();
        for (auto row = rows.begin(); row != rows.end(); ++row) {
            bool ok = false;
            int id = row.key().toInt(&ok);
            if (!ok)
                throw Error("Invalid project record ID");
            auto text = row.value().toString().toLatin1();
            auto bytes = QByteArray::fromHex(text);
            if (text.toLower() != bytes.toHex())
                throw Error("Invalid project record bytes");
            // Name addresses belong to the source ROM's allocations, not to the
            // authored stats. Keep the destination's address; names are imported
            // separately below and allocated normally during export.
            if (sourcePolicy == SourcePolicy::ImportIntoCurrentRom &&
                bytes.size() == candidate.record(table, id).bytes.size())
                bytes.replace(0, 4, candidate.record(table, id).original.first(4));
            candidate.replaceBytes(table, id, bytes);
        }
    }
    const auto replacements=object["replacedClassAssets"].toObject();
    for (auto it=replacements.begin();it!=replacements.end();++it) {
        bool ok;const int id=it.key().toInt(&ok);const auto row=it.value().toObject();
        if (!ok || id<165 || id>=candidate.records(Table::Classes).size()) throw Error("Invalid reused class ID");
        auto asset=candidate.classAsset(id);
        asset.name=QByteArray::fromHex(row["name"].toString().toLatin1());
        asset.appearance=QByteArray::fromHex(row["appearance"].toString().toLatin1());asset.namedAlias=0;
        asset.record=candidate.record(Table::Classes,id).bytes;
        restoreClassLookups(row,asset,id,true);
        auto data=candidate.classData();data.set(id,asset);
        candidate.replacedClassAssets_[id]=asset;candidate.setClassNameBytes(id,asset.name);
    }
    if (object.contains("classNames") && !object["classNames"].isObject())
        throw Error("Class names must be an object");
    const auto names = object["classNames"].toObject();
    for (auto it = names.begin(); it != names.end(); ++it) {
        bool ok = false;
        const auto id = it.key().toInt(&ok);
        const auto text = it.value().toString().toLatin1();
        const auto bytes = QByteArray::fromHex(text);
        if (!ok || !it.value().isString() || text.toLower() != bytes.toHex())
            throw Error("Invalid saved class name");
        candidate.setClassNameBytes(id, bytes);
    }
    if (object.contains("personalNames")) candidate.setPersonalNames(object["personalNames"].toObject());
    if (object.contains("nameTables")) candidate.setNameTables(object["nameTables"].toObject());
    else if (nameTables_) candidate.loadNameTables();
    candidate.retained_ = object;
    for (auto &bank : candidate.texts_)
        for (auto &entry : bank.entries)
            entry.bytes = entry.original;
    if (object.contains("descriptions") && !object["descriptions"].isObject())
        throw Error("Project descriptions must be an object");
    const auto descriptions = object.value("descriptions").toObject();
    for (auto bank = descriptions.begin(); bank != descriptions.end(); ++bank) {
        if (!bank.value().isObject())
            throw Error("Description bank must be an object");
        const auto rows = bank.value().toObject();
        for (auto row = rows.begin(); row != rows.end(); ++row) {
            bool ok = false;
            int id = row.key().toInt(&ok);
            auto hex = row.value().toString().toLatin1();
            auto bytes = QByteArray::fromHex(hex);
            if (!ok || !row.value().isString() || bytes.toHex() != hex.toLower())
                throw Error("Invalid saved description bytes");
            candidate.replaceTextBytes(bank.key(), id, bytes);
        }
    }
    candidate.legacy_ = object.value("legacyImport").toObject();
    if (object.contains("legacySceneImportVersion")) {
        if (object["legacySceneImportVersion"] != 1 || !object["scenePrograms"].isObject() ||
            !object["sceneEvents"].isObject() || !object["dialogues"].isObject())
            throw Error("Incomplete saved native conversion of browser scenes");
        candidate.legacyScenesImported_ = true;
    } else {
        rejectBrowserScenes(candidate.legacy_);
    }
    if (object.contains("categoryIcons")) {
        if (!object["categoryIcons"].isObject())
            throw Error("Invalid saved category icons");
        candidate.setCategoryIcons(object["categoryIcons"].toObject());
    }
    if(object.contains("iconArtwork")) {
        if(!object["iconArtwork"].isObject())throw Error("Invalid saved icon artwork");
        candidate.setIconArtwork(object["iconArtwork"].toObject());
    } else candidate.importLegacyIconArtwork(candidate.legacy_);
    if(object.contains("avatarArtwork")) {
        if(!object["avatarArtwork"].isObject())throw Error("Invalid saved portrait artwork");
        candidate.setAvatarArtwork(object["avatarArtwork"].toObject());
    } else candidate.importLegacyAvatarArtwork(candidate.legacy_);
    if(object.contains("armyArtwork")) {
        if(!object["armyArtwork"].isObject())throw Error("Invalid saved Army artwork");
        candidate.setArmyArtwork(object["armyArtwork"].toObject());
    } else candidate.importLegacyArmyArtwork(candidate.legacy_);
    const bool crossRomImport = sourcePolicy == SourcePolicy::ImportIntoCurrentRom;
    if (object.contains("combatArtwork")) {
        if (!object["combatArtwork"].isObject()) throw Error("Invalid saved combat artwork");
        if (crossRomImport) {
            try {
                candidate.setCombatArtwork(object["combatArtwork"].toObject());
            } catch (const Error &e) {
                candidate.combat_.reset();
                candidate.retained_.remove("combatArtwork");
                candidate.importWarnings_
                    << QString("Skipped saved combat artwork because it did not match this ROM "
                               "(%1). All other project edits were imported.")
                           .arg(QString::fromUtf8(e.what()));
            }
        } else {
            candidate.setCombatArtwork(object["combatArtwork"].toObject());
        }
    } else
        candidate.importLegacyCombatArtwork(candidate.legacy_);
    if (!crossRomImport && object.contains("animationSequences")) {
        if(!object["animationSequences"].isObject())throw Error("Invalid saved private animation sequences");
        candidate.loadAnimationSequences();candidate.animationSequences_->apply(object["animationSequences"].toObject());
        candidate.legacyAnimationSequencesImported_ = true;
    }
    if (object.contains("animationRoutes")) {
        if (!object["animationRoutes"].isObject())
            throw Error("Invalid saved animation routes");
        if (crossRomImport) {
            try {
                candidate.loadAnimationRoutes();
                auto next = *candidate.animationRoutes_;
                next.apply(object["animationRoutes"].toObject(), true);
                const int count = int(candidate.records(Table::Classes).size());
                for (auto it = next.edits().cbegin(); it != next.edits().cend(); ++it)
                    if (it.key() >= count)
                        throw Error("Animation assignment selects a class outside this project");
                for (int id : next.pending())
                    if (id >= count)
                        throw Error("Pending animation class is outside this project");
                for (int id = candidate.originalClasses_
                                  ? int(candidate.originalClasses_->entries().size())
                                  : count;
                     id < count; ++id)
                    if (!next.pending().contains(id))
                        next.entry(id);
                candidate.animationRoutes_ = std::move(next);
            } catch (const Error &e) {
                candidate.animationRoutes_.reset();
                candidate.retained_.remove("animationRoutes");
                if (candidate.originalItems_ && !candidate.addedItems_.isEmpty()) {
                    candidate.loadAnimationRoutes();
                    const int base = int(candidate.originalItems_->entries().size());
                    for (int i = 0; i < candidate.addedItems_.size(); ++i)
                        candidate.animationRoutes_->newEquipment(base + i);
                }
                candidate.importWarnings_
                    << QString("Skipped saved class-animation routes because they did not match "
                               "this ROM (%1). All other project edits were imported.")
                           .arg(QString::fromUtf8(e.what()));
            }
        } else {
            candidate.setAnimationRoutes(object["animationRoutes"].toObject());
        }
    } else if (!candidate.addedClasses_.isEmpty()) {
        candidate.loadAnimationRoutes();
        for (int added = 0; added < candidate.addedClasses_.size(); ++added) {
            const int id = int(candidate.originalClasses_->entries().size()) + added;
            const auto &record = candidate.addedClasses_[added].record;
            std::optional<AnimationRoutes::Entry> inherited;
            bool ambiguous = false;
            for (int source = 1; source < candidate.originalClasses_->entries().size(); ++source) {
                if (record != candidate.originalClasses_->entries()[source].record &&
                    record != candidate.record(Table::Classes, source).bytes)
                    continue;
                const auto entry = candidate.animationRoutes_->entry(source);
                if (inherited && *inherited != entry)
                    ambiguous = true;
                inherited = entry;
            }
            if (inherited && !ambiguous)
                candidate.animationRoutes_->setEntry(id, *inherited);
            else {
                candidate.animationRoutes_->requireAssignment(id);
                candidate.importWarnings_
                    << QString("Added class %1 has no saved animation template; choose its "
                               "animation source before export.")
                           .arg(id);
            }
        }
    }
    if (crossRomImport && object.contains("animationSequences")) {
        if (!object["animationSequences"].isObject())
            throw Error("Invalid saved private animation sequences");
        try {
            candidate.loadAnimationSequences();
            candidate.loadAnimationRoutes();
            auto next = *candidate.animationSequences_;
            next.apply(object["animationSequences"].toObject());
            next.validate(*candidate.animationRoutes_, int(candidate.records(Table::Classes).size()));
            candidate.animationSequences_ = std::move(next);
            candidate.legacyAnimationSequencesImported_ = true;
        } catch (const Error &e) {
            candidate.animationSequences_ = AnimationSequences::load(candidate.rom_);
            candidate.legacyAnimationSequencesImported_ = false;
            candidate.retained_.remove("animationSequences");
            candidate.importWarnings_
                << QString("Skipped saved private animation sequences because they referenced "
                           "modified animation handles from a different source ROM (%1). All "
                           "other project edits were imported.")
                       .arg(QString::fromUtf8(e.what()));
        }
    } else if (candidate.animationSequences_) {
        candidate.loadAnimationRoutes();
        candidate.animationSequences_->validate(*candidate.animationRoutes_,
                                                int(candidate.records(Table::Classes).size()));
    }
    if (object.contains("animationOverrides")) {
        if (!object["animationOverrides"].isObject()) throw Error("Invalid saved animation overrides");
        if (crossRomImport) {
            try {
                candidate.setAnimationOverrides(object["animationOverrides"].toObject());
            } catch (const Error &e) {
                candidate.animationOverrides_.reset();
                candidate.retained_.remove("animationOverrides");
                candidate.importWarnings_
                    << QString("Skipped saved animation overrides because they did not match this "
                               "ROM (%1). All other project edits were imported.")
                           .arg(QString::fromUtf8(e.what()));
            }
        } else {
            candidate.setAnimationOverrides(object["animationOverrides"].toObject());
        }
    } else candidate.importLegacyAnimationOverrides(candidate.legacy_);
    if (!object.contains("animationSequences")) candidate.importLegacyAnimationSequences(candidate.legacy_);
    candidate.validateAnimationAssignments();
    const auto spriteLibrary = object.contains("spriteLibrary")
                                   ? object["spriteLibrary"]
                                   : candidate.legacy_["patches"].toObject().value("spriteLibrary");
    if (!spriteLibrary.isUndefined() && !spriteLibrary.isNull()) {
        if (!spriteLibrary.isObject())
            throw Error("Invalid saved sprite library");
        candidate.sprites_ = SpriteLibrary::fromJson(spriteLibrary.toObject());
    }
    if (!object["records"].toObject().contains("consumables"))
        candidate.importLegacyConsumables(candidate.legacy_);
    if (object.contains("shops")) {
        if (!object["shops"].isObject())
            throw Error("Invalid saved shops");
        candidate.setShops(object["shops"].toObject());
    } else {
        candidate.importLegacyShops(candidate.legacy_);
    }
    if (object.contains("tools")) {
        if (!object["tools"].isObject())
            throw Error("Invalid saved tools");
        candidate.setTools(object["tools"].toObject());
    } else
        candidate.importLegacyTools(candidate.legacy_);
    if (object.contains("consumableEffects")) {
        if (!object["consumableEffects"].isObject())
            throw Error("Invalid saved consumable effects");
        candidate.setConsumableEffects(object["consumableEffects"].toObject());
    } else {
        candidate.importLegacyConsumableEffects(candidate.legacy_);
    }
    if (object.contains("encounters")) {
        if (!object["encounters"].isObject())
            throw Error("Invalid saved encounters");
        candidate.setEncounters(object["encounters"].toObject());
    } else {
        candidate.importLegacyEncounters(candidate.legacy_);
    }
    if (!object["encounters"].toObject().contains("globalRate"))
        candidate.importLegacyGlobalRate(candidate.legacy_);
    if (!object["encounters"].toObject().contains("rewards"))
        candidate.importLegacyRewards(candidate.legacy_);
    if (!object["encounters"].toObject().contains("scenarioRates"))
        candidate.importLegacyScenarioRates(candidate.legacy_);
    if (!object["encounters"].toObject().contains("customSquads"))
        candidate.importLegacyCustomSquads(candidate.legacy_);
    for (auto it = legacyClassTemplates.cbegin(); it != legacyClassTemplates.cend(); ++it) {
        const int target = it.key(), source = it.value();
        if (!object.contains("personalNames")) {
            auto personal = candidate.personalNames();
            personal.assign(target, personal.assignment(source));
            candidate.setPersonalNames(personal.json());
        }
        if (!object["tools"].toObject().contains("leaderAffinity")) {
            candidate.loadTools();
            candidate.tools_->copyClassAffinity(source, target);
        }
        if (!object["encounters"].toObject().contains("persuasion")) {
            candidate.loadEncounters();
            candidate.encounters_->copyClassPersuasion(source, target);
        }
    }
    if (object.contains("scenarios")) {
        if (!object["scenarios"].isObject())
            throw Error("Invalid saved scenarios");
        candidate.setScenarios(object["scenarios"].toObject());
    } else
        candidate.importLegacyScenarios(candidate.legacy_);
    if (object.contains("portalSpawner")) {
        if (!object["portalSpawner"].isObject())
            throw Error("Invalid saved portal spawner");
        candidate.setPortalSpawner(object["portalSpawner"].toObject());
    }
    if (object.contains("customMusic")) {
        if (!object["customMusic"].isObject())
            throw Error("Invalid saved custom music library");
        candidate.setCustomMusic(object["customMusic"].toObject());
    }
    if (object.contains("graduationOath")) {
        if (!object["graduationOath"].isObject())
            throw Error("Invalid saved graduation oath settings");
        candidate.setGraduationOath(object["graduationOath"].toObject());
    }
    if(object.contains("training")) candidate.setTraining(object["training"].toObject());
    if (object.contains("world")) {
        if (!object["world"].isObject())
            throw Error("Invalid saved scenario world data");
        candidate.setWorld(object["world"].toObject());
    } else
        candidate.importLegacyWorld(candidate.legacy_);
    if(object.contains("campaignMap")) {
        if(!object["campaignMap"].isObject()) throw Error("Invalid saved campaign map");
        candidate.setCampaignMap(object["campaignMap"].toObject());
    }
    if(object.contains("mapEdits")){
        if(!object["mapEdits"].isObject())throw Error("Invalid saved map edits");
        candidate.setMapEdits(object["mapEdits"].toObject());
    }
    if (object.contains("scenePrograms")) {
        if (!object["scenePrograms"].isObject())
            throw Error("Invalid saved scene programs");
        candidate.loadScenePrograms();
        candidate.scenePrograms_->apply(object["scenePrograms"].toObject());
    }
    if (object.contains("sceneEvents")) {
        if (!object["sceneEvents"].isObject())
            throw Error("Invalid saved scene event bindings");
        candidate.setSceneEvents(object["sceneEvents"].toObject());
    } else if (sceneEvents_ || object.contains("scenePrograms"))
        candidate.loadSceneEvents();
    if (candidate.sceneEvents_)
        candidate.sceneEvents_->validate(*candidate.scenePrograms_);
    if (object.contains("dialogues")) {
        if (!object["dialogues"].isObject())
            throw Error("Invalid saved dialogue edits");
        candidate.setDialogues(object["dialogues"].toObject());
    }
    if (candidate.promotion_ && candidate.addedClasses_.isEmpty())
        candidate.promotion_ = Promotion::load(rom_);
    if (object.contains("promotion")) {
        if (!object["promotion"].isObject())
            throw Error("Invalid saved promotion data");
        candidate.setPromotion(object["promotion"].toObject());
    }
    if (object.contains("dayNightTransforms")) {
        if (!object["dayNightTransforms"].isObject())
            throw Error("Invalid saved day/night transform data");
        candidate.setDayNightTransforms(object["dayNightTransforms"].toObject());
    }
    if (!candidate.addedClasses_.isEmpty() &&
        (!object.contains("promotion") ||
         candidate.promotion_->classCount() != candidate.records(Table::Classes).size()))
        throw Error("Added classes require matching promotion data");
    for (const auto &bank : candidate.texts_)
        bank.validateRuntimeSize();
    candidate.setDeletedContent(object.contains("deletedContent")?object["deletedContent"].toObject():inheritedDeleted);
    if (candidate.rom().revision() == 0) {
        for (const auto &v : candidate.deletedContent_.value("classes").toArray()) {
            const int id = v.toInt();
            if (candidate.army_ && candidate.army_->routes().contains(id))
                candidate.army_->restoreRoute(id);
            if (candidate.animationSequences_) {
                for (int flags = 0; flags < 4; ++flags)
                    if (candidate.animationSequences_->find(id, flags))
                        candidate.removePrivateAnimation(id, flags);
            }
            if (candidate.animationOverrides_) {
                QJsonArray kept;
                for (const auto &entry : candidate.animationOverrides_->entries())
                    if (entry.toObject()["classId"].toInt() != id)
                        kept.append(entry);
                if (kept.size() != candidate.animationOverrides_->entries().size()) {
                    candidate.loadAnimationRoutes();
                    auto overrides = *candidate.animationOverrides_;
                    overrides.setEntries(kept, candidate.rom(), candidate.classData(),
                                         *candidate.animationRoutes_);
                    candidate.setAnimationOverrides(overrides.json());
                }
            }
        }
    }
    *this = std::move(candidate);
}
void atomicWrite(const QString &path, const QByteArray &data) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        throw Error("Cannot save " + path + ": " + file.errorString());
}
void Project::saveFolder(const QString &folder) const {
    if (!QDir().mkpath(folder))
        throw Error("Cannot create project folder");
    saveJsonFile(QDir(folder).filePath("project.json"));
}
void Project::saveJsonFile(const QString &path) const {
    const QFileInfo file(path);
    if (!rom_.sourcePath().isEmpty() && file.exists() && file == QFileInfo(rom_.sourcePath()))
        throw Error("A project file cannot overwrite the source ROM");
    auto object = manifest();
    object.remove("sourcePath");
    const auto bytes = QJsonDocument(object).toJson();
    if (bytes.size() > 512 * 1024 * 1024)
        throw Error("Project exceeds the 512 MiB document limit");
    atomicWrite(path, bytes);
}
QJsonObject Project::readProject(const QString &path) {
    constexpr qsizetype limit = 512 * 1024 * 1024;
    QFile file(QFileInfo(path).isDir() ? QDir(path).filePath("project.json") : path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > limit)
        throw Error("Cannot read project or project is too large");
    return decodeProject(file.readAll());
}
QJsonObject decodeProject(QByteArray bytes) {
    constexpr qsizetype limit = 512 * 1024 * 1024;
    if(bytes.size()>limit)throw Error("Project exceeds the document limit");
    if (isZipArchiveBytes(bytes))
        return unpackProjectArchive(bytes, limit);
    if (bytes.startsWith("LC05PACK\n")) {
        bytes = bytes.mid(9);
        if (bytes.size() < 5 || u32(bytes, 0) == 0 || u32(bytes, 0) > limit)
            throw Error("Project archive exceeds decoded size limit");
        uLongf produced = u32(bytes, 0);
        uLong consumed = uLong(bytes.size() - 4);
        QByteArray decoded(qsizetype(produced), Qt::Uninitialized);
        const int status = uncompress2(reinterpret_cast<Bytef *>(decoded.data()), &produced,
            reinterpret_cast<const Bytef *>(bytes.constData() + 4), &consumed);
        if (status != Z_OK || produced != uLongf(decoded.size()) || consumed != uLong(bytes.size() - 4))
            throw Error("Damaged project archive");
        bytes = std::move(decoded);
    }
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        throw Error("Invalid project JSON: " + error.errorString());
    return doc.object();
}
void Project::saveArchive(const QString &path) const {
    if (!rom_.sourcePath().isEmpty() &&
        QFileInfo(path).canonicalFilePath() == QFileInfo(rom_.sourcePath()).canonicalFilePath())
        throw Error("A project archive cannot overwrite the source ROM");
    atomicWrite(path, packProjectArchive(manifest()));
}
} // namespace lordly
