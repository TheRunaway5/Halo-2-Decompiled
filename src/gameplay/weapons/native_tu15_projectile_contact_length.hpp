#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_contact_length {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::esp;
using physics_step_detail::f;
using physics_step_detail::r;

constexpr std::uint32_t entry = 0xfe665u;
constexpr std::uint32_t length_owner = 0x24570u;
constexpr std::uint32_t length_return = 0xfe66au;
constexpr std::uint32_t evaluate_contact = 0xfe6a3u;
constexpr std::uint32_t skip_contact = 0xfe6c5u;

// The original memory forms choose a NaN before an independent FLDS would
// quiet it. Keep the read, x87 operation and status commit at the same site.
template<bool Multiply>
void memory_arithmetic(WorldState &s, std::uint32_t address) {
    using namespace physics_step_detail;
    if (s.image != SourcePhysicsContactImage::TitleUpdate15 || !s.fp.count ||
        !native_raw_x87_detail::supported(s)) {
        const auto operand = ext(f(r(s.memory,address)));
        if constexpr (Multiply)
            s.fp.st(0) = mul(s.fp.st(0),operand);
        else
            s.fp.st(0) = add(s.fp.st(0),operand);
        return;
    }
    native_raw_x87_detail::Scope<WorldState> x87(s);
    std::uint32_t bits;
    if (!native_raw_x87_detail::direct_read(s.memory,address,std::as_writable_bytes(std::span(&bits,1))))
        x87.io([&] { bits = r(s.memory,address); });
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if constexpr (Multiply)
        asm volatile("fmuls %0" :: "m"(bits) : "st");
    else
        asm volatile("fadds %0" :: "m"(bits) : "st");
#endif
}

inline void publish_length(WorldState &s) {
    constexpr auto pc = 0xfe689u;
    const auto address = s.gp[esp] + 0x80u;
    if (!native_projectile_collision_vector::literal_x87(s,1,0,[&](auto &fp) { fp.spill(pc,address,true); })) {
        using namespace physics_step_detail;
        w(s.memory,s.observe,pc,address,4,u(spill(s.fp.st(0))));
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

    void at(std::uint32_t pc) const {
        if (position)
            *position = pc;
    }

    void recheck(std::uint32_t next) const {
        if (!quiet())
            throw Resume{next};
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return native_raw_x87_detail::supported(state) &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    template<class Invoke>
    std::uint32_t run(Invoke &invoke) {
        at(entry);
        native_two_bone_solve::push_word(state,entry,length_return);
        invoke(length_owner,entry,false);
        recheck(length_return);

        at(length_return); state.xmm[1] = _mm_set_ss(f(r(state.memory,gp[ebx]+0xe0u)));
        recheck(0xfe672u);
        at(0xfe672u); state.xmm[0] = _mm_setzero_ps();
        at(0xfe675u); memory_arithmetic<false>(state,gp[esp]+0xacu);
        recheck(0xfe67cu);

        at(0xfe67cu); flags.scalar_compare(state.xmm[1],state.xmm[0],true);
        at(0xfe67fu); state.set(eax,flags.bits()|2u,1,8);
        at(0xfe680u); flags.logic(state.reg(eax,1,8)&0x44u,1);
        at(0xfe683u); memory_arithmetic<true>(state,0x46a0ccu);
        recheck(0xfe689u);
        at(0xfe689u); publish_length(state);
        recheck(0xfe690u);
        at(0xfe690u);
        if (flags.pf)
            return skip_contact;

        at(0xfe692u); state.xmm[1] = _mm_set_ss(f(r(state.memory,gp[ebx]+0xd8u)));
        recheck(0xfe69au);
        at(0xfe69au); flags.scalar_compare(state.xmm[1],state.xmm[0],true);
        at(0xfe69du); state.set(eax,flags.bits()|2u,1,8);
        at(0xfe69eu); flags.logic(state.reg(eax,1,8)&0x44u,1);
        at(0xfe6a1u);
        return flags.pf ? skip_contact : evaluate_contact;
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_LENGTH");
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
} // namespace halo2::native_projectile_contact_length
