#pragma once

#include "gameplay/objects/native_tu15_object_leaves_systems.hpp"
#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_observed_attachment_root {
using namespace native_tu15_weapon_reload;
namespace logic = native_object_leaves;

template<class State>
void find(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &handle = frame.gp[eax], &object = frame.gp[ecx], &index_or_flags = frame.gp[edx];
    auto &rows = frame.gp[esi];

    frame.at(0xbcf70u);
    flags.minus(handle, logic::none, 4);
    frame.at(0xbcf73u);
    if (handle != logic::none) {
        object = frame.read(0xbcf75u, logic::globals::object_headers);
        frame.push(0xbcf7bu, rows);
        rows = frame.read(0xbcf7cu, object + object_rows);
        frame.at(0xbcf7fu);
        do {
            frame.at(0xbcf80u);
            object = handle;
            frame.at(0xbcf82u);
            object = flags.logic(object & 0xffffu, 4);
            frame.at(0xbcf88u);
            index_or_flags = object * (object_stride / 4u);
            object = frame.read(0xbcf8bu, rows + index_or_flags * 4u + row_body);
            index_or_flags = frame.read(0xbcf8fu, object + offsetof(logic::ObjectData, attachment_flags));
            frame.at(0xbcf92u);
            index_or_flags = flags.right(index_or_flags, logic::attachment_root::attached_bit, 4, false);
            frame.at(0xbcf95u);
            flags.logic(index_or_flags & 1u, 1);
            frame.at(0xbcf98u);
            if (flags.zf) break;
            handle = frame.read(0xbcf9au, object + offsetof(logic::ObjectData, parent));
            frame.at(0xbcf9du);
            flags.minus(handle, logic::none, 4);
            frame.at(0xbcfa0u);
        } while (handle != logic::none);
        frame.pop(0xbcfa2u, esi);
    }
    frame.finish(0xbcfa3u, 0u);
}

} // namespace halo2::native_tu15_observed_attachment_root
