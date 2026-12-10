#pragma once

#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_contact_filter_20f9a0_detail {
using namespace native_vehicle_wheel_stage_detail;

inline constexpr std::uint32_t scan_candidate = 0x20b1b0u, next_descriptor = 0x20b01au;
inline constexpr std::uint32_t check_counter = 0x20b0b5u, apply_match = 0x20b24cu;

inline constexpr std::uint32_t setup_sites[]{0x20b0a0u,0x20b0a2u,0x20b0a6u,0x20b0abu,0x20b0afu};
inline constexpr std::uint32_t advance_sites[]{0x20b193u,0x20b197u,0x20b198u};
inline constexpr std::uint32_t scan_sites[]{
    0x20b19du,0x20b1a4u,0x20b1a8u,0x20b1b0u,0x20b1b7u,0x20b1b9u,0x20b1bbu,0x20b1beu,
    0x20b1c0u,0x20b1c2u,0x20b1c6u,0x20b1c9u,0x20b1d0u,0x20b1d3u,0x20b1d5u,0x20b1d7u,
    0x20b1d9u,0x20b1ddu,0x20b1dfu,0x20b1e1u,0x20b1e3u,0x20b1e8u,0x20b1ebu,0x20b1eeu,
    0x20b1f2u,0x20b1f4u,0x20b1f7u,0x20b1f9u,0x20b1fcu,0x20b1feu,0x20b200u,0x20b204u,
    0x20b208u,0x20b20au,0x20b20eu,0x20b212u,0x20b214u,0x20b218u,0x20b21cu,0x20b21du,
    0x20b220u,0x20b222u,0x20b226u,0x20b22bu,0x20b22fu,0x20b233u,0x20b234u,0x20b236u,
    0x20b23au,0x20b240u,0x20b244u,0x20b246u,
};
inline constexpr std::uint32_t resume_sites[]{0x20b251u,0x20b255u,0x20b256u};

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
class ContactFilter {
    enum Register : unsigned { eax,ecx,edx,ebx,esp,ebp,esi,edi };
    MotionState &state;
    Provider &io;
    decltype(MotionState::gp) &g;
    decltype(MotionState::flags) &flags;

    std::uint32_t stack(std::uint32_t offset) const { return g[esp]+offset; }
    bool zero(std::uint32_t pc) { io.at(pc); return flags.zf; }
    std::uint32_t signed_word(std::uint32_t pc,std::uint32_t address) {
        const auto raw=std::uint16_t(io.word(pc,address,2));
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw)));
    }

    void load_saved_cursor() {
        g[eax]=io.word(0x20b19du,stack(0x98u));
        g[edx]=io.word(0x20b1a4u,stack(0x40u));
        io.at(0x20b1a8u);
    }

    bool same_shape() {
        g[eax]=io.word(0x20b1e1u,g[edx]);
        io.at(0x20b1e3u);
        g[eax]=flags.logic(g[eax]&0xffffu,4);
        io.at(0x20b1e8u);
        g[eax]*=5u;
        io.at(0x20b1ebu);
        g[eax]=flags.shift(g[eax],5u,4);
        state.set(ecx,io.word(0x20b1eeu,g[eax]+g[esi]+0xdu,1),1);
        io.at(0x20b1f2u);
        g[eax]=flags.plus(g[eax],g[esi],4);
        io.at(0x20b1f4u);
        flags.minus(state.reg(ecx,1),0xffu,1);
        if (zero(0x20b1f7u)) return false;
        state.set(ecx,io.word(0x20b1f9u,g[eax]+0xeu,1),1);
        io.at(0x20b1fcu);
        flags.logic(state.reg(ecx,1),1);
        if (!zero(0x20b1feu)) return false;
        state.set(ecx,io.word(0x20b200u,g[edi]+0x2cu,2),2);
        flags.minus(io.word(0x20b204u,g[eax]+0x2cu,2),state.reg(ecx,2),2);
        if (!zero(0x20b208u)) return false;
        state.set(ecx,io.word(0x20b20au,g[edi]+0x2eu,2),2);
        flags.minus(io.word(0x20b20eu,g[eax]+0x2eu,2),state.reg(ecx,2),2);
        return zero(0x20b212u);
    }

    bool within_shape_list() {
        io.at(0x20b1d0u);
        flags.minus(g[ecx],0xffffffffu,4);
        if (zero(0x20b1d3u)) {
            io.at(0x20b1d5u);
            g[eax]=flags.logic(0u,4);
            io.at(0x20b1d7u);
        } else g[eax]=signed_word(0x20b1d9u,g[eax]+2u);
        io.at(0x20b1ddu);
        flags.minus(g[ebx],g[eax],4);
        io.at(0x20b1dfu);
        return flags.sf!=flags.of;
    }

    void find_partner() {
        io.at(0x20b1b9u);
        g[edx]=g[ebp];
        io.at(0x20b1bbu);
        g[edx]=flags.shift(g[edx],6u,4);
        io.at(0x20b1beu);
        g[ebx]=flags.logic(0u,4);
        io.at(0x20b1c0u);
        g[eax]=flags.plus(g[eax],g[edx],4);
        io.store_word(0x20b1c2u,stack(0x28u),g[eax]);
        io.at(0x20b1c6u);
        g[edx]=g[eax]+4u;
        io.at(0x20b1c9u); // Original LEA ESP,[ESP] before the inner scan.
        while (within_shape_list()) {
            if (same_shape()) {
                g[ecx]=io.word(0x20b222u,stack(0x30u));
                io.store_word(0x20b226u,stack(0x13u),1u,1);
                return;
            }
            g[eax]=io.word(0x20b214u,stack(0x28u));
            g[ecx]=io.word(0x20b218u,stack(0x30u));
            io.at(0x20b21cu);
            g[ebx]=flags.increment(g[ebx],4,false);
            io.at(0x20b21du);
            g[edx]=flags.plus(g[edx],4u,4);
            io.at(0x20b220u);
        }
    }

    bool more_candidates() {
        g[ebx]=io.word(0x20b22bu,stack(0x3cu));
        g[eax]=io.word(0x20b22fu,stack(0x2cu));
        io.at(0x20b233u);
        g[ebx]=flags.increment(g[ebx],4,false);
        io.at(0x20b234u);
        flags.minus(g[ebx],g[eax],4);
        io.store_word(0x20b236u,stack(0x3cu),g[ebx]);
        io.at(0x20b23au);
        return flags.sf!=flags.of;
    }

public:
    ContactFilter(MotionState &live,Provider &provider):state(live),io(provider),g(live.gp),flags(live.flags) {}

    std::uint32_t setup() {
        io.at(0x20b0a0u);
        g[ebx]=flags.logic(0u,4);
        flags.minus(io.word(0x20b0a2u,stack(0x2cu)),g[ebx],4);
        io.store_word(0x20b0a6u,stack(0x13u),0u,1);
        io.store_word(0x20b0abu,stack(0x3cu),g[ebx]);
        io.at(0x20b0afu);
        return !flags.zf && flags.sf==flags.of ? scan_candidate : check_counter;
    }

    std::uint32_t scan(std::uint32_t entry) {
        if (entry==scan_sites[0]) load_saved_cursor();
        for (;;) {
            flags.minus(io.word(0x20b1b0u,stack(0x15cu)+4u*g[ebx]),g[edx],4);
            if (zero(0x20b1b7u)) find_partner();
            if (!more_candidates()) break;
            load_saved_cursor();
        }
        state.set(eax,io.word(0x20b240u,stack(0x13u),1),1);
        io.at(0x20b244u);
        flags.logic(state.reg(eax,1),1);
        return zero(0x20b246u) ? check_counter : apply_match;
    }

    std::uint32_t advance(std::span<const std::uint32_t> sites) {
        g[edx]=io.word(sites[0],stack(0x38u));
        io.at(sites[1]);
        g[edx]=flags.increment(g[edx],4,false);
        io.at(sites[2]);
        return next_descriptor;
    }
};
#endif

inline std::uint32_t bridge(MotionState &state,std::uint32_t entry) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference=[] {const auto *value=std::getenv("HALO2_REFERENCE_VEHICLE_CONTACT_FILTER_20F9A0");return value && *value;}();
    if (reference) return 0;
    if (entry==setup_sites[0]) return run_stage_with_exit(state,setup_sites,[](MotionState &live,Provider &io) {
        return ContactFilter(live,io).setup();
    });
    if (entry==scan_sites[0] || entry==scan_candidate)
        return run_stage_with_exit(state,scan_sites,[entry](MotionState &live,Provider &io) {
            return ContactFilter(live,io).scan(entry);
        });
    if (entry!=advance_sites[0] && entry!=resume_sites[0]) return 0;
    const std::span<const std::uint32_t> sites=entry==advance_sites[0] ? advance_sites : resume_sites;
    return run_stage_with_exit(state,sites,[sites](MotionState &live,Provider &io) {
        return ContactFilter(live,io).advance(sites);
    });
#else
    (void)state;
    (void)entry;
    return 0;
#endif
}
} // namespace halo2::native_vehicle_contact_filter_20f9a0_detail
