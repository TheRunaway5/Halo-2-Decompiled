#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_replication_entity_detail {

template<class State>
class Initialization {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4,
                              ebp = 5, esi = 6, edi = 7;
    static constexpr std::uint32_t none = 0xffffffffu;

    void at(std::uint32_t site) {
        state_.instruction_literal(site);
    }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned bytes = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, bytes);
    }

    std::uint32_t local(std::uint32_t site, unsigned offset, unsigned bytes = 4) {
        return load(site, gp_[esp] + offset, bytes);
    }

    void write_row(std::uint32_t site, unsigned offset, std::uint32_t value, unsigned bytes = 4) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, gp_[eax] + offset, bytes, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        state_.push(site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void ret(std::uint32_t site, unsigned arguments) {
        at(site);
        state_.pop();
        gp_[esp] += arguments;
    }

public:
    explicit Initialization(State &state) : state_(state) {}

    // 8ECC0 installs the published handle and the two already-owned buffers.
    // Interleaved stack reads preserve the original order when the row aliases them.
    void initialize_row() {
        at(0x8ecc0u);
        gp_[eax] = gp_[ecx];
        at(0x8ecc2u);
        gp_[eax] = flags_.logic(gp_[eax] & 0x3ffu, 4);
        at(0x8ecc7u);
        gp_[eax] *= 9u;
        at(0x8eccau);
        gp_[eax] = gp_[edx] + gp_[eax] * 4u + 0x14u;
        gp_[edx] = local(0x8ecceu, 8);
        write_row(0x8ecd2u, 0x00u, gp_[ecx]);
        state_.set(ecx, local(0x8ecd4u, 4, 2), 2, 0);
        write_row(0x8ecd9u, 0x04u, gp_[ecx], 2);
        at(0x8ecddu);
        gp_[ecx] = flags_.logic(0, 4);
        write_row(0x8ecdfu, 0x06u, 0, 1);
        write_row(0x8ece2u, 0x0cu, 0);
        write_row(0x8ece5u, 0x10u, 0);
        write_row(0x8ece8u, 0x07u, 0, 1);
        gp_[ecx] = local(0x8ecebu, 0xcu);
        write_row(0x8ecefu, 0x14u, gp_[edx]);
        gp_[edx] = local(0x8ecf2u, 0x10u);
        write_row(0x8ecf6u, 0x18u, gp_[ecx]);
        gp_[ecx] = local(0x8ecf9u, 0x14u);
        write_row(0x8ecfdu, 0x08u, none);
        write_row(0x8ed04u, 0x1cu, gp_[edx]);
        write_row(0x8ed07u, 0x20u, gp_[ecx]);
        ret(0x8ed0au, 0x14u);
    }

    // 8DF7A follows the two buffer allocations. A failure to publish leaves
    // the original frame intact for the caller's cleanup at 8DFCA.
    template<class Reserve, class Publish, class Install>
    bool finish_creation(Reserve reserve, Publish publish, Install install) {
        gp_[esi] = load(0x8df7au, gp_[ebp] + 0xcu);
        at(0x8df7du);
        gp_[edi] = flags_.logic(none, 4);
        push(0x8df80u, 0x8df85u);
        reserve(state_);
        at(0x8df85u);
        flags_.minus(gp_[eax], none, 4);
        at(0x8df88u);
        if (!flags_.zf) {
            at(0x8df8au);
            gp_[ecx] = gp_[eax];
            at(0x8df8cu);
            gp_[edx] = gp_[esi];
            push(0x8df8eu, 0x8df93u);
            publish(state_);
            at(0x8df93u);
            gp_[edi] = gp_[eax];
        }
        at(0x8df95u);
        flags_.minus(gp_[edi], none, 4);
        at(0x8df98u);
        gp_[ebx] = gp_[edi];
        at(0x8df9au);
        if (flags_.zf)
            return false;

        gp_[ecx] = local(0x8df9cu, 0x20u);
        gp_[edx] = local(0x8dfa0u, 0x14u);
        gp_[eax] = local(0x8dfa4u, 0x10u);
        push(0x8dfa8u, gp_[ecx]);
        gp_[ecx] = local(0x8dfa9u, 0x1cu);
        push(0x8dfadu, gp_[edx]);
        gp_[edx] = local(0x8dfaeu, 0x2cu);
        push(0x8dfb2u, gp_[eax]);
        push(0x8dfb3u, gp_[ecx]);
        push(0x8dfb4u, gp_[edx]);
        at(0x8dfb5u);
        gp_[ecx] = gp_[edi];
        at(0x8dfb7u);
        gp_[edx] = gp_[ebp];
        push(0x8dfb9u, 0x8dfbeu);
        install(state_);
        pop(0x8dfbeu, edi);
        pop(0x8dfbfu, esi);
        pop(0x8dfc0u, ebp);
        at(0x8dfc1u);
        gp_[eax] = gp_[ebx];
        pop(0x8dfc3u, ebx);
        at(0x8dfc4u);
        gp_[esp] = flags_.plus(gp_[esp], 0xcu, 4);
        ret(0x8dfc7u, 8);
        return true;
    }
};

} // namespace halo2::native_replication_entity_detail
