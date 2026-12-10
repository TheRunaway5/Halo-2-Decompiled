#pragma once

#include "gameplay/multiplayer/native_tu15_replication_arena_pages.hpp"
#include "gameplay/multiplayer/native_tu15_replication_lock_abi.hpp"
#include "halo2/native_tu15_replication_lookup_fields.hpp"
#include <bit>
#include <stdexcept>

namespace halo2::native_replication_descriptor_reclamation_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class DescriptorReclamation {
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

    void unwind(std::uint32_t first) {
        pop(first, edi);
        pop(first + 1u, esi);
        pop(first + 2u, ebp);
        pop(first + 3u, ebx);
        at(first + 4u);
        gp_[esp] = flags_.plus(gp_[esp], 0xcu, 4);
        leave(first + 7u, 4u);
    }

    bool admits_last_slot_reclamation_lock() const {
        return physics_step_detail::r(state_.memory, stack(0x1cu)) == 0x3392ceu;
    }

    template<class Dispatch>
    void lock_reclamation(Dispatch &dispatch) {
        at(0x3353d6u);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x3353d8u, 0x3353ddu);
        const auto owner = load(0x3353ddu, gp_[ebp] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x3353e0u);
        if (flags_.zf)
            return;
        at(0x3353e2u);
        gp_[ebp] = gp_[ebx] + 0x3cu;
        at(0x3353e5u);
        gp_[eax] = gp_[ebp] + 0xcu;
        store(0x3353e8u, stack(0x14u), gp_[eax]);
        gp_[ecx] = load(0x3353ecu, stack(0x14u));
        at(0x3353f0u);
        gp_[edx] = 1u;
        at(0x3353f5u);
        gp_[eax] = 0;
        if (!admits_last_slot_reclamation_lock()) {
            at(0x3353fau);
            throw std::runtime_error("Replication descriptor reclamation requires the original 3353FA lock acquisition");
        }
        native_replication_lock_detail::exchange_lock_word<true>(state_, 0x3353fau);
        at(0x3353feu);
        flags_.logic(gp_[eax], 4);
        at(0x335400u);
        if (flags_.zf)
            return;
        push(0x335402u, 0xffffffffu);
        at(0x335404u);
        gp_[ecx] = gp_[ebp];
        push(0x335406u, 0x33540bu);
        dispatch(state_, 0x335020u, 0x335406u);
    }

    template<class Dispatch>
    void unlock_reclamation(Dispatch &dispatch) {
        gp_[esi] = load(0x33544au, gp_[ebx] + 0x38u);
        state_.set(eax, load(0x33544du, gp_[esi] + 0x20u, 1), 1, 0);
        at(0x335450u);
        flags_.logic(gp_[eax], 1);
        at(0x335452u);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x335454u, 0x335459u);
        const auto owner = load(0x335459u, gp_[esi] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x33545cu);
        if (flags_.zf)
            return;
        at(0x33545eu);
        gp_[edx] = gp_[ebx] + 0x3cu;
        at(0x335461u);
        gp_[ecx] = gp_[edx] + 0xcu;
        store(0x335464u, stack(0x14u), gp_[ecx]);
        gp_[ecx] = load(0x335468u, stack(0x14u));
        at(0x33546cu);
        gp_[eax] = 0;
        if (!admits_last_slot_reclamation_lock()) {
            at(0x335471u);
            throw std::runtime_error("Replication descriptor reclamation requires the original 335471 lock release");
        }
        native_replication_lock_detail::exchange_lock_word<false>(state_, 0x335471u);
        gp_[eax] = load(0x335474u, gp_[edx] + 0x10u);
        at(0x335477u);
        flags_.logic(gp_[eax], 4);
        at(0x335479u);
        if (flags_.zf || flags_.sf != flags_.of)
            return;
        at(0x33547bu);
        gp_[ecx] = gp_[edx];
        push(0x33547du, 0x335482u);
        dispatch(state_, 0x3350d0u, 0x33547du);
    }

    // 338F60 cuts the node out before clearing its two links.
public:
    // 338F60 detaches a node from the supplied intrusive list.
    void unlink_node() {
        gp_[eax] = load(0x338f60u, gp_[ecx] + 4u);
        at(0x338f63u);
        flags_.logic(gp_[eax], 4);
        gp_[edx] = load(0x338f65u, stack(4u));
        at(0x338f69u);
        if (flags_.zf) {
            gp_[eax] = load(0x338f73u, gp_[ecx]);
            store(0x338f75u, gp_[edx], gp_[eax]);
        } else {
            push(0x338f6bu, gp_[edi]);
            gp_[edi] = load(0x338f6cu, gp_[ecx]);
            store(0x338f6eu, gp_[eax], gp_[edi]);
            pop(0x338f70u, edi);
            at(0x338f71u);
        }
        gp_[eax] = load(0x338f77u, gp_[ecx]);
        at(0x338f79u);
        flags_.logic(gp_[eax], 4);
        at(0x338f7bu);
        if (flags_.zf) {
            gp_[eax] = load(0x338f93u, gp_[ecx] + 4u);
            store(0x338f96u, gp_[edx] + 4u, gp_[eax]);
            store(0x338f99u, gp_[ecx] + 4u, 0);
            store(0x338fa0u, gp_[ecx], 0);
            leave(0x338fa6u, 4u);
        } else {
            gp_[edx] = load(0x338f7du, gp_[ecx] + 4u);
            store(0x338f80u, gp_[eax] + 4u, gp_[edx]);
            store(0x338f83u, gp_[ecx] + 4u, 0);
            store(0x338f8au, gp_[ecx], 0);
            leave(0x338f90u, 4u);
        }
    }

    // 338FB0 appends a node to its original intrusive list.
    void append_node() {
        gp_[eax] = load(0x338fb0u, stack(4u));
        gp_[edx] = load(0x338fb4u, gp_[eax] + 4u);
        at(0x338fb7u);
        flags_.logic(gp_[edx], 4);
        store(0x338fb9u, gp_[ecx] + 4u, gp_[edx]);
        at(0x338fbcu);
        if (flags_.zf) {
            store(0x338fbeu, gp_[eax], gp_[ecx]);
            store(0x338fc0u, gp_[eax] + 4u, gp_[ecx]);
            store(0x338fc3u, gp_[ecx], gp_[edx]);
            leave(0x338fc5u, 4u);
        } else {
            gp_[edx] = load(0x338fc8u, gp_[eax] + 4u);
            store(0x338fcbu, gp_[edx], gp_[ecx]);
            store(0x338fcdu, gp_[eax] + 4u, gp_[ecx]);
            store(0x338fd0u, gp_[ecx], 0);
            leave(0x338fd6u, 4u);
        }
    }

private:
    template<class Dispatch>
    void acquire_hash_policy(Dispatch &dispatch) {
        gp_[edi] = load(0x3370deu, gp_[esi] + 0x3cu);
        state_.set(eax, load(0x3370e1u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x3370e4u);
        flags_.logic(gp_[eax], 1);
        store(0x3370e6u, stack(0x10u), gp_[ebp]);
        at(0x3370eau);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x3370ecu, 0x3370f1u);
        const auto owner = load(0x3370f1u, gp_[edi] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x3370f4u);
        if (flags_.zf)
            return;
        at(0x3370f6u);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x3370f9u);
        gp_[edi] = gp_[edx] + 0xcu;
        store(0x3370fcu, stack(0x18u), gp_[edi]);
        gp_[ecx] = load(0x337100u, stack(0x18u));
        at(0x337104u);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x337109u);
        at(0x33710du);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        at(0x33710eu);
        gp_[eax] = gp_[edx] + 8u;
        store(0x337111u, stack(0x18u), gp_[eax]);
        gp_[ecx] = load(0x337115u, stack(0x18u));
        at(0x337119u);
        gp_[eax] = 1u;
        native_replication_lock_detail::exchange_add(state_, 0x33711eu);
        at(0x337122u);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        const auto readers = load(0x337123u, gp_[edi]);
        flags_.minus(readers, 1u, 4);
        at(0x337126u);
        if (flags_.zf)
            return;
        push(0x337128u, 0xffffffffu);
        at(0x33712au);
        gp_[ecx] = gp_[edx];
        push(0x33712cu, 0x337131u);
        dispatch(state_, 0x33a240u, 0x33712cu);
    }

    void detach_hash_node() {
        gp_[ecx] = load(0x337131u, gp_[esi] + 0xcu);
        state_.set(eax, load(0x337134u, gp_[esi] + 0x10u, 1), 1, 0);
        at(0x337137u);
        gp_[edx] = gp_[ebp];
        at(0x337139u);
        gp_[edx] = flags_.product(gp_[edx], native_replication_lookup_fields::hash_multiplier);
        at(0x33713fu);
        gp_[edx] = flags_.right(gp_[edx], gp_[ecx] & 0xffu, 4, false);
        const auto mask = load(0x337141u, gp_[esi] + 8u);
        gp_[edx] = flags_.logic(gp_[edx] & mask, 4);
        at(0x337144u);
        flags_.logic(gp_[eax], 1);
        gp_[eax] = load(0x337146u, gp_[esi] + 0x30u);
        at(0x337149u);
        gp_[ecx] = gp_[eax] + gp_[edx] * 8u;
        push(0x33714cu, gp_[ecx]);
        at(0x33714du);
        gp_[ecx] = gp_[ebx] + native_replication_lookup_fields::descriptor_link_offset(false);
        at(0x337150u);
        if (!flags_.zf) {
            at(0x337152u);
            gp_[ecx] = gp_[ebx] + native_replication_lookup_fields::descriptor_link_offset(true);
        }
        push(0x337155u, 0x33715au);
        unlink_node();
    }

    void clear_cached_descriptors() {
        gp_[edx] = load(0x33715au, gp_[esi] + 0x20u);
        const auto threshold = load(0x33715du, gp_[esi] + 0x2cu);
        flags_.minus(gp_[edx], threshold, 4);
        at(0x337160u);
        if (flags_.sf != flags_.of)
            return;
        gp_[ebx] = load(0x337162u, gp_[ebx] + 0x34u);
        gp_[edi] = load(0x337165u, gp_[ebx] + 0x1cu);
        gp_[eax] = load(0x337168u, gp_[esi] + 0x1cu);
        at(0x33716bu);
        flags_.minus(gp_[edi], gp_[eax], 4);
        at(0x33716du);
        if (flags_.zf || flags_.sf != flags_.of) {
            at(0x33716fu);
            gp_[edi] = gp_[eax] + 1u;
        }
        gp_[eax] = load(0x337172u, gp_[ebx] + 0x24u);
        at(0x337175u);
        gp_[edx] = flags_.logic(0, 4);
        at(0x337177u);
        flags_.logic(gp_[eax], 4);
        at(0x337179u);
        if (flags_.zf || flags_.sf != flags_.of)
            return;
        at(0x33717bu);
        for (;;) {
            gp_[ecx] = load(0x337181u, gp_[esi] + 0x1cu);
            at(0x337184u);
            gp_[eax] = gp_[edx] + gp_[ebp];
            at(0x337187u);
            gp_[ecx] = ~gp_[ecx];
            at(0x337189u);
            gp_[eax] = flags_.logic(gp_[eax] & gp_[ecx], 4);
            gp_[ecx] = load(0x33718bu, gp_[esi] + 0x28u);
            at(0x33718eu);
            gp_[ebp] = gp_[eax];
            at(0x337190u);
            gp_[ebp] = flags_.product(gp_[ebp], native_replication_lookup_fields::hash_multiplier);
            at(0x337196u);
            gp_[ebp] = flags_.right(gp_[ebp], gp_[ecx] & 0xffu, 4, false);
            const auto mask = load(0x337198u, gp_[esi] + 0x24u);
            gp_[ebp] = flags_.logic(gp_[ebp] & mask, 4);
            gp_[ecx] = load(0x33719bu, gp_[esi] + 0x34u);
            at(0x33719eu);
            gp_[ecx] += gp_[ebp] * 8u;
            const auto cached = load(0x3371a1u, gp_[ecx]);
            flags_.minus(gp_[eax], cached, 4);
            at(0x3371a3u);
            if (flags_.zf) {
                store(0x3371a5u, gp_[ecx], 0xffffffffu);
                store(0x3371abu, gp_[ecx] + 4u, 0xffffffffu);
            }
            gp_[eax] = load(0x3371b2u, gp_[ebx] + 0x24u);
            at(0x3371b5u);
            gp_[edx] = flags_.plus(gp_[edx], gp_[edi], 4);
            at(0x3371b7u);
            flags_.minus(gp_[edx], gp_[eax], 4);
            at(0x3371b9u);
            if (flags_.sf == flags_.of)
                return;
            gp_[ebp] = load(0x33717du, stack(0x10u));
        }
    }

    template<class Dispatch>
    void release_hash_policy(Dispatch &dispatch) {
        gp_[ecx] = load(0x3371bbu, gp_[esi] + 0x78u);
        gp_[edi] = load(0x3371beu, gp_[esi] + 0x3cu);
        at(0x3371c1u);
        gp_[ecx] = flags_.increment(gp_[ecx], 4, true);
        store(0x3371c2u, gp_[esi] + 0x78u, gp_[ecx]);
        state_.set(eax, load(0x3371c5u, gp_[edi] + 0x20u, 1), 1, 0);
        at(0x3371c8u);
        flags_.logic(gp_[eax], 1);
        at(0x3371cau);
        if (flags_.zf)
            return;
        native_replication_lock_detail::read_thread_id(state_, 0x3371ccu, 0x3371d1u);
        const auto owner = load(0x3371d1u, gp_[edi] + 4u);
        flags_.minus(gp_[eax], owner, 4);
        at(0x3371d4u);
        if (flags_.zf)
            return;
        at(0x3371d6u);
        gp_[edx] = gp_[esi] + 0x44u;
        at(0x3371d9u);
        gp_[eax] = gp_[edx] + 8u;
        store(0x3371dcu, stack(0x18u), gp_[eax]);
        gp_[ecx] = load(0x3371e0u, stack(0x18u));
        at(0x3371e4u);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, 0x3371e9u);
        at(0x3371edu);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        at(0x3371eeu);
        gp_[ecx] = gp_[edx] + 0xcu;
        store(0x3371f1u, stack(0x18u), gp_[ecx]);
        gp_[ecx] = load(0x3371f5u, stack(0x18u));
        at(0x3371f9u);
        gp_[eax] = 0xffffffffu;
        native_replication_lock_detail::exchange_add(state_, 0x3371feu);
        at(0x337202u);
        gp_[eax] = flags_.increment(gp_[eax], 4, true);
        gp_[eax] = load(0x337203u, gp_[edx] + 0x1cu);
        at(0x337206u);
        flags_.logic(gp_[eax], 4);
        at(0x337208u);
        if (flags_.zf || flags_.sf != flags_.of) {
            gp_[eax] = load(0x33720au, gp_[edx] + 0x14u);
            at(0x33720du);
            flags_.logic(gp_[eax], 4);
            at(0x33720fu);
            if (flags_.zf || flags_.sf != flags_.of)
                return;
        }
        at(0x337211u);
        gp_[ecx] = gp_[edx];
        push(0x337213u, 0x337218u);
        dispatch(state_, 0x33a0b0u, 0x337213u);
    }

public:
    // 339AD0 removes a descriptor from the class's available list.
    template<class Dispatch>
    void detach_from_class(Dispatch &dispatch) {
        push(0x339ad0u, gp_[esi]);
        at(0x339ad1u);
        gp_[esi] = gp_[ecx];
        const auto count = load(0x339ad3u, gp_[esi] + 0x28u);
        const auto after = flags_.increment(count, 4, true);
        physics_step_detail::w(state_.memory, state_.observe, 0x339ad3u, gp_[esi] + 0x28u, 4, after);
        at(0x339ad6u);
        if (flags_.sf) {
            push(0x339b08u, 1u);
            push(0x339b0au, 0x420db0u);
            push(0x339b0fu, 0x339b14u);
            dispatch(state_, 0x334f40u, 0x339b0fu);
            at(0x339b14u);
            gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
            pop(0x339b17u, esi);
            leave(0x339b18u, 4u);
            return;
        }
        gp_[ecx] = load(0x339ad8u, stack(8u));
        at(0x339adcu);
        gp_[eax] = gp_[esi] + 0x2cu;
        push(0x339adfu, gp_[eax]);
        push(0x339ae0u, 0x339ae5u);
        unlink_node();
        gp_[eax] = load(0x339ae5u, gp_[esi] + 0x30u);
        at(0x339ae8u);
        flags_.logic(gp_[eax], 4);
        at(0x339aeau);
        if (flags_.zf) {
            store(0x339afdu, gp_[esi] + 0x34u, 0xffffffffu);
            pop(0x339b04u, esi);
            leave(0x339b05u, 4u);
        } else {
            gp_[ecx] = load(0x339aecu, gp_[eax] + 0x20u);
            gp_[edx] = load(0x339aefu, gp_[esi] + 0x24u);
            at(0x339af2u);
            gp_[eax] = gp_[ecx] + gp_[edx] - 1u;
            store(0x339af6u, gp_[esi] + 0x34u, gp_[eax]);
            pop(0x339af9u, esi);
            leave(0x339afau, 4u);
        }
    }

private:
    template<class Dispatch>
    void detach_from_hash_tables(Dispatch &dispatch) {
        push(0x339840u, gp_[esi]);
        at(0x339841u);
        gp_[esi] = gp_[ecx];
        gp_[ecx] = load(0x339843u, gp_[esi] + 0x14u);
        at(0x339846u);
        flags_.logic(gp_[ecx], 4);
        push(0x339848u, gp_[edi]);
        gp_[edi] = load(0x339849u, stack(0xcu));
        at(0x33984du);
        if (!flags_.zf) {
            push(0x33984fu, gp_[edi]);
            push(0x339850u, 0x339855u);
            remove_hash_descriptor(dispatch);
        }
        gp_[ecx] = load(0x339855u, gp_[esi] + 0x10u);
        at(0x339858u);
        flags_.logic(gp_[ecx], 4);
        at(0x33985au);
        if (!flags_.zf) {
            push(0x33985cu, gp_[edi]);
            push(0x33985du, 0x339862u);
            remove_hash_descriptor(dispatch);
        }
        pop(0x339862u, edi);
        pop(0x339863u, esi);
        leave(0x339864u, 4u);
    }

    void clear_links() {
        store(0x339080u, gp_[ecx] + 4u, 0);
        store(0x339087u, gp_[ecx], 0);
        leave(0x33908du, 0);
    }

    void enter_recycle_frame(std::uint32_t entry, std::uint32_t handler) {
        push(entry, 0xffffffffu);
        push(entry + 2u, handler);
        gp_[eax] = load(entry + 7u, state_.fs_base);
        push(entry + 0xdu, gp_[eax]);
        store(entry + 0xeu, state_.fs_base, gp_[esp]);
        push(entry + 0x15u, gp_[ecx]);
        push(entry + 0x16u, gp_[esi]);
        at(entry + 0x17u);
        gp_[esi] = gp_[ecx];
    }

    void leave_recycle_frame(std::uint32_t first) {
        gp_[ecx] = load(first, stack(8u));
        pop(first + 4u, esi);
        store(first + 5u, state_.fs_base, gp_[ecx]);
        at(first + 0xcu);
        gp_[esp] = flags_.plus(gp_[esp], 0x10u, 4);
        leave(first + 0xfu, 0);
    }

    void reset_descriptor_lists() {
        enter_recycle_frame(0x339150u, 0x380270u);
        store(0x339169u, stack(4u), gp_[esi]);
        at(0x33916du);
        gp_[ecx] = gp_[esi] + 0x10u;
        store(0x339170u, stack(0x10u), 0);
        push(0x339178u, 0x33917du);
        clear_links();
        at(0x33917du);
        gp_[ecx] = gp_[esi] + 8u;
        store(0x339180u, stack(0x10u), 1u);
        push(0x339188u, 0x33918du);
        clear_links();
        at(0x33918du);
        gp_[ecx] = gp_[esi];
        store(0x33918fu, stack(0x10u), 0xffffffffu);
        push(0x339197u, 0x33919cu);
        clear_links();
        leave_recycle_frame(0x33919cu);
    }

public:
    // 3397C0 clears the descriptor's linked fields before list reuse.
    void recycle_descriptor() {
        enter_recycle_frame(0x3397c0u, 0x380288u);
        gp_[eax] = load(0x3397d9u, gp_[esi] + 0x28u);
        at(0x3397dcu);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        store(0x3397ddu, stack(4u), gp_[esi]);
        store(0x3397e1u, gp_[esi] + 0x28u, gp_[eax]);
        at(0x3397e4u);
        gp_[ecx] = gp_[esi] + 0x18u;
        store(0x3397e7u, stack(0x10u), 0);
        push(0x3397efu, 0x3397f4u);
        clear_links();
        at(0x3397f4u);
        gp_[ecx] = gp_[esi];
        store(0x3397f6u, stack(0x10u), 0xffffffffu);
        push(0x3397feu, 0x339803u);
        reset_descriptor_lists();
        leave_recycle_frame(0x339803u);
    }

private:
    template<class Dispatch>
    void free_backing(Dispatch &dispatch) {
        gp_[eax] = load(0x335482u, stack(0x18u));
        at(0x335486u);
        flags_.minus(gp_[eax], 0xffffffffu, 4);
        at(0x335489u);
        if (!flags_.zf) {
            gp_[ebx] = load(0x3354b9u, gp_[ebx] + 0x30u);
            gp_[edx] = load(0x3354bcu, gp_[ebx]);
            push(0x3354beu, 1u);
            push(0x3354c0u, gp_[eax]);
            gp_[eax] = load(0x3354c1u, stack(0x18u));
            push(0x3354c5u, gp_[eax]);
            at(0x3354c6u);
            gp_[ecx] = gp_[ebx];
            const auto method = load(0x3354c8u, gp_[edx]);
            native_two_bone_solve::push_word(state_, 0x3354c8u, 0x3354cau);
            if (method == 0x1ab610u)
                native_replication_arena_pages_detail::ArenaPages{state_}.release_arena_span();
            else
                dispatch(state_, method, 0x3354c8u);
        } else {
            gp_[edx] = load(0x33548bu, stack(0x20u));
            gp_[eax] = load(0x33548fu, stack(0x10u));
            gp_[ecx] = load(0x335493u, gp_[edx] + 0xcu);
            push(0x335496u, gp_[eax]);
            push(0x335497u, 0x33549cu);
            dispatch(state_, 0x338b80u, 0x335497u);
            at(0x33549cu);
            flags_.logic(gp_[eax], 1);
            at(0x33549eu);
            if (flags_.zf) {
                push(0x3354a0u, 1u);
                push(0x3354a2u, 0x42094cu);
                push(0x3354a7u, 0x3354acu);
                dispatch(state_, 0x334f40u, 0x3354a7u);
                at(0x3354acu);
                gp_[esp] = flags_.plus(gp_[esp], 8u, 4);
                unwind(0x3354afu);
                return;
            }
        }
        unwind(0x3354cau);
    }

public:
    explicit DescriptorReclamation(State &state) : state_(state) {}

    // 3370D0 removes a descriptor from its hash bucket and invalidates
    // matching address-cache entries before releasing the pool policy.
    template<class Dispatch>
    void remove_hash_descriptor(Dispatch &dispatch) {
        push(0x3370d0u, gp_[ecx]);
        push(0x3370d1u, gp_[ebx]);
        gp_[ebx] = load(0x3370d2u, stack(0xcu));
        push(0x3370d6u, gp_[ebp]);
        gp_[ebp] = load(0x3370d7u, gp_[ebx] + 0x20u);
        push(0x3370dau, gp_[esi]);
        at(0x3370dbu);
        gp_[esi] = gp_[ecx];
        push(0x3370ddu, gp_[edi]);
        acquire_hash_policy(dispatch);
        detach_hash_node();
        clear_cached_descriptors();
        release_hash_policy(dispatch);
        pop(0x337218u, edi);
        pop(0x337219u, esi);
        pop(0x33721au, ebp);
        pop(0x33721bu, ebx);
        pop(0x33721cu, ecx);
        leave(0x33721du, 4u);
    }

    // 3353A0 unlinks and recycles a descriptor before releasing its
    // backing storage through the original class or arena provider.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        at(0x3353a0u);
        gp_[esp] = flags_.minus(gp_[esp], 0xcu, 4);
        push(0x3353a3u, gp_[ebx]);
        push(0x3353a4u, gp_[ebp]);
        push(0x3353a5u, gp_[esi]);
        push(0x3353a6u, gp_[edi]);
        gp_[edi] = load(0x3353a7u, stack(0x20u));
        gp_[eax] = load(0x3353abu, gp_[edi] + 0x34u);
        const auto index = std::uint16_t(load(0x3353aeu, gp_[eax] + 0x56u, 2));
        gp_[esi] = std::uint32_t(std::bit_cast<std::int16_t>(index));
        gp_[edx] = load(0x3353b2u, gp_[edi] + 0x24u);
        at(0x3353b5u);
        gp_[ebx] = gp_[ecx];
        gp_[ecx] = load(0x3353b7u, gp_[edi] + 0x20u);
        gp_[ebp] = load(0x3353bau, gp_[ebx] + 0x38u);
        store(0x3353bdu, stack(0x10u), gp_[ecx]);
        gp_[ecx] = load(0x3353c1u, gp_[ebx] + 0x28u);
        at(0x3353c4u);
        gp_[esi] = flags_.shift(gp_[esi], native_replication_lookup_fields::descriptor_directory_shift, 4);
        store(0x3353c7u, stack(0x20u), gp_[eax]);
        state_.set(eax, load(0x3353cbu, gp_[ebp] + 0x20u, 1), 1, 0);
        at(0x3353ceu);
        gp_[esi] = flags_.plus(gp_[esi], gp_[ecx], 4);
        at(0x3353d0u);
        flags_.logic(gp_[eax], 1);
        store(0x3353d2u, stack(0x18u), gp_[edx]);
        lock_reclamation(dispatch);

        gp_[ecx] = load(0x33540bu, stack(0x20u));
        push(0x33540fu, gp_[edi]);
        push(0x335410u, 0x335415u);
        detach_from_class(dispatch);
        gp_[ebp] = load(0x335415u, stack(0x20u));
        push(0x335419u, gp_[edi]);
        at(0x33541au);
        gp_[ecx] = gp_[ebp];
        push(0x33541cu, 0x335421u);
        detach_from_hash_tables(dispatch);
        const auto backing = load(0x335421u, gp_[ebp] + 0xcu);
        flags_.minus(backing, 0xffffffffu, 4);
        at(0x335425u);
        gp_[eax] = gp_[esi] + native_replication_lookup_fields::descriptor_directory_list_offset(true);
        at(0x335428u);
        if (!flags_.zf) {
            at(0x33542au);
            gp_[eax] = gp_[esi] + native_replication_lookup_fields::descriptor_directory_list_offset(false);
        }
        at(0x33542du);
        gp_[ebp] = gp_[edi] + 8u;
        push(0x335430u, gp_[eax]);
        at(0x335431u);
        gp_[ecx] = gp_[ebp];
        push(0x335433u, 0x335438u);
        unlink_node();
        at(0x335438u);
        gp_[ecx] = gp_[edi];
        push(0x33543au, 0x33543fu);
        recycle_descriptor();
        at(0x33543fu);
        gp_[esi] = flags_.plus(gp_[esi], 0xcu, 4);
        push(0x335442u, gp_[esi]);
        at(0x335443u);
        gp_[ecx] = gp_[ebp];
        push(0x335445u, 0x33544au);
        append_node();
        unlock_reclamation(dispatch);
        free_backing(dispatch);
    }
};

} // namespace halo2::native_replication_descriptor_reclamation_detail
