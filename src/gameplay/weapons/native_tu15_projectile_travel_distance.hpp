#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_travel_distance {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esp;
using native_tu15_leaves::ordered_difference_ss;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::w;

constexpr std::uint32_t entry = 0xfe997u;
constexpr std::uint32_t last_instruction = 0xfea3bu;
constexpr std::uint32_t length_call = 0xfea13u;
constexpr std::uint32_t length_return = 0xfea18u;
constexpr std::uint32_t length_owner = 0x24570u;
constexpr std::uint32_t skip_travel = 0xfefc3u;
constexpr std::uint32_t skip_contact_scan = 0xfea79u;
constexpr std::uint32_t contact_scan = 0xfea40u;

// FADD m32 uses the original overwrite operand and commits only after a
// successful read. Loading the operand through an independent FLDS would
// quiet a signaling NaN too early and change which payload wins the ADD.
inline void accumulate_distance(WorldState &s) {
    const auto address = s.gp[ebp] + 0x168u;
    if (s.image != SourcePhysicsContactImage::TitleUpdate15 || !s.fp.count ||
        !native_raw_x87_detail::supported(s)) {
        s.fp.st(0) = physics_step_detail::add(s.fp.st(0),physics_step_detail::ext(f(r(s.memory,address))));
        return;
    }
    native_raw_x87_detail::Scope<WorldState> x87(s);
    std::uint32_t bits;
    if (!native_raw_x87_detail::direct_read(s.memory,address,std::as_writable_bytes(std::span(&bits,1))))
        x87.io([&] { bits = r(s.memory,address); });
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fadds %0" :: "m"(bits) : "st");
#endif
}

inline void publish_distance(WorldState &s) {
    constexpr auto pc = 0xfea24u;
    const auto address = s.gp[ebp] + 0x168u;
    if (!native_projectile_collision_vector::literal_x87(s,1,0,[&](auto &fp) { fp.spill(pc,address,true); })) {
        w(s.memory,s.observe,pc,address,4,physics_step_detail::u(physics_step_detail::spill(s.fp.st(0))));
        s.fp.pop();
    }
}

struct Resume {
    std::uint32_t pc;
};

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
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
        const auto word = r(state.memory,address,width);
        provider_returned = true;
        return word;
    }

    void write(std::uint32_t pc, std::uint32_t offset, std::uint32_t word) {
        at(pc);
        w(state.memory,state.observe,pc,gp[esp]+offset,4,word);
        provider_returned = true;
    }

    void subtract(std::uint32_t pc, unsigned lane, std::uint32_t offset) {
        const auto bits = read(pc,gp[ebp]+offset);
        const auto operand = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
        state.xmm[lane] = ordered_difference_ss(state.xmm[lane],operand);
    }

    std::uint32_t scalar_bits(unsigned lane) const {
        return std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(state.xmm[lane])));
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    template<class Invoke>
    std::uint32_t run(Invoke &invoke) {
        gp[eax] = read(entry,gp[ebp]+0x12cu);
        at(0xfe99du); gp[eax] = flags.right(gp[eax],3,4,false);
        at(0xfe9a0u); flags.logic(gp[eax]&1u,1);
        at(0xfe9a2u);
        if (!flags.zf)
            return skip_travel;
        state.set(eax,read(0xfe9a8u,gp[esp]+0x1eu,1),1);
        at(0xfe9acu); flags.logic(state.reg(eax,1),1);
        at(0xfe9aeu);
        if (flags.zf)
            return skip_travel;

        subtract(0xfe9b4u,2,0x64u);
        subtract(0xfe9b9u,1,0x68u);
        subtract(0xfe9beu,0,0x6cu);
        at(0xfe9c3u); gp[eax] = gp[ebp]+0x70u;
        gp[ecx] = read(0xfe9c6u,gp[eax]);
        gp[edx] = read(0xfe9c8u,gp[eax]+4u);
        gp[eax] = read(0xfe9cbu,gp[eax]+8u);
        write(0xfe9ceu,0x30u,gp[ecx]);
        at(0xfe9d2u); gp[ecx] = gp[ebp]+0x7cu;
        write(0xfe9d5u,0x34u,gp[edx]);
        gp[edx] = read(0xfe9d9u,gp[ecx]);
        write(0xfe9dbu,0x38u,gp[eax]);
        gp[eax] = read(0xfe9dfu,gp[ecx]+4u);
        gp[ecx] = read(0xfe9e2u,gp[ecx]+8u);
        write(0xfe9e5u,0x28u,gp[eax]);
        at(0xfe9e9u); gp[eax] = gp[esp]+0xb4u;
        write(0xfe9f0u,0x24u,gp[edx]);
        write(0xfe9f4u,0x2cu,gp[ecx]);
        write(0xfe9f8u,0xb4u,scalar_bits(2));
        write(0xfea01u,0xb8u,scalar_bits(1));
        write(0xfea0au,0xbcu,scalar_bits(0));

        at(length_call);
        native_two_bone_solve::push_word(state,length_call,length_return);
        invoke(length_owner,length_call,false);
        provider_returned = true;

        at(length_return);
        accumulate_distance(state);
        provider_returned = true;
        state.set(eax,read(0xfea1eu,gp[esp]+0x1fu,1),1);
        at(0xfea22u); flags.logic(state.reg(eax,1),1);
        at(0xfea24u);
        publish_distance(state);
        provider_returned = true;
        at(0xfea2au);
        if (!flags.zf)
            return skip_contact_scan;
        gp[edx] = read(0xfea2cu,gp[esp]+0x3cu);
        flags.minus(read(0xfea30u,gp[edx]+0x13cu),0xffffffffu,4);
        at(0xfea37u);
        if (flags.zf)
            return skip_contact_scan;
        at(0xfea39u); gp[esi] = flags.logic(0u,4);
        at(last_instruction);
        return contact_scan;
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_TRAVEL_DISTANCE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    // The shared quiet predicate accepts only the three pinned World service
    // points, all outside this block. The genuine child keeps its own policy.
    try {
        return frame.run(invoke);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_travel_distance
