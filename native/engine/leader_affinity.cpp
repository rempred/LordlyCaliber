#include "engine/leader_affinity.h"
#include "engine/shiftable_manifest.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include "engine/class_data.h"
#include <algorithm>
#include <cmath>

namespace lordly {
int LeaderAffinity::capacity() { return 255; }
LeaderAffinity::Bonuses LeaderAffinity::retail(int leader, bool fixedFallthrough) {
    if (fixedFallthrough) {
        switch (leader) {
        case 0x09: return {10, 0, 0, 0};
        case 0x0a: return {0, 10, 0, 0};
        case 0x0e: return {0, 0, 10, 0};
        case 0x18: case 0x5a: return {15, 0, 0, 0};
        case 0x19: case 0x7b: return {0, 15, 0, 0};
        case 0x1d: return {0, 0, 15, 0};
        case 0x2b: case 0x36: return {0, 0, 0, 10};
        case 0x74: return {0, 0, 0, 15};
        default: return {};
        }
    }
    switch (leader) {
    case 0x09: return {10, 10, 10, 10};
    case 0x0a: return {0, 10, 10, 10};
    case 0x0e: return {0, 0, 10, 10};
    case 0x18: case 0x5a: return {15, 10, 10, 10};
    case 0x19: case 0x7b: return {0, 15, 10, 10};
    case 0x1d: return {0, 0, 15, 10};
    case 0x2b: case 0x36: return {0, 0, 0, 10};
    case 0x74: return {0, 0, 0, 15};
    default: return {};
    }
}
void LeaderAffinity::applyFixedFallthroughBaseline() {
    for (const int id : {0x09, 0x0a, 0x0e, 0x18, 0x5a, 0x19, 0x7b, 0x1d, 0x2b, 0x36, 0x74}) {
        const auto values = retail(id, true);
        for (int group = 0; group < groups_.size(); ++group)
            for (int orig = 0; orig < 4; ++orig)
                if (groups_[group].members == members(orig))
                    set(id, group, values[orig]);
    }
}
bool LeaderAffinity::hasUntouchedFallthroughRows(bool targetFixed) const {
    if (!unavailable_.isEmpty())
        return false;
    std::array<int, 4> groupIdx{-1, -1, -1, -1};
    for (int g = 0; g < groups_.size(); ++g)
        for (int orig = 0; orig < 4; ++orig)
            if (groups_[g].members == members(orig))
                groupIdx[orig] = g;
    for (const int id : {0x09, 0x0a, 0x0e, 0x18, 0x5a, 0x19, 0x7b, 0x1d}) {
        const auto fromValues = retail(id, !targetFixed);
        const auto toValues = retail(id, targetFixed);
        bool anyDelta = false;
        bool matchesFrom = true;
        for (int orig = 0; orig < 4; ++orig) {
            if (groupIdx[orig] < 0)
                continue;
            if (fromValues[orig] != toValues[orig])
                anyDelta = true;
            if (strength(id, groupIdx[orig]) != fromValues[orig]) {
                matchesFrom = false;
                break;
            }
        }
        if (anyDelta && matchesFrom)
            return true;
    }
    return false;
}
bool LeaderAffinity::syncUntouchedFallthroughBaseline(bool enableFix) {
    if (!unavailable_.isEmpty())
        return false;
    std::array<int, 4> groupIdx{-1, -1, -1, -1};
    for (int g = 0; g < groups_.size(); ++g)
        for (int orig = 0; orig < 4; ++orig)
            if (groups_[g].members == members(orig))
                groupIdx[orig] = g;
    bool changed = false;
    for (const int id : {0x09, 0x0a, 0x0e, 0x18, 0x5a, 0x19, 0x7b, 0x1d}) {
        const auto fromValues = retail(id, !enableFix);
        const auto toValues = retail(id, enableFix);
        bool anyDelta = false;
        bool matchesFrom = true;
        for (int orig = 0; orig < 4; ++orig) {
            if (groupIdx[orig] < 0)
                continue;
            if (fromValues[orig] != toValues[orig])
                anyDelta = true;
            if (strength(id, groupIdx[orig]) != fromValues[orig]) {
                matchesFrom = false;
                break;
            }
        }
        if (!anyDelta || !matchesFrom)
            continue;
        for (int orig = 0; orig < 4; ++orig) {
            if (groupIdx[orig] >= 0 && fromValues[orig] != toValues[orig]) {
                set(id, groupIdx[orig], toValues[orig]);
                changed = true;
            }
        }
    }
    return changed;
}
QVector<int> LeaderAffinity::members(int group) {
    QVector<int> out;
    if (group == 3) return {0x31, 0x34, 0x35, 0x37};
    const int first = group == 0 ? 0x45 : group == 1 ? 0x4e : 0x38;
    const int count = group == 0 ? 8 : group == 1 ? 3 : group == 2 ? 13 : 0;
    for (int i = 0; i < count; ++i) out << first + i;
    return out;
}
QString LeaderAffinity::groupName(int group) {
    const QStringList names{"Beasts", "Golems", "Dragons", "Other monsters"};
    return names.value(group);
}
namespace {
QVector<LeaderAffinityGroup> retailGroups() {
    QVector<LeaderAffinityGroup> groups;
    for (int i=0;i<4;++i) groups.append({LeaderAffinity::groupName(i),LeaderAffinity::members(i)});
    return groups;
}
void validateGroup(const QString &name,const QVector<int> &members,int classCount) {
    if (name.trimmed().isEmpty() || name!=name.trimmed() || name.size()>64 || name.contains(QChar(0)))
        throw Error("Use a group name of 1 to 64 characters");
    if(classCount<1 || classCount>256) throw Error("Invalid class count");
    QSet<int> seen;
    for(int member:members) {
        if(member<1 || member>=classCount || seen.contains(member))
            throw Error("Choose each available member class only once");
        seen.insert(member);
    }
}
}
LeaderAffinity LeaderAffinity::load(const Rom &rom) {
    LeaderAffinity out; out.groups_=retailGroups();
    try {
        rom.requireSupported();
        if (rom.revision()) throw Error("Leader affinity requires US revision 0.");
        out.owner_ = rom.bytes().mid(offset, size);
        const auto descriptor = out.owner_.mid(directoryOffset, 64);
        const auto manifest = ShiftableManifest::read(rom);
        const bool waveA = manifest && manifest->leaderAffinityRom && manifest->leaderAffinityAddress &&
                           manifest->leaderAffinitySize;
        out.extended_ = waveA || descriptor.startsWith("LCAF0003");
        auto loadData = [&](quint32 at, quint32 addr, quint32 length, const QByteArray &expectedHexSha) {
            const auto placed = ClassPlacement::read(rom);
            if (!placed || addr % 16 || addr < placed->layout.indexBase ||
                quint64(addr) + length > placed->layout.end || length < 320 || length > 1024 * 1024 ||
                quint64(at) + length > quint64(rom.bytes().size()) ||
                quint64(at) != quint64(placed->dataRomOffset) + addr - placed->layout.indexBase)
                throw Error("Combat-affinity data is outside its permanent allocation");
            const auto data = rom.bytes().mid(at, length);
            if (!data.startsWith("LCAFDT02") || u32(data, 8) != length || sha256(data) != expectedHexSha)
                throw Error("Damaged combat-affinity data");
            const auto jsonAt = u32(data, 16), jsonBytes = u32(data, 20);
            if (jsonAt < 320 || quint64(jsonAt) + jsonBytes > length)
                throw Error("Invalid combat-affinity directory");
            QJsonParseError error;
            const auto doc = QJsonDocument::fromJson(data.mid(jsonAt, jsonBytes), &error);
            if (error.error != QJsonParseError::NoError || !doc.isObject())
                throw Error("Invalid combat-affinity group metadata");
            out.apply(doc.object());
            if (out.runtimeData() != data)
                throw Error("Combat-affinity code and group data disagree");
        };
        if (waveA) {
            loadData(manifest->leaderAffinityRom, manifest->leaderAffinityAddress,
                     manifest->leaderAffinitySize, manifest->leaderAffinitySha256.toHex());
        } else if (sha256(out.owner_) == "e28eed794d8c20a6b78428bd53da9f8633c3cf8588d82ca4a8eafd8e8dd9c890") {
            for (int id = 1; id <= 255; ++id) {
                const auto values=retail(id);
                if(values!=Bonuses{})out.rows_[id]=QVector<int>(values.begin(),values.end());
            }
        } else if (!out.extended_) {
            if (!manifest || !manifest->shiftedScopes.contains("slab:resource-loader-0022a280"))
                throw Error("Unrecognized combat-affinity owner");
            for (int id = 1; id <= 255; ++id) {
                const auto values=retail(id);
                if(values!=Bonuses{})out.rows_[id]=QVector<int>(values.begin(),values.end());
            }
        } else {
            const auto ownerHash = sha256(out.owner_.first(directoryOffset));
            if (out.owner_.size() != size || !out.extended_ ||
                (ownerHash != codeHash && ownerHash != petrifiedFixCodeHash) ||
                u32(descriptor, 20) || out.owner_.sliced(directoryOffset + 56) !=
                    QByteArray(size - directoryOffset - 56, 0))
                throw Error("Unrecognized combat-affinity owner");
            loadData(u32(descriptor, 8), u32(descriptor, 12), u32(descriptor, 16),
                     descriptor.mid(24, 32).toHex());
        }
    } catch(const Error &e) {out.rows_.clear();out.unavailable_=QString::fromUtf8(e.what());}
    out.original_=out.json();return out;
}
LeaderAffinity::Bonuses LeaderAffinity::bonuses(int leader) const {
    Bonuses out{};for(int group=0;group<4;++group)out[group]=strength(leader,group);return out;
}
int LeaderAffinity::strength(int leader,int group) const {
    return group>=0 && group<groups_.size() ? rows_.value(leader).value(group):0;
}
QList<int> LeaderAffinity::leaders(int group) const {
    QList<int> result;for(auto it=rows_.cbegin();it!=rows_.cend();++it)if(it.value().value(group)!=0)result.append(it.key());return result;
}
int LeaderAffinity::groupFor(int member) const {
    for(int group=0;group<groups_.size();++group)if(groups_[group].members.contains(member))return group;
    return -1;
}
void LeaderAffinity::copyClass(int source, int target) {
    if (rows_.contains(source)) rows_[target] = rows_.value(source);
    else rows_.remove(target);
    for (auto &group : groups_) {
        group.members.removeAll(target);
        if (group.members.contains(source)) {
            group.members.append(target);
            std::sort(group.members.begin(), group.members.end());
        }
    }
}
void LeaderAffinity::set(int leader,int group,int value) {
    if(!unavailable_.isEmpty())throw Error(unavailable_);
    if(leader<1 || leader>255 || group<0 || group>=groups_.size() || value< -100 || value>100)
        throw Error("Choose a class, an affinity group and a strength from -100 to 100.");
    auto values=rows_.value(leader,QVector<int>(groups_.size(),0));values[group]=value;
    if(std::all_of(values.begin(),values.end(),[](int v){return v==0;}))rows_.remove(leader);else rows_[leader]=values;
}
void LeaderAffinity::addGroup(const QString &name,const QVector<int> &members,int classCount) {
    if(groups_.size()>=255)throw Error("All 255 combat-affinity groups are in use");
    auto next=*this;next.groups_.append(LeaderAffinityGroup{});for(auto &row:next.rows_)row.append(0);
    next.editGroup(int(next.groups_.size())-1,name,members,classCount);*this=std::move(next);
}
void LeaderAffinity::editGroup(int group,const QString &name,const QVector<int> &members,int classCount) {
    if(!unavailable_.isEmpty())throw Error(unavailable_);
    if(group<0 || group>=groups_.size())throw Error("Choose an affinity group");
    validateGroup(name,members,classCount);
    for(int i=0;i<groups_.size();++i)if(i!=group && groups_[i].name.compare(name,Qt::CaseInsensitive)==0)
        throw Error("Choose a different group name");
    auto next=groups_;
    for(auto &entry:next)for(int member:members)entry.members.removeAll(member);
    auto sorted=members;std::sort(sorted.begin(),sorted.end());next[group]={name,sorted};groups_=std::move(next);
}
void LeaderAffinity::removeGroup(int group) {
    if(!unavailable_.isEmpty())throw Error(unavailable_);
    if(group<0 || group>=groups_.size())throw Error("Choose an affinity group");
    groups_.removeAt(group);
    for(auto it=rows_.begin();it!=rows_.end();) {
        it.value().removeAt(group);
        if(std::all_of(it.value().begin(),it.value().end(),[](int v){return v==0;}))it=rows_.erase(it);else ++it;
    }
}
QJsonObject LeaderAffinity::json() const {
    QJsonObject rows;QJsonArray groups;
    for(const auto &group:groups_) {QJsonArray members;for(int id:group.members)members.append(id);groups.append(QJsonObject{{"name",group.name},{"members",members}});}
    for(auto it=rows_.cbegin();it!=rows_.cend();++it) {QJsonArray values;for(int v:it.value())values.append(v);rows[QString::number(it.key())]=values;}
    return {{"version",2},{"groups",groups},{"rows",rows}};
}
void LeaderAffinity::apply(const QJsonObject &value) {
    if(value==json())return;
    // Older projects also serialize a read-only, unrecognized owner. Accept
    // that unchanged v1 representation without attempting to replace its code.
    if(value["version"]==1 && value.size()==2 && value["rows"].isObject() &&
       groups_==retailGroups() && value["rows"]==json()["rows"])return;
    if(!unavailable_.isEmpty())throw Error(unavailable_);
    const bool legacy=value["version"]==1;
    if((!legacy && value["version"]!=2) || value.size()!=(legacy ? 2:3) || !value["rows"].isObject() ||
       (!legacy && (!value["groups"].isArray() || value["groups"].toArray().size()>255)))
        throw Error("Invalid leader-affinity settings.");
    auto next=*this;next.groups_=legacy ? retailGroups():QVector<LeaderAffinityGroup>{};next.rows_.clear();
    if(!legacy) {
        QSet<int> used;QSet<QString> names;
        for(const auto &v:value["groups"].toArray()) {
            const auto row=v.toObject();QVector<int> members;
            if(row.size()!=2 || !row["name"].isString() || !row["members"].isArray())throw Error("Invalid affinity group");
            for(const auto &member:row["members"].toArray()) {
                const int id=member.toInt(-1);
                if(!member.isDouble() || member.toDouble()!=id || used.contains(id))throw Error("A member class can belong to only one affinity group");
                used.insert(id);members.append(id);
            }
            const auto name=row["name"].toString();validateGroup(name,members,256);
            if(names.contains(name.toCaseFolded()))throw Error("Duplicate affinity group name");names.insert(name.toCaseFolded());
            std::sort(members.begin(),members.end());next.groups_.append({name,members});
        }
    }
    const auto rows=value["rows"].toObject();
    for(auto it=rows.begin();it!=rows.end();++it) {
        bool valid=false;const int id=it.key().toInt(&valid);
        if(!valid || QString::number(id)!=it.key() || id<1 || id>255 || !it->isArray() || it->toArray().size()!=next.groups_.size())
            throw Error("Invalid leader-affinity class or group row.");
        const auto array=it->toArray();
        for(int group=0;group<array.size();++group) {
            const double v=array[group].toDouble(-999);
            if(!array[group].isDouble() || !std::isfinite(v) || std::floor(v)!=v || v< -100 || v>100)
                throw Error("Leader-affinity strength must be an integer from -100 to 100.");
            next.set(id,group,int(v));
        }
    }
    *this=std::move(next);
}
void LeaderAffinity::validateClasses(int count) const {
    if(!unavailable_.isEmpty())throw Error(unavailable_);
    for(const auto &group:groups_)validateGroup(group.name,group.members,count);
    for(auto it=rows_.begin();it!=rows_.end();++it)if(it.key()>=count)throw Error("Combat affinity references a missing leader class");
}
QByteArray LeaderAffinity::runtimeData() const {
    if(!unavailable_.isEmpty())throw Error(unavailable_);
    const auto metadata=QJsonDocument(json()).toJson(QJsonDocument::Compact);
    const int jsonAt=320+256*int(groups_.size());
    QByteArray bytes(jsonAt,0);bytes.replace(0,8,"LCAFDT02");put32(bytes,12,quint32(groups_.size()));
    put32(bytes,16,jsonAt);put32(bytes,20,quint32(metadata.size()));
    bytes.replace(64,256,QByteArray(256,char(-1)));
    for(int group=0;group<groups_.size();++group)for(int member:groups_[group].members)put8(bytes,64+member,quint8(group));
    for(auto row=rows_.cbegin();row!=rows_.cend();++row)for(int group=0;group<groups_.size();++group)
        put8(bytes,320+row.key()*groups_.size()+group,quint8(row.value()[group]));
    bytes+=metadata;while(bytes.size()%16)bytes.append(char(0));put32(bytes,8,quint32(bytes.size()));return bytes;
}
}
