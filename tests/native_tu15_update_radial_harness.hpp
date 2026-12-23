#pragma once
#include "native_tu15_update_service_harness.hpp"
#include "halo2/source_physics_entry_observation.hpp"

namespace update_service_harness {
// Both gameplay listeners and host diagnostics must see the same entries,
// normal returns and ABI. A fault unwinds without a return notification.
template<auto Body>
decltype(auto) observe_radial(WorldState &s) {
    const auto note = [](Word marker, const SourcePhysicsWorldRuntimeAbi &abi) {
        auto hash = mix(marker, abi.eflags);
        for (auto reg : abi.gp) hash = mix(hash, reg);
        log_call(hash);
    };
    SourceAreaDamageBindingTu15 area(s.memory, [&](const auto &abi) { note(0xad000000, abi); });
    SourcePhysicsEntryObserverBinding diagnostics(s.memory, [&](bool entering, Word pc, const auto &abi) {
        note(pc | (Word(entering) << 31), abi);
        if (entering && policy % 32 == 30) throw std::runtime_error("Interrupted at physics entry");
    });
    return Body(s);
}
} // namespace update_service_harness
