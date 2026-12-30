#include "engine/capacity_placement.h"
#include "engine/class_data.h"
#include "engine/movement_runtime.h"
#include "engine/promotion.h"
#include "engine/shiftable_manifest.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace lordly {
std::optional<CapacityPlacement> CapacityPlacement::read(const Rom &rom) {
    if (const auto movement=MovementPlacement::read(rom)) return read(Rom::fromBytes(movement->canonical(rom)));
    const auto &bytes=rom.bytes();qsizetype search=0x2800000;
    const auto manifest = ShiftableManifest::read(rom);
    QByteArray unshiftedBytes;
    const QByteArray *verifyBytes = &bytes;
    if (manifest) {
        unshiftedBytes = bytes;
        ShiftableManifest::restoreShiftedWrites(unshiftedBytes, *manifest);
        verifyBytes = &unshiftedBytes;
    }
    std::optional<CapacityPlacement> found;
    while((search=bytes.indexOf("LC07CAPA",search))>=0) {
        const auto at=search;search+=8;
        if(at%16 || at+64>bytes.size() || u32(bytes,at+12)!=at)continue;
        if(found)throw Error("Multiple expanded-army placement records");
        const auto header=bytes.mid(at,64);
        CapacityPlacement p;
        p.offset=quint32(at);p.size=u32(header,16);p.originalSize=u32(header,20);
        p.base=u32(header,24);p.codeAddress=u32(header,28);
        const auto version=u32(header,8);
        p.waveA=(version==2U);
        const auto payloadBytes=u32(header,32);
        const bool validBase=p.waveA?(p.base>=0x80243db0U && (p.base&15U)==0)
                                    :(p.base>=0x80250000U && (p.base%65536U)==0);
        if(rom.revision() || (version!=1U && version!=2U) || p.size<64 || p.size%16 ||
            quint64(at)+p.size>quint64(bytes.size()) || p.originalSize>p.offset ||
            p.offset-p.originalSize>15 || !validBase ||
            p.codeAddress<p.base+0xad00 || p.codeAddress>=0x80800000U || payloadBytes>p.size-64 ||
            payloadBytes>1024*1024 || u32(header,60)!=crc32(header.first(60)) ||
            header.mid(44,16)!=QByteArray(16,0))
            throw Error("Damaged expanded-army placement record");
        const auto payload=bytes.mid(at+64,payloadBytes);
        if(crc32(payload)!=u32(header,36))throw Error("Damaged expanded-army patch record");
        const auto doc=QJsonDocument::fromJson(payload);
        if(!doc.isArray() || doc.array().size()!=u32(header,40) || doc.array().size()>16384)
            throw Error("Invalid expanded-army patch list");
        quint32 priorEnd=0;
        for(const auto v:doc.array()) {
            const auto row=v.toArray();
            if(row.size()!=3 || !row[0].isDouble() || !row[1].isString() || !row[2].isString())
                throw Error("Invalid expanded-army patch");
            const auto site=row[0].toInteger(-1);
            if(site<0 || site>=0x2800000 || row[0].toDouble()!=double(site))
                throw Error("Invalid expanded-army patch address");
            Patch patch{quint32(site),QByteArray::fromHex(row[1].toString().toLatin1()),
                QByteArray::fromHex(row[2].toString().toLatin1())};
            if(patch.site%4 || patch.site<priorEnd || patch.before.isEmpty() || patch.before.size()%4 ||
                patch.before.toHex()!=row[1].toString().toLatin1() || patch.after.toHex()!=row[2].toString().toLatin1() ||
                patch.before.size()!=patch.after.size() || quint64(patch.site)+patch.after.size()>0x2800000 ||
                verifyBytes->mid(patch.site,patch.after.size())!=patch.after)
                throw Error(QString("Expanded-army code differs from its recorded build at ROM %1")
                                .arg(patch.site, 0, 16));
            priorEnd=patch.site+quint32(patch.after.size());p.patches.append(patch);
        }
        found=p;
    }
    return found;
}
Rom CapacityPlacement::canonical(const Rom &rom) const {
    if (const auto movement=MovementPlacement::read(rom)) return canonical(Rom::fromBytes(movement->canonical(rom)));
    auto bytes=rom.bytes();
    const auto manifest = ShiftableManifest::read(rom);
    QByteArray unshiftedBytes;
    if (manifest) {
        unshiftedBytes = bytes;
        ShiftableManifest::restoreShiftedWrites(unshiftedBytes, *manifest);
    }
    for(const auto &patch:patches) {
        if(bytes.mid(patch.site,patch.after.size())==patch.after) {
            bytes.replace(patch.site,patch.before.size(),patch.before);
        } else if (manifest &&
                   manifest->overlapsWriteSpan(patch.site, quint32(patch.after.size())) &&
                   unshiftedBytes.mid(patch.site, patch.after.size()) == patch.after) {
            // Preserve ShiftableLinker's bytes for LCBF0001; remove-shiftable-manifest
            // restores patch.after and then reverts patch.before during re-export.
            continue;
        } else {
            throw Error("Cannot restore an altered expanded-army owner");
        }
    }
    if (bytes.size() >= ClassPlacement::descriptorRomOffset + ClassPlacement::descriptorSize &&
        bytes.mid(ClassPlacement::descriptorRomOffset, 8) == "LC05CLAS") {
        put32(bytes, ClassPlacement::descriptorRomOffset + 124,
              crc32(bytes.mid(ClassPlacement::descriptorRomOffset, 124)));
    }
    if(quint64(offset)+size==quint64(bytes.size()))bytes.resize(originalSize);
    else bytes.replace(offset,size,QByteArray(size,char(-1)));
    Rom::updateChecksum(bytes);
    return Rom::fromBytes(rom.serialize(bytes),rom.sourcePath());
}
QByteArray CapacityPlacement::record(const QByteArray &before,const QByteArray &after,quint32 base,quint32 codeAddress,
                                    const std::optional<CapacityPlacement> &prior, bool waveA) {
    if(before.size()!=after.size() || before.size()<0x2800000 || before.mid(0x2800000)!=after.mid(0x2800000))
        throw Error("Capacity patch record must preserve all resource allocations");
    QJsonArray patches;
    for(quint32 at=0;at<0x2800000;) {
        // Cartridge CRCs and the LC05CLAS descriptor header CRC describe the
        // complete export, not this feature's ownership. Later exporters
        // (including shiftable-scopes resealing LcNativeServiceTable) legitimately
        // recompute them again; canonical() recomputes both CRCs on restore.
        if(at==0x10){at=0x18;continue;}
        if(at==quint32(ClassPlacement::descriptorRomOffset + 124)){at+=4;continue;}
        if(u32(before,at)==u32(after,at)){at+=4;continue;}
        const auto start=at;
        do {at+=4;}while(at<0x2800000 && at!=0x10 &&
                         at!=quint32(ClassPlacement::descriptorRomOffset + 124) &&
                         u32(before,at)!=u32(after,at));
        patches.append(QJsonArray{double(start),QString::fromLatin1(before.mid(start,at-start).toHex()),
            QString::fromLatin1(after.mid(start,at-start).toHex())});
    }
    const auto payload=QJsonDocument(patches).toJson(QJsonDocument::Compact);
    auto image=after;
    const auto required=(64U+quint32(payload.size())+15U)&~15U;
    // canonical() clears a non-tail record without truncating later feature
    // allocations. Reuse only that authenticated record's still-empty extent.
    const bool reuse=prior && prior->offset>=0x2800000 && prior->offset%16==0 &&
        prior->originalSize<=prior->offset && prior->offset-prior->originalSize<=15 &&
        prior->size>=required && prior->size%16==0 &&
        quint64(prior->offset)+prior->size<=quint64(image.size()) &&
        image.mid(prior->offset,prior->size)==QByteArray(prior->size,char(-1));
    if(!reuse)while(image.size()%16)image.append(char(-1));
    const auto at=reuse?prior->offset:quint32(image.size()),size=reuse?prior->size:required;
    if(quint64(at)+size>0x4000000)throw Error("Capacity metadata exceeds cartridge space");
    QByteArray header(64,0);header.replace(0,8,"LC07CAPA");
    put32(header,8,waveA?2U:1U);put32(header,12,at);put32(header,16,size);
    put32(header,20,reuse?prior->originalSize:quint32(before.size()));
    put32(header,24,base);put32(header,28,codeAddress);put32(header,32,quint32(payload.size()));
    put32(header,36,crc32(payload));put32(header,40,quint32(patches.size()));put32(header,60,crc32(header.first(60)));
    const auto record=header+payload+QByteArray(size-64-payload.size(),char(-1));
    if(reuse)image.replace(at,size,record);else image+=record;
    return image;
}
} // namespace lordly
