#pragma once

#include "halo2/physics_world_runtime.hpp"

#include <optional>

namespace halo2 {

// 12E32B and 12E6A8 call 1A9D90 with EAX holding the unic datum, EDI holding
// the source string ID and one stack argument pointing to 256 UTF-16 units.
// An unset language calls the platform's 1A9DA2 -> 33A4A6 service.
// Prepared cache callers can supply a verified resident ID for the same
// authored string. The source register and tag range remain unchanged.
void native_campaign_save_notice_locale_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {},
    std::optional<std::uint32_t> resident_key = std::nullopt);

} // namespace halo2
