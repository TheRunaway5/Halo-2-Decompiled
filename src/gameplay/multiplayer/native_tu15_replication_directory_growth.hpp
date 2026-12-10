#pragma once

#include "gameplay/multiplayer/native_tu15_replication_arena_pages.hpp"

namespace halo2::native_replication_directory_growth_detail {

using namespace native_object_tick_detail::boundary;

template<class State>
class DirectoryGrowth {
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

    void copy_directory_units(std::uint32_t site, unsigned width) {
        at(site);
        const auto step = (state_.other_flags & 0x400u) ? 0u - width : width;
        while (gp_[ecx]) {
            const auto entry = physics_step_detail::r(state_.memory, gp_[esi], width);
            native_replication_store_detail::store_and_commit(state_, site, gp_[edi], width, entry, [&] {
                gp_[esi] += step;
                gp_[edi] += step;
                --gp_[ecx];
            });
            at(site);
        }
    }

    bool greater() const { return !flags_.zf && flags_.sf == flags_.of; }

    template<class Dispatch>
    void publish_directory(Dispatch &dispatch) {
        gp_[edx] = load(0x335543u, gp_[ebx] + 0x18u);
        at(0x335546u);
        flags_.logic(gp_[edx], 4);
        gp_[edx] = load(0x335548u, gp_[ebx] + 0xcu);
        store(0x33554bu, stack(0xfu), unsigned(greater()), 1);
        at(0x335550u);
        gp_[ecx] = gp_[esi];
        at(0x335552u);
        gp_[ecx] = flags_.right(gp_[ecx], 2u, 4, false);
        store(0x335555u, gp_[ebx] + 0xcu, gp_[ecx]);
        at(0x335558u);
        gp_[edx] = flags_.shift(gp_[edx], 2u, 4);
        at(0x33555bu);
        gp_[ecx] = gp_[edx];
        at(0x33555du);
        gp_[eax] = gp_[ecx];
        at(0x33555fu);
        gp_[ecx] = flags_.right(gp_[ecx], 2u, 4, false);
        push(0x335562u, gp_[ebp]);
        gp_[ebp] = load(0x335563u, gp_[ebx] + 0x2cu);
        store(0x335566u, gp_[ebx] + 0x18u, gp_[esi]);
        store(0x335569u, gp_[ebx] + 0x2cu, gp_[edi]);
        at(0x33556cu);
        gp_[esi] = gp_[ebp];
        copy_directory_units(0x33556eu, 4u);
        at(0x335570u);
        gp_[ecx] = gp_[eax];
        state_.set(eax, load(0x335572u, stack(0x13u), 1), 1, 0);
        at(0x335576u);
        gp_[ecx] = flags_.logic(gp_[ecx] & 3u, 4);
        at(0x335579u);
        flags_.logic(gp_[eax], 1);
        copy_directory_units(0x33557bu, 1u);
        at(0x33557du);
        if (!flags_.zf) {
            gp_[ebx] = load(0x33557fu, gp_[ebx] + 0x30u);
            gp_[eax] = load(0x335582u, gp_[ebx]);
            push(0x335584u, 0);
            push(0x335586u, gp_[edx]);
            push(0x335587u, gp_[ebp]);
            at(0x335588u);
            gp_[ecx] = gp_[ebx];
            native_replication_arena_pages_detail::ArenaPages{state_}.template invoke_provider<false>(
                dispatch, 0x33558au, 0x33558cu, gp_[eax]);
        }
        pop(0x33558cu, ebp);
    }

public:
    explicit DirectoryGrowth(State &state) : state_(state) {}

    // 335510 expands a full directory and releases only its owned old span.
    template<class Dispatch>
    void run(Dispatch &&dispatch) {
        push(0x335510u, gp_[ecx]);
        push(0x335511u, gp_[ebx]);
        at(0x335512u);
        gp_[ebx] = gp_[ecx];
        gp_[eax] = load(0x335514u, gp_[ebx] + 0x18u);
        at(0x335517u);
        flags_.logic(gp_[eax], 4);
        push(0x335519u, gp_[esi]);
        at(0x33551au);
        if (!greater())
            gp_[eax] = load(0x33551cu, gp_[ebx] + 0x10u);
        gp_[ecx] = load(0x33551fu, gp_[ebx] + 0xcu);
        at(0x335522u);
        gp_[esi] = gp_[eax] * 2u;
        gp_[eax] = load(0x335525u, gp_[ebx] + 0x1cu);
        at(0x335528u);
        flags_.minus(gp_[eax], gp_[ecx], 4);
        at(0x33552au);
        if (flags_.sf == flags_.of) {
            gp_[eax] = load(0x33552cu, gp_[ebx] + 0x10u);
            gp_[ecx] = load(0x33552fu, gp_[ebx] + 0x30u);
            gp_[edx] = load(0x335532u, gp_[ecx]);
            push(0x335534u, gp_[edi]);
            push(0x335535u, 0);
            push(0x335537u, gp_[esi]);
            at(0x335538u);
            gp_[eax] = flags_.increment(gp_[eax], 4, true);
            push(0x335539u, gp_[eax]);
            native_replication_arena_pages_detail::ArenaPages{state_}.template invoke_provider<true>(
                dispatch, 0x33553au, 0x33553du, gp_[edx]);
            at(0x33553du);
            gp_[edi] = gp_[eax];
            at(0x33553fu);
            flags_.logic(gp_[edi], 4);
            at(0x335541u);
            if (!flags_.zf)
                publish_directory(dispatch);
            pop(0x33558du, edi);
        }
        pop(0x33558eu, esi);
        pop(0x33558fu, ebx);
        pop(0x335590u, ecx);
        at(0x335591u);
        (void)state_.pop();
    }
};

} // namespace halo2::native_replication_directory_growth_detail
