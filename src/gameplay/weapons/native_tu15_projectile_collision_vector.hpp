#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"

#include "physics/runtime/native_tu15_raw_x87_scope.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_collision_vector {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esp;

constexpr std::uint32_t entry = 0xfe09au;
constexpr std::uint32_t last_instruction = 0xfe124u;
constexpr std::uint32_t continue_collision = 0xfe12au;
constexpr std::uint32_t no_material = 0xfe4e1u;

class Arithmetic {
    WorldState &state;
    native_raw_x87_detail::Scope<WorldState> x87;

public:
    explicit Arithmetic(WorldState &s) : state(s), x87(s) {}

    std::uint32_t read(std::uint32_t address) {
        std::uint32_t word;
        if (!native_raw_x87_detail::direct_read(state.memory,address,std::as_writable_bytes(std::span(&word,1))))
            x87.io([&] { word = physics_step_detail::r(state.memory,address,4); });
        return word;
    }

    void write(std::uint32_t pc, std::uint32_t address, unsigned bytes, std::uint32_t word) {
        x87.io([&] { physics_step_detail::w(state.memory,state.observe,pc,address,bytes,word); });
    }

    void load(std::uint32_t address) {
        const auto bits = read(address);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("flds %0" :: "m"(bits) : "st");
#endif
    }

    template<unsigned Slot> void duplicate() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("fld %%st(%c0)" :: "i"(Slot) : "st");
#endif
    }

    template<unsigned Slot> void multiply() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("fmul %%st(%c0),%%st(0)" :: "i"(Slot) : "st");
#endif
    }

    void add_and_pop() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("faddp %%st(0),%%st(1)" ::: "st","st(1)");
#endif
    }

    void square_root() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("fsqrt" ::: "st");
#endif
    }

    template<unsigned Slot> void store_and_pop() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("fstp %%st(%c0)" :: "i"(Slot) : "st");
#endif
    }

    void spill(std::uint32_t pc, std::uint32_t address, bool pop) {
        // A faulting store leaves the spill and its FP effects pending.
        // Once the provider returns, its observer sees committed C1 and TOP.
        const auto spill = x87.stage_single(pop);
        if (!state.observe) {
            write(pc,address,4,spill.bits);
            x87.commit(spill);
            return;
        }
        SourcePhysicsContactRecordStore event{pc,address,{},{}};
        event.before.resize(4);
        const auto bytes = std::as_bytes(std::span(&spill.bits,1));
        event.written.assign(bytes.begin(),bytes.end());
        x87.io([&] {
            state.memory.read(address,event.before);
            state.memory.write(address,event.written);
        });
        x87.commit(spill);
        x87.io([&] { state.observe(event); });
    }
};

// The exact x87 operations also serve the literal path after a trace reopens.
// The older emulation remains available for images or stack topologies the
// dense masked x87 backend cannot own.
template<class Operation>
bool literal_x87(WorldState &state, unsigned used, unsigned extra, Operation execute) {
    if (state.image != SourcePhysicsContactImage::TitleUpdate15 || state.fp.count < used ||
        state.fp.count + extra > 8 || !native_raw_x87_detail::supported(state))
        return false;
    Arithmetic arithmetic(state);
    execute(arithmetic);
    return true;
}

struct Resume {
    std::uint32_t pc;
};

class Frame {
    WorldState &state;
    Arithmetic arithmetic;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;

    void at(std::uint32_t pc) const {
        if (position)
            *position = pc;
    }

    void recheck(std::uint32_t next) const {
        if (!quiet(state,cursor,position))
            throw Resume{next};
    }

    template<class Commit>
    void load(std::uint32_t pc, std::uint32_t next, std::uint32_t address, Commit commit) {
        at(pc);
        commit(arithmetic.read(address));
        recheck(next);
    }

    void load_float(std::uint32_t pc, std::uint32_t next, std::uint32_t address) {
        at(pc);
        arithmetic.load(address);
        recheck(next);
    }

    void write(std::uint32_t pc, std::uint32_t next, std::uint32_t offset, unsigned width, std::uint32_t value) {
        at(pc);
        arithmetic.write(pc,gp[esp]+offset,width,value);
        recheck(next);
    }

    void spill(std::uint32_t pc, std::uint32_t next, std::uint32_t offset, bool pop) {
        at(pc);
        arithmetic.spill(pc,gp[esp]+offset,pop);
        recheck(next);
    }

public:
    explicit Frame(WorldState &s) : state(s), arithmetic(s) {}

    static bool quiet(const WorldState &s, const WorldState::InstructionCursor *cursor,
                      const std::uint32_t *position) {
        if (!s.services.instruction)
            return !cursor && !s.observe;
        return cursor && s.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) &&
            (cursor->observation_only_stores || source_physics_store_observer_is_read_only_tu15(s.observe)) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        load_float(0xfe09au,0xfe0a0u,gp[ebp]+0x90u);
        at(0xfe0a0u); gp[esi] = gp[ebp]+0x88u;
        load_float(0xfe0a6u,0xfe0a9u,gp[esi]+4u);
        load(0xfe0a9u,0xfe0afu,gp[esp]+0x20u,[&](std::uint32_t bits) {
            state.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
        });
        load_float(0xfe0afu,0xfe0b1u,gp[esi]);
        at(0xfe0b1u); gp[eax] = gp[esi];
        at(0xfe0b3u); arithmetic.duplicate<0>();
        load(0xfe0b5u,0xfe0b7u,gp[eax],[&](std::uint32_t bits) { gp[ecx] = bits; });
        at(0xfe0b7u); arithmetic.multiply<1>();
        load(0xfe0b9u,0xfe0bcu,gp[eax]+4u,[&](std::uint32_t bits) { gp[edx] = bits; });
        at(0xfe0bcu); arithmetic.duplicate<2>();
        load(0xfe0beu,0xfe0c1u,gp[eax]+8u,[&](std::uint32_t bits) { gp[eax] = bits; });
        at(0xfe0c1u); arithmetic.multiply<3>();
        write(0xfe0c3u,0xfe0c7u,0x10u,4,gp[ecx]);
        at(0xfe0c7u); gp[ecx] = gp[esi];
        write(0xfe0c9u,0xfe0cdu,0x14u,4,gp[edx]);
        at(0xfe0cdu); arithmetic.add_and_pop();
        load(0xfe0cfu,0xfe0d1u,gp[ecx],[&](std::uint32_t bits) { gp[edx] = bits; });
        at(0xfe0d1u); arithmetic.duplicate<3>();
        write(0xfe0d3u,0xfe0d7u,0x18u,4,gp[eax]);
        at(0xfe0d7u); arithmetic.multiply<4>();
        load(0xfe0d9u,0xfe0dcu,gp[ecx]+4u,[&](std::uint32_t bits) { gp[eax] = bits; });
        load(0xfe0dcu,0xfe0dfu,gp[ecx]+8u,[&](std::uint32_t bits) { gp[ecx] = bits; });
        at(0xfe0dfu); gp[edi] = flags.logic(0xffffffffu,4);
        at(0xfe0e2u); arithmetic.add_and_pop();
        write(0xfe0e4u,0xfe0e8u,0x4cu,4,gp[eax]);
        load(0xfe0e8u,0xfe0eeu,gp[ebp]+0x144u,[&](std::uint32_t bits) { gp[eax] = bits; });
        at(0xfe0eeu); flags.minus(gp[eax],gp[edi],4);
        at(0xfe0f0u); arithmetic.square_root();
        write(0xfe0f2u,0xfe0fbu,0xa8u,4,std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(state.xmm[0]))));
        write(0xfe0fbu,0xfe103u,0xf0u,2,gp[edi]);
        write(0xfe103u,0xfe108u,0x1eu,1,0u);
        write(0xfe108u,0xfe10cu,0x48u,4,gp[edx]);
        write(0xfe10cu,0xfe110u,0x50u,4,gp[ecx]);
        at(0xfe110u); arithmetic.store_and_pop<3>();
        at(0xfe112u); arithmetic.store_and_pop<0>();
        at(0xfe114u); arithmetic.store_and_pop<0>();
        spill(0xfe116u,0xfe11du,0xacu,false);
        spill(0xfe11du,0xfe124u,0x80u,true);
        at(last_instruction);
        return flags.zf ? no_material : continue_collision;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_COLLISION_VECTOR");
        return value && *value;
    }();
    const auto *cursor = state.live_instruction_cursor();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.fp.count > 3 ||
        !Frame::quiet(state,cursor,cursor ? cursor->position : nullptr) || !native_raw_x87_detail::supported(state))
        return 0;
    if (cursor)
        for (const auto site : cursor->service_sites)
            if (site >= entry && site <= last_instruction)
                return 0;
    try {
        return Frame(state).run();
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_collision_vector
