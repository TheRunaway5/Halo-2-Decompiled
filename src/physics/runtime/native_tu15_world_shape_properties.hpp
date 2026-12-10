#pragma once

#include "physics/runtime/native_tu15_world_object_bitmap_scan.hpp"

namespace halo2::native_world_shape_properties {

template<class State>
bool enabled(const State &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_WORLD_SHAPE_PROPERTIES");
        return value && *value && *value != '0';
    }();
    return !reference && state.selected_observation_pcs && state.image == SourcePhysicsContactImage::TitleUpdate15;
}

struct ScanSites {
    std::uint32_t compare_key;
    std::uint32_t branch_to_hit;
    std::uint32_t increment_index;
    std::uint32_t advance_record;
    std::uint32_t compare_count;
    std::uint32_t branch_to_next;
};

template<class State>
bool find(native_world_object_bitmap_scan::Frame<State> &frame, const ScanSites &site,
          unsigned index, unsigned count, std::uint32_t key) {
    using native_world_leaves_detail::edx;
    using physics_step_detail::r;
    auto &g = frame.gp;
    auto &flags = frame.flags;
    do {
        frame.at(site.compare_key);
        flags.minus(r(frame.state.memory,g[edx]),key,4u);
        frame.at(site.branch_to_hit);
        if (flags.zf) return true;
        frame.at(site.increment_index);
        g[index] = flags.increment(g[index],4u,false);
        frame.at(site.advance_record);
        g[edx] = flags.plus(g[edx],8u,4u);
        frame.at(site.compare_count);
        flags.minus(g[index],g[count],4u);
        frame.at(site.branch_to_next);
    } while (flags.sf != flags.of);
    return false;
}

template<class State>
void run(State &state) {
    using namespace native_world_leaves_detail;
    using physics_step_detail::r;
    using physics_step_detail::w;

    native_world_object_bitmap_scan::Frame frame{state};
    auto &g = frame.gp;
    auto &flags = frame.flags;
    auto &memory = state.memory;
    const auto has_records = [&] { return !flags.zf && flags.sf == flags.of; };

    frame.at(0x281890u);
    g[esp] = flags.minus(g[esp],0x68u,4u);
    frame.push(0x281893u,ebx);
    frame.push(0x281894u,ebp);
    frame.push(0x281895u,esi);
    frame.at(0x281896u);
    g[esi] = r(memory,g[esp]+0x94u);
    frame.at(0x28189du);
    g[eax] = r(memory,g[esi]+0x34u);
    frame.at(0x2818a0u);
    g[ebp] = flags.logic(0u,4u);
    frame.at(0x2818a2u);
    g[ecx] = flags.logic(0u,4u);
    frame.at(0x2818a4u);
    flags.minus(g[eax],g[ebp],4u);
    frame.push(0x2818a6u,edi);
    frame.at(0x2818a7u);
    bool found = false;
    if (has_records()) {
        frame.at(0x2818a9u);
        g[edi] = r(memory,g[esi]+0x30u);
        frame.at(0x2818acu);
        g[edx] = g[edi];
        frame.at(0x2818aeu);
        found = find(frame,{0x2818b0u,0x2818b6u,0x2818bcu,0x2818bdu,0x2818c0u,0x2818c2u},ecx,eax,0x2001u);
    }
    if (found) {
        frame.at(0x281b70u);
        g[ecx] = r(memory,g[edi]+g[ecx]*8u+4u);
        frame.at(0x281b74u);
        w(memory,state.observe,0x281b74u,g[esp]+0x10u,4u,g[ecx]);
        frame.at(0x281b78u);
    } else {
        frame.at(0x2818c4u);
        w(memory,state.observe,0x2818c4u,g[esp]+0x10u,4u,g[ebp]);
    }

    frame.at(0x2818c8u);
    g[ecx] = flags.logic(0u,4u);
    frame.at(0x2818cau);
    flags.minus(g[eax],g[ebp],4u);
    frame.at(0x2818ccu);
    found = false;
    if (has_records()) {
        frame.at(0x2818ceu);
        g[esi] = r(memory,g[esi]+0x30u);
        frame.at(0x2818d1u);
        g[edx] = g[esi];
        found = find(frame,{0x2818d3u,0x2818d9u,0x2818dfu,0x2818e0u,0x2818e3u,0x2818e5u},ecx,eax,0x2002u);
    }
    if (found) {
        frame.at(0x281b7du);
        g[edx] = r(memory,g[esi]+g[ecx]*8u+4u);
        frame.at(0x281b81u);
        w(memory,state.observe,0x281b81u,g[esp]+0x34u,4u,g[edx]);
        frame.at(0x281b85u);
    } else {
        frame.at(0x2818e7u);
        w(memory,state.observe,0x2818e7u,g[esp]+0x34u,4u,g[ebp]);
    }

    frame.at(0x2818ebu);
    g[edi] = r(memory,g[esp]+0x9cu);
    frame.at(0x2818f2u);
    g[ecx] = r(memory,g[edi]+0x34u);
    frame.at(0x2818f5u);
    g[eax] = flags.logic(0u,4u);
    frame.at(0x2818f7u);
    flags.minus(g[ecx],g[ebp],4u);
    frame.at(0x2818f9u);
    found = false;
    if (has_records()) {
        frame.at(0x2818fbu);
        g[esi] = r(memory,g[edi]+0x30u);
        frame.at(0x2818feu);
        g[edx] = g[esi];
        found = find(frame,{0x281900u,0x281906u,0x28190cu,0x28190du,0x281910u,0x281912u},eax,ecx,0x2001u);
    }
    if (found) {
        frame.at(0x281b8au);
        g[ebx] = r(memory,g[esi]+g[eax]*8u+4u);
        frame.at(0x281b8eu);
    } else {
        frame.at(0x281914u);
        g[ebx] = flags.logic(0u,4u);
    }

    frame.at(0x281916u);
    g[eax] = flags.logic(0u,4u);
    frame.at(0x281918u);
    flags.minus(g[ecx],g[ebp],4u);
    frame.at(0x28191au);
    found = false;
    if (has_records()) {
        frame.at(0x28191cu);
        g[esi] = r(memory,g[edi]+0x30u);
        frame.at(0x28191fu);
        g[edx] = g[esi];
        found = find(frame,{0x281921u,0x281927u,0x28192du,0x28192eu,0x281931u,0x281933u},eax,ecx,0x2002u);
    }
    if (found) {
        frame.at(0x281b93u);
        g[eax] = r(memory,g[esi]+g[eax]*8u+4u);
        frame.at(0x281b97u);
        w(memory,state.observe,0x281b97u,g[esp]+0x30u,4u,g[eax]);
        frame.at(0x281b9bu);
    } else {
        frame.at(0x281935u);
        w(memory,state.observe,0x281935u,g[esp]+0x30u,4u,g[ebp]);
    }
}
} // namespace halo2::native_world_shape_properties
