#pragma once

#include "gameplay/units/native_tu15_melee_authority.hpp"

namespace halo2::native_tu15_melee_replication {

template<class State>
class MeleeReplication {
public:
    explicit MeleeReplication(State &state) : state_(state) {}

    bool prepare() {
        mark(0xb3490u);
        gp()[esp] = flags().minus(gp()[esp], frame_size, 4);
        push(0xb3493u, gp()[edi]);
        mark(0xb3494u);
        gp()[edx] = 1;
        push(0xb3499u, 0xb349eu);
        native_tu15_melee_authority::MeleePlayerAuthority{state_}.query(0xb349eu);
        mark(0xb349eu);
        flags().logic(gp()[eax], 1);
        mark(0xb34a0u);
        if (flags().zf || !admit_target()) return false;

        build_payload();
        prepare_publication();
        return true;
    }

    void finish() {
        mark(0xb355bu);
        gp()[esp] = flags().plus(gp()[esp], frame_size, 4);
        mark(0xb355eu);
        state_.pop();
        gp()[esp] += 4u;
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t frame_size = 0x24u;
    static constexpr std::uint32_t object_headers = 0x4ecbd0u;
    static constexpr std::uint32_t publication_context = 0x4db7c8u;
    static constexpr std::uint32_t melee_event = 0x17u;
    static constexpr std::uint32_t object_reference_count = 2u;
    static constexpr std::uint32_t payload_size = 0x1cu;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    std::uint32_t record(std::uint32_t offset, unsigned width = 4) { return read(gp()[esi] + offset, width); }
    void push(std::uint32_t pc, std::uint32_t value) {
        mark(pc);
        state_.push(pc, value);
    }
    void store(std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned width = 4) {
        mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, gp()[esp] + offset, width, value);
    }
    bool admit_target() {
        mark(0xb34a6u);
        gp()[edx] = record(0);
        mark(0xb34a8u);
        gp()[eax] = flags().logic(none, 4);
        mark(0xb34abu);
        flags().minus(gp()[edx], gp()[eax], 4);
        mark(0xb34adu);
        if (flags().zf) {
            mark(0xb34afu);
            flags().minus(record(0xcu), gp()[eax], 4);
            mark(0xb34b2u);
            if (flags().zf) return false;
            mark(0xb34b8u);
            return true;
        }

        push(0xb34bau, gp()[ebx]);
        mark(0xb34bbu);
        gp()[ebx] = read(object_headers);
        mark(0xb34c1u);
        gp()[ebx] = read(gp()[ebx] + 0x44u);
        mark(0xb34c4u);
        gp()[ecx] = gp()[edx];
        mark(0xb34c6u);
        gp()[ecx] = flags().logic(gp()[ecx] & 0xffffu, 4);
        mark(0xb34ccu);
        gp()[ecx] *= 3u;
        mark(0xb34cfu);
        gp()[ecx] = read(gp()[ebx] + gp()[ecx] * 4u + 8u);
        mark(0xb34d3u);
        flags().minus(read(gp()[ecx] + 0xd4u), gp()[eax], 4);
        mark(0xb34d9u);
        state_.set(ecx, flags().zf, 1, 0);
        mark(0xb34dcu);
        flags().logic(gp()[ecx], 1);
        mark(0xb34deu);
        gp()[ebx] = state_.pop();
        mark(0xb34dfu);
        return flags().zf;
    }
    void build_payload() {
        mark(0xb34e1u);
        gp()[ecx] = read(gp()[esp] + frame_size + 4u);
        store(0xb34e5u, 4, gp()[edx]);
        mark(0xb34e9u);
        gp()[edx] = flags().logic(0, 4);
        store(0xb34ebu, 0x8u, gp()[edx]);
        store(0xb34efu, 0xcu, gp()[edx]);
        store(0xb34f3u, 0x10u, gp()[edx]);
        store(0xb34f7u, 0x14u, gp()[edx]);
        mark(0xb34fbu);
        state_.xmm[0] = _mm_set_ss(physics_step_detail::f(record(0x14u)));
        store(0xb3500u, 0x18u, gp()[edx]);
        store(0xb3504u, 0x1cu, gp()[edx]);
        store(0xb3508u, 0x20u, gp()[edx]);

        mark(0xb350cu);
        gp()[edx] = record(4);
        store(0xb350fu, 0x8u, gp()[ecx]);
        mark(0xb3513u);
        gp()[ecx] = record(8);
        store(0xb3516u, 0xcu, gp()[edx]);
        mark(0xb351au);
        gp()[edx] = record(0xcu);
        store(0xb351du, 0x10u, gp()[ecx]);
        mark(0xb3521u);
        state_.set(ecx, record(0x10u, 2), 2, 0);
        store(0xb3525u, 0x14u, gp()[edx]);
        mark(0xb3529u);
        state_.set(edx, record(0x18u, 1), 1, 0);
        store(0xb352cu, 0x18u, gp()[ecx], 2);
    }
    void prepare_publication() {
        mark(0xb3531u);
        gp()[ecx] = read(publication_context);
        push(0xb3537u, gp()[ecx]);
        store(0xb3538u, 0x24u, gp()[edx], 1);
        mark(0xb353cu);
        gp()[edx] = gp()[esp] + 0xcu;
        push(0xb3540u, gp()[edx]);
        push(0xb3541u, payload_size);
        mark(0xb3543u);
        gp()[ecx] = gp()[esp] + 0xcu;
        push(0xb3547u, gp()[ecx]);
        push(0xb3548u, object_reference_count);
        push(0xb354au, melee_event);
        store(0xb354cu, 0x18u, gp()[edi]);
        store(0xb3550u, 0x34u, physics_step_detail::u(_mm_cvtss_f32(state_.xmm[0])));
        push(0xb3556u, 0xb355bu);
    }
};

} // namespace halo2::native_tu15_melee_replication
