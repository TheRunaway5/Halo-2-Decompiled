#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_request_queue_tu15 {

// 1AAB20 creates a queued read request. 123270 owns the free list and
// 123380 publishes the ticket and wakes the worker. Dispatch supplies the
// queue ordering and synchronization owners with their original frames.
template<class State, class Dispatch>
class ReadRequestQueue {
public:
    ReadRequestQueue(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void submit() {
        const auto entry = gp()[esp];
        mark(0x1aab20u);
        const auto descriptor = gp()[esp] = flags().minus(gp()[esp], 0x28u, 4);
        mark(0x1aab23u);
        gp()[eax] = flags().logic(0, 4);
        store(0x1aab25u, descriptor, gp()[eax]);
        gp()[ecx] = read(0x1aab28u, entry + 4u);
        for (Word offset = 4; offset < 0x28u; offset += 4u)
            store(0x1aab28u + offset, descriptor + offset, gp()[eax]);
        gp()[eax] = read(0x1aab50u, entry + 8u);
        store(0x1aab54u, descriptor + 8u, gp()[eax]);
        gp()[eax] = read(0x1aab58u, submitted_count);
        push(0x1aab5du, gp()[esi]);
        store(0x1aab5eu, descriptor, gp()[ecx]);
        gp()[ecx] = read(0x1aab62u, entry + 12u);
        store(0x1aab66u, descriptor + 4u, gp()[edx]);
        gp()[edx] = read(0x1aab6au, entry + 24u);
        mark(0x1aab6eu);
        gp()[eax] = flags().increment(gp()[eax], 4, false);
        store(0x1aab6fu, submitted_count, gp()[eax]);
        push(0x1aab74u, gp()[edi]);
        store(0x1aab75u, descriptor + 12u, gp()[ecx]);
        store(0x1aab79u, descriptor + 16u, gp()[edx]);
        store(0x1aab7du, gp()[ebx], 0, 1);
        push(0x1aab80u, 0x1aab85u);
        acquire_record();

        gp()[edx] = read(0x1aab85u, entry + 16u);
        mark(0x1aab89u);
        gp()[edi] = gp()[eax] + 8u;
        mark(0x1aab8cu);
        gp()[ecx] = 10u;
        mark(0x1aab91u);
        gp()[esi] = descriptor;
        const Word stride = state_.other_flags & 0x400u ? 0xfffffffcu : 4u;
        do {
            mark(0x1aab95u);
            const auto value = physics_step_detail::r(state_.memory, gp()[esi], 4);
            physics_step_detail::w(state_.memory, state_.observe, 0x1aab95u, gp()[edi], 4, value);
            gp()[esi] += stride;
            gp()[edi] += stride;
        } while (--gp()[ecx]);

        gp()[ecx] = read(0x1aab97u, entry + 20u);
        store(0x1aab9bu, gp()[eax] + 0x38u, gp()[ebx]);
        store(0x1aab9eu, gp()[eax], gp()[ecx]);
        store(0x1aaba0u, gp()[eax] + 0x34u, 0x1aaa80u);
        store(0x1aaba7u, gp()[eax] + 0x30u, gp()[edx]);
        push(0x1aabaau, 0x1aabafu);
        publish_record();

        gp()[edi] = pop(0x1aabafu);
        gp()[esi] = pop(0x1aabb0u);
        mark(0x1aabb1u);
        gp()[esp] = flags().plus(gp()[esp], 0x28u, 4);
        pop(0x1aabb4u);
        gp()[esp] += 24u;
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word free_list_lock = 0x4ecc28u;
    static constexpr Word pending_list_lock = 0x4ecc2cu;
    static constexpr Word worker_signal = 0x4ecc30u;
    static constexpr Word ticket_sequence = 0x4ecc34u;
    static constexpr Word slots = 0x4ecc38u;
    static constexpr Word free_head = 0x4ef1b8u;
    static constexpr Word submitted_count = 0x4ef1c0u;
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
    Word pop(Word site) {
        mark(site);
        return state_.pop();
    }
    void call(Word site, Word owner, Word resume) {
        push(site, resume);
        dispatch_(state_, owner, site);
    }

public:
    // Common queue owners used by both the read and write producers. The
    // producer has already pushed the original caller's return word.
    void acquire_record() {
        push(0x123270u, gp()[esi]);
        mark(0x123271u);
        gp()[esi] = flags().logic(0, 4);
        for (;;) {
            gp()[eax] = read(0x123273u, free_list_lock);
            push(0x123278u, 0xffffffffu);
            push(0x12327au, gp()[eax]);
            call(0x12327bu, 0x2e0478u, 0x123280u);
            gp()[eax] = read(0x123280u, free_head);
            mark(0x123285u);
            flags().logic(gp()[eax], 4);
            mark(0x123287u);
            if (!flags().zf) {
                mark(0x123289u);
                gp()[esi] = gp()[eax];
                gp()[ecx] = read(0x12328bu, gp()[esi] + 0x3cu);
                store(0x12328eu, free_head, gp()[ecx]);
                store(0x123294u, gp()[esi] + 0x3cu, 0);
            }
            gp()[edx] = read(0x12329bu, free_list_lock);
            push(0x1232a1u, gp()[edx]);
            call(0x1232a2u, 0x2e0342u, 0x1232a7u);
            mark(0x1232a7u);
            flags().logic(gp()[esi], 4);
            mark(0x1232a9u);
            if (!flags().zf) break;
            call(0x1232abu, 0x2dbf74u, 0x1232b0u);
            mark(0x1232b0u);
        }
        mark(0x1232b2u);
        gp()[eax] = gp()[esi];
        gp()[esi] = pop(0x1232b4u);
        pop(0x1232b5u);
    }

    void publish_record() {
        push(0x123380u, gp()[ecx]);
        push(0x123381u, gp()[esi]);
        mark(0x123382u);
        gp()[esi] = gp()[eax];
        gp()[eax] = read(0x123384u, pending_list_lock);
        push(0x123389u, 0xffffffffu);
        push(0x12338bu, gp()[eax]);
        call(0x12338cu, 0x2e0478u, 0x123391u);
        push(0x123391u, gp()[esi]);
        call(0x123392u, 0x1232c0u, 0x123397u);

        mark(0x123397u);
        gp()[eax] = gp()[esi];
        mark(0x123399u);
        gp()[eax] = flags().minus(gp()[eax], slots, 4);
        mark(0x12339eu);
        gp()[eax] = flags().right(gp()[eax], 6u, 4, true);
        store(0x1233a1u, gp()[esi] + 4u, gp()[eax]);
        gp()[ecx] = read(0x1233a4u, ticket_sequence);
        mark(0x1233aau);
        gp()[ecx] = flags().shift(gp()[ecx], 8u, 4);
        mark(0x1233adu);
        gp()[ecx] = flags().logic(gp()[ecx] | gp()[eax], 4);
        store(0x1233afu, gp()[esi] + 4u, gp()[ecx]);
        gp()[ecx] = read(0x1233b2u, ticket_sequence);
        gp()[edx] = read(0x1233b8u, pending_list_lock);
        mark(0x1233beu);
        gp()[ecx] = flags().increment(gp()[ecx], 4, false);
        store(0x1233bfu, ticket_sequence, gp()[ecx]);
        gp()[esi] = read(0x1233c5u, gp()[esi] + 4u);
        push(0x1233c8u, gp()[edx]);
        call(0x1233c9u, 0x2e0342u, 0x1233ceu);
        gp()[ecx] = read(0x1233ceu, worker_signal);
        mark(0x1233d4u);
        gp()[eax] = gp()[esp] + 4u;
        push(0x1233d8u, gp()[eax]);
        push(0x1233d9u, 1);
        push(0x1233dbu, gp()[ecx]);
        store(0x1233dcu, gp()[esp] + 0x10u, 0);
        call(0x1233e4u, 0x2e02c4u, 0x1233e9u);

        mark(0x1233e9u);
        gp()[eax] = gp()[esi];
        gp()[esi] = pop(0x1233ebu);
        gp()[ecx] = pop(0x1233ecu);
        pop(0x1233edu);
    }
};

} // namespace halo2::native_campaign_cache_request_queue_tu15
