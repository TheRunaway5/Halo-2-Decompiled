#pragma once

#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_deae0_attachment_record {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;
using native_world_leaves_detail::ordered_add_ss;

constexpr std::uint32_t continuation = 0xdf1cdu;
struct Resume { std::uint32_t site; };

class AttachmentRecord {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t site) {
        if (provider_returned && !quiet())
            throw Resume{site};
        provider_returned = false;
        if (position)
            *position = site;
    }

    std::uint32_t local(std::uint32_t offset) const { return gp[esp] + offset; }

    std::uint32_t read(std::uint32_t site, std::uint32_t address) {
        at(site);
        const auto bits = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return bits;
    }

    __m128 scalar(std::uint32_t site, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(site, address))));
    }

    void write(std::uint32_t site, std::uint32_t address, std::uint32_t bits, unsigned width = 4) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, address, width, bits);
        provider_returned = true;
    }

public:
    explicit AttachmentRecord(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        auto &xmm = state.xmm;
        xmm[0] = scalar(0xdf151u, 0x46a0d0u);
        xmm[2] = scalar(0xdf159u, gp[ebp] + 0x21cu);
        gp[ecx] = read(0xdf161u, local(0x18u));
        gp[edx] = read(0xdf165u, local(0x1cu));
        at(0xdf169u);
        xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0xdf16du, gp[ebp] + 0x218u));
        at(0xdf175u);
        xmm[2] = ordered_mul_ss(xmm[2], xmm[1]);
        at(0xdf179u);
        xmm[0] = ordered_add_ss(xmm[0], xmm[2]);
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0xdf17du, gp[edi] + 0xa0u));
        xmm[0] = ordered_add_ss(xmm[0], scalar(0xdf185u, local(0x20u)));
        write(0xdf18bu, local(0x20u), std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(xmm[0]))));

        // The record can overlap the caller frame. Preserve the original
        // reload and the interleaved transfers into both frame vectors.
        gp[eax] = read(0xdf191u, local(0x20u));
        at(0xdf195u);
        gp[edi] = state.flags.plus(gp[edi], 0x168u, 4);
        write(0xdf19bu, local(0x48u), gp[ecx]);
        gp[ecx] = read(0xdf19fu, gp[edi]);
        write(0xdf1a1u, local(0x4cu), gp[edx]);
        gp[edx] = read(0xdf1a5u, gp[edi] + 4u);
        write(0xdf1a8u, local(0x50u), gp[eax]);
        gp[eax] = read(0xdf1acu, gp[edi] + 8u);
        write(0xdf1afu, local(0x2cu), gp[ecx]);
        write(0xdf1b3u, local(0x30u), gp[edx]);
        at(0xdf1b7u);
        gp[edx] = local(0x54u);
        at(0xdf1bbu);
        gp[ecx] = local(0x2cu);
        write(0xdf1bfu, local(0xd4u), 0xffffu, 2);
        write(0xdf1c9u, local(0x34u), gp[eax]);
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_ATTACHMENT_RECORD");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    AttachmentRecord record(state);
    if (!record.quiet())
        return 0;
    try {
        return record.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_attachment_record
