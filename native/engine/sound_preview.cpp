#include "engine/sound_preview.h"
#include "engine/custom_music.h"
#include "engine/effect_machine.h"
#include "engine/sound_parts.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/sound_preview_runtime.h"
#include <QJsonDocument>
#include "third_party/vadpcm/codec/vadpcm.h"
#include <QHash>
#include <QtEndian>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
namespace lordly {
namespace {
constexpr quint32 bank = 0x80104710, effects = 0x8010a760;
constexpr quint32 channels = 0x80400000, voices = 0x80410000;
struct Sample {
    QVector<qint16> pcm;
    int loopStart = 0, loopEnd = 0;
    quint32 loops = 0;
};
struct Voice {
    std::shared_ptr<Sample> sample;
    double position = 0, pitch = 1, volume = 0, targetVolume = 0;
    int ramp = 0, pan = 64;
    quint32 loops = 0;
    int part = -1;
};
int lastPartStart(const AttackSound &s,int variant) {
    int result=0;
    for(const auto &v:s.parts) {
        const auto p=v.toObject();
        if(p["muted"].toBool())continue;
        const auto original=soundPartState(p,variant?"original":"enemyOriginal");
        const int tick=p["tick"].toInt()>=0?p["tick"].toInt():original.isEmpty()?0:u32(original,0x144);
        result=qMax(result,tick+lastPartStart(AttackSound::fromJson(p["source"].toObject()),variant));
    }
    if(result>5400)throw Error("Nested sound timing exceeds the 90-second preview limit");
    return result;
}
} // namespace
static SoundPreview render(const Rom &rom, int request,
                                const std::shared_ptr<std::atomic_bool> &cancel,const AttackSound *imported,
                                bool collectParts, const QVector<AudioCue> *timeline = nullptr, int visualTicks = 0) {
    rom.requireSupported();
    auto bytes = rom.bytes();
    if (!timeline && !imported && (request < 0 || request >= int(u32(bytes, 0x4e3144))))
        throw Error("This request is outside the game's sound-effect bank");
    EffectMachine m;
    m.mount(0x80070000, bytes.mid(0x400, 0x2ec00), true);
    // Resident libmus tables/constants; placement confirmed by their callers.
    m.mount(0x800a7c00, bytes.mid(0x38000, 0x7000), false);
    // func_00016cdc scales each channel with opposite ends of this signed Q15 table.
    std::array<double, 128> panGain;
    for (size_t i = 0; i < panGain.size(); ++i)
        panGain[i] = qint16(m.half(0x800a9d40 + quint32(i * 2))) / 32768.;
    m.mount(bank, bytes.mid(0x423ff0, 0x5ce0), false);
    m.mount(effects, bytes.mid(0x4e3140, 0xde70), false);
    // Game-side request queue, including duplicate/priority/handle handling.
    // This relocated resident family uses ROM + 0x800AAA70, not the boot delta.
    m.mount(0x800e9c20, bytes.mid(0x3f1b0, 0x1cd0), true);
    static const auto requestRouter = acceptedRomBytes(0x208dc8, 232);
    m.mount(0x801c5938, requestRouter, true);
    if (bytes.mid(0x423ff0, 15) != "N64 PtrTablesV2")
        throw Error("Unsupported sound sample bank");
    m.registers[29] = 0x807ff000;
    auto call = [&](quint32 pc, std::initializer_list<quint32> args = {}) {
        int i = 0;
        for (auto arg : args) {
            if (i < 4)
                m.registers[4 + i] = arg;
            else
                m.word(m.registers[29] + 16 + (i - 4) * 4, arg);
            ++i;
        }
        m.call(pc, 2000000);
    };
    m.service(0x800901c0, [] {}); // Data-cache writeback has no host side effect.
    call(0x80081db4, {bank, 0x429cd0u});
    call(0x80081f7c, {effects});
    // Native game loader binds this effects bank to the second sample bank.
    call(0x8008202c, {effects, bank});
    for (const auto &[a, v] :
         std::array<std::pair<quint32, quint32>, 8>{{{0x800b1804, 68},
                                                     {0x800b1808, voices},
                                                     {0x800b180c, channels},
                                                     {0x800b1810, channels + 4 * 0x13c},
                                                     {0x800b1814, 60},
                                                     {0x800b1818, 16666},
                                                     {0x800b1820, 1},
                                                     {0x800b1824, 0x12345678}}})
        m.word(a, v);
    m.half(0x800b181c, 26623);
    m.half(0x800b181e, 32767);
    for (int i = 0; i < 68; ++i)
        call(0x80083738, {channels + quint32(i) * 0x13c});
    QHash<quint32, std::shared_ptr<Sample>> samples;
    auto sample = [&](quint32 wave) {
        if (samples.contains(wave))
            return samples.value(wave);
        const auto start = m.word(wave), length = m.word(wave + 4), book = m.word(wave + 16);
        if (start > quint32(bytes.size()) || length > quint32(bytes.size()) - start ||
            length > 0x400000 || m.byte(wave + 8) > 1)
            throw Error("Unsupported or out-of-range sound sample");
        if(m.byte(wave+8)==1){
            if(length%2)throw Error("Invalid raw16 sound length");
            auto result=std::make_shared<Sample>();result->pcm.resize(length/2);
            for(quint32 i=0;i<length/2;++i)result->pcm[i]=qint16(u16(bytes,start+i*2));
            if(const auto loop=m.word(wave+12)) {
                result->loopStart=m.word(loop);result->loopEnd=m.word(loop+4);result->loops=m.word(loop+8);
                if(result->loops && (result->loopStart<0 || result->loopEnd<=result->loopStart || result->loopEnd>result->pcm.size()))
                    throw Error("Invalid raw sound loop");
            }
            samples.insert(wave,result);return result;
        }
        const int order = int(m.word(book)), predictors = int(m.word(book + 4));
        if (order < 1 || order > 8 || predictors < 1 || predictors > 16 || length % 9)
            throw Error("Invalid sound predictor or frame data");
        QVector<vadpcm_vector> coefficients(order * predictors);
        for (int i = 0; i < coefficients.size(); ++i)
            for (int j = 0; j < 8; ++j)
                coefficients[i].v[j] = qint16(m.half(book + 8 + (i * 8 + j) * 2));
        auto result = std::make_shared<Sample>();
        result->pcm.resize(length / 9 * 16);
        vadpcm_vector state{};
        if (vadpcm_decode(predictors, order, coefficients.constData(), &state, length / 9,
                          result->pcm.data(), bytes.constData() + start) != kVADPCMErrNone)
            throw Error("Invalid sound predictor index");
        if (const auto loop = m.word(wave + 12)) {
            result->loopStart = int(m.word(loop));
            result->loopEnd = int(m.word(loop + 4));
            result->loops = m.word(loop + 8);
            if (result->loops && (result->loopStart < 0 || result->loopEnd <= result->loopStart ||
                                  result->loopEnd > result->pcm.size()))
                throw Error("Invalid sound sample loop");
        }
        samples.insert(wave, result);
        return result;
    };
    std::array<Voice, 64> active;
    auto voice = [&]() -> Voice & {
        const auto address = m.registers[4];
        if (address < voices || address >= voices + 64 * 28 || (address - voices) % 28)
            throw Error("Sound voice is outside the preview pool");
        return active[(address - voices) / 28];
    };
    SoundPreview result;
    int audioTick = 0;
    QHash<quint32,QByteArray> channelStates;
    QHash<quint32,int> ordinals;
    quint32 flushingChannel = 0;
    m.observe(0x80083738,[&]{ordinals.remove(m.registers[4]);});
    m.observe(0x8008236c,[&]{
        const auto c=m.registers[17];
        if(collectParts) {
            auto state=m.memory.mid(m.physical(c,0x13c),0x13c);
            state.resize(soundPartStateSize);put32(state,0x148,m.word(0x800b1824));channelStates[c]=state;
        }
    });
    m.observe(0x80082ae8,[&]{flushingChannel=m.registers[4];});
    m.service(0x800884c0, [&] {
        auto &v = voice();
        v.sample = sample(m.registers[5]);
        v.position = 0;
        v.loops = v.sample->loops;
        ++result.voices;
        if (collectParts) {
            v.part = int(result.parts.size());
            result.parts.append({audioTick, int((m.registers[4] - voices) / 28),
                                 m.word(m.registers[5]), {}});
            auto state=channelStates.value(flushingChannel);
            if(state.size()==soundPartStateSize) {
                const auto owner=m.word(flushingChannel+0x78);
                const bool carrier=owner>=64 && m.word(owner-64)==0x4c43534e && m.word(owner-60)==0x44303031 && m.word(owner-48)==3;
                put32(state,0x13c,m.word(flushingChannel+0x80)-(carrier?owner:effects));
                put32(state,0x140,++ordinals[flushingChannel]);put32(state,0x144,audioTick);
                result.parts.last().state=state;
            }
        }
    });
    m.service(0x80088550, [&] { voice().sample.reset(); });
    m.service(0x80088410, [&] {
        auto &v = voice();
        v.targetVolume = std::clamp(int(m.registers[5]), 0, 32767) / 32767.;
        v.ramp = std::clamp(int(m.registers[6] * .032), 0, 32000);
        if (!v.ramp)
            v.volume = v.targetVolume;
    });
    m.service(0x80088380, [&] {
        const auto bits = m.registers[5];
        float pitch;
        std::memcpy(&pitch, &bits, 4);
        if (!std::isfinite(pitch) || pitch < 0 || pitch > 2)
            throw Error("Invalid sound pitch");
        voice().pitch = pitch;
    });
    m.service(0x800882e0, [&] { voice().pan = int(m.registers[5] & 127); });
    m.service(0x80088240, [] {}); // Dry audition, no N64 reverb return.
    QVector<AudioCue> cues = timeline ? *timeline : QVector<AudioCue>{{0, -1, request}};
    if (imported) cues[0].pcm = imported->pcm;
    std::stable_sort(cues.begin(), cues.end(), [](const auto &a, const auto &b) { return a.tick < b.tick; });
    QHash<QByteArray, quint32> importedBanks;
    QHash<QByteArray, quint32> authoredBanks;
    quint32 submit = 0;
    quint32 nextBank = 0x80300000;
    int lastTick = visualTicks * 2, nextCue = 0;
    for (const auto &cue : cues) {
        if (cue.tick < 0 || cue.tick > 2700) throw Error("Sound cue is outside the preview");
        lastTick = qMax(lastTick, cue.tick * 2);
        if (!cue.source.isEmpty()) {
            const auto source=AttackSound::fromJson(cue.source);
            lastTick=qMax(lastTick,cue.tick*2+lastPartStart(source,cue.variant));
            const auto key=QJsonDocument(cue.source).toJson(QJsonDocument::Compact);
            if(authoredBanks.contains(key))continue;
            if(!submit)submit=installSoundPreviewRuntime(m);
            const auto encoded=buildSoundSource(source,bytes.size());bytes+=encoded;
            if(nextBank+encoded.size()>channels)throw Error("Private sounds exceed the preview allocation");
            m.mount(nextBank,encoded);authoredBanks.insert(key,nextBank);
            nextBank+=(encoded.size()+15)&~15;continue;
        }
        if (cue.pcm.isEmpty() || importedBanks.contains(cue.pcm)) continue;
        AttackSound sound; sound.pcm = cue.pcm;
        const auto custom = sound.bank(bytes.size()); bytes += custom;
        if (nextBank + custom.size() > channels) throw Error("Imported sound preview exceeds its bank allocation");
        m.mount(nextBank, custom, false);
        call(0x80081db4, {nextBank, 0});
        call(0x80081f7c, {nextBank + 128});
        call(0x8008202c, {nextBank + 128, nextBank});
        importedBanks.insert(cue.pcm, nextBank + 128);
        nextBank += (custom.size() + 15) & ~15;
    }
    // Imported bank initialization changes the default bank. Restore retail.
    call(0x80081f7c, {effects});
    // Preview loops are bounded. Original sequencing runs at 60 Hz; the game
    // requests a 32 kHz DAC at boot (ROM 22B4), independent of visual 30 Hz.
    for (int tick = 0; tick < lastTick + 900; ++tick) {
        if (cancel && cancel->load())
            return {};
        audioTick = tick;
        while (nextCue < cues.size() && cues[nextCue].tick * 2 == tick) {
            const auto &cue = cues[nextCue++];
            if (!cue.source.isEmpty())
                call(submit,{authoredBanks[QJsonDocument(cue.source).toJson(QJsonDocument::Compact)],quint32(cue.variant)});
            else if (!cue.pcm.isEmpty())
                call(0x80083b24, {importedBanks[cue.pcm], 0, 128, 128, 0xffffffff});
            else if (cue.request >= 0 && cue.request < int(u32(bytes, 0x4e3144)))
                call(0x801c5938, {0, quint32(cue.request)});
            else ++result.unresolved;
        }
        call(0x800eac24);
        call(0x800eaf1c);
        call(0x800822ac);
        const int count = (tick + 1) * 32000 / 60 - tick * 32000 / 60;
        const auto offset = result.pcm.size();
        result.pcm.resize(offset + count * 4);
        for (int i = 0; i < count; ++i) {
            double left = 0, right = 0;
            for (auto &v : active) {
                if (!v.sample)
                    continue;
                auto &s = *v.sample;
                if (v.loops && v.position >= s.loopEnd) {
                    v.position =
                        s.loopStart + std::fmod(v.position - s.loopEnd, s.loopEnd - s.loopStart);
                    if (v.loops != 0xffffffff)
                        --v.loops;
                }
                if (v.position >= s.pcm.size()) {
                    v.sample.reset();
                    continue;
                }
                if (v.ramp) {
                    v.volume += (v.targetVolume - v.volume) / v.ramp;
                    --v.ramp;
                }
                const int at = int(v.position);
                const double fraction = v.position - at;
                const int next = v.loops && at + 1 >= s.loopEnd
                                     ? s.loopStart
                                     : std::min(at + 1, int(s.pcm.size()) - 1);
                const double value =
                    (s.pcm[at] * (1 - fraction) + s.pcm[next] * fraction) * v.volume;
                const double partLeft = value * panGain[v.pan];
                const double partRight = value * panGain[127 - v.pan];
                left += partLeft;
                right += partRight;
                if (collectParts && v.part >= 0) {
                    auto &pcm = result.parts[v.part].pcm;
                    const auto partOffset = pcm.size();
                    pcm.resize(partOffset + 4);
                    qToLittleEndian<qint16>(qint16(std::clamp(partLeft * .5, -32768., 32767.)), pcm.data() + partOffset);
                    qToLittleEndian<qint16>(qint16(std::clamp(partRight * .5, -32768., 32767.)), pcm.data() + partOffset + 2);
                }
                v.position += v.pitch;
            }
            // Fixed headroom, not per-sound normalization: relative loudness remains.
            qToLittleEndian<qint16>(qint16(std::clamp(left * .5, -32768., 32767.)),
                                    result.pcm.data() + offset + i * 4);
            qToLittleEndian<qint16>(qint16(std::clamp(right * .5, -32768., 32767.)),
                                    result.pcm.data() + offset + i * 4 + 2);
        }
        result.ticks = tick + 1;
        bool busy = false;
        for (int i = 4; i < 68; ++i)
            busy |= m.word(channels + i * 0x13c + 4) != 0;
        const bool pending=submit && m.word(0x80511000+4112+4);
        if (!busy && !pending && nextCue == cues.size() && tick + 1 >= visualTicks * 2)
            return result;
    }
    result.limited = true;
    return result;
}
SoundPreview renderSoundPreview(const Rom &rom,int request,const std::shared_ptr<std::atomic_bool> &cancel,bool parts){return render(rom,request,cancel,nullptr,parts);}
SoundPreview renderImportedSoundPreview(const Rom &rom,const AttackSound &s,const std::shared_ptr<std::atomic_bool> &cancel,bool parts){
    s.validate();if(s.pcm.isEmpty())throw Error("No imported sound");return render(rom,1,cancel,&s,parts);
}
SoundPreview renderAuthoredSound(const Rom &rom,const AttackSound &s,int variant,
                                const std::shared_ptr<std::atomic_bool> &cancel,bool parts) {
    if(!s.hasParts()) {
        if(!s.pcm.isEmpty())return renderImportedSoundPreview(rom,s,cancel,parts);
        const int request=s.cue>=0 ? u16(rom.bytes(),0x2123a0+s.cue*4+(variant?2:0))
                                   : !variant && s.enemyRequest>=0?s.enemyRequest:s.request;
        return renderSoundPreview(rom,request,cancel,parts);
    }
    AudioCue cue{0,-1,-2};cue.source=s.json();cue.variant=variant;
    const QVector<AudioCue> cues{cue};
    auto result=render(rom,0,cancel,nullptr,parts,&cues,0);
    if(!parts)return result;
    if(!s.parts.isEmpty()) {
        auto base=s;base.parts={};
        result.parts=renderAuthoredSound(rom,base,variant,cancel,true).parts;
        for(const auto &value:s.parts) {
            const auto p=value.toObject();const int i=p["index"].toInt();
            if(i<0 || i>=result.parts.size())throw Error("Edited part is absent from this sound variant");
            auto &part=result.parts[i];
            if(p["tick"].toInt()>=0)part.tick=p["tick"].toInt();
            if(p["muted"].toBool())part.pcm.clear();
            else part.pcm=renderAuthoredSound(rom,AttackSound::fromJson(p["source"].toObject()),variant,cancel,true).pcm;
        }
    } else if(!s.state.isEmpty() && !result.parts.isEmpty()) {
        result.parts.resize(1); result.parts[0].tick=0;
        result.pcm=result.parts[0].pcm;
    }
    return result;
}
SoundPreview renderSoundTimeline(const Rom &rom, const QVector<AudioCue> &cues, int visualTicks,
                                const std::shared_ptr<std::atomic_bool> &cancel,bool parts) {
    if (visualTicks < 0 || visualTicks > 2700) throw Error("Effect preview is too long");
    return render(rom, 0, cancel, nullptr, parts, &cues, visualTicks);
}

QVector<SongInfo> songCatalog() {
    static const QVector<SongInfo> catalog{
        {0, "Overture", "Title Screen / Opening Stage"},
        {1, "(Empty slot 1)", "Unused", true},
        {2, "Class Introduction", "Class Demo / Introduction"},
        {3, "New Game / Options", "New Game Setup & Questions"},
        {4, "Save / Load Menu", "Save & Load File Select"},
        {5, "(Empty slot 5)", "Unused", true},
        {6, "World Map", "Palatinus Campaign Map"},
        {7, "Organize / Warren Report", "Army Organization & Reports"},
        {8, "Cutscene / Event 08", "Story Cutscene"},
        {9, "Cutscene / Event 09", "Story Cutscene"},
        {10, "Stage Victory", "Mission Accomplished"},
        {11, "Stage Defeat", "Mission Failed / Game Over"},
        {12, "Cutscene / Event 12", "Story Cutscene"},
        {13, "Special Track 13", "Hidden Sound Test / Event"},
        {14, "Special Track 14", "Hidden Sound Test / Event"},
        {15, "(Empty slot 15)", "Unused", true},
        {16, "Chapter Opening", "Chapter Title Card"},
        {17, "Stage Map I (Revolt)", "Early Campaign Stages (Tenne Plains)"},
        {18, "Stage Map II", "Mid & Late Campaign Stages"},
        {19, "Stage Map III (Decisive Battleground)", "Volmus Mine & Early-Mid Stages"},
        {20, "Stage Map IV", "Highland & Mountain Stages"},
        {21, "Stage Map V", "Mid-Campaign Field Stages"},
        {22, "Cutscene / Event 22", "Story Cutscene"},
        {23, "Stage Map VI", "Special Stage (Key 29)"},
        {24, "Stage Map VII", "Fortress & Late Castle Stages"},
        {25, "Stage Map VIII (Final)", "Final Castle Stage (Key 54)"},
        {26, "Battle (Normal)", "Standard Squad Battle"},
        {27, "Battle (Legion)", "Legion Battle"},
        {28, "Boss Battle (Default)", "Boss Battle Fallback"},
        {29, "Boss Battle (Group A)", "Major Boss Theme A"},
        {30, "Boss Battle (Group B)", "Major Boss Theme B"},
        {31, "Final Boss Battle", "Final Boss Theme"},
        {32, "Battle Defeat / Draw", "Battle Loss or Draw"},
        {33, "Battle Victory", "Battle Win Fanfare"},
        {34, "Cutscene / Event 34", "Story Cutscene"},
        {35, "Cutscene / Event 35", "Story Cutscene"},
        {36, "Cutscene / Event 36", "Story Cutscene"},
        {37, "Cutscene / Event 37", "Story Cutscene"},
        {38, "Cutscene / Event 38", "Story Cutscene"},
        {39, "Cutscene / Event 39", "Story Cutscene"},
        {40, "Cutscene / Event 40", "Story Cutscene"},
        {41, "Cutscene / Event 41", "Story Cutscene"},
        {42, "Cutscene / Event 42", "Story Cutscene"},
        {43, "Cutscene / Event 43", "Story Cutscene"},
        {44, "Cutscene / Event 44", "Story Cutscene"},
        {45, "Cutscene / Event 45", "Story Cutscene"},
        {46, "Cutscene / Event 46", "Story Cutscene"},
        {47, "Cutscene / Event 47", "Story Cutscene"},
        {48, "Cutscene / Event 48", "Story Cutscene"},
        {49, "Cutscene / Event 49", "Story Cutscene"},
        {50, "Cutscene / Event 50", "Story Cutscene"},
        {51, "Short Jingle 51", "Unused / Short Jingle"},
        {52, "Intro Logo Chime", "Company Logo Intro"},
        {53, "Prologue", "Opening Story Prologue"},
        {54, "Cutscene / Event 54", "Story Cutscene"},
        {55, "Shop & Church", "Town Shop & Recovery"},
        {56, "Cutscene / Event 56", "Story Cutscene"},
        {57, "Cutscene / Event 57", "Story Cutscene"},
        {58, "Cutscene / Event 58", "Story Cutscene"},
        {59, "Cutscene / Event 59", "Story Cutscene"},
        {60, "Cutscene / Event 60", "Story Cutscene"},
        {61, "Cutscene / Event 61", "Story Cutscene"},
        {62, "Cutscene / Event 62", "Story Cutscene"},
        {63, "Cutscene / Event 63", "Story Cutscene"},
        {64, "Ending Theme", "Credits / Ending"},
        {65, "Epilogue", "Ending Epilogue"},
    };
    return catalog;
}

QString songLabel(int songId, const CustomMusicLibrary *custom) {
    if (custom) {
        if (const auto *entry = custom->track(songId))
            return QString("%1 · %2 (Custom)").arg(songId, 2, 10, QChar('0')).arg(entry->name);
    }
    const auto &cat = songCatalog();
    if (songId >= 0 && songId < cat.size())
        return QString("%1 · %2").arg(songId, 2, 10, QChar('0')).arg(cat[songId].name);
    return QString("Track %1").arg(songId);
}

struct LibmusAudioSession::Impl {
    static constexpr quint32 bgmBank = 0x80164770U;
    static constexpr quint32 sfxBank = 0x80104710U;
    static constexpr quint32 fxBank = 0x8010a760U;
    static constexpr quint32 bgmChannelAddr = 0x800eb0b0U;
    static constexpr quint32 songBuf0 = 0x800ebb00U;
    static constexpr quint32 songBuf1 = 0x800f6300U;
    static constexpr quint32 fifoBuf = 0x80420000U;

    QByteArray romBytes;
    qsizetype baseRomSize = 0;
    EffectMachine m;
    std::array<double, 128> panGain{};
    QHash<quint32, std::shared_ptr<Sample>> samples;
    std::array<Voice, 64> active{};
    std::array<bool, 64> voiceIsSfx{};
    quint32 flushingChannel = 0;
    int tickCount = 0;
    int fxCount = 0;
    int currentSong = -1;
    double songGain = 1.0;
    double sfxGain = 1.0;
    QHash<quint32, int> channelLoopHits;
    int streamLoopHits = 0;
    bool playingStream = false;
    quint32 activeBgmBank = bgmBank;
    const CustomMusicLibrary *customMusic = nullptr;

    void call(quint32 pc, std::initializer_list<quint32> args = {}) {
        int i = 0;
        for (auto arg : args) {
            if (i < 4)
                m.registers[4 + i] = arg;
            else
                m.word(m.registers[29] + 16 + (i - 4) * 4, arg);
            ++i;
        }
        m.call(pc, 2000000);
    }

    std::shared_ptr<Sample> decodeSample(quint32 wave) {
        if (samples.contains(wave))
            return samples.value(wave);
        const auto start = m.word(wave), length = m.word(wave + 4), book = m.word(wave + 16);
        if (start > quint32(romBytes.size()) || length > quint32(romBytes.size()) - start ||
            length > 0x1000000U || m.byte(wave + 8) > 1)
            throw Error("Unsupported or out-of-range sound sample");
        if (m.byte(wave + 8) == 1) {
            if (length % 2) throw Error("Invalid raw16 sound length");
            auto result = std::make_shared<Sample>();
            result->pcm.resize(length / 2);
            for (quint32 i = 0; i < length / 2; ++i)
                result->pcm[i] = qint16(u16(romBytes, start + i * 2));
            if (const auto loop = m.word(wave + 12)) {
                result->loopStart = int(m.word(loop));
                result->loopEnd = int(m.word(loop + 4));
                result->loops = m.word(loop + 8);
            }
            samples.insert(wave, result);
            return result;
        }
        const int order = int(m.word(book)), predictors = int(m.word(book + 4));
        if (order < 1 || order > 8 || predictors < 1 || predictors > 16 || length % 9)
            throw Error("Invalid sound predictor or frame data");
        QVector<vadpcm_vector> coefficients(order * predictors);
        for (int i = 0; i < coefficients.size(); ++i)
            for (int j = 0; j < 8; ++j)
                coefficients[i].v[j] = qint16(m.half(book + 8 + (i * 8 + j) * 2));
        auto result = std::make_shared<Sample>();
        result->pcm.resize(length / 9 * 16);
        vadpcm_vector state{};
        if (vadpcm_decode(predictors, order, coefficients.constData(), &state, length / 9,
                          result->pcm.data(), romBytes.constData() + start) != kVADPCMErrNone)
            throw Error("Invalid sound predictor index");
        if (const auto loop = m.word(wave + 12)) {
            result->loopStart = int(m.word(loop));
            result->loopEnd = int(m.word(loop + 4));
            result->loops = m.word(loop + 8);
            if (result->loops && (result->loopStart < 0 || result->loopEnd <= result->loopStart ||
                                  result->loopEnd > result->pcm.size()))
                result->loops = 0;
        }
        samples.insert(wave, result);
        return result;
    }

    int voiceIndex() const {
        const auto address = m.registers[4];
        if (address < voices || address >= voices + 64 * 28 || (address - voices) % 28)
            throw Error("Sound voice is outside the preview pool");
        return int((address - voices) / 28);
    }

    explicit Impl(const Rom &rom, const CustomMusicLibrary *custom) : customMusic(custom) {
        rom.requireSupported();
        romBytes = rom.bytes();
        baseRomSize = romBytes.size();
        if (romBytes.size() < 0x4f1000)
            throw Error("ROM image is incomplete for audio preview");
        fxCount = int(u32(romBytes, 0x4e3144));
        m.mount(0x80070000, romBytes.mid(0x400, 0x2ec00), true);
        m.mount(0x800a7c00, romBytes.mid(0x38000, 0x7000), false);
        for (size_t i = 0; i < panGain.size(); ++i)
            panGain[i] = qint16(m.half(0x800a9d40 + quint32(i * 2))) / 32768.;
        m.mount(bgmBank, romBytes.mid(0x2b8ba0, 0x66b0), false);
        m.mount(sfxBank, romBytes.mid(0x423ff0, 0x5ce0), false);
        m.mount(fxBank, romBytes.mid(0x4e3140, 0xde70), false);
        m.mount(0x800e9c20, romBytes.mid(0x3f1b0, 0x1cd0), true);
        static const auto requestRouter = acceptedRomBytes(0x208dc8, 232);
        m.mount(0x801c5938, requestRouter, true);
        if (romBytes.mid(0x2b8ba0, 15) != "N64 PtrTablesV2" ||
            romBytes.mid(0x423ff0, 15) != "N64 PtrTablesV2")
            throw Error("Unsupported sound sample bank");
        m.registers[29] = 0x807ff000;

        m.service(0x800901c0, [] {}); // osWritebackDCache
        m.service(0x80090010, [] {}); // osInvalDCache
        m.service(0x800900c0, [] {}); // osInvalICache
        // PI-DMA helper func_0001a380(romAddr, ramDest, size)
        m.service(0x80089f80, [this] {
            const quint32 romAt = m.registers[4];
            const quint32 ramAt = m.registers[5];
            const quint32 len = m.registers[6];
            if (romAt > quint32(romBytes.size()) || len > quint32(romBytes.size()) - romAt || len > 0x20000U)
                throw Error("Audio DMA transfer is outside cartridge bounds");
            const auto phys = m.physical(ramAt, len);
            std::memcpy(m.memory.data() + phys, romBytes.constData() + romAt, len);
        });

        call(0x80081db4, {bgmBank, 0x2bf250u});
        call(0x80081df0, {bgmBank});
        call(0x80081db4, {sfxBank, 0x429cd0u});
        call(0x80081f7c, {fxBank});
        call(0x8008202c, {fxBank, sfxBank});

        for (const auto &[a, v] :
             std::array<std::pair<quint32, quint32>, 12>{{{0x800b1804, 68},
                                                          {0x800b1808, voices},
                                                          {0x800b180c, channels},
                                                          {0x800b1810, channels + 4 * 0x13c},
                                                          {0x800b1814, 60},
                                                          {0x800b1818, 16666},
                                                          {0x800b1820, 1},
                                                          {0x800b1824, 0x12345678},
                                                          {0x800b1844, 0},
                                                          {0x800b1848, 0},
                                                          {0x800b184c, 64},
                                                          {0x800b1850, fifoBuf}}})
            m.word(a, v);
        m.half(0x800b181c, 26623);
        m.half(0x800b181e, 32767);
        for (int i = 0; i < 68; ++i)
            call(0x80083738, {channels + quint32(i) * 0x13c});

        // Initialize resident sound channel song buffers (mirrors func_0003f27c).
        m.word(bgmChannelAddr + 0x48, songBuf0);
        m.word(0x800eb100U + 0x48, songBuf1);
        m.word(0x800eb150U + 0x48, songBuf1);
        m.word(0x800eb240U + 0x28, 0xffffffffU);
        m.word(0x800eb290U + 0x28, 0xffffffffU);

        m.observe(0x80082ae8, [this] { flushingChannel = m.registers[4]; });
        // Observe libmus opcode 0xA1 (func_00014a14) loop jump on BGM channels.
        m.observe(0x80084614, [this] {
            const quint32 ch = m.registers[4];
            if (!playingStream && ch >= channels && ch < channels + 68 * 0x13c && m.word(ch + 0x78) == 0)
                channelLoopHits[ch] = channelLoopHits.value(ch, 0) + 1;
        });
        // Observe libmus opcode 0x96 (func_0001489c) infinite loop end (loopcount == 0xFF) on BGM channels.
        m.observe(0x8008449c, [this] {
            const quint32 ch = m.registers[4];
            if (!playingStream && ch >= channels && ch < channels + 68 * 0x13c && m.word(ch + 0x78) == 0) {
                const int depth = int(m.byte(ch + 0xdb));
                if (depth >= 1 && depth <= 4 && m.byte(ch + 0x120 + quint32(depth - 1)) == 0xff)
                    channelLoopHits[ch] = channelLoopHits.value(ch, 0) + 1;
            }
        });
        m.service(0x800884c0, [this] {
            const int idx = voiceIndex();
            auto &v = active[idx];
            v.sample = decodeSample(m.registers[5]);
            v.position = 0;
            v.loops = v.sample->loops;
            voiceIsSfx[idx] = flushingChannel ? (m.word(flushingChannel + 0x78) != 0) : false;
        });
        m.service(0x80088550, [this] { active[voiceIndex()].sample.reset(); });
        m.service(0x80088410, [this] {
            auto &v = active[voiceIndex()];
            v.targetVolume = std::clamp(int(m.registers[5]), 0, 32767) / 32767.;
            v.ramp = std::clamp(int(m.registers[6] * .032), 0, 32000);
            if (!v.ramp)
                v.volume = v.targetVolume;
        });
        m.service(0x80088380, [this] {
            const auto bits = m.registers[5];
            float pitch;
            std::memcpy(&pitch, &bits, 4);
            if (!std::isfinite(pitch) || pitch < 0 || pitch > 4)
                pitch = 1.0f;
            active[voiceIndex()].pitch = std::clamp(double(pitch), 0.0, 2.0);
        });
        m.service(0x800882e0, [this] { active[voiceIndex()].pan = int(m.registers[5] & 127); });
        m.service(0x80088240, [] {});
    }
};

LibmusAudioSession::LibmusAudioSession(const Rom &rom, const CustomMusicLibrary *custom)
    : impl_(std::make_unique<Impl>(rom, custom)) {}
LibmusAudioSession::~LibmusAudioSession() = default;

void LibmusAudioSession::playSong(int songId, int fadeFrames) {
    impl_->channelLoopHits.clear();
    impl_->streamLoopHits = 0;
    impl_->playingStream = false;
    impl_->activeBgmBank = Impl::bgmBank;
    if (impl_->customMusic && impl_->customMusic->contains(songId)) {
        const auto *entry = impl_->customMusic->track(songId);
        // Stop any running BGM and drain libmus's 1-tick deferred stop (cp->unk10 -> cp->unk04 = 0)
        // BEFORE overwriting songBuf0 (0x800EBB00), matching retail tu_0003f1b0.c:93-99.
        impl_->call(0x800ea76c);
        for (int drain = 0; drain < 4 && songSequencerActive(); ++drain)
            impl_->call(0x800822ac);
        impl_->channelLoopHits.clear();
        impl_->streamLoopHits = 0;
        for (size_t i = 0; i < impl_->active.size(); ++i)
            if (!impl_->voiceIsSfx[i])
                impl_->active[i].sample.reset();
        // Evict cached samples referencing songBuf0 from prior custom streams.
        for (auto it = impl_->samples.begin(); it != impl_->samples.end();) {
            if (it.key() >= Impl::songBuf0 && it.key() < Impl::songBuf1)
                it = impl_->samples.erase(it);
            else
                ++it;
        }
        const quint32 scaledVol =
            quint32(std::clamp(int(std::llround(double(entry->volume) * 266.24)), 0, 32767));
        if (entry->kind == CustomTrackKind::VadpcmStream) {
            const auto unpacked = CustomMusicLibrary::unpackStream(entry->payload);
            impl_->romBytes.truncate(impl_->baseRomSize);
            while (impl_->romBytes.size() % 16)
                impl_->romBytes.append(char(0));
            const quint32 streamRomAddr = quint32(impl_->romBytes.size());
            impl_->romBytes.append(unpacked.streamFrames);
            const auto phys = impl_->m.physical(Impl::songBuf0, quint32(unpacked.headerAndSong.size()));
            std::memcpy(impl_->m.memory.data() + phys, unpacked.headerAndSong.constData(),
                        size_t(unpacked.headerAndSong.size()));
            impl_->call(0x800814c4, {2U, scaledVol});                           // func_000118c4
            impl_->call(0x80081db4, {Impl::songBuf0, streamRomAddr});           // func_000121b4
            impl_->call(0x80081df0, {Impl::songBuf0});                          // func_000121f0
            impl_->call(0x800814f0, {Impl::songBuf0 + unpacked.songRelOffset}); // func_000118f0
            const quint32 handle = impl_->m.registers[2];
            impl_->m.word(Impl::bgmChannelAddr + 0x24, handle);
            impl_->call(0x80081d2c, {handle, 0U}); // dry reverb
            impl_->playingStream = true;
            impl_->activeBgmBank = Impl::songBuf0;
            impl_->currentSong = songId;
            return;
        }
        // Custom libmus v2.15 MIDI song using OB64's built-in bgmBank.
        const auto phys = impl_->m.physical(Impl::songBuf0, quint32(entry->payload.size()));
        std::memcpy(impl_->m.memory.data() + phys, entry->payload.constData(),
                    size_t(entry->payload.size()));
        impl_->call(0x800814c4, {2U, scaledVol});
        impl_->call(0x80081df0, {Impl::bgmBank});
        impl_->call(0x800814f0, {Impl::songBuf0});
        const quint32 handle = impl_->m.registers[2];
        impl_->m.word(Impl::bgmChannelAddr + 0x24, handle);
        impl_->call(0x80081d2c, {handle, 13U});
        impl_->playingStream = false;
        impl_->activeBgmBank = Impl::bgmBank;
        impl_->currentSong = songId;
        return;
    }
    if (songId < 0 || songId >= 66) {
        stopSong(fadeFrames);
        return;
    }
    const quint32 romStart = impl_->m.word(0x800eb4f0U + quint32(songId) * 8U);
    const quint32 romEnd = impl_->m.word(0x800eb4f0U + quint32(songId) * 8U + 4U);
    if (romEnd <= romStart + 4U || romEnd > quint32(impl_->romBytes.size())) {
        stopSong(fadeFrames);
        return;
    }
    // Always restore BGM sample bank as default before starting a song.
    impl_->call(0x80081df0, {Impl::bgmBank});
    impl_->call(0x800ea6b0, {Impl::bgmChannelAddr, quint32(songId), quint32(std::max(0, fadeFrames))});
    impl_->currentSong = songId;
}

void LibmusAudioSession::stopSong(int fadeFrames) {
    if (fadeFrames <= 0)
        impl_->call(0x800ea76c); // func_0003fcfc: stop BGM immediately
    else
        impl_->call(0x800ea7e4, {Impl::bgmChannelAddr, quint32(fadeFrames)}); // func_0003fd74
    impl_->currentSong = -1;
}

void LibmusAudioSession::playSfx(int request) {
    if (request < 0 || request >= impl_->fxCount)
        return;
    impl_->call(0x801c5938, {0, quint32(request)});
    impl_->call(0x80081df0, {Impl::bgmBank});
}

void LibmusAudioSession::stopAll() {
    impl_->call(0x800ea714); // func_0003fca4
    for (auto &v : impl_->active)
        v.sample.reset();
    impl_->currentSong = -1;
}

void LibmusAudioSession::setChannelGain(double songGain, double sfxGain) {
    impl_->songGain = std::clamp(songGain, 0.0, 2.0);
    impl_->sfxGain = std::clamp(sfxGain, 0.0, 2.0);
}

int LibmusAudioSession::activeVoiceCount() const {
    int count = 0;
    for (const auto &v : impl_->active)
        if (v.sample) ++count;
    return count;
}

int LibmusAudioSession::currentSongId() const { return impl_->currentSong; }

int LibmusAudioSession::songLoopHits() const {
    if (impl_->playingStream)
        return impl_->streamLoopHits;
    int best = 0;
    for (int count : impl_->channelLoopHits)
        best = std::max(best, count);
    return best;
}

bool LibmusAudioSession::songSequencerActive() const {
    for (int i = 0; i < 68; ++i) {
        const quint32 ch = channels + quint32(i) * 0x13c;
        if (impl_->m.word(ch + 4) != 0 && impl_->m.word(ch + 0x78) == 0)
            return true;
    }
    return false;
}

void LibmusAudioSession::resetLoopCounter() {
    impl_->channelLoopHits.clear();
    impl_->streamLoopHits = 0;
}

QByteArray LibmusAudioSession::stepTicks(int ticks) {
    if (ticks <= 0)
        return {};
    QByteArray out;
    out.reserve(ticks * 534 * 4);
    for (int t = 0; t < ticks; ++t) {
        // Keep BGM default bank active before channel manager processes queued BGM loads.
        impl_->call(0x80081df0, {impl_->activeBgmBank});
        impl_->call(0x800e9e34); // func_0003f3c4: BGM + channel manager tick
        impl_->call(0x800eac24); // SFX queue step 1
        impl_->call(0x800eaf1c); // SFX queue step 2
        impl_->call(0x800822ac); // func_000126ac: libmus 60 Hz sequencer update

        const int tick = impl_->tickCount++;
        const int count = (tick + 1) * 32000 / 60 - tick * 32000 / 60;
        const auto offset = out.size();
        out.resize(offset + count * 4);
        for (int i = 0; i < count; ++i) {
            double left = 0, right = 0;
            bool countedStreamLoopThisSample = false;
            for (size_t vi = 0; vi < impl_->active.size(); ++vi) {
                auto &v = impl_->active[vi];
                if (!v.sample)
                    continue;
                auto &s = *v.sample;
                if (v.loops && v.position >= s.loopEnd) {
                    v.position = s.loopStart + std::fmod(v.position - s.loopEnd, s.loopEnd - s.loopStart);
                    if (v.loops != 0xffffffffU)
                        --v.loops;
                    else if (impl_->playingStream && !impl_->voiceIsSfx[vi] && !countedStreamLoopThisSample) {
                        ++impl_->streamLoopHits;
                        countedStreamLoopThisSample = true;
                    }
                }
                if (v.position >= s.pcm.size()) {
                    v.sample.reset();
                    continue;
                }
                if (v.ramp) {
                    v.volume += (v.targetVolume - v.volume) / v.ramp;
                    --v.ramp;
                }
                const int at = int(v.position);
                const double fraction = v.position - at;
                const int next = v.loops && at + 1 >= s.loopEnd
                                     ? s.loopStart
                                     : std::min(at + 1, int(s.pcm.size()) - 1);
                const double chGain = impl_->voiceIsSfx[vi] ? impl_->sfxGain : impl_->songGain;
                const double value =
                    (s.pcm[at] * (1.0 - fraction) + s.pcm[next] * fraction) * v.volume * chGain;
                left += value * impl_->panGain[v.pan];
                right += value * impl_->panGain[127 - v.pan];
                v.position += v.pitch;
            }
            qToLittleEndian<qint16>(qint16(std::clamp(left * 0.45, -32768.0, 32767.0)),
                                    out.data() + offset + i * 4);
            qToLittleEndian<qint16>(qint16(std::clamp(right * 0.45, -32768.0, 32767.0)),
                                    out.data() + offset + i * 4 + 2);
        }
    }
    return out;
}

SoundPreview renderSongPreview(const Rom &rom, int songId, int durationMs,
                               const std::shared_ptr<std::atomic_bool> &cancel) {
    if (songId < 0 || songId >= 66)
        throw Error("Music track ID is outside the game's 0..65 song table");
    const int totalTicks = std::clamp(durationMs * 60 / 1000, 1, 5400);
    LibmusAudioSession session(rom);
    session.playSong(songId, 0);
    SoundPreview out;
    out.pcm.reserve(totalTicks * 534 * 4);
    for (int t = 0; t < totalTicks; t += 6) {
        if (cancel && cancel->load())
            return {};
        const int step = std::min(6, totalTicks - t);
        out.pcm += session.stepTicks(step);
        out.ticks += step;
        out.voices = std::max(out.voices, session.activeVoiceCount());
    }
    return out;
}
} // namespace lordly
