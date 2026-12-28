#pragma once
#include "engine/campaign_runtime.h"
#include "rebuild/compiler.h"
#include <optional>
namespace lordly {
struct CampaignDataBuild {
    bool active = false;
    quint32 descriptor = 0;
    quint32 payloadRom = 0;
    quint32 payloadSize = 0;
    quint32 totalSize = 0;
    int version = 0;
};
CampaignDataBuild buildCampaignDataPack(const Project &p, QByteArray &image,
                                        const std::optional<CampaignPlacement> &prior);
}
