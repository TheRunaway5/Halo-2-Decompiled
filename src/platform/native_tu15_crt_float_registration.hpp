#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_tu15_crt_float {

inline void register_formatters(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRecordObserver &observe,
    const std::function<void(std::uint32_t)> &instruction,
    std::uint32_t &result, std::uint32_t &stack_pointer) {
    struct Registration {
        std::uint32_t site;
        std::uint32_t slot;
        std::uint32_t formatter;
    };
    constexpr std::uint32_t default_formatter = 0x331e10u;
    constexpr std::array registrations{
        Registration{0x32cbc5u, 0x46ec80u, default_formatter},
        Registration{0x32cbcau, 0x46ec84u, 0x331abdu},
        Registration{0x32cbd4u, 0x46ec88u, 0x331b22u},
        Registration{0x32cbdeu, 0x46ec8cu, 0x331a65u},
        Registration{0x32cbe8u, 0x46ec90u, 0x331b08u},
        Registration{0x32cbf2u, 0x46ec94u, default_formatter},
    };

    if (instruction) instruction(0x32cbc0u);
    result = default_formatter;
    for (const auto &registration : registrations) {
        if (instruction) instruction(registration.site);
        physics_step_detail::w(memory, observe, registration.site, registration.slot,
            sizeof(registration.formatter), registration.formatter);
    }

    // The retained return must still fault before advancing an unreadable stack.
    if (instruction) instruction(0x32cbf7u);
    (void)physics_step_detail::r(memory, stack_pointer);
    stack_pointer += sizeof(std::uint32_t);
}

} // namespace halo2::native_tu15_crt_float
