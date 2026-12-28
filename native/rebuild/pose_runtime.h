#pragma once
#include "engine/class_data.h"
#include "engine/rom.h"
#include <optional>
namespace lordly {
quint32 poseHeightRuntimeAddress(const Rom &, const std::optional<ClassPlacement> &);
inline constexpr quint32 poseHeightHeaderSize = 16;
}
