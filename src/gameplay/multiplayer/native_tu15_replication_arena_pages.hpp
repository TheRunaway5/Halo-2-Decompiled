#pragma once

#include "gameplay/multiplayer/native_tu15_replication_lock_abi.hpp"
#include "gameplay/multiplayer/native_tu15_replication_store.hpp"
#include "halo2/native_tu15_replication_lookup_fields.hpp"

namespace halo2::native_replication_arena_pages_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class ArenaPages {
    State &state_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    static constexpr auto page_bytes = native_replication_lookup_fields::arena_page_bytes;
    static constexpr auto page_shift = native_replication_lookup_fields::arena_page_shift;
    static constexpr std::uint32_t base_offset = 4u;
    static constexpr std::uint32_t page_count_offset = 0xcu;
    static constexpr std::uint32_t bitmap_offset = 0x10u;
    static constexpr std::uint32_t committed_count_pointer_offset = 0xffcu;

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

    void bias_page_division(std::uint32_t sign, std::uint32_t mask, std::uint32_t add) {
        at(sign);
        gp_[edx] = 0u - (gp_[eax] >> 31);
        at(mask);
        gp_[edx] = flags_.logic(gp_[edx] & (page_bytes - 1u), 4);
        at(add);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edx], 4);
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }
    bool less() const { return flags_.sf != flags_.of; }

    bool save_alignment_exponent() {
        at(0x1ab6a8u);
        gp_[eax] = flags_.logic(0, 4);
        at(0x1ab6aau);
        flags_.minus(gp_[ecx], 0x3fffu, 4);
        at(0x1ab6b0u);
        if (greater()) {
            at(0x1ab6e2u);
            flags_.minus(gp_[ecx], 0x7fffu, 4);
            at(0x1ab6e8u);
            if (flags_.zf) {
                store(0x1ab700u, stack(0xcu), 3u);
            } else {
                at(0x1ab6eau);
                flags_.minus(gp_[ecx], 0xffffu, 4);
                at(0x1ab6f0u);
                if (!flags_.zf)
                    return false;
                store(0x1ab6f6u, stack(0xcu), 4u);
                at(0x1ab6feu);
            }
            return true;
        }
        at(0x1ab6b2u);
        if (flags_.zf) {
            store(0x1ab6d8u, stack(0xcu), 2u);
            at(0x1ab6e0u);
            return true;
        }
        at(0x1ab6b4u);
        flags_.minus(gp_[ecx], 0xfffu, 4);
        at(0x1ab6bau);
        if (flags_.zf) {
            store(0x1ab6d2u, stack(0xcu), gp_[eax]);
            at(0x1ab6d6u);
            return true;
        }
        at(0x1ab6bcu);
        flags_.minus(gp_[ecx], 0x1fffu, 4);
        at(0x1ab6c2u);
        if (!flags_.zf)
            return false;
        store(0x1ab6c8u, stack(0xcu), 1u);
        at(0x1ab6d0u);
        return true;
    }

    void enter_candidate_range() {
        gp_[eax] = load(0x1ab708u, stack(0x10u));
        gp_[ecx] = load(0x1ab70cu, stack(0xcu));
        at(0x1ab710u);
        gp_[eax] = flags_.plus(gp_[eax], page_bytes - 1u, 4);
        bias_page_division(0x1ab715u, 0x1ab716u, 0x1ab71cu);
        at(0x1ab71eu);
        gp_[ecx] = flags_.plus(gp_[ecx], page_shift, 4);
        push(0x1ab721u, gp_[ebp]);
        at(0x1ab722u);
        gp_[edx] = 1u;
        at(0x1ab727u);
        gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
        gp_[ecx] = load(0x1ab729u, gp_[ebx] + base_offset);
        push(0x1ab72cu, gp_[esi]);
        at(0x1ab72du);
        gp_[esi] = gp_[eax];
        at(0x1ab72fu);
        gp_[esi] = flags_.right(gp_[esi], page_shift, 4, true);
        at(0x1ab732u);
        gp_[edx] = flags_.increment(gp_[edx], 4, true);
        at(0x1ab733u);
        gp_[eax] = gp_[ecx] + gp_[edx];
        at(0x1ab736u);
        gp_[edx] = ~gp_[edx];
        at(0x1ab738u);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[edx], 4);
        at(0x1ab73au);
        gp_[eax] = flags_.minus(gp_[eax], gp_[ecx], 4);
        gp_[ecx] = load(0x1ab73cu, gp_[ebx] + page_count_offset);
        bias_page_division(0x1ab73fu, 0x1ab740u, 0x1ab746u);
        at(0x1ab748u);
        gp_[eax] = flags_.right(gp_[eax], page_shift, 4, true);
        push(0x1ab74bu, gp_[edi]);
        at(0x1ab74cu);
        gp_[edi] = gp_[eax] + gp_[esi];
        at(0x1ab74fu);
        flags_.minus(gp_[edi], gp_[ecx], 4);
        store(0x1ab751u, stack(0x1cu), gp_[esi]);
        store(0x1ab755u, stack(0x10u), gp_[eax]);
    }

    bool candidate_is_free() {
        at(0x1ab760u);
        flags_.minus(gp_[eax], gp_[edi], 4);
        at(0x1ab762u);
        state_.set(edx, 1u, 1, 0);
        at(0x1ab764u);
        gp_[ebp] = gp_[eax];
        at(0x1ab766u);
        gp_[esi] = gp_[eax];
        at(0x1ab768u);
        if (!less())
            return true;
        at(0x1ab76au);
        do {
            at(0x1ab770u);
            flags_.logic(gp_[edx], 1);
            at(0x1ab772u);
            if (flags_.zf)
                return false;
            at(0x1ab774u);
            gp_[ecx] = gp_[esi];
            at(0x1ab776u);
            gp_[ecx] = flags_.logic(gp_[ecx] & 0x1fu, 4);
            at(0x1ab779u);
            gp_[edx] = 1u;
            at(0x1ab77eu);
            gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
            at(0x1ab780u);
            gp_[ecx] = gp_[esi];
            at(0x1ab782u);
            gp_[ecx] = flags_.right(gp_[ecx], 5u, 4, true);
            const auto occupied = load(0x1ab785u, gp_[ebx] + gp_[ecx] * 4u + bitmap_offset);
            gp_[edx] = flags_.logic(gp_[edx] & occupied, 4);
            at(0x1ab789u);
            gp_[edx] = flags_.minus(0u, gp_[edx], 4);
            at(0x1ab78bu);
            state_.set(edx, flags_.borrow(gp_[edx], gp_[edx], 1), 1, 0);
            at(0x1ab78du);
            state_.set(edx, flags_.increment(gp_[edx], 1, false), 1, 0);
            at(0x1ab78fu);
            gp_[esi] = flags_.increment(gp_[esi], 4, false);
            at(0x1ab790u);
            gp_[ebp] = flags_.increment(gp_[ebp], 4, false);
            at(0x1ab791u);
            flags_.minus(gp_[esi], gp_[edi], 4);
            at(0x1ab793u);
        } while (less());
        at(0x1ab795u);
        flags_.logic(gp_[edx], 1);
        at(0x1ab797u);
        return !flags_.zf;
    }

    void advance_to_aligned_candidate() {
        gp_[ecx] = load(0x1ab799u, stack(0x18u));
        at(0x1ab79du);
        gp_[eax] = flags_.increment(gp_[eax], 4, false);
        at(0x1ab79eu);
        flags_.minus(gp_[eax], gp_[ebp], 4);
        at(0x1ab7a0u);
        if (!greater())
            gp_[eax] = gp_[ebp];
        at(0x1ab7a3u);
        gp_[edx] = 1u;
        at(0x1ab7a8u);
        gp_[edx] = flags_.shift(gp_[edx], gp_[ecx] & 0xffu, 4);
        gp_[ecx] = load(0x1ab7aau, stack(0x10u));
        at(0x1ab7aeu);
        gp_[eax] = flags_.minus(gp_[eax], gp_[ecx], 4);
        at(0x1ab7b0u);
        gp_[edx] = flags_.increment(gp_[edx], 4, true);
        at(0x1ab7b1u);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edx], 4);
        at(0x1ab7b3u);
        gp_[edx] = ~gp_[edx];
        at(0x1ab7b5u);
        gp_[eax] = flags_.logic(gp_[eax] & gp_[edx], 4);
        gp_[edx] = load(0x1ab7b7u, stack(0x1cu));
        at(0x1ab7bbu);
        gp_[eax] = flags_.plus(gp_[eax], gp_[ecx], 4);
        gp_[ecx] = load(0x1ab7bdu, gp_[ebx] + page_count_offset);
        at(0x1ab7c0u);
        gp_[edi] = gp_[eax] + gp_[edx];
        at(0x1ab7c3u);
        flags_.minus(gp_[edi], gp_[ecx], 4);
        at(0x1ab7c5u);
    }

    void reserve_candidate() {
        at(0x1ab7d5u);
        flags_.minus(gp_[eax], gp_[ecx], 4);
        at(0x1ab7d7u);
        gp_[edx] = gp_[eax];
        at(0x1ab7d9u);
        if (!less())
            return;
        at(0x1ab7dbu);
        do {
            at(0x1ab7e0u);
            gp_[ecx] = gp_[edx];
            at(0x1ab7e2u);
            gp_[ecx] = flags_.right(gp_[ecx], 5u, 4, true);
            at(0x1ab7e5u);
            gp_[edi] = gp_[ebx] + gp_[ecx] * 4u + bitmap_offset;
            at(0x1ab7e9u);
            gp_[ecx] = gp_[edx];
            at(0x1ab7ebu);
            gp_[ecx] = flags_.logic(gp_[ecx] & 0x1fu, 4);
            at(0x1ab7eeu);
            gp_[ebp] = 1u;
            at(0x1ab7f3u);
            gp_[ebp] = flags_.shift(gp_[ebp], gp_[ecx] & 0xffu, 4);
            const auto bitmap = load(0x1ab7f5u, gp_[edi]);
            auto updated_flags = flags_;
            const auto reserved = updated_flags.logic(bitmap | gp_[ebp], 4);
            native_replication_store_detail::store_and_commit(
                state_, 0x1ab7f5u, gp_[edi], 4, reserved, [&] { flags_ = updated_flags; });
            at(0x1ab7f7u);
            gp_[edx] = flags_.increment(gp_[edx], 4, false);
            at(0x1ab7f8u);
            gp_[ecx] = gp_[eax] + gp_[esi];
            at(0x1ab7fbu);
            flags_.minus(gp_[edx], gp_[ecx], 4);
            at(0x1ab7fdu);
        } while (less());
    }

public:
    explicit ArenaPages(State &state) : state_(state) {}

    template<bool Allocate, class Dispatch>
    void invoke_provider(Dispatch &dispatch, std::uint32_t site, std::uint32_t resume,
                         std::uint32_t table) {
        const auto method = load(site, table + (Allocate ? 8u : 0u));
        native_two_bone_solve::push_word(state_, site, resume);
        if constexpr (Allocate) {
            if (method == 0x1ab6a0u) {
                allocate_arena_span();
                return;
            }
        } else {
            if (method == 0x1ab610u) {
                release_arena_span();
                return;
            }
        }
        dispatch(state_, method, site);
    }

    // 1AB6A0 reserves an aligned free run and returns its backing address.
    void allocate_arena_span() {
        push(0x1ab6a0u, gp_[ecx]);
        push(0x1ab6a1u, gp_[ebx]);
        at(0x1ab6a2u);
        gp_[ebx] = gp_[ecx];
        gp_[ecx] = load(0x1ab6a4u, stack(0xcu));
        if (!save_alignment_exponent()) {
            pop(0x1ab820u, ebx);
            pop(0x1ab821u, ecx);
            leave(0x1ab822u, 12u);
            return;
        }
        enter_candidate_range();
        at(0x1ab759u);
        if (!greater()) {
            at(0x1ab75bu);
            do {
                if (candidate_is_free())
                    break;
                advance_to_aligned_candidate();
            } while (!greater());
            gp_[esi] = load(0x1ab7c7u, stack(0x1cu));
        }
        gp_[edx] = load(0x1ab7cbu, gp_[ebx] + page_count_offset);
        at(0x1ab7ceu);
        gp_[ecx] = gp_[eax] + gp_[esi];
        at(0x1ab7d1u);
        flags_.minus(gp_[ecx], gp_[edx], 4);
        at(0x1ab7d3u);
        if (greater()) {
            pop(0x1ab81bu, edi);
            pop(0x1ab81cu, esi);
            at(0x1ab81du);
            gp_[eax] = flags_.logic(0, 4);
            pop(0x1ab81fu, ebp);
            pop(0x1ab820u, ebx);
            pop(0x1ab821u, ecx);
            leave(0x1ab822u, 12u);
            return;
        }
        reserve_candidate();
        gp_[edx] = load(0x1ab7ffu, gp_[ebx] + base_offset);
        gp_[ebx] = load(0x1ab802u, gp_[ebx] + committed_count_pointer_offset);
        gp_[ecx] = load(0x1ab808u, gp_[ebx]);
        at(0x1ab80au);
        gp_[eax] = flags_.shift(gp_[eax], page_shift, 4);
        pop(0x1ab80du, edi);
        at(0x1ab80eu);
        gp_[eax] = flags_.plus(gp_[eax], gp_[edx], 4);
        at(0x1ab810u);
        gp_[ecx] = flags_.plus(gp_[ecx], gp_[esi], 4);
        pop(0x1ab812u, esi);
        pop(0x1ab813u, ebp);
        store(0x1ab814u, gp_[ebx], gp_[ecx]);
        pop(0x1ab816u, ebx);
        pop(0x1ab817u, ecx);
        leave(0x1ab818u, 12u);
    }

    // 1AB610 clears the bitmap for the released pages and adjusts the
    // provider's committed-page counter. Its receiver owns both fields.
    void release_arena_span() {
        push(0x1ab610u, gp_[ebx]);
        at(0x1ab611u);
        gp_[ebx] = gp_[ecx];
        gp_[ecx] = load(0x1ab613u, stack(8u));
        push(0x1ab617u, gp_[ebp]);
        const auto base = load(0x1ab618u, gp_[ebx] + base_offset);
        gp_[ecx] = flags_.minus(gp_[ecx], base, 4);
        at(0x1ab61bu);
        gp_[eax] = gp_[ecx];
        bias_page_division(0x1ab61du, 0x1ab61eu, 0x1ab624u);
        push(0x1ab626u, gp_[esi]);
        at(0x1ab627u);
        gp_[esi] = gp_[eax];
        gp_[eax] = load(0x1ab629u, stack(0x14u));
        at(0x1ab62du);
        gp_[eax] += gp_[ecx] + page_bytes - 1u;
        bias_page_division(0x1ab634u, 0x1ab635u, 0x1ab63bu);
        at(0x1ab63du);
        gp_[esi] = flags_.right(gp_[esi], page_shift, 4, true);
        at(0x1ab640u);
        gp_[eax] = flags_.right(gp_[eax], page_shift, 4, true);
        at(0x1ab643u);
        flags_.minus(gp_[esi], gp_[eax], 4);
        at(0x1ab645u);
        gp_[edx] = gp_[esi];
        at(0x1ab647u);
        if (flags_.sf != flags_.of) {
            push(0x1ab649u, gp_[edi]);
            at(0x1ab64au);
            do {
                at(0x1ab650u);
                gp_[ecx] = gp_[edx];
                at(0x1ab652u);
                gp_[ecx] = flags_.right(gp_[ecx], 5u, 4, true);
                at(0x1ab655u);
                gp_[edi] = gp_[ebx] + gp_[ecx] * 4u + bitmap_offset;
                at(0x1ab659u);
                gp_[ecx] = gp_[edx];
                at(0x1ab65bu);
                gp_[ecx] = flags_.logic(gp_[ecx] & 0x1fu, 4);
                at(0x1ab65eu);
                gp_[ebp] = 1u;
                at(0x1ab663u);
                gp_[ebp] = flags_.shift(gp_[ebp], gp_[ecx] & 0xffu, 4);
                gp_[ecx] = load(0x1ab665u, gp_[edi]);
                at(0x1ab667u);
                gp_[ebp] = ~gp_[ebp];
                at(0x1ab669u);
                gp_[ecx] = flags_.logic(gp_[ecx] & gp_[ebp], 4);
                at(0x1ab66bu);
                gp_[edx] = flags_.increment(gp_[edx], 4, false);
                at(0x1ab66cu);
                flags_.minus(gp_[edx], gp_[eax], 4);
                store(0x1ab66eu, gp_[edi], gp_[ecx]);
                at(0x1ab670u);
            } while (flags_.sf != flags_.of);
            pop(0x1ab672u, edi);
        }
        gp_[ebx] = load(0x1ab673u, gp_[ebx] + committed_count_pointer_offset);
        at(0x1ab679u);
        gp_[esi] = flags_.minus(gp_[esi], gp_[eax], 4);
        gp_[eax] = load(0x1ab67bu, gp_[ebx]);
        at(0x1ab67du);
        gp_[eax] = flags_.plus(gp_[eax], gp_[esi], 4);
        pop(0x1ab67fu, esi);
        pop(0x1ab680u, ebp);
        store(0x1ab681u, gp_[ebx], gp_[eax]);
        pop(0x1ab683u, ebx);
        leave(0x1ab684u, 12u);
    }

};

} // namespace halo2::native_replication_arena_pages_detail
