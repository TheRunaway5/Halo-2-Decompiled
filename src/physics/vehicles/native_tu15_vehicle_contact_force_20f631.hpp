#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"
#include "physics/vehicles/native_tu15_frame_vehicle_contact.hpp"

namespace halo2::native_vehicle_contact_force_20f631_detail {
using namespace native_vehicle_wheel_stage_detail;

inline constexpr std::uint32_t first_query = 0x20ad4cu, next_query = 0x20ad85u;
inline constexpr std::uint32_t skipped_query = 0x20adcau, publish = 0x20adcfu, output = 0x20ade0u;
inline constexpr std::uint32_t first_sites[]{
    0x20ad31u, 0x20ad35u, 0x20ad3cu, 0x20ad3du, 0x20ad3eu, 0x20ad42u, 0x20ad43u, 0x20ad4au, 0x20ad4bu,
};
inline constexpr std::uint32_t second_sites[]{
    0x20ad51u, 0x20ad57u, 0x20ad59u, 0x20ad61u, 0x20ad63u, 0x20ad69u, 0x20ad6bu, 0x20ad6du, 0x20ad6fu,
    0x20ad71u, 0x20ad73u, 0x20ad75u, 0x20ad76u, 0x20ad77u, 0x20ad7bu, 0x20ad7cu, 0x20ad83u, 0x20ad84u,
};
inline constexpr std::uint32_t append_sites[]{
    0x20ad8au, 0x20ad8du, 0x20ad8fu, 0x20ad93u, 0x20ad95u, 0x20ad97u, 0x20ad99u, 0x20ada0u, 0x20ada7u,
    0x20ada9u, 0x20adaau, 0x20adacu, 0x20adaeu, 0x20adb1u, 0x20adb3u, 0x20adbau, 0x20adbbu, 0x20adbfu,
};
inline constexpr std::uint32_t skipped_sites[]{0x20adc1u, 0x20adc5u, 0x20adc7u, 0x20adc8u};
inline constexpr std::uint32_t output_sites[]{0x20adcfu, 0x20add5u};

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
class ContactForce {
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    MotionState &state;
    Provider &io;
    decltype(MotionState::gp) &g;
    decltype(MotionState::flags) &flags;
    bool pushed{};

    std::uint32_t stack(std::uint32_t offset) const { return g[esp] + offset; }
    void reopen_after_push(std::uint32_t pc) {
        if (pushed && !io.admitted()) throw Resume{pc};
        pushed = false;
    }
    void at(std::uint32_t pc) { reopen_after_push(pc); io.at(pc); }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        reopen_after_push(pc);
        return io.word(pc, address, width);
    }
    void store(std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        reopen_after_push(pc);
        io.store_word(pc, address, value, width);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
        pushed = true;
    }
    bool zero(std::uint32_t pc) { at(pc); return flags.zf; }

    std::uint32_t initial_force() {
        g[esi] = read(0x20ad31u, stack(0x30u));
        g[ebx] = read(0x20ad35u, stack(0x5a0u));
        if (io.admitted() && native_frame_vehicle_contact::Motion::submit(state, first_query))
            return second_sites[0];
        push(0x20ad3cu, g[eax]);
        push(0x20ad3du, g[esi]);
        at(0x20ad3eu);
        g[ecx] = stack(0x4cu);
        push(0x20ad42u, g[ecx]);
        at(0x20ad43u);
        g[edx] = stack(0x128u);
        push(0x20ad4au, g[edx]);
        push(0x20ad4bu, g[ebx]);
        return first_query;
    }

    bool enables_reaction() {
        state.set(eax, read(0x20ad51u, g[edi] + 0x82u, 1), 1);
        at(0x20ad57u);
        flags.logic(state.reg(eax, 1), 1);
        store(0x20ad59u, stack(0x154u), 1u, 1);
        if (!zero(0x20ad61u)) return true;
        state.set(eax, read(0x20ad63u, g[edi] + 0x83u, 1), 1);
        at(0x20ad69u);
        flags.logic(state.reg(eax, 1), 1);
        return !zero(0x20ad6bu);
    }

    std::uint32_t response_force() {
        if (enables_reaction()) {
            at(0x20ad71u);
            g[eax] = flags.logic(0u, 4);
            at(0x20ad73u);
            state.set(eax, 1u, 1);
        } else {
            at(0x20ad6du);
            state.set(eax, flags.logic(0u, 1), 1);
            at(0x20ad6fu);
        }
        if (io.admitted() && native_frame_vehicle_contact::Motion::submit(state, next_query))
            return append_sites[0];
        push(0x20ad75u, g[eax]);
        push(0x20ad76u, g[esi]);
        at(0x20ad77u);
        g[eax] = stack(0x4cu);
        push(0x20ad7bu, g[eax]);
        at(0x20ad7cu);
        g[ecx] = stack(0x128u);
        push(0x20ad83u, g[ecx]);
        push(0x20ad84u, g[ebx]);
        return next_query;
    }

    bool has_contact() {
        at(0x20ad99u); // Original LEA ESP,[ESP] before the scan.
        do {
            flags.minus(read(0x20ada0u, stack(0x15cu) + 4u * g[ecx]), g[eax], 4);
            if (zero(0x20ada7u)) return true;
            at(0x20ada9u);
            g[ecx] = flags.increment(g[ecx], 4, false);
            at(0x20adaau);
            flags.minus(g[ecx], g[edx], 4);
            at(0x20adacu);
        } while (flags.sf != flags.of);
        return false;
    }

    std::uint32_t append_contact() {
        at(0x20ad8au);
        flags.minus(g[eax], 0xffffffffu, 4);
        if (zero(0x20ad8du)) return publish;
        g[edx] = read(0x20ad8fu, stack(0x2cu));
        at(0x20ad93u);
        g[ecx] = flags.logic(0u, 4);
        at(0x20ad95u);
        flags.logic(g[edx], 4);
        at(0x20ad97u);
        if (!flags.zf && flags.sf == flags.of && has_contact()) return publish;
        at(0x20adaeu);
        flags.minus(g[edx], 0x20u, 4);
        at(0x20adb1u);
        if (!flags.cf) return publish;
        store(0x20adb3u, stack(0x15cu) + 4u * g[edx], g[eax]);
        at(0x20adbau);
        g[edx] = flags.increment(g[edx], 4, false);
        store(0x20adbbu, stack(0x2cu), g[edx]);
        at(0x20adbfu);
        return publish;
    }

    std::uint32_t skipped_force() {
        g[edx] = read(0x20adc1u, stack(0x1cu));
        push(0x20adc5u, 0u);
        push(0x20adc7u, g[edx]);
        at(0x20adc8u);
        g[eax] = g[ebp];
        return skipped_query;
    }

public:
    ContactForce(MotionState &live, Provider &provider) : state(live), io(provider), g(live.gp), flags(live.flags) {}

    std::uint32_t run(std::uint32_t entry) {
        switch (entry) {
        case first_sites[0]: return initial_force();
        case second_sites[0]: return response_force();
        case append_sites[0]: return append_contact();
        case skipped_sites[0]: return skipped_force();
        case output_sites[0]:
            state.xmm[1] = _mm_set_ss(f(read(0x20adcfu, stack(0x54u))));
            at(0x20add5u);
            return output;
        default: return 0;
        }
    }
};
#endif

inline std::uint32_t bridge(MotionState &state, std::uint32_t entry) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = native_small_queries_detail::flag("HALO2_REFERENCE_VEHICLE_CONTACT_FORCE_20F631");
    if (reference) return 0;
    const auto run = [entry](MotionState &live, Provider &io) { return ContactForce(live, io).run(entry); };
    switch (entry) {
    case first_sites[0]: return run_stage_with_exit(state, first_sites, run);
    case second_sites[0]: return run_stage_with_exit(state, second_sites, run);
    case append_sites[0]: return run_stage_with_exit(state, append_sites, run);
    case skipped_sites[0]: return run_stage_with_exit(state, skipped_sites, run);
    case output_sites[0]: return run_stage_with_exit(state, output_sites, run);
    }
#else
    (void)state;
    (void)entry;
#endif
    return 0;
}
} // namespace halo2::native_vehicle_contact_force_20f631_detail
