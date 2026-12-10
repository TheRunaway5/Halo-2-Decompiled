#include "halo2/native_campaign_hs_boolean_publish_tu15.hpp"

#include "physics/runtime/physics_contact_runtime_internal.hpp"

namespace halo2 {
namespace {

void publish_matching_result(std::uint16_t type,SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    using Word = std::uint32_t;
    constexpr Word thread_pool = 0x505e5cu;
    constexpr Word syntax_pool = 0x505e6cu;
    constexpr Word builtins = 0x480c00u;
    constexpr Word arithmetic_flags = 0x8d5u;

    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = abi.gp;
    physics_contact_runtime_detail::Flags flags;
    flags.load(abi.eflags);
    const auto publish_flags = [&] { abi.eflags = (abi.eflags & ~arithmetic_flags) | flags.bits(); };
    const auto at = [&](Word site) {
        if (services.instruction)
            services.instruction(site);
    };
    const auto read = [&](Word site, Word address, unsigned width = 4u) {
        at(site);
        return r(memory, address, width);
    };
    const auto push = [&](Word site, Word value) {
        at(site);
        const auto destination = esp - 4u;
        if (observe) {
            const SourcePhysicsContactRecordObserver committed = [&](const auto &event) {
                esp = destination;
                observe(event);
            };
            w(memory, committed, site, destination, 4u, value);
        } else {
            w(memory, observe, site, destination, 4u, value);
            esp = destination;
        }
    };
    const auto pop = [&](Word site) {
        const auto value = read(site, esp);
        esp += 4u;
        return value;
    };

    at(0x211da0u);
    ecx = flags.logic(ecx & 0xffffu, 4u);
    publish_flags();
    push(0x211da6u, esi);
    at(0x211da7u);
    esi = ecx;
    ecx = read(0x211da9u, thread_pool);
    at(0x211dafu);
    esi = flags.product(esi, 0x418u);
    publish_flags();
    push(0x211db5u, edi);
    edi = read(0x211db6u, ecx + 0x44u);
    edx = read(0x211db9u, edi + esi + 0x10u);
    ecx = read(0x211dbdu, edx + 4u);
    edx = read(0x211dc0u, syntax_pool);
    edx = read(0x211dc6u, edx + 0x44u);
    at(0x211dc9u);
    edi = flags.plus(edi, esi, 4u);
    publish_flags();
    at(0x211dcbu);
    ecx = flags.logic(ecx & 0xffffu, 4u);
    publish_flags();
    at(0x211dd1u);
    ecx *= 5u;
    at(0x211dd4u);
    ecx = edx + ecx * 4u;
    const bool script = flags.logic(read(0x211dd7u, ecx + 6u, 1u) & 2u, 1u) != 0;
    publish_flags();
    edx = Word(std::bit_cast<std::int16_t>(std::uint16_t(read(0x211ddbu, ecx + 2u, 2u))));
    at(0x211ddfu);
    if (script)
        throw std::runtime_error("Native HS Boolean result requires a builtin return descriptor");

    edx = read(0x211de1u, builtins + edx * 4u);
    const auto source = read(0x211de8u, edx, 2u);
    edx = (edx & 0xffff0000u) | source;
    at(0x211debu);
    const auto destination = read(0x211e03u, ecx + 4u, 2u);
    ecx = (ecx & 0xffff0000u) | destination;
    at(0x211e07u);
    flags.minus(source, destination, 2u);
    publish_flags();
    at(0x211e0au);
    if (source != type || destination != type)
        throw std::runtime_error("Native HS result requires its matching authored and requested builtin type");

    ecx = read(0x211e50u, edi + 0x10u);
    edx = read(0x211e53u, ecx);
    ecx = read(0x211e55u, edx + 8u);
    edx = read(0x211e58u, thread_pool);
    at(0x211e5eu);
    w(memory, observe, 0x211e5eu, ecx, 4u, eax);

    // Publication may alias a binding or frame field. The original keeps
    // the pool binding above and reloads its row and current-frame pointers.
    eax = read(0x211e60u, edx + 0x44u);
    ecx = read(0x211e63u, eax + esi + 0x10u);
    edx = read(0x211e67u, ecx);
    at(0x211e69u);
    eax = flags.plus(eax, esi, 4u);
    publish_flags();
    edi = pop(0x211e6bu);
    at(0x211e6cu);
    w(memory, observe, 0x211e6cu, eax + 0x10u, 4u, edx);
    esi = pop(0x211e6fu);
    static_cast<void>(pop(0x211e70u));
}

} // namespace

void native_campaign_hs_boolean_publish_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi,const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    publish_matching_result(5u,memory,abi,services,observe);
}

void native_campaign_hs_void_publish_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi,const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    publish_matching_result(4u,memory,abi,services,observe);
}

} // namespace halo2
