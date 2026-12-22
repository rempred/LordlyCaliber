#include "engine/project.h"
#include "engine/scene_import.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <cmath>
#include <functional>
#include <limits>
#include <tuple>
#include <utility>

namespace lordly {
void Project::importLegacyTools(const QJsonObject &object) {
    const auto patches = object["patches"].toObject();
    if (patches.contains("tools") && !patches["tools"].isObject())
        throw Error("Imported tool settings must be an object");
    const auto tools = patches["tools"].toObject();
    const auto owner = object["rebuild_owners"].toObject();
    QJsonValue percent(QJsonValue::Undefined);
    if (tools.contains("experience-size-scale")) {
        const auto value = tools["experience-size-scale"].toObject();
        if (value["schema"] != 1 || !value.contains("percent"))
            throw Error("Invalid imported experience setting");
        percent = value["percent"];
    }
    if (owner.contains("experience_scale_percent")) {
        if (!percent.isUndefined() && percent != owner["experience_scale_percent"])
            throw Error("Imported experience settings disagree");
        percent = owner["experience_scale_percent"];
    }
    QJsonValue chaos(QJsonValue::Undefined);
    if (tools.contains("cf-army-counter"))
        chaos = tools["cf-army-counter"];
    if (owner.contains("chaos_frame_counter")) {
        if (!chaos.isUndefined() && chaos != owner["chaos_frame_counter"])
            throw Error("Imported Chaos Frame settings disagree");
        chaos = owner["chaos_frame_counter"];
    }
    QJsonObject displays;
    for (const auto &[id, ownerKey, field] :
         {std::tuple{"character-card-luck", "character_card_luck", "characterCardLuck"},
          std::tuple{"squad-menu-alignment", "squad_menu_alignment", "squadMenuAlignment"},
          std::tuple{"high-attack-streamsplit", "high_attack_streamsplit", "highAttackStreamSplit"}}) {
        QJsonValue value(QJsonValue::Undefined);
        if (tools.contains(id))
            value = tools[id];
        if (owner.contains(ownerKey)) {
            if (!value.isUndefined() && value != owner[ownerKey])
                throw Error("Imported Tools settings disagree: " + QString(id));
            value = owner[ownerKey];
        }
        if (!value.isUndefined())
            displays[field] = value;
    }
    if (!percent.isUndefined() || !chaos.isUndefined() || !displays.isEmpty()) {
        loadTools();
        auto settings = tools_->json();
        if (!percent.isUndefined())
            settings["experienceScalePercent"] = percent;
        if (!chaos.isUndefined())
            settings["chaosFrameCounter"] = chaos;
        for (auto it = displays.begin(); it != displays.end(); ++it)
            settings[it.key()] = it.value();
        setTools(settings);
    }
}
void Project::importLegacyAnimationOverrides(const QJsonObject &object) {
    const auto payload=object["patches"].toObject().value("combatAnimationOverrides");
    if(payload.isNull()||payload.isUndefined())return;
    if(!payload.isObject())throw Error("Invalid browser combat animation overrides");
    loadAnimationOverrides();loadAnimationRoutes();auto next=*animationOverrides_;
    next.importLegacy(payload.toObject(),object["version"].toInt(),rom_,classData(),*animationRoutes_);
    animationOverrides_=std::move(next);
}
void Project::importLegacyCombatArtwork(const QJsonObject &object) {
    const auto art = object["patches"].toObject().value("art");
    if (art.isNull() || art.isUndefined()) return;
    if (!art.isObject()) throw Error("Invalid imported art");
    if (art.toObject().contains("animations")) {loadCombatArtwork(); combat_->importLegacy(art.toObject());}
}
void Project::importLegacyArmyArtwork(const QJsonObject &object) {
    const auto art = object["patches"].toObject().value("art");
    if (art.isNull() || art.isUndefined())
        return;
    if (!art.isObject())
        throw Error("Invalid imported art");
    if(art.toObject().contains("armySprites")) {loadArmyArtwork();army_->importLegacy(art.toObject());}
}
void Project::importLegacyAvatarArtwork(const QJsonObject &object) {
    const auto art=object["patches"].toObject().value("art");
    if(art.isNull() || art.isUndefined())return;
    if(!art.isObject())throw Error("Invalid imported art");
    if(art.toObject().contains("avatars")) {
        const auto rows = art.toObject().value("avatars");
        if (!avatars_ && rows.isObject() && rows.toObject().isEmpty()) return;
        loadAvatarArtwork();avatars_->importLegacy(classData(),art.toObject());
    }
}
void Project::importLegacyIconArtwork(const QJsonObject &object) {
    const auto art=object["patches"].toObject().value("art");
    if(art.isNull() || art.isUndefined())return;
    if(!art.isObject())throw Error("Invalid imported art");
    if(art.toObject().contains("icons")) {
        loadIconArtwork();icons_->importLegacy(art.toObject());
    }
}
void Project::importLegacyGlobalRate(const QJsonObject &object) {
    // Copy the value; a reference into the temporary patch object would dangle.
    const QJsonValue value = object["patches"].toObject()["neutral_global_rate"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported global encounter rate");
    if (value.toObject().isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacyGlobalRate(value.toObject());
}
void Project::importLegacyRewards(const QJsonObject &object) {
    const QJsonValue value = object["patches"].toObject()["creatureDrops"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported creature rewards");
    if (value.toObject().isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacyRewards(value.toObject());
}
void Project::importLegacyScenarioRates(const QJsonObject &object) {
    const QJsonValue value =
        object["patches"].toObject()["neutral_encounters"].toObject()["scenario_rates"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported scenario rates");
    if (value.toObject().isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacyScenarioRates(value.toObject());
}
void Project::importLegacyCustomSquads(const QJsonObject &object) {
    const QJsonValue value =
        object["patches"].toObject()["neutral_encounters"].toObject()["custom_squads"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported custom squads");
    if (value.toObject().isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacyCustomSquads(value.toObject(), int(records(Table::Classes).size()));
}
void Project::importLegacyScenarios(const QJsonObject &object) {
    const auto patches = object["patches"].toObject();
    auto part = [&](const QString &key) {
        const auto value = patches[key];
        if (value.isUndefined() || value.isNull())
            return QJsonObject{};
        if (!value.isObject())
            throw Error("Invalid imported " + key);
        return value.toObject();
    };
    const auto scenario = part("scenario"), squads = part("squadOverrides"),
               oldSquads = part("squad_overrides");
    if (!squads.isEmpty() && !oldSquads.isEmpty() && squads != oldSquads)
        throw Error("Conflicting imported squad override sections");
    if (scenario.isEmpty() && squads.isEmpty() && oldSquads.isEmpty())
        return;
    loadScenarios();
    scenarios_->importBrowser(rom_, scenario, squads.isEmpty() ? oldSquads : squads, classData());
}
void Project::importLegacyWorld(const QJsonObject &object) {
    const auto value = object["patches"].toObject()["scenario"];
    if (value.isUndefined() || value.isNull())
        return;
    if (!value.isObject())
        throw Error("Invalid imported scenario world data");
    loadWorld();
    world_->importBrowser(rom_, value.toObject());
}
void Project::importLegacyEncounters(const QJsonObject &object) {
    const auto patches = object["patches"].toObject();
    if (!patches.contains("neutral_encounters"))
        return;
    if (!patches["neutral_encounters"].isObject())
        throw Error("Invalid imported encounters");
    const auto values = patches["neutral_encounters"].toObject();
    if (values.isEmpty())
        return;
    loadEncounters();
    encounters_->importLegacy(values, int(records(Table::Classes).size()));
}
void Project::importLegacyConsumableEffects(const QJsonObject &object) {
    const auto patch = object["patches"].toObject();
    if (patch.contains("consumableEffects") && !patch["consumableEffects"].isObject())
        throw Error("Imported consumable effects must be an object");
    const auto values = patch["consumableEffects"].toObject();
    if (values.isEmpty())
        return;
    loadConsumableEffects();
    auto effects = *consumableEffects_;
    effects.importLegacy(values, object["version"].toInt());
    for (const auto &entry : ConsumableEffects::definitions()) {
        const auto def = entry.toObject();
        if (values.contains(def["projectKey"].toString()))
            editConsumableEffect(def["key"].toString(),
                                 effects.models()[def["key"].toString()].toObject());
    }
}
void Project::importLegacyConsumables(const QJsonObject &object) {
    const auto patch = object["patches"].toObject();
    if (patch.contains("consumables") && !patch["consumables"].isObject())
        throw Error("Imported consumables must be an object");
    const auto edits = patch["consumables"].toObject();
    auto number = [](const QJsonValue &v, int maximum) {
        const auto value = v.toDouble(-1);
        if (!v.isDouble() || !std::isfinite(value) || value != std::floor(value) || value < 0 ||
            value > maximum)
            throw Error("Invalid imported consumable value");
        return int(value);
    };
    for (auto it = edits.begin(); it != edits.end(); ++it) {
        bool ok = false;
        const auto id = it.key().toInt(&ok);
        if (!ok || QString::number(id) != it.key() || !it.value().isObject())
            throw Error("Invalid imported consumable ID");
        auto bytes = record(Table::Consumables, id).bytes;
        const auto fields = it.value().toObject();
        for (auto field = fields.begin(); field != fields.end(); ++field) {
            if (field.key() == "price" || field.key() == "flagHi")
                put16(bytes, field.key() == "price" ? 6 : 4, quint16(number(field.value(), 65535)));
            else if (field.key() == "flagLo") {
                if (!field.value().isArray() || field.value().toArray().size() > 4)
                    throw Error("Consumable metadata must contain at most four bytes");
                const auto values = field.value().toArray();
                for (int index = 0; index < values.size(); ++index)
                    put8(bytes, 8 + index, quint8(number(values[index], 255)));
            } else
                throw Error("Unrecognized imported consumable field: " + field.key());
        }
        replaceBytes(Table::Consumables, id, bytes);
    }
}
void Project::importLegacyShops(const QJsonObject &object) {
    const auto patch = object["patches"].toObject();
    if (patch.contains("shops") && !patch["shops"].isObject())
        throw Error("Imported shops must be an object");
    const auto importedShops = patch["shops"].toObject();
    if (!importedShops.isEmpty() ||
        object["rebuild_owners"].toObject()["shop_memberships"].toBool()) {
        loadShops();
        auto next = shops_->json();
        auto records = next["records"].toArray();
        for (auto it = importedShops.begin(); it != importedShops.end(); ++it) {
            bool ok = false;
            const auto id = it.key().toInt(&ok);
            if (!ok || QString::number(id) != it.key() || id < 0 || id >= Shops::count ||
                !it.value().isObject())
                throw Error("Invalid imported shop ID");
            const auto entry = it.value().toObject();
            if (entry.isEmpty())
                throw Error("Imported shop needs equipment or consumable membership");
            for (auto value = entry.begin(); value != entry.end(); ++value)
                if (value.key() != "items" && value.key() != "consumables")
                    throw Error("Unrecognized imported shop field: " + value.key());
            auto row = records[id].toObject();
            if (entry.contains("items"))
                row["equipment"] = entry["items"];
            if (entry.contains("consumables"))
                row["consumables"] = entry["consumables"];
            records[id] = row;
        }
        next["records"] = records;
        setShops(next);
    }
}
void Project::importLegacy(const QJsonObject &object) {
    rejectBrowserScenes(object);
    if (object["format"] == "ob64-scenario-project") {
        importLegacy(QJsonObject{{"format", "ob64-patch"},
                                 {"version", 36},
                                 {"patches", QJsonObject{{"scenario", object}}}});
        return;
    }
    if (object.value("format").toString() != "ob64-patch")
        throw Error("Unsupported browser project format");
    int version = object.value("version").toInt();
    if (version < 9 || version > 36)
        throw Error("Browser project version requires an explicit migration before import");
    if (!object.value("patches").isObject())
        throw Error("Browser project patches must be an object");
    auto candidate = *this;
    auto patch = object.value("patches").toObject();
    for (auto table : {Table::Classes, Table::Items}) {
        auto key = table == Table::Classes ? QString("classDefs") : QString("items");
        if (patch.contains(key) && !patch[key].isObject())
            throw Error("Imported record table must be an object");
        auto rows = patch.value(key).toObject();
        for (auto it = rows.begin(); it != rows.end(); ++it) {
            bool ok = false;
            auto id = it.key().toInt(&ok);
            if (!ok || !it.value().isObject())
                throw Error("Invalid imported record ID");
            auto bytes = candidate.record(table, id).bytes;
            auto entry = it.value().toObject();
            if (table == Table::Items) {
                for (auto value = entry.begin(); value != entry.end(); ++value) {
                    int field = -1;
                    for (int n = 0; n < fields(table).size(); ++n)
                        if (fields(table)[n].key == value.key())
                            field = n;
                    if (field < 0)
                        throw Error("Unrecognized imported item field: " + value.key());
                    double number =
                        value.value().toDouble(std::numeric_limits<double>::quiet_NaN());
                    if (!std::isfinite(number) || std::floor(number) != number ||
                        number < fields(table)[field].minimum() ||
                        number > fields(table)[field].maximum())
                        throw Error("Invalid imported item field value");
                    candidate.setValue(table, id, field, int(number));
                }
                continue;
            }
            if (table == Table::Classes && entry.contains("record_index") &&
                entry["record_index"].toInt() != id + 1)
                throw Error("Imported class record index disagrees with class ID");
            if (entry.contains("bytes") && !entry["bytes"].isObject())
                throw Error("Imported class bytes must be an object");
            auto changes = entry.value("bytes").toObject();
            for (auto v = changes.begin(); v != changes.end(); ++v) {
                int offset = v.key().toInt(&ok);
                double value = v.value().toDouble(-1);
                if (!ok || offset < 0 || offset >= bytes.size() || value < 0 || value > 255 ||
                    std::floor(value) != value)
                    throw Error("Invalid imported record byte");
                int header = table == Table::Classes ? 12 : 4, body = int(bytes.size()) - header;
                put8(bytes, offset < body ? offset + header : offset - body, quint8(value));
            }
            candidate.replaceBytes(table, id, bytes);
        }
    }
    if (patch.contains("item_prices") && !patch["item_prices"].isObject())
        throw Error("Imported item prices must be an object");
    const auto prices = patch.value("item_prices").toObject();
    for (auto it = prices.begin(); it != prices.end(); ++it) {
        bool ok = false;
        int id = it.key().toInt(&ok);
        double value = it.value().toDouble(-1);
        if (!ok || value < 0 || value > 65535 || std::floor(value) != value)
            throw Error("Invalid imported item price");
        auto bytes = candidate.record(Table::Items, id).bytes;
        put16(bytes, 8, quint16(value));
        candidate.replaceBytes(Table::Items, id, bytes);
    }
    candidate.importLegacyShops(object);
    candidate.importLegacyConsumables(object);
    candidate.importLegacyConsumableEffects(object);
    candidate.importLegacyTools(object);
    candidate.importLegacyIconArtwork(object);
    candidate.importLegacyAvatarArtwork(object);
    candidate.importLegacyArmyArtwork(object);
    candidate.importLegacyCombatArtwork(object);
    candidate.importLegacyAnimationOverrides(object);
    candidate.importLegacyAnimationSequences(object);
    if (patch.contains("spriteLibrary") && !patch["spriteLibrary"].isNull()) {
        if (!patch["spriteLibrary"].isObject()) throw Error("Invalid imported sprite library");
        candidate.sprites_.merge(SpriteLibrary::fromJson(patch["spriteLibrary"].toObject()));
    }
    candidate.importLegacyEncounters(object);
    candidate.importLegacyGlobalRate(object);
    candidate.importLegacyRewards(object);
    candidate.importLegacyScenarioRates(object);
    candidate.importLegacyCustomSquads(object);
    candidate.importLegacyScenarios(object);
    candidate.importLegacyWorld(object);
    candidate.legacy_ = object;
    if (patch.contains("descriptions") && !patch["descriptions"].isObject())
        throw Error("Imported descriptions must be an object");
    const auto descriptions = patch.value("descriptions").toObject();
    for (auto bank = descriptions.begin(); bank != descriptions.end(); ++bank) {
        if (!bank.value().isObject())
            throw Error("Imported description bank must be an object");
        const auto rows = bank.value().toObject();
        for (auto row = rows.begin(); row != rows.end(); ++row) {
            bool ok = false;
            int id = row.key().toInt(&ok);
            if (!ok || !row.value().isString())
                throw Error("Invalid imported description");
            candidate.setText(bank.key(), id, row.value().toString());
        }
    }
    candidate.importWarnings_.clear();
    if (patch.contains("statGates")) {
        if (!patch["statGates"].isObject())
            throw Error("Invalid imported stat gates");
        const auto gates = patch["statGates"].toObject();
        if (!gates.isEmpty()) {
            candidate.loadPromotion();
            const QStringList keys = {"str", "vit", "int", "men", "agi", "dex", "alnMin", "alnMax"};
            for (auto row = gates.begin(); row != gates.end(); ++row) {
                bool ok = false;
                auto id = row.key().toInt(&ok);
                if (!ok || !row.value().isObject())
                    throw Error("Invalid imported stat gate row");
                const auto values = row.value().toObject();
                for (auto field = values.begin(); field != values.end(); ++field) {
                    auto v = field.value().toDouble(-1);
                    if (!std::isfinite(v) || v != std::floor(v) || v < 0 || v > 255)
                        throw Error("Invalid imported stat gate value");
                    candidate.promotion_->setGate(id, int(keys.indexOf(field.key())), int(v));
                }
            }
        }
    }
    if (patch.contains("classFamilies") && !patch["classFamilies"].isNull()) {
        if (!patch["classFamilies"].isObject())
            throw Error("Invalid imported class families");
        candidate.loadPromotion();
        candidate.promotion_->families =
            Promotion::validateFamilies(patch["classFamilies"].toObject());
    }
    auto pending = candidate.pendingLegacySections();
    if (!pending.isEmpty())
        candidate.importWarnings_ = {
            "Retained sections awaiting native support: " + pending.join(", ") +
            ". Export will preserve your work by stopping until these sections can be built."};
    *this = std::move(candidate);
}
QStringList Project::pendingLegacySections() const {
    std::function<bool(QJsonValue)> changed = [&](QJsonValue value) {
        if (value.isNull() || value.isUndefined())
            return false;
        if (value.isArray())
            return !value.toArray().isEmpty();
        if (value.isObject()) {
            const auto object = value.toObject();
            for (auto it = object.begin(); it != object.end(); ++it) {
                if (it.key() == "schemaVersion" || it.key() == "schema")
                    continue;
                if (changed(it.value()))
                    return true;
            }
            return false;
        }
        return true;
    };
    QStringList pending;
    const auto patches = legacy_.value("patches").toObject();
    for (auto it = patches.begin(); it != patches.end(); ++it) {
        if (it.key() == "spriteLibrary")
            continue;
        if(it.key()=="combatAnimationOverrides"&&animationOverrides_)
            continue;
        if(it.key()=="art" && (icons_ || avatars_ || army_ || combat_ || legacyAnimationSequencesImported_)) {
            const auto sections=it.value().toObject();
            for(auto section=sections.begin();section!=sections.end();++section)
                if(section.key()!="schemaVersion" && !(section.key()=="icons" && icons_) && !(section.key()=="avatars" && avatars_) && !(section.key()=="armySprites" && army_) && !(section.key()=="animations" && combat_) && !(section.key()=="separations" && legacyAnimationSequencesImported_) && changed(section.value()))
                    pending << "art."+section.key();
            continue;
        }
        if (it.key() == "tools" && tools_) {
            const auto values = it.value().toObject();
            for (auto setting = values.begin(); setting != values.end(); ++setting)
                if (setting.key() != "experience-size-scale" &&
                    setting.key() != "cf-army-counter" && setting.key() != "character-card-luck" &&
                    setting.key() != "squad-menu-alignment" &&
                    setting.key() != "high-attack-streamsplit" && changed(setting.value()))
                    pending << "tools." + setting.key();
            continue;
        }
        if (it.key() == "cutscenes" && legacyScenesImported_)
            continue;
        if (scenarios_ && (it.key() == "squadOverrides" || it.key() == "squad_overrides"))
            continue;
        if (scenarios_ && it.key() == "scenario") {
            const QSet<QString> consumed{
                "format",        "version",        "created_at",  "source",           "settings",
                "modifiedEsets", "levelBaseEdits", "addedSquads", "squadLevelCopies", "layers"};
            const auto parts = it.value().toObject();
            for (auto part = parts.begin(); part != parts.end(); ++part)
                if (!consumed.contains(part.key()) &&
                    !(world_ &&
                      (part.key() == "modifiedTreasures" || part.key() == "siteAllegiances" ||
                       part.key() == "strongholdFields")) &&
                    changed(part.value()))
                    pending << "scenario." + part.key();
            continue;
        }
        if (it.key() == "neutral_global_rate" && encounters_)
            continue;
        if (it.key() == "creatureDrops" && encounters_)
            continue;
        if (it.key() == "neutral_encounters" && encounters_) {
            const auto parts = it.value().toObject();
            for (auto part = parts.begin(); part != parts.end(); ++part)
                if (part.key() != "scenario_slices" && part.key() != "terrain_rates" &&
                    part.key() != "scenario_rates" && part.key() != "custom_squads" &&
                    changed(part.value()))
                    pending << "neutral_encounters." + part.key();
            continue;
        }
        if (it.key() != "classDefs" && it.key() != "items" && it.key() != "item_prices" &&
            it.key() != "descriptions" && it.key() != "statGates" && it.key() != "classFamilies" &&
            it.key() != "shops" && it.key() != "consumables" && it.key() != "consumableEffects" &&
            changed(it.value()))
            pending << it.key();
    }
    const auto owners = legacy_.value("rebuild_owners").toObject();
    for (auto it = owners.begin(); it != owners.end(); ++it) {
        if (it.key() == "schema")
            continue;
        if (it.key() == "shop_memberships" && it.value().isBool() && shops_)
            continue;
        if (it.key() == "experience_scale_percent" && (tools_ || it.value().toInt() == 100))
            continue;
        if (it.key() == "chaos_frame_counter" && tools_)
            continue;
        if ((it.key() == "character_card_luck" || it.key() == "squad_menu_alignment" ||
             it.key() == "high_attack_streamsplit") && tools_)
            continue;
        if (it.value().isBool() && !it.value().toBool())
            continue;
        pending << "rebuild owner " + it.key();
    }
    return pending;
}
} // namespace lordly
