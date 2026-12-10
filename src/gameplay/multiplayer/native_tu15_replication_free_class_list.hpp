#pragma once

#include "gameplay/multiplayer/native_tu15_replication_descriptor_reclamation.hpp"

namespace halo2::native_replication_free_class_list_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class FreeClassList {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) { state_.instruction_literal(site); }
    std::uint32_t stack(unsigned offset) const { return gp_[esp] + offset; }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state_, site, value);
    }

    void pop(std::uint32_t site, unsigned reg) {
        at(site);
        gp_[reg] = state_.pop();
    }

    void leave(std::uint32_t site, unsigned arguments) {
        at(site);
        (void)state_.pop();
        gp_[esp] += arguments;
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }

public:
    // 338FE0 and 339030 splice after or before the current node.
    template<bool Before>
    void insert_adjacent() {
        constexpr auto entry = Before ? 0x339030u : 0x338fe0u;
        constexpr unsigned adjacent = Before ? 4u : 0u;
        constexpr unsigned reverse = 4u - adjacent;
        gp_[edx] = load(entry, stack(4u));
        gp_[eax] = load(entry + 4u, gp_[edx] + 4u);
        at(entry + 7u);
        flags_.logic(gp_[eax], 4);
        gp_[eax] = load(entry + 9u, stack(8u));
        at(entry + 0xdu);
        if (flags_.zf) {
            store(entry + 0x0fu, gp_[edx] + 4u, gp_[eax]);
            store(entry + 0x12u, gp_[edx], gp_[eax]);
            store(entry + 0x14u, gp_[eax] + 4u, 0);
            store(entry + 0x1bu, gp_[eax], 0);
            leave(entry + 0x21u, 8u);
            return;
        }
        push(entry + 0x24u, gp_[esi]);
        gp_[esi] = load(entry + 0x25u, gp_[ecx] + adjacent);
        at(Before ? 0x339058u : 0x339007u);
        flags_.logic(gp_[esi], 4);
        at(Before ? 0x33905au : 0x339009u);
        if (flags_.zf) {
            store(Before ? 0x33906du : 0x33901bu, gp_[edx] + reverse, gp_[eax]);
            gp_[edx] = load(Before ? 0x33906fu : 0x33901eu, gp_[ecx] + adjacent);
            store(Before ? 0x339072u : 0x339020u, gp_[eax] + adjacent, gp_[edx]);
            store(Before ? 0x339075u : 0x339022u, gp_[eax] + reverse, gp_[ecx]);
            store(Before ? 0x339077u : 0x339025u, gp_[ecx] + adjacent, gp_[eax]);
            pop(Before ? 0x33907au : 0x339027u, esi);
            leave(Before ? 0x33907bu : 0x339028u, 8u);
        } else {
            store(Before ? 0x33905cu : 0x33900bu, gp_[esi] + reverse, gp_[eax]);
            gp_[edx] = load(Before ? 0x33905eu : 0x33900eu, gp_[ecx] + adjacent);
            store(Before ? 0x339061u : 0x339010u, gp_[eax] + adjacent, gp_[edx]);
            store(Before ? 0x339064u : 0x339012u, gp_[eax] + reverse, gp_[ecx]);
            store(Before ? 0x339066u : 0x339015u, gp_[ecx] + adjacent, gp_[eax]);
            pop(Before ? 0x339069u : 0x339017u, esi);
            leave(Before ? 0x33906au : 0x339018u, 8u);
        }
    }

private:
    void insert_ordered() {
        gp_[ebx] = load(0x339b2fu, stack(0x10u));
        gp_[eax] = load(0x339b33u, gp_[esi] + 0x2cu);
        gp_[edx] = load(0x339b36u, gp_[ebx] + 0x20u);
        at(0x339b39u);
        gp_[edi] = gp_[esi] + 0x2cu;
        const auto head_base = load(0x339b3cu, gp_[eax] + 0x20u);
        flags_.minus(gp_[edx], head_base, 4);
        at(0x339b3fu);
        if (!flags_.cf) {
            push(0x339b58u, gp_[ebx]);
            push(0x339b59u, gp_[edi]);
            at(0x339b5au);
            gp_[ecx] = gp_[eax];
            push(0x339b5cu, 0x339b61u);
            insert_adjacent<true>();
            at(0x339b61u);
            return;
        }
        for (;;) {
            const auto current_base = load(0x339b41u, gp_[ecx] + 0x20u);
            flags_.minus(gp_[edx], current_base, 4);
            at(0x339b44u);
            if (flags_.cf) {
                push(0x339b4fu, gp_[ebx]);
                push(0x339b50u, gp_[edi]);
                push(0x339b51u, 0x339b56u);
                insert_adjacent<false>();
                at(0x339b56u);
                return;
            }
            gp_[ecx] = load(0x339b46u, gp_[ecx] + 4u);
            at(0x339b49u);
            flags_.logic(gp_[ecx], 4);
            at(0x339b4bu);
            if (flags_.zf) {
                at(0x339b4du);
                return;
            }
        }
    }

public:
    explicit FreeClassList(State &state) : state_(state) {}

    // 339B20 makes a formerly full descriptor available again.
    void insert() {
        push(0x339b20u, gp_[ebx]);
        push(0x339b21u, gp_[esi]);
        at(0x339b22u);
        gp_[esi] = gp_[ecx];
        const auto count = load(0x339b24u, gp_[esi] + 0x28u);
        const auto after = flags_.increment(count, 4, false);
        physics_step_detail::w(state_.memory, state_.observe, 0x339b24u, gp_[esi] + 0x28u, 4, after);
        gp_[ecx] = load(0x339b27u, gp_[esi] + 0x30u);
        at(0x339b2au);
        flags_.logic(gp_[ecx], 4);
        push(0x339b2cu, gp_[edi]);
        at(0x339b2du);
        if (flags_.zf) {
            gp_[ecx] = load(0x339b63u, stack(0x10u));
            at(0x339b67u);
            gp_[eax] = gp_[esi] + 0x2cu;
            push(0x339b6au, gp_[eax]);
            push(0x339b6bu, 0x339b70u);
            native_replication_descriptor_reclamation_detail::DescriptorReclamation{state_}.append_node();
        } else {
            insert_ordered();
        }
        gp_[ecx] = load(0x339b70u, gp_[esi] + 0x30u);
        gp_[edx] = load(0x339b73u, gp_[esi] + 0x24u);
        gp_[eax] = load(0x339b76u, gp_[ecx] + 0x20u);
        at(0x339b79u);
        gp_[ecx] = gp_[edx] + gp_[eax] - 1u;
        pop(0x339b7du, edi);
        store(0x339b7eu, gp_[esi] + 0x34u, gp_[ecx]);
        pop(0x339b81u, esi);
        pop(0x339b82u, ebx);
        leave(0x339b83u, 4u);
    }

    // 339D10 preserves the configured number of empty class descriptors.
    template<class Dispatch>
    void trim(Dispatch &dispatch) {
        push(0x339d10u, gp_[ebx]);
        push(0x339d11u, gp_[ebp]);
        gp_[ebp] = load(0x339d12u, stack(0xcu));
        at(0x339d16u);
        gp_[ebx] = gp_[ecx];
        push(0x339d18u, gp_[esi]);
        gp_[esi] = load(0x339d19u, gp_[ebx] + 0x28u);
        at(0x339d1cu);
        flags_.minus(gp_[esi], gp_[ebp], 4);
        at(0x339d1eu);
        if (greater()) {
            gp_[eax] = load(0x339d20u, gp_[ebx] + 0x2cu);
            push(0x339d23u, gp_[edi]);
            do {
                at(0x339d24u);
                flags_.logic(gp_[eax], 4);
                at(0x339d26u);
                if (flags_.zf)
                    break;
                const auto live = load(0x339d28u, gp_[eax] + 0x2cu, 2);
                flags_.minus(live, 0, 2);
                gp_[edi] = load(0x339d2du, gp_[eax]);
                at(0x339d2fu);
                if (!greater()) {
                    gp_[ecx] = load(0x339d31u, gp_[ebx] + 8u);
                    push(0x339d34u, gp_[eax]);
                    at(0x339d35u);
                    gp_[esi] = flags_.increment(gp_[esi], 4, true);
                    push(0x339d36u, 0x339d3bu);
                    dispatch(state_, 0x3353a0u, 0x339d36u);
                }
                at(0x339d3bu);
                flags_.minus(gp_[esi], gp_[ebp], 4);
                at(0x339d3du);
                gp_[eax] = gp_[edi];
                at(0x339d3fu);
            } while (greater());
            pop(0x339d41u, edi);
        }
        pop(0x339d42u, esi);
        pop(0x339d43u, ebp);
        pop(0x339d44u, ebx);
        leave(0x339d45u, 4u);
    }
};

} // namespace halo2::native_replication_free_class_list_detail
