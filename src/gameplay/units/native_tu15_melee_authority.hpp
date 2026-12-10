#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_melee_authority {

template<class State>
class MeleePlayerAuthority {
public:
    explicit MeleePlayerAuthority(State &state) : state_(state) {}

    void query(std::uint32_t resume) {
        mark(0xb18b0u);
        gp()[eax] = read(game_options);
        mark(0xb18b5u);
        state_.set(ecx, read(gp()[eax] + 0xcu, 1), 1, 0);
        push(0xb18b8u, gp()[ebx]);
        mark(0xb18b9u);
        state_.set(ebx, flags().logic(0, 1), 1, 0);
        mark(0xb18bbu);
        flags().minus(gp()[ecx], authority_mode, 1);
        mark(0xb18beu);
        if (flags().zf) {
            mark(0xb18c0u);
            gp()[ecx] = gp()[esp] + 8u;
            push(0xb18c4u, gp()[ecx]);
            mark(0xb18c5u);
            gp()[ecx] = stack(0xcu);
            push(0xb18c9u, gp()[edx]);
            push(0xb18cau, 0xb18cfu);
            lookup_melee_player();
            mark(0xb18cfu);
            flags().logic(gp()[eax], 1);
            mark(0xb18d1u);
            if (!flags().zf) {
                query_player_binding(resume);
                return;
            }
        }
        mark(0xb18f8u);
        state_.set(eax, gp()[ebx], 1, 0);
        pop(0xb18fau, ebx);
        finish_call(0xb18fbu, resume, 4);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t game_options = 0x4f3218u;
    static constexpr std::uint32_t authority_mode = 4u;
    static constexpr std::uint32_t object_headers = 0x4ecbd0u;
    static constexpr std::uint32_t player_headers = 0x4f54f4u;
    static constexpr std::uint32_t player_stride = 0x21cu;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    std::uint32_t stack(std::uint32_t offset) { return read(gp()[esp] + offset); }
    void push(std::uint32_t pc, std::uint32_t value) {
        mark(pc);
        state_.push(pc, value);
    }
    void pop(std::uint32_t pc, Register destination) {
        mark(pc);
        gp()[destination] = state_.pop();
    }
    void finish_call(std::uint32_t pc, std::uint32_t resume, unsigned arguments) {
        mark(pc);
        if (state_.pop() != resume) throw std::runtime_error("TU1.5 melee authority return address differs");
        gp()[esp] += arguments;
    }
    bool less() { return flags().sf != flags().of; }
    bool greater() { return !flags().zf && !less(); }

    void query_player_binding(std::uint32_t resume) {
        mark(0xb18d3u);
        gp()[eax] = stack(8);
        mark(0xb18d7u);
        gp()[ecx] = read(player_headers);
        mark(0xb18ddu);
        gp()[edx] = read(gp()[ecx] + 0x44u);
        mark(0xb18e0u);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xb18e5u);
        gp()[eax] = flags().product(gp()[eax], player_stride);
        mark(0xb18ebu);
        flags().minus(read(gp()[eax] + gp()[edx] + 0x28u, 2), none, 2);
        pop(0xb18f1u, ebx);
        mark(0xb18f2u);
        state_.set(eax, !flags().zf, 1, 0);
        finish_call(0xb18f5u, resume, 4);
    }
    void lookup_melee_player() {
        mark(0xb1900u);
        gp()[edx] = read(game_options);
        mark(0xb1906u);
        gp()[edx] = std::uint32_t(std::int32_t(std::int8_t(read(gp()[edx] + 0xcu, 1))));
        mark(0xb190au);
        gp()[eax] = flags().logic(none, 4);
        mark(0xb190du);
        flags().minus(gp()[edx], authority_mode, 4);
        push(0xb1910u, gp()[ebp]);
        mark(0xb1911u);
        gp()[ebp] = stack(0xcu);
        mark(0xb1915u);
        if (!less()) {
            mark(0xb191bu);
            flags().minus(gp()[edx], 5u, 4);
            mark(0xb191eu);
            if (!greater()) find_attacker_player();
        }

        mark(0xb19a8u);
        flags().logic(gp()[ebp], 4);
        mark(0xb19aau);
        if (!flags().zf) {
            mark(0xb19acu);
            physics_step_detail::w(state_.memory, state_.observe, 0xb19acu, gp()[ebp], 4, gp()[eax]);
        }
        mark(0xb19afu);
        gp()[ecx] = flags().logic(0, 4);
        mark(0xb19b1u);
        flags().minus(gp()[eax], none, 4);
        mark(0xb19b4u);
        state_.set(ecx, !flags().zf, 1, 0);
        mark(0xb19b7u);
        state_.set(eax, gp()[ecx], 1, 0);
        pop(0xb19b9u, ebp);
        finish_call(0xb19bau, 0xb18cfu, 8);
    }
    void find_attacker_player() {
        mark(0xb1924u);
        gp()[edx] = read(object_headers);
        push(0xb192au, gp()[esi]);
        mark(0xb192bu);
        gp()[ecx] = flags().logic(gp()[ecx] & 0xffffu, 4);
        push(0xb1931u, gp()[edi]);
        mark(0xb1932u);
        gp()[edi] = read(gp()[edx] + 0x44u);
        mark(0xb1935u);
        gp()[ecx] *= 3u;
        mark(0xb1938u);
        gp()[esi] = read(gp()[edi] + gp()[ecx] * 4u + 8u);
        mark(0xb193cu);
        state_.set(ecx, read(gp()[esi] + 0xaau, 1), 1, 0);
        mark(0xb1942u);
        gp()[edx] = 1u;
        mark(0xb1947u);
        gp()[edx] = flags().shift(gp()[edx], gp()[ecx] & 0xffu, 4);
        mark(0xb1949u);
        flags().logic(gp()[edx] & 3u, 1);
        mark(0xb194cu);
        if (!flags().zf) lookup_primary_player();
        pop(0xb19a6u, edi);
        pop(0xb19a7u, esi);
    }
    void lookup_primary_player() {
        mark(0xb194eu);
        gp()[ecx] = stack(0x10u);
        mark(0xb1952u);
        gp()[ecx] = flags().minus(gp()[ecx], 0, 4);
        mark(0xb1955u);
        gp()[eax] = read(gp()[esi] + 0x13cu);
        mark(0xb195bu);
        if (!flags().zf) {
            lookup_replication_player();
            return;
        }

        mark(0xb1984u);
        flags().minus(gp()[eax], none, 4);
        mark(0xb1987u);
        if (!flags().zf) return;
        mark(0xb1989u);
        gp()[ecx] = read(gp()[esi] + 0x248u);
        mark(0xb198fu);
        flags().minus(gp()[ecx], gp()[eax], 4);
        mark(0xb1991u);
        if (flags().zf) return;
        mark(0xb1993u);
        gp()[ecx] = flags().logic(gp()[ecx] & 0xffffu, 4);
        mark(0xb1999u);
        gp()[edx] = gp()[ecx] * 3u;
        mark(0xb199cu);
        gp()[eax] = read(gp()[edi] + gp()[edx] * 4u + 8u);
        mark(0xb19a0u);
        gp()[eax] = read(gp()[eax] + 0x13cu);
    }
    void lookup_replication_player() {
        mark(0xb195du);
        gp()[ecx] = flags().increment(gp()[ecx], 4, true);
        mark(0xb195eu);
        if (!flags().zf) return;
        mark(0xb1960u);
        flags().minus(gp()[eax], none, 4);
        mark(0xb1963u);
        if (!flags().zf) return;
        mark(0xb1965u);
        gp()[ecx] = read(gp()[esi] + 0x24cu);
        mark(0xb196bu);
        flags().minus(gp()[ecx], gp()[eax], 4);
        mark(0xb196du);
        if (flags().zf) return;
        mark(0xb196fu);
        gp()[ecx] = flags().logic(gp()[ecx] & 0xffffu, 4);
        mark(0xb1975u);
        gp()[eax] = gp()[ecx] * 3u;
        mark(0xb1978u);
        gp()[ecx] = read(gp()[edi] + gp()[eax] * 4u + 8u);
        mark(0xb197cu);
        gp()[eax] = read(gp()[ecx] + 0x13cu);
        mark(0xb1982u);
    }
};

} // namespace halo2::native_tu15_melee_authority
