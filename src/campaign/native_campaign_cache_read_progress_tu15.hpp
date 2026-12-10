#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_read_progress_tu15 {

// 1AAA80 services one chunk of the queued read at node+8. Dispatch retains
// the original seek/read service frames and owns the file and destination.
template<class State, class Dispatch>
class ReadProgress {
public:
    ReadProgress(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        const auto entry = gp()[esp];
        const auto high_position = entry - 4u;
        const auto bytes_read = entry + 4u;
        push(0x1aaa80u, gp()[ecx]);
        push(0x1aaa81u, gp()[esi]);
        gp()[esi] = read(0x1aaa82u, entry + 4u);
        const auto request = gp()[esi];
        gp()[edx] = read(0x1aaa86u, request + progress);
        gp()[eax] = read(0x1aaa89u, request + total);
        gp()[ecx] = read(0x1aaa8cu, request + file);
        push(0x1aaa8eu, gp()[edi]);
        gp()[edi] = read(0x1aaa8fu, chunk_limit);
        mark(0x1aaa95u);
        gp()[eax] = flags().minus(gp()[eax], gp()[edx], 4);
        mark(0x1aaa97u);
        flags().minus(gp()[eax], gp()[edi], 4);
        push(0x1aaa99u, 0); // FILE_BEGIN
        mark(0x1aaa9bu);
        gp()[edx] = high_position;
        mark(0x1aaa9fu);
        if (flags().cf || flags().zf) gp()[edi] = gp()[eax];
        gp()[eax] = read(0x1aaaa2u, request + position);
        push(0x1aaaa5u, gp()[edx]);
        push(0x1aaaa6u, gp()[eax]);
        push(0x1aaaa7u, gp()[ecx]);
        store(0x1aaaa8u, bytes_read, 0);
        store(0x1aaab0u, high_position, 0);
        call(0x1aaab8u, 0x2dc378u, 0x1aaabdu);

        mark(0x1aaabdu);
        flags().minus(gp()[eax], 0xffffffffu, 4);
        mark(0x1aaac0u);
        if (!flags().zf) read_chunk(bytes_read);

        gp()[eax] = read(0x1aaaf8u, gp()[esi] + total);
        flags().minus(gp()[eax], read(0x1aaafbu, gp()[esi] + progress), 4);
        mark(0x1aaafeu);
        if (flags().zf) return finish(true);
        flags().minus(read(0x1aab00u, bytes_read), gp()[edi], 4);
        mark(0x1aab04u);
        finish(flags().cf);
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word file = 0x00u;
    static constexpr Word destination = 0x04u;
    static constexpr Word total = 0x08u;
    static constexpr Word position = 0x0cu;
    static constexpr Word count_output = 0x10u;
    static constexpr Word progress = 0x14u;
    static constexpr Word chunk_limit = 0x47b148u;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(Word site) { state_.instruction_literal(site); }
    Word read(Word site, Word address) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, 4);
    }
    void store(Word site, Word address, Word value) {
        mark(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }
    void push(Word site, Word value) {
        mark(site);
        state_.push(site, value);
    }
    Word pop(Word site) {
        mark(site);
        return state_.pop();
    }
    void call(Word site, Word owner, Word resume) {
        push(site, resume);
        dispatch_(state_, owner, site);
    }

    void read_chunk(Word bytes_read) {
        const auto request = gp()[esi];
        gp()[ecx] = read(0x1aaac2u, request + destination);
        gp()[edx] = read(0x1aaac5u, request + file);
        push(0x1aaac7u, 0); // synchronous ReadFile, no OVERLAPPED record
        mark(0x1aaac9u);
        gp()[eax] = bytes_read;
        push(0x1aaacdu, gp()[eax]);
        gp()[eax] = read(0x1aaaceu, request + progress);
        push(0x1aaad1u, gp()[edi]);
        mark(0x1aaad2u);
        gp()[ecx] = flags().plus(gp()[ecx], gp()[eax], 4);
        push(0x1aaad4u, gp()[ecx]);
        push(0x1aaad5u, gp()[edx]);
        call(0x1aaad6u, 0x2dc131u, 0x1aaadbu);

        gp()[eax] = read(0x1aaadbu, bytes_read);
        gp()[ecx] = read(0x1aaadfu, gp()[esi] + progress);
        gp()[edx] = read(0x1aaae2u, gp()[esi] + position);
        mark(0x1aaae5u);
        gp()[ecx] = flags().plus(gp()[ecx], gp()[eax], 4);
        mark(0x1aaae7u);
        gp()[edx] = flags().plus(gp()[edx], gp()[eax], 4);
        gp()[eax] = read(0x1aaae9u, gp()[esi] + count_output);
        mark(0x1aaaecu);
        flags().logic(gp()[eax], 4);
        store(0x1aaaeeu, gp()[esi] + progress, gp()[ecx]);
        store(0x1aaaf1u, gp()[esi] + position, gp()[edx]);
        mark(0x1aaaf4u);
        if (!flags().zf) store(0x1aaaf6u, gp()[eax], gp()[ecx]);
    }

    void finish(bool terminal) {
        gp()[edi] = pop(terminal ? 0x1aab0eu : 0x1aab06u);
        mark(terminal ? 0x1aab0fu : 0x1aab07u);
        gp()[eax] = terminal ? 1u : flags().logic(0, 4);
        gp()[esi] = pop(terminal ? 0x1aab14u : 0x1aab09u);
        gp()[ecx] = pop(terminal ? 0x1aab15u : 0x1aab0au);
        pop(terminal ? 0x1aab16u : 0x1aab0bu);
        gp()[esp] += 4u;
    }
};

// 1233F0 removes the worker's pending node in ESI. The node stays queued
// across its callback, and other requests may take priority before unlink.
template<class State, class Dispatch>
void unlink_pending_read(State &state, Dispatch &dispatch) {
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    constexpr Word pending_lock = 0x4ecc2cu;
    constexpr Word pending_head = 0x4ef1bcu;
    constexpr Word ticket = 4u;
    constexpr Word next = 0x3cu;
    auto &gp = state.gp;
    auto &flags = state.flags;
    const auto mark = [&](Word site) { state.instruction_literal(site); };
    const auto read = [&](Word site, Word address) {
        mark(site);
        return physics_step_detail::r(state.memory, address, 4);
    };
    const auto store = [&](Word site, Word address, Word value) {
        mark(site);
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
    };
    const auto push = [&](Word site, Word value) {
        mark(site);
        state.push(site, value);
    };

    gp[eax] = read(0x1233f0u, pending_lock);
    push(0x1233f5u, 0xffffffffu);
    push(0x1233f7u, gp[eax]);
    push(0x1233f8u, 0x1233fdu);
    dispatch(state, 0x2e0478u, 0x1233f8u);
    gp[eax] = read(0x1233fdu, pending_head);
    mark(0x123402u);
    flags.minus(gp[eax], gp[esi], 4);
    mark(0x123404u);
    if (flags.zf) {
        gp[ecx] = read(0x123406u, gp[esi] + next);
        store(0x123409u, pending_head, gp[ecx]);
        store(0x12340fu, gp[esi] + ticket, 0xffffffffu);
        gp[eax] = read(0x123416u, pending_lock);
        push(0x12341bu, gp[eax]);
        push(0x12341cu, 0x123421u);
        dispatch(state, 0x2e0342u, 0x12341cu);
        mark(0x123421u);
        state.pop();
        return;
    }

    flags.minus(read(0x123422u, gp[eax] + next), gp[esi], 4);
    mark(0x123425u);
    while (!flags.zf) {
        gp[eax] = read(0x123427u, gp[eax] + next);
        flags.minus(read(0x12342au, gp[eax] + next), gp[esi], 4);
        mark(0x12342du);
    }
    gp[edx] = read(0x12342fu, gp[esi] + next);
    store(0x123432u, gp[eax] + next, gp[edx]);
    store(0x123435u, gp[esi] + ticket, 0xffffffffu);
    gp[eax] = read(0x12343cu, pending_lock);
    push(0x123441u, gp[eax]);
    push(0x123442u, 0x123447u);
    dispatch(state, 0x2e0342u, 0x123442u);
    mark(0x123447u);
    state.pop();
}

// A pass through 123600. The thread owner supplies the outer lifetime and
// starts subsequent passes at 123602, keeping the original two saved words.
template<class State, class Dispatch>
class ReadWorkerPass {
public:
    ReadWorkerPass(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    std::uint32_t run(bool initial) {
        if (initial) {
            push(0x123600u, gp()[ecx]);
            push(0x123601u, gp()[esi]);
        }
        gp()[eax] = read(0x123602u, semaphore);
        push(0x123607u, 0xffffffffu);
        push(0x123609u, gp()[eax]);
        call(0x12360au, 0x2e0478u, 0x12360fu);
        gp()[ecx] = read(0x12360fu, pending_lock);
        push(0x123615u, 0xffffffffu);
        push(0x123617u, gp()[ecx]);
        call(0x123618u, 0x2e0478u, 0x12361du);
        gp()[edx] = read(0x12361du, pending_lock);
        gp()[esi] = read(0x123623u, pending_head);
        push(0x123629u, gp()[edx]);
        call(0x12362au, 0x2e0342u, 0x12362fu);
        mark(0x12362fu);
        gp()[eax] = gp()[esi] + 8u;
        push(0x123632u, gp()[eax]);
        store(0x123633u, 0x51db10u, gp()[esi]);
        const auto target = read(0x123639u, gp()[esi] + 0x34u);
        state_.push(0x123639u, 0x12363cu);
        if (target == 0x1aaa80u) ReadProgress(state_, dispatch_).run();
        else dispatch_(state_, target, 0x123639u);

        mark(0x12363cu);
        flags().logic(gp()[eax], 4);
        mark(0x12363eu);
        if (flags().zf) return reschedule();
        mark(0x123640u);
        flags().minus(gp()[eax], 1u, 4);
        mark(0x123643u);
        if (flags().zf) {
            gp()[eax] = read(0x123645u, gp()[esi] + 0x38u);
            mark(0x123648u);
            flags().logic(gp()[eax], 4);
            mark(0x12364au);
            if (!flags().zf) store(0x12364cu, gp()[eax], 1, 1);
        }
        push(0x12364fu, 0x123654u);
        unlink_pending_read(state_, dispatch_);
        gp()[ecx] = read(0x123654u, free_lock);
        push(0x12365au, 0xffffffffu);
        push(0x12365cu, gp()[ecx]);
        call(0x12365du, 0x2e0478u, 0x123662u);
        gp()[edx] = read(0x123662u, free_head);
        store(0x123668u, gp()[esi] + 0x3cu, gp()[edx]);
        gp()[eax] = read(0x12366bu, free_lock);
        push(0x123670u, gp()[eax]);
        store(0x123671u, free_head, gp()[esi]);
        call(0x123677u, 0x2e0342u, 0x12367cu);
        return 0x12367cu;
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word free_lock = 0x4ecc28u;
    static constexpr Word pending_lock = 0x4ecc2cu;
    static constexpr Word semaphore = 0x4ecc30u;
    static constexpr Word free_head = 0x4ef1b8u;
    static constexpr Word pending_head = 0x4ef1bcu;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(Word site) { state_.instruction_literal(site); }
    Word read(Word site, Word address) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, 4);
    }
    void store(Word site, Word address, Word value, unsigned width = 4) {
        mark(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }
    void push(Word site, Word value) {
        mark(site);
        state_.push(site, value);
    }
    void call(Word site, Word owner, Word resume) {
        push(site, resume);
        dispatch_(state_, owner, site);
    }

    Word reschedule() {
        gp()[edx] = read(0x12367eu, semaphore);
        mark(0x123684u);
        gp()[ecx] = gp()[esp] + 4u;
        push(0x123688u, gp()[ecx]);
        push(0x123689u, 1);
        push(0x12368bu, gp()[edx]);
        store(0x12368cu, gp()[esp] + 0x10u, 0);
        call(0x123694u, 0x2e02c4u, 0x123699u);
        return 0x123699u;
    }
};

} // namespace halo2::native_campaign_cache_read_progress_tu15
