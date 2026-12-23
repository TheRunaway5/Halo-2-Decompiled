#pragma once

#include "gameplay/units/native_tu15_effect_runtime_call.hpp"

namespace halo2::native_tu15_frame_records {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;

// The first value of the five-word parameter block lives in the header
// of the source record. The remaining four are contiguous at offset 80.
struct Parameters { Word first; Word components[4]; };
static_assert(sizeof(Parameters) == 20 && offsetof(Parameters, components) == 4);

template<Word Entry, class Base>
struct Record : Base {
    using Base::Base;
    using Base::gp;
    using Base::load;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;

    void construct() {
        push(Entry, gp[esi]);
        gp[esi] = gp[ecx];
        if constexpr (Entry == 0x31e430) {
            child(0x31e433, 0x325d70);
            // Preserve the original single-precision bit patterns.
            constexpr Parameters defaults{0xbf800000, {0x3c23d70a, 0x3ba3d70a, 0x3dcccccd, 0x3e4ccccd}};
            store(0x31e438, gp[esi], 4, defaults.first);
            for (Word i = 0; i < 4; ++i)
                store(0x31e43e + 7 * i, gp[esi] + 4 + i * 4, 4, defaults.components[i]);
            gp[eax] = gp[esi];
            gp[esi] = pop(0x31e45c);
            finish(0x31e45d);
        } else {
            child(0x325d73, 0x176a10);
            gp[eax] = gp[esi];
            gp[esi] = pop(0x325d7a);
            finish(0x325d7b);
        }
    }

    // A store can alias the source of the following load. Export reads
    // the first component before it fetches the pointer from the stack.
    void parameters() {
        constexpr bool write_back = Entry == 0x31e590;
        if constexpr (write_back) gp[eax] = load(0x31e590, gp[esp] + 4);
        for (Word i = 0; i < 4; ++i) {
            const auto field = gp[ecx] + 0x50 + i * 4;
            const auto component = 4 + i * 4;
            if constexpr (write_back) {
                gp[edx] = load(0x31e594 + 6 * i, gp[eax] + component);
                store(0x31e597 + 6 * i, field, 4, gp[edx]);
            } else {
                gp[edx] = load(i ? 0x31e564 + 6 * i : 0x31e560, field);
                if (i == 0) gp[eax] = load(0x31e563, gp[esp] + 4);
                store(0x31e567 + 6 * i, gp[eax] + component, 4, gp[edx]);
            }
        }
        if constexpr (write_back) {
            gp[eax] = load(0x31e5ac, gp[eax]);
            store(0x31e5ae, gp[ecx] + 8, 4, gp[eax]);
            finish(0x31e5b1, 4);
        } else {
            gp[ecx] = load(0x31e57c, gp[ecx] + 8);
            store(0x31e57f, gp[eax], 4, gp[ecx]);
            finish(0x31e581, 4);
        }
    }

    void execute() {
        if constexpr (Entry == 0x176a10) {
            gp[eax] = gp[ecx];
            finish(0x176a12);
        } else if constexpr (Entry == 0x325d70 || Entry == 0x31e430) construct();
        else if constexpr (Entry == 0x31e560 || Entry == 0x31e590) parameters();
        else if constexpr (Entry == 0x22b720) {
            gp[eax] = load(0x22b720, gp[ecx] + 8);
            gp[ecx] = load(0x22b723, gp[eax] + 0x1c);
            gp[edx] = load(0x22b726, native_effect_runtime::definition_table);
            gp[ecx] = this->definition_index(gp[ecx]);
            gp[eax] = load(0x22b735, gp[ecx] + gp[edx] + 8);
            gp[eax] = load(0x22b739, gp[eax] + 0x24);
            finish(0x22b73c);
        } else if constexpr (Entry == 0x31e330) {
            gp[eax] = load(0x31e330, gp[esp] + 4);
            store(0x31e334, gp[eax], 4, 0);
            store(0x31e33a, gp[eax] + 8, 4, 36);
            store(0x31e341, gp[eax] + 4, 4, 144);
            store(0x31e348, gp[eax] + 12, 4, 3);
            finish(0x31e34f, 4);
        } else static_assert(Entry == 0, "Unknown TU1.5 record entry");
    }
};

template<Word Entry, Word End, class State, class Route>
Word bridge(State& state, Route route) {
    static const bool reference = native_small_queries_detail::flag("HALO2_REFERENCE_FRAME_RECORDS");
    if (reference) return native_effect_runtime::none;
    using Base = native_effect_runtime::Call<Entry, End, State, Route>;
    Record<Entry, Base> record(state, nullptr, nullptr, route);
    return record.run([&] { record.execute(); });
}
} // namespace halo2::native_tu15_frame_records
