#pragma once

#include "physics/runtime/native_tu15_raw_x87_scope.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_deae0_difficulty_weight {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

constexpr std::uint32_t entry = 0xdecd1u;
constexpr std::uint32_t difficulty_owner = 0x1f1950u;
constexpr std::uint32_t difficulty_call = 0xdecf5u;
constexpr std::uint32_t difficulty_return = 0xdecfau;
constexpr std::uint32_t continuation = 0xded37u;

inline void divide_remainder(WorldState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto &g = state.gp;
    auto divisor = g[ecx];
    if (g[edx] >= divisor) {
        state.quotient(divisor,false);
        return;
    }
    const auto previous = state.flags.bits();
    auto flags = ((previous&0xd5u)<<8u)|((previous>>11u)&1u);
    // The original DIV's unspecified flags are visible at the next store.
    asm volatile("xchgl %%eax,%3;addb $127,%%al;sahf;xchgl %%eax,%3;"
                 "divl %%ecx;seto %%cl;"
                 "xchgl %%eax,%3;lahf;movzbl %%ah,%%eax;xchgl %%eax,%3"
                 :"+&a"(g[eax]),"+&d"(g[edx]),"+c"(divisor),"+&r"(flags)::"cc");
    state.flags.load((flags&0xd5u)|((divisor&1u)<<11u));
#else
    state.quotient(state.gp[ecx],false);
#endif
}

class Arithmetic {
    WorldState &state;
    native_raw_x87_detail::Scope<WorldState> fp;

    std::uint32_t read(std::uint32_t address) {
        std::uint32_t bits;
        if (!native_raw_x87_detail::direct_read(state.memory,address,std::as_writable_bytes(std::span(&bits,1))))
            fp.io([&] { bits = physics_step_detail::r(state.memory,address,4); });
        return bits;
    }

public:
    explicit Arithmetic(WorldState &s) : state(s), fp(s) {}

    void integer(std::uint32_t address) {
        const auto bits = read(address);
        fp.require_capacity(1);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("fildl %0"::"m"(bits):"st");
#endif
    }

    void add(std::uint32_t address) {
        const auto bits = read(address);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("fadds %0"::"m"(bits):"st");
#endif
    }

    void multiply(std::uint32_t address) {
        const auto bits = read(address);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("fmuls %0"::"m"(bits):"st");
#endif
    }

    void spill(std::uint32_t address) {
        constexpr std::uint32_t pc = 0xded2du;
        const auto spill = fp.stage_single(true);
        if (!state.observe) {
            fp.io([&] { physics_step_detail::w(state.memory,state.observe,pc,address,4,spill.bits); });
            fp.commit(spill);
            return;
        }
        const auto bytes = std::as_bytes(std::span(&spill.bits,1));
        SourcePhysicsContactRecordStore event{pc,address,{},{}};
        event.before.resize(4);
        event.written.assign(bytes.begin(),bytes.end());
        fp.io([&] {
            state.memory.read(address,event.before);
            state.memory.write(address,event.written);
        });
        fp.commit(spill);
        fp.io([&] { state.observe(event); });
    }
};

template<class Operation>
bool literal_x87(WorldState &state, unsigned used, unsigned extra, Operation execute) {
    if (state.image != SourcePhysicsContactImage::TitleUpdate15 || state.fp.count < used ||
        state.fp.count + extra > 8 || !native_raw_x87_detail::supported(state))
        return false;
    Arithmetic arithmetic(state);
    execute(arithmetic);
    return true;
}

struct Resume { std::uint32_t pc; };

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet())
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        const auto bits = physics_step_detail::r(state.memory,address,width);
        provider_returned = true;
        return bits;
    }

    void store(std::uint32_t pc, std::uint32_t offset, std::uint32_t bits) {
        at(pc);
        physics_step_detail::w(state.memory,state.observe,pc,gp[esp]+offset,4,bits);
        provider_returned = true;
    }

    void weighted_remainder() {
        constexpr std::uint32_t first = 0xded11u;
        if (state.fp.count >= 8 || !native_raw_x87_detail::supported(state))
            throw Resume{first};
        at(first);
        Arithmetic fp(state);
        fp.integer(gp[esp]+0x24u);
        provider_returned = true;
        at(0xded15u);
        if (state.flags.sf != state.flags.of) {
            at(0xded17u); fp.add(0x46a0c8u);
            provider_returned = true;
        }
        at(0xded1du); fp.multiply(0x46aa8cu);
        provider_returned = true;
        at(0xded23u); fp.multiply(gp[esp]+0x28u);
        provider_returned = true;
        at(0xded27u); fp.add(0x46a0d0u);
        provider_returned = true;
        at(0xded2du); fp.spill(gp[esp]+0x28u);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t finish() {
        weighted_remainder();
        const auto bits = read(0xded31u,gp[esp]+0x28u);
        state.xmm[5] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
        return continuation;
    }

    template<class Invoke>
    std::uint32_t run(Invoke &invoke) {
        auto &flags = state.flags;
        state.set(eax,read(entry,gp[ebx]+0x1bcu,1),1);
        at(0xdecd7u); flags.logic(gp[eax]&0xffu,1);
        at(0xdecd9u);
        if (!flags.zf)
            return continuation;

        gp[eax] = read(0xdecdbu,0x4f3218u);
        gp[edx] = read(0xdece0u,gp[eax]+8u);
        at(0xdece3u); gp[ecx] = 1;
        at(0xdece8u); flags.minus(gp[edx],gp[ecx],4);
        at(0xdeceau);
        if (flags.zf) {
            const auto bits = std::uint16_t(read(0xdececu,gp[eax]+0x132u,2));
            gp[ecx] = std::uint32_t(std::bit_cast<std::int16_t>(bits));
        }

        at(0xdecf3u);
        native_two_bone_solve::push_word(state,0xdecf3u,8);
        provider_returned = true;
        at(difficulty_call);
        native_two_bone_solve::push_word(state,difficulty_call,difficulty_return);
        invoke(difficulty_owner,difficulty_call,false);
        provider_returned = true;

        at(difficulty_return); gp[edx] = flags.logic(0,4);
        at(0xdecfcu); gp[eax] = gp[edi];
        at(0xdecfeu); gp[ecx] = 0x89u;
        at(0xded03u); divide_remainder(state);
        store(0xded05u,0x28u,std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(state.xmm[0]))));
        at(0xded0bu); flags.logic(gp[edx],4);
        store(0xded0du,0x24u,gp[edx]);
        return finish();
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_DIFFICULTY_WEIGHT");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(invoke);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_deae0_difficulty_weight
