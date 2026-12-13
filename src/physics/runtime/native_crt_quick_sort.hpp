#pragma once

#include "campaign/native_tu15_crt_qsort.hpp"
#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_crt_divide.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_quick_sort {

// The generic CRT quicksort retains an explicit stack of pending ranges.
// Range endpoints, byte exchanges and comparator frames remain observable.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route, class ShortSort>
void run(State& state, Route route, ShortSort short_sort) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto current_low = 0x10u;
    constexpr auto current_high = 0x14u;
    constexpr auto pending_count = 0x18u;
    constexpr auto swap_remaining = 0x1cu;
    constexpr auto pending_low = 0x20u;
    constexpr auto pending_high = 0x98u;
    constexpr auto element_width = 0x11cu;
    constexpr auto comparator = 0x120u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto local = [&](std::uint32_t address) { return read(g[esp] + address); };
    const auto write = [&](std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), address, width, value);
    };
    const auto load = [&](std::uint32_t site, unsigned reg, std::uint32_t offset) {
        at(site); g[reg] = local(offset);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned reg) {
        at(site); write(site, g[esp] + offset, 4, g[reg]);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        at(site); native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto above = [&] { return !flags.cf && !flags.zf; };
    const auto positive = [&] { return !flags.zf && flags.sf == flags.of; };
    const auto compare = [&](unsigned index, unsigned right, unsigned left, std::uint32_t test) {
        const auto& site = native_crt_qsort_detail::cmp_sites[index];
        push(site.push_b_pc, right);
        push(site.push_a_pc, left);
        at(site.call_pc);
        const auto target = local(comparator + 8u);
        native_crt_stack::push(state, pc(site.call_pc), pc(site.ret_pc));
        route(state, target, pc(site.call_pc));
        at(site.ret_pc); g[esp] = flags.plus(g[esp], 8u, 4);
        at(test); flags.logic(g[eax], 4);
    };
    const auto swap_pivot_bytes = [&](std::uint32_t first_load, std::uint32_t second_load, std::uint32_t first_store,
                                      std::uint32_t second_store, std::uint32_t next, std::uint32_t count,
                                      std::uint32_t branch) {
        do {
            at(first_load); set_low_byte(g[ebx], read(g[eax], 1));
            at(second_load); set_low_byte(g[edx], read(g[ecx] + g[eax], 1));
            at(first_store); write(first_store, g[ecx] + g[eax], 1, g[ebx]);
            at(second_store); write(second_store, g[eax], 1, g[edx]);
            at(next); g[eax] = flags.increment(g[eax], 4, false);
            at(count); g[esi] = flags.increment(g[esi], 4, true);
            at(branch);
        } while (!flags.zf);
    };
    const auto compare_pivots = [&](unsigned index, unsigned right, unsigned left, std::uint32_t test,
                                    std::uint32_t branch, std::uint32_t distinct_test, std::uint32_t select,
                                    std::uint32_t distinct_jump) {
        compare(index, right, left, test);
        at(branch);
        if (!positive()) return false;
        at(distinct_test); flags.minus(g[left], g[right], 4);
        at(select); g[eax] = g[right];
        at(distinct_jump);
        return !flags.zf;
    };
    const auto queue = [&](std::uint32_t count, std::uint32_t low, std::uint32_t high, std::uint32_t increment,
                           std::uint32_t save, unsigned low_register, unsigned high_register) {
        load(count, ecx, pending_count);
        at(low); write(low, g[esp] + g[ecx] * 4u + pending_low, 4, g[low_register]);
        at(high); write(high, g[esp] + g[ecx] * 4u + pending_high, 4, g[high_register]);
        at(increment); g[ecx] = flags.increment(g[ecx], 4, false);
        store(save, pending_count, ecx);
    };
    const auto queue_next = [&] {
        load(0x32b5c7u, eax, pending_count);
        at(0x32b5cbu); g[eax] = flags.increment(g[eax], 4, true);
        store(0x32b5ccu, pending_count, eax);
        at(0x32b5d0u);
        if (flags.sf) return false;
        at(0x32b5d6u); g[edx] = local(pending_low + g[eax] * 4u);
        at(0x32b5dau); g[eax] = local(pending_high + g[eax] * 4u);
        store(0x32b5e1u, current_low, edx);
        store(0x32b5e5u, current_high, eax);
        at(0x32b5e9u); g[ebx] = g[edx];
        at(0x32b5ebu); g[esi] = g[eax];
        at(0x32b5edu);
        return true;
    };
    const auto finish = [&] {
        at(0x32b7dcu); g[esp] = flags.plus(g[esp], 0x100u, 4);
        port.ret(pc(0x32b7e2u), 0);
    };

    load(0x32b560u, eax, 8u);
    at(0x32b564u); g[esp] = flags.minus(g[esp], 0x100u, 4);
    at(0x32b56au); flags.minus(g[eax], 2u, 4);
    at(0x32b56du);
    if (flags.cf) {
        finish();
        return;
    }
    push(0x32b573u, ebp);
    load(0x32b574u, ebp, 0x110u);
    at(0x32b57bu); flags.logic(g[ebp], 4);
    at(0x32b57du);
    if (flags.zf) {
        g[ebp] = port.pop(pc(0x32b7dbu));
        finish();
        return;
    }
    push(0x32b583u, ebx);
    load(0x32b584u, ebx, 0x10cu);
    push(0x32b58bu, esi);
    at(0x32b58cu); g[esi] = g[eax] - 1u;
    at(0x32b58fu); g[esi] = flags.product(g[esi], g[ebp]);
    at(0x32b592u); g[esi] = flags.plus(g[esi], g[ebx], 4);
    at(0x32b594u); write(0x32b594u, g[esp] + pending_count - 4u, 4, 0u);
    store(0x32b59cu, current_low - 4u, ebx);
    store(0x32b5a0u, current_high - 4u, esi);
    push(0x32b5a4u, edi);

    for (;;) {
        at(0x32b5a5u); g[eax] = g[esi];
        at(0x32b5a7u); g[eax] = flags.minus(g[eax], g[ebx], 4);
        at(0x32b5a9u); g[edx] = flags.logic(0u, 4);
        at(0x32b5abu); native_tu15_crt_integer::detail::unsigned_operation<true>(state, g[ebp]);
        at(0x32b5adu); g[eax] = flags.increment(g[eax], 4, false);
        at(0x32b5aeu); flags.minus(g[eax], 8u, 4);
        at(0x32b5b1u);
        if (!above()) {
            load(0x32b5b3u, eax, comparator);
            push(0x32b5bau, eax);
            push(0x32b5bbu, ebp);
            push(0x32b5bcu, ebx);
            at(0x32b5bdu); g[eax] = g[esi];
            at(0x32b5bfu); native_crt_stack::push(state, pc(0x32b5bfu), pc(0x32b5c4u));
            short_sort(state);
            at(0x32b5c4u); g[esp] = flags.plus(g[esp], 0xcu, 4);
            if (!queue_next()) break;
            continue;
        }

        at(0x32b5efu); g[eax] = native_tu15_crt_integer::detail::shift_lower_word(flags, g[eax]);
        at(0x32b5f1u); g[eax] = flags.product(g[eax], g[ebp]);
        at(0x32b5f4u); g[eax] = flags.plus(g[eax], g[ebx], 4);
        at(0x32b5f6u); g[edi] = g[eax];
        if (compare_pivots(0, edi, ebx, 0x32b604u,
                           0x32b606u, 0x32b608u, 0x32b60au, 0x32b60cu)) {
            at(0x32b60eu); g[ecx] = g[ebx];
            at(0x32b610u); g[ecx] = flags.minus(g[ecx], g[edi], 4);
            at(0x32b612u); g[esi] = g[ebp];
            swap_pivot_bytes(0x32b614u, 0x32b616u, 0x32b619u, 0x32b61cu, 0x32b61eu, 0x32b61fu, 0x32b620u);
            load(0x32b622u, ebx, current_low);
            load(0x32b626u, esi, current_high);
        }
        if (compare_pivots(1, esi, ebx, 0x32b636u,
                           0x32b638u, 0x32b63au, 0x32b63cu, 0x32b63eu)) {
            at(0x32b640u); g[ecx] = g[ebx];
            at(0x32b642u); g[ecx] = flags.minus(g[ecx], g[esi], 4);
            at(0x32b644u); g[esi] = g[ebp];
            swap_pivot_bytes(0x32b646u, 0x32b648u, 0x32b64bu, 0x32b64eu, 0x32b650u, 0x32b651u, 0x32b652u);
            load(0x32b654u, ebx, current_low);
            load(0x32b658u, esi, current_high);
        }
        if (compare_pivots(2, esi, edi, 0x32b668u,
                           0x32b66au, 0x32b66cu, 0x32b66eu, 0x32b670u)) {
            at(0x32b672u); g[ecx] = g[edi];
            at(0x32b674u); g[ecx] = flags.minus(g[ecx], g[esi], 4);
            at(0x32b676u); g[esi] = g[ebp];
            swap_pivot_bytes(0x32b678u, 0x32b67au, 0x32b67du, 0x32b680u, 0x32b682u, 0x32b683u, 0x32b684u);
            load(0x32b686u, ebx, current_low);
        }
        load(0x32b68au, esi, current_high);
        at(0x32b68eu);

        for (;;) {
            at(0x32b690u); flags.minus(g[edi], g[ebx], 4);
            at(0x32b692u);
            bool scan_past_pivot = true;
            if (above()) {
                for (;;) {
                    at(0x32b694u); g[ebx] = flags.plus(g[ebx], g[ebp], 4);
                    at(0x32b696u); flags.minus(g[ebx], g[edi], 4);
                    at(0x32b698u);
                    if (!flags.cf) break;
                    compare(3, edi, ebx, 0x32b6a6u);
                    at(0x32b6a8u);
                    if (positive()) {
                        at(0x32b6aau); flags.minus(g[edi], g[ebx], 4);
                        at(0x32b6acu);
                        scan_past_pivot = !above();
                        if (scan_past_pivot) at(0x32b6aeu);
                        break;
                    }
                }
            }
            if (scan_past_pivot) {
                for (;;) {
                    load(0x32b6b0u, eax, current_high);
                    at(0x32b6b4u); g[ebx] = flags.plus(g[ebx], g[ebp], 4);
                    at(0x32b6b6u); flags.minus(g[ebx], g[eax], 4);
                    at(0x32b6b8u);
                    if (above()) break;
                    compare(4, edi, ebx, 0x32b6c6u);
                    at(0x32b6c8u);
                    if (positive()) {
                        at(0x32b6cau);
                        break;
                    }
                }
            }
            for (;;) {
                at(0x32b6d0u); g[esi] = flags.minus(g[esi], g[ebp], 4);
                at(0x32b6d2u); flags.minus(g[esi], g[edi], 4);
                at(0x32b6d4u);
                if (!above()) break;
                compare(5, edi, esi, 0x32b6e2u);
                at(0x32b6e4u);
                if (!positive()) break;
            }

            at(0x32b6e6u); flags.minus(g[ebx], g[esi], 4);
            at(0x32b6e8u);
            if (above()) break;
            at(0x32b6eau); g[eax] = g[esi];
            at(0x32b6ecu);
            if (!flags.zf) {
                load(0x32b6eeu, ecx, element_width);
                at(0x32b6f5u); g[ebp] = g[ebx];
                at(0x32b6f7u); g[ebp] = flags.minus(g[ebp], g[esi], 4);
                store(0x32b6f9u, swap_remaining, ecx);
                at(0x32b6fdu);
                do {
                    at(0x32b700u); set_low_byte(g[ecx], read(g[eax] + g[ebp], 1));
                    at(0x32b703u); set_low_byte(g[edx], read(g[eax], 1));
                    at(0x32b705u); write(0x32b705u, g[eax] + g[ebp], 1, g[edx]);
                    at(0x32b708u); write(0x32b708u, g[eax], 1, g[ecx]);
                    load(0x32b70au, ecx, swap_remaining);
                    at(0x32b70eu); g[eax] = flags.increment(g[eax], 4, false);
                    at(0x32b70fu); g[ecx] = flags.increment(g[ecx], 4, true);
                    store(0x32b710u, swap_remaining, ecx);
                    at(0x32b714u);
                } while (!flags.zf);
                load(0x32b716u, ebp, element_width);
            }
            at(0x32b71du); flags.minus(g[edi], g[esi], 4);
            at(0x32b71fu);
            if (flags.zf) {
                at(0x32b725u); g[edi] = g[ebx];
                at(0x32b727u);
            }
        }

        at(0x32b72cu); g[esi] = flags.plus(g[esi], g[ebp], 4);
        at(0x32b72eu); flags.minus(g[edi], g[esi], 4);
        at(0x32b730u);
        bool scan_equal_below_pivot = true;
        if (flags.cf) {
            for (;;) {
                at(0x32b732u); g[esi] = flags.minus(g[esi], g[ebp], 4);
                at(0x32b734u); flags.minus(g[esi], g[edi], 4);
                at(0x32b736u);
                if (!above()) break;
                compare(6, edi, esi, 0x32b744u);
                at(0x32b746u);
                if (!flags.zf) {
                    at(0x32b748u); flags.minus(g[edi], g[esi], 4);
                    at(0x32b74au);
                    scan_equal_below_pivot = !flags.cf;
                    if (scan_equal_below_pivot) at(0x32b74cu);
                    break;
                }
            }
        }
        if (scan_equal_below_pivot) {
            for (;;) {
                load(0x32b750u, eax, current_low);
                at(0x32b754u); g[esi] = flags.minus(g[esi], g[ebp], 4);
                at(0x32b756u); flags.minus(g[esi], g[eax], 4);
                at(0x32b758u);
                if (!above()) break;
                compare(7, edi, esi, 0x32b766u);
                at(0x32b768u);
                if (!flags.zf) {
                    load(0x32b76au, eax, current_low);
                    break;
                }
            }
        } else {
            load(0x32b76au, eax, current_low);
        }

        load(0x32b76eu, edx, current_high);
        at(0x32b772u); g[ecx] = g[edx];
        at(0x32b774u); g[edi] = g[esi];
        at(0x32b776u); g[ecx] = flags.minus(g[ecx], g[ebx], 4);
        at(0x32b778u); g[edi] = flags.minus(g[edi], g[eax], 4);
        at(0x32b77au); flags.minus(g[edi], g[ecx], 4);
        at(0x32b77cu);
        if (flags.sf == flags.of) {
            at(0x32b77eu); flags.minus(g[eax], g[esi], 4);
            at(0x32b780u);
            if (flags.cf) queue(0x32b782u, 0x32b786u, 0x32b78au, 0x32b791u, 0x32b792u, eax, esi);
            at(0x32b796u); flags.minus(g[ebx], g[edx], 4);
            at(0x32b798u);
            if (flags.cf) {
                load(0x32b79eu, esi, current_high);
                store(0x32b7a2u, current_low, ebx);
                at(0x32b7a6u);
                continue;
            }
        } else {
            at(0x32b7abu); flags.minus(g[ebx], g[edx], 4);
            at(0x32b7adu);
            if (flags.cf) queue(0x32b7afu, 0x32b7b3u, 0x32b7b7u, 0x32b7beu, 0x32b7bfu, ebx, edx);
            at(0x32b7c3u); flags.minus(g[eax], g[esi], 4);
            at(0x32b7c5u);
            if (flags.cf) {
                load(0x32b7cbu, ebx, current_low);
                store(0x32b7cfu, current_high, esi);
                at(0x32b7d3u);
                continue;
            }
        }
        if (!queue_next()) break;
    }

    g[edi] = port.pop(pc(0x32b7d8u));
    g[esi] = port.pop(pc(0x32b7d9u));
    g[ebx] = port.pop(pc(0x32b7dau));
    g[ebp] = port.pop(pc(0x32b7dbu));
    finish();
}

} // namespace halo2::native_crt_quick_sort
