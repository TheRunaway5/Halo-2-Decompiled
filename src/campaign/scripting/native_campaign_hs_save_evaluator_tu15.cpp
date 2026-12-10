#include "halo2/native_campaign_hs_save_evaluator_tu15.hpp"

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2 {

void native_campaign_hs_save_evaluator_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &eax = abi.gp[0];
    auto &ecx = abi.gp[1];
    auto &esp = abi.gp[4];
    const auto at = [&](std::uint32_t site) {
        if (services.instruction)
            services.instruction(site);
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        at(site);
        const auto destination = esp - 4u;
        if (observe) {
            const SourcePhysicsContactRecordObserver committed = [&](const auto &store) {
                esp = destination;
                observe(store);
            };
            w(memory, committed, site, destination, 4u, value);
        } else {
            w(memory, observe, site, destination, 4u, value);
            esp = destination;
        }
    };
    const auto call = [&](std::uint32_t site, std::uint32_t target) {
        const auto saved_stack = esp;
        push(site, site + 5u);
        if (!services.required_owner)
            throw std::runtime_error("Native game_safe_to_save requires its actual child owner");
        services.required_owner(memory, {site, target, false}, abi, observe);
        if (esp != saved_stack)
            throw std::runtime_error("Native game_safe_to_save child returned an unbalanced frame");
    };

    push(0x2b3910u, ecx);
    at(0x2b3911u);
    w(memory, observe, 0x2b3911u, esp, 4u, 0u);
    call(0x2b3918u, 0x22cb90u);
    at(0x2b391du);
    ecx = r(memory, esp + 0xcu);
    at(0x2b3921u);
    w(memory, observe, 0x2b3921u, esp, 1u, eax & 0xffu);
    at(0x2b3924u);
    eax = r(memory, esp);
    call(0x2b3927u, 0x211da0u);
    at(0x2b392cu);
    ecx = r(memory, esp);
    esp += 4u;
    at(0x2b392du);
    static_cast<void>(r(memory, esp));
    esp += 16u;
}

} // namespace halo2
