#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_object_damage_entry {

// DA0D0 stages the amount-provider frame and the original target list before
// the remaining damage dispatcher examines the returned model information.
template<class State>
class ObjectDamageEntry {
public:
    explicit ObjectDamageEntry(State &state) : state_(state) {}

    template<class Amount, class Model>
    void start(Amount amount, Model model) {
        prepare_amount();
        amount(state_);
        stage_targets();
        mark(0xda179u);
        gp()[ecx] = gp()[ebx];
        push(0xda17bu, 0xda180u);
        model(state_);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t tag_table = 0x4f0414u;
    static constexpr std::uint32_t object_headers = 0x4ecbd0u;
    static constexpr std::uint32_t target_list = 0x6cu;
    static constexpr std::uint32_t target_count = 0x28u;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address) { return physics_step_detail::r(state_.memory, address, 4); }
    std::uint32_t stack(std::uint32_t offset) { return read(gp()[esp] + offset); }
    void write_stack(std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned size = 4) {
        mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, gp()[esp] + offset, size, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        mark(pc);
        state_.push(pc, value);
    }

    void prepare_amount() {
        mark(0xda0d0u);
        gp()[esp] = flags().minus(gp()[esp], 0xf4u, 4);
        mark(0xda0d6u);
        gp()[ecx] = read(tag_table);
        push(0xda0dcu, gp()[ebx]);
        mark(0xda0ddu);
        gp()[ebx] = stack(0x100u);
        push(0xda0e4u, gp()[ebp]);
        mark(0xda0e5u);
        gp()[ebp] = stack(0x100u);
        mark(0xda0ecu);
        state_.set(eax, 1, 1, 0);
        write_stack(0xda0eeu, 0xbu, gp()[eax], 1);
        write_stack(0xda0f2u, 0xeu, gp()[eax], 1);
        mark(0xda0f6u);
        gp()[eax] = read(gp()[ebp]);
        mark(0xda0f9u);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xda0feu);
        gp()[eax] = flags().shift(gp()[eax], 4, 4);
        mark(0xda101u);
        gp()[eax] = read(gp()[eax] + gp()[ecx] + 8u);
        push(0xda105u, gp()[edi]);
        mark(0xda106u);
        gp()[ecx] = gp()[eax] + 0x10u;
        mark(0xda109u);
        gp()[edx] = gp()[esp] + 0x10u;
        push(0xda10du, gp()[edx]);
        mark(0xda10eu);
        gp()[eax] = gp()[ebp];
        write_stack(0xda110u, 0x14u, 0, 1);
        write_stack(0xda115u, 0x20u, gp()[ecx]);
        push(0xda119u, 0xda11eu);
    }

    void stage_targets() {
        mark(0xda11eu);
        gp()[eax] = read(gp()[ebp] + 4u);
        mark(0xda121u);
        gp()[edi] = flags().logic(0, 4);
        mark(0xda123u);
        flags().logic(gp()[eax] & 5u, 1);
        const auto amount = physics_step_detail::u(_mm_cvtss_f32(state_.xmm[0]));
        write_stack(0xda125u, 0x64u, amount);
        write_stack(0xda12bu, 0x24u, amount);
        write_stack(0xda131u, target_count, gp()[edi]);
        write_stack(0xda135u, 0x11u, 0, 1);
        mark(0xda13au);
        if (flags().zf) {
            mark(0xda13cu);
            flags().logic((gp()[eax] >> 8u) & 2u, 1);
            mark(0xda13fu);
        }
        if (!flags().zf) {
            write_stack(0xda16cu, target_list, gp()[ebx]);
            mark(0xda170u);
            gp()[edi] = 1;
        } else {
            mark(0xda141u);
            flags().minus(gp()[ebx], none, 4);
            mark(0xda144u);
            gp()[eax] = gp()[ebx];
            mark(0xda146u);
            if (flags().zf) return;
            stage_ancestors();
        }
        write_stack(0xda175u, target_count, gp()[edi]);
    }

    void stage_ancestors() {
        mark(0xda148u);
        gp()[ecx] = read(object_headers);
        mark(0xda14eu);
        gp()[ecx] = read(gp()[ecx] + 0x44u);
        do {
            write_stack(0xda151u, target_list + gp()[edi] * 4u, gp()[eax]);
            mark(0xda155u);
            gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
            mark(0xda15au);
            gp()[edx] = gp()[eax] * 3u;
            mark(0xda15du);
            gp()[eax] = read(gp()[ecx] + gp()[edx] * 4u + 8u);
            mark(0xda161u);
            gp()[eax] = read(gp()[eax] + 0x14u);
            mark(0xda164u);
            gp()[edi] = flags().increment(gp()[edi], 4, false);
            mark(0xda165u);
            flags().minus(gp()[eax], none, 4);
            mark(0xda168u);
        } while (!flags().zf);
        mark(0xda16au);
    }
};

} // namespace halo2::native_tu15_object_damage_entry
