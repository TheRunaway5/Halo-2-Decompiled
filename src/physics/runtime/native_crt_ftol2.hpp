#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_live_support_systems.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"

namespace halo2::native_crt_ftol2 {

enum class X87Status { Physical, StoreRounding, UntrackedStores };

namespace detail {

inline std::uint64_t read_integer(const SourcePhysicsContactMemory& memory, std::uint32_t address) {
    std::array<std::byte, 8> bytes;
    memory.read(address, bytes);
    std::uint64_t value = 0;
    for (unsigned offset = 0; offset < bytes.size(); ++offset)
        value |= std::uint64_t(std::to_integer<unsigned>(bytes[offset])) << (offset * 8u);
    return value;
}

template<class Flags>
std::uint32_t add_carry(Flags& flags, std::uint32_t value) {
    const auto result = std::uint64_t(value) + unsigned(flags.cf);
    const auto low = std::uint32_t(result);
    const auto change = value ^ low;
    flags.cf = (result >> 32u) != 0;
    flags.of = ((~value & change) >> 31u) != 0;
    flags.af = (change & 0x10u) != 0;
    flags.result(low, 4u);
    return low;
}

template<X87Status Status, class Stack>
void subtract_and_pop(Stack& stack) {
    if constexpr (Status != X87Status::Physical) {
        stack.st(1) = native_live_support::x87::subtract(stack.st(1), stack.st(0));
        stack.pop();
    } else {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        long double difference;
        std::uint16_t status;
        asm volatile("fldt %2;fldt %3;.intel_syntax noprefix;fsubp st(1),st(0);.att_syntax prefix;"
                     "fnstsw %1;fstpt %0" : "=m"(difference), "=m"(status)
                     : "m"(stack.st(1)), "m"(stack.st(0)) : "st", "st(1)");
        stack.st(1) = difference;
        stack.pop();
        stack.status = (stack.status & ~0x200u) | (status & 0x200u);
#else
        throw std::runtime_error("Required original x87 subtraction backend unavailable");
#endif
    }
}

template<X87Status Status, class State, class Convert>
void store(State& state, std::uint32_t site, std::uint32_t address, unsigned width, Convert convert) {
    const auto publish_rounding = [&](bool rounded_up) {
        if constexpr (Status != X87Status::UntrackedStores)
            state.fp.status = (state.fp.status & ~0x200u) | (rounded_up ? 0x200u : 0u);
    };
    using physics_contact_runtime_detail::source_load_x87_exception_flags;
    using physics_contact_runtime_detail::source_x87_exception_flags;
    const auto initial = source_x87_exception_flags();
    const auto value = convert(state.fp.st(0));
    const auto retired = source_x87_exception_flags();
    if (retired != initial) source_load_x87_exception_flags(initial);
    const auto publish = [&] {
        if (retired != initial) source_load_x87_exception_flags(retired);
        publish_rounding(value.rounded_up);
    };
    // Conversion only publishes its x87 effects after the memory store
    // succeeds. A fault leaves the pre-instruction FP frame live.
    if (state.observe) {
        const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
            publish();
            state.observe(record);
        };
        physics_step_detail::w(state.memory, commit, site, address, width, value.bits);
    } else {
        physics_step_detail::w(state.memory, state.observe, site, address, width, value.bits);
        publish();
    }
}

// The ordinary port retires each conversion after the provider has accepted
// its store. The bounded port is for an already admitted, callback-free
// TU1.5 stack. Its stores cannot fault, so no FP rollback is needed.
template<bool Literal, X87Status Status, SourcePhysicsContactImage Image, bool SplitIntegerRead,
         bool Bounded, class State, class Port>
void execute(State& state, Port& port) {
    using namespace native_object_tick_detail::boundary;
    namespace X87 = native_live_support::x87;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    auto& g = state.gp;
    auto& flags = state.flags;
    auto& stack = state.fp;
    const auto read = [&](unsigned offset) {
        if constexpr (Bounded) return port.read(g[esp] + offset);
        else return physics_step_detail::r(state.memory, g[esp] + offset);
    };
    const auto put = [&](std::uint32_t site, unsigned offset, unsigned width, auto convert) {
        if constexpr (Bounded) {
            static_assert(Status == X87Status::StoreRounding && Literal && !SplitIntegerRead &&
                          Image == SourcePhysicsContactImage::TitleUpdate15);
            const auto value = convert(stack.st(0));
            port.write(g[esp] + offset, width, value.bits);
            stack.status = (stack.status & ~0x200u) | (value.rounded_up ? 0x200u : 0u);
        } else detail::store<Status>(state, pc(site), g[esp] + offset, width, convert);
    };
    const auto store_single = [&](std::uint32_t site, unsigned offset) {
        port.at(pc(site));
        put(site, offset, 4u, X87::store_single);
    };

    port.at(pc(0x32cc0cu));
    if constexpr (Bounded) {
        port.write(g[esp] - 4u, 4u, g[ebp]);
        g[esp] -= 4u;
    } else native_crt_stack::push(state, pc(0x32cc0cu), g[ebp]);
    port.at(pc(0x32cc0du));
    g[ebp] = g[esp];
    port.at(pc(0x32cc0fu));
    g[esp] = flags.minus(g[esp], 0x20u, 4u);
    port.at(pc(0x32cc12u));
    g[esp] = flags.logic(g[esp] & 0xfffffff0u, 4u);
    port.at(pc(0x32cc15u));
    stack.push(stack.st(0));
    store_single(0x32cc17u, 0x18u);
    port.at(pc(0x32cc1bu));
    put(0x32cc1bu, 0x10u, 8u, X87::store_int64);
    stack.pop();
    port.at(pc(0x32cc1fu));
    std::uint64_t saved_integer;
    if constexpr (SplitIntegerRead) {
        const auto low = read(0x10u);
        saved_integer = low | (std::uint64_t(read(0x14u)) << 32u);
    } else if constexpr (Bounded) {
        saved_integer = port.template read<std::uint64_t>(g[esp] + 0x10u);
    } else {
        saved_integer = detail::read_integer(state.memory, g[esp] + 0x10u);
    }
    stack.push(X87::load_int64(saved_integer));
    port.at(pc(0x32cc23u));
    g[edx] = read(0x18u);
    port.at(pc(0x32cc27u));
    g[eax] = read(0x10u);
    port.at(pc(0x32cc2bu));
    flags.logic(g[eax], 4u);
    port.at(pc(0x32cc2du));

    bool zero_or_indefinite = false;
    if (flags.zf) {
        port.at(pc(0x32cc6bu));
        g[edx] = read(0x14u);
        port.at(pc(0x32cc6fu));
        flags.logic(g[edx] & 0x7fffffffu, 4u);
        port.at(pc(0x32cc75u));
        zero_or_indefinite = flags.zf;
    }
    if (zero_or_indefinite) {
        store_single(0x32cc77u, 0x18u);
        stack.pop();
        store_single(0x32cc7bu, 0x18u);
        stack.pop();
    } else {
        port.at(pc(0x32cc2fu));
        detail::subtract_and_pop<Status>(stack);
        port.at(pc(0x32cc31u));
        flags.logic(g[edx], 4u);
        port.at(pc(0x32cc33u));
        const bool negative = flags.sf;
        store_single(negative ? 0x32cc35u : 0x32cc53u, 0u);
        stack.pop();
        port.at(pc(negative ? 0x32cc38u : 0x32cc56u));
        g[ecx] = read(0u);
        if (negative) {
            port.at(pc(0x32cc3bu));
            g[ecx] = flags.logic(g[ecx] ^ 0x80000000u, 4u);
        }
        port.at(pc(negative ? 0x32cc41u : 0x32cc59u));
        g[ecx] = flags.plus(g[ecx], 0x7fffffffu, 4u);
        port.at(pc(negative ? 0x32cc47u : 0x32cc5fu));
        g[eax] = negative ? detail::add_carry(flags, g[eax]) : flags.borrow(g[eax], 0u, 4u);
        port.at(pc(negative ? 0x32cc4au : 0x32cc62u));
        g[edx] = read(0x14u);
        port.at(pc(negative ? 0x32cc4eu : 0x32cc66u));
        g[edx] = negative ? detail::add_carry(flags, g[edx]) : flags.borrow(g[edx], 0u, 4u);
        port.at(pc(negative ? 0x32cc51u : 0x32cc69u));
    }
    port.at(pc(0x32cc7fu));
    g[esp] = g[ebp];
    if constexpr (Bounded) {
        g[ebp] = read(0u);
        g[esp] += 4u;
        port.at(pc(0x32cc80u));
        (void)read(0u);
        g[esp] += 4u;
    } else {
        g[ebp] = state.pop();
        port.ret(pc(0x32cc80u), 0u);
    }
}

} // namespace detail

template<bool Literal, X87Status Status, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         bool SplitIntegerRead = false, class State>
void run(State& state) {
    native_object_tick_detail::boundary::Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    detail::execute<Literal, Status, Image, SplitIntegerRead, false>(state, port);
}

} // namespace halo2::native_crt_ftol2
