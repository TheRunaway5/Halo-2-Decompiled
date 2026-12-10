#pragma once

#include "gameplay/multiplayer/native_tu15_replication_store.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

#include <bit>

namespace halo2::native_replication_descriptor_initialization_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class DescriptorInitialization {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t stack(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void leave(std::uint32_t site, unsigned arguments = 0) {
        at(site);
        (void)state_.pop();
        gp_[esp] += arguments;
    }

    void enter_exception_frame(std::uint32_t entry, std::uint32_t handler) {
        push(entry, 0xffffffffu);
        push(entry + 2u, handler);
        gp_[eax] = load(entry + 7u, state_.fs_base);
        push(entry + 0xdu, gp_[eax]);
        store(entry + 0xeu, state_.fs_base, gp_[esp]);
        push(entry + 0x15u, gp_[ecx]);
    }

    void leave_exception_frame(std::uint32_t site) {
        store(site, state_.fs_base, gp_[ecx]);
        at(site + 7u);
        gp_[esp] = flags_.plus(gp_[esp], 0x10u, 4);
    }

    void clear_slot_words() {
        at(0x339220u);
        gp_[edi] = gp_[esi] + 0x3cu;
        at(0x339223u);
        gp_[eax] = flags_.logic(0, 4);
        at(0x339225u);
        const unsigned step = (state_.other_flags & 0x400u) ? 0u - 4u : 4u;
        while (gp_[ecx]) {
            native_replication_store_detail::store_and_commit(
                state_, 0x339225u, gp_[edi], 4, gp_[eax], [&] {
                    gp_[edi] += step;
                    --gp_[ecx];
                });
        }
    }

public:
    explicit DescriptorInitialization(State &state) : state_(state) {}

    // 338F50 constructs an empty intrusive list and returns its address.
    void construct_list() {
        at(0x338f50u);
        gp_[eax] = gp_[ecx];
        store(0x338f52u, gp_[eax] + 4u, 0);
        store(0x338f59u, gp_[eax], 0);
        leave(0x338f5fu);
    }

    // 3390F0 constructs the three adjacent descriptor link pairs.
    void construct_links() {
        enter_exception_frame(0x3390f0u, 0x380250u);
        push(0x339106u, gp_[esi]);
        at(0x339107u);
        gp_[esi] = gp_[ecx];
        store(0x339109u, stack(4u), gp_[esi]);
        push(0x33910du, 0x339112u);
        construct_list();
        at(0x339112u);
        gp_[ecx] = gp_[esi] + 8u;
        store(0x339115u, stack(0x10u), 0);
        push(0x33911du, 0x339122u);
        construct_list();
        at(0x339122u);
        gp_[ecx] = gp_[esi] + 0x10u;
        store(0x339125u, stack(0x10u), 1u);
        push(0x33912du, 0x339132u);
        construct_list();
        gp_[ecx] = load(0x339132u, stack(8u));
        at(0x339136u);
        gp_[eax] = gp_[esi];
        pop(0x339138u, esi);
        leave_exception_frame(0x339139u);
        leave(0x339143u);
    }

    // 3391B0 initializes one descriptor using the constructor's class record.
    void construct_descriptor() {
        enter_exception_frame(0x3391b0u, 0x380288u);
        push(0x3391c6u, gp_[ebx]);
        push(0x3391c7u, gp_[esi]);
        at(0x3391c8u);
        gp_[esi] = gp_[ecx];
        push(0x3391cau, gp_[edi]);
        store(0x3391cbu, stack(0xcu), gp_[esi]);
        push(0x3391cfu, 0x3391d4u);
        construct_links();
        at(0x3391d4u);
        gp_[edi] = flags_.logic(0, 4);
        at(0x3391d6u);
        gp_[ecx] = gp_[esi] + 0x18u;
        store(0x3391d9u, stack(0x18u), gp_[edi]);
        push(0x3391ddu, 0x3391e2u);
        construct_list();

        gp_[eax] = load(0x3391e2u, stack(0x24u));
        state_.set(ecx, load(0x3391e6u, gp_[eax] + 0x50u, 2), 2, 0);
        state_.set(edx, load(0x3391eau, gp_[eax] + 0x54u, 2), 2, 0);
        gp_[ebx] = load(0x3391eeu, stack(0x20u));
        store(0x3391f2u, gp_[esi] + 0x20u, gp_[ebx]);
        gp_[ebx] = load(0x3391f5u, stack(0x28u));
        store(0x3391f9u, gp_[esi] + 0x2eu, gp_[ecx], 2);
        at(0x3391fdu);
        gp_[ecx] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp_[edx])));
        at(0x339200u);
        flags_.minus(gp_[ecx], gp_[edi], 4);
        store(0x339202u, gp_[esi] + 0x24u, gp_[ebx]);
        gp_[ebx] = load(0x339205u, stack(0x30u));
        store(0x339209u, gp_[esi] + 0x34u, gp_[eax]);
        gp_[eax] = load(0x33920cu, stack(0x2cu));
        store(0x339210u, gp_[esi] + 0x28u, gp_[ebx]);
        store(0x339213u, gp_[esi] + 0x2cu, gp_[edi], 2);
        store(0x339217u, gp_[esi] + 0x30u, gp_[edi], 2);
        store(0x33921bu, gp_[esi] + 0x38u, gp_[eax]);
        at(0x33921eu);
        if (!flags_.zf && flags_.sf == flags_.of)
            clear_slot_words();

        gp_[ecx] = load(0x339227u, stack(0x10u));
        pop(0x33922bu, edi);
        at(0x33922cu);
        gp_[eax] = gp_[esi];
        pop(0x33922eu, esi);
        pop(0x33922fu, ebx);
        leave_exception_frame(0x339230u);
        leave(0x33923au, 20u);
    }

    // The 3355A0 metadata-page loop prepares one free-list descriptor.
    void initialize_metadata_slot() {
        store(0x3356e0u, stack(0x24u), gp_[edi]);
        store(0x3356e4u, stack(0x20u), gp_[edi]);
        at(0x3356e8u);
        flags_.logic(gp_[edi], 4);
        store(0x3356eau, stack(0x30u), 0);
        at(0x3356f2u);
        if (flags_.zf)
            return;
        gp_[ecx] = load(0x3356f4u, stack(0x38u));
        push(0x3356f8u, 0);
        push(0x3356fau, 0);
        push(0x3356fcu, 0);
        push(0x3356feu, gp_[ecx]);
        push(0x3356ffu, 0);
        at(0x335701u);
        gp_[ecx] = gp_[edi];
        push(0x335703u, 0x335708u);
        construct_descriptor();
    }

    // A live backing span supplies the descriptor constructor's five fields.
    // The enclosing provisioner chooses the disposal or registration path.
    bool initialize_backing_descriptor() {
        gp_[ecx] = load(0x335859u, stack(0x3cu));
        at(0x33585du);
        flags_.logic(gp_[ecx], 4);
        at(0x33585fu);
        if (flags_.zf)
            return false;
        store(0x335861u, stack(0x3cu), gp_[edi]);
        at(0x335865u);
        flags_.logic(gp_[edi], 4);
        store(0x335867u, stack(0x30u), 1);
        at(0x33586fu);
        if (flags_.zf) {
            gp_[ebp] = load(0x335890u, stack(0x38u));
            return true;
        }

        gp_[eax] = load(0x335871u, gp_[esi] + 0x20u);
        at(0x335874u);
        gp_[eax] = flags_.plus(gp_[eax], 2u, 4);
        push(0x335877u, gp_[eax]);
        store(0x335878u, gp_[esi] + 0x20u, gp_[eax]);
        gp_[eax] = load(0x33587bu, stack(0x20u));
        push(0x33587fu, gp_[eax]);
        push(0x335880u, gp_[ebp]);
        gp_[ebp] = load(0x335881u, stack(0x44u));
        push(0x335885u, gp_[ebp]);
        push(0x335886u, gp_[ecx]);
        at(0x335887u);
        gp_[ecx] = gp_[edi];
        push(0x335889u, 0x33588eu);
        construct_descriptor();
        at(0x33588eu);
        return true;
    }
};

} // namespace halo2::native_replication_descriptor_initialization_detail
