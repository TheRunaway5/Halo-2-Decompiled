#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick_systems.hpp"

namespace halo2::native_observed_datum_delete {
inline constexpr std::uint32_t tu15_entry = 0x16e8a0u, mappack_entry = 0x16d4c0u;

// The shared datum-delete data contract uses the pool row size, bitmap and
// extent fields. This adapter keeps the original ABI live across every read,
// committed store, debug fill iteration and register restoration.
template<bool Literal, SourcePhysicsContactImage Image, SourcePhysicsContactImage StoreImage=Image, class State>
void erase(State &state) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    using native_object_update::DataArray;
    constexpr auto entry = Image == SourcePhysicsContactImage::TitleUpdate15 ? tu15_entry : mappack_entry;
    constexpr auto store_entry = StoreImage == SourcePhysicsContactImage::TitleUpdate15 ? tu15_entry : mappack_entry;
    auto &[rows, index, pool, datum, stack, saved_stride, record, stride] = state.gp;
    auto &flags = state.flags;
    const auto at = [&](unsigned offset) {
        if constexpr (Literal) state.instruction_literal(entry + offset);
        else if (state.services.instruction) state.services.instruction(entry + offset);
    };
    const auto read = [&](unsigned offset, std::uint32_t address, unsigned width = 4) {
        at(offset);
        return r(state.memory, address, width);
    };
    const auto write = [&](unsigned offset, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(offset);
        w(state.memory, state.observe, store_entry + offset, address, width, value);
    };
    const auto push = [&](unsigned offset, unsigned reg) {
        at(offset);
        native_crt_stack::push(state, store_entry + offset, state.gp[reg]);
    };
    const auto pop = [&](unsigned offset) {
        at(offset);
        return state.pop();
    };
    const auto poison = [&](unsigned offset, std::uint32_t width) {
        at(offset);
        while (index) {
            w(state.memory, state.observe, store_entry + offset, stride, width, rows);
            stride += (state.other_flags & 1024u) ? 0u - width : width;
            --index;
            at(offset);
        }
    };
    push(0x00, 3);
    push(0x01, 6);
    at(0x02);
    datum = rows;
    rows = read(0x04, pool + offsetof(DataArray, data));
    push(0x07, 7);
    stride = read(0x08, pool + offsetof(DataArray, datum_size));
    at(0x0b);
    datum = flags.logic(datum & 0xffffu, 4);
    at(0x11);
    record = stride;
    at(0x13);
    record = flags.product(record, datum);
    at(0x16);
    record = flags.plus(record, rows, 4);
    state.set(0, read(0x18, pool + 0x2au, 1), 1);
    at(0x1b);
    state.set(0, flags.right(rows & 0xffu, 3, 1, false), 1);
    at(0x1e);
    flags.logic(rows & 1u, 1);
    at(0x20);
    if (!flags.zf) {
        at(0x22);
        index = stride;
        push(0x24, 5);
        at(0x25);
        saved_stride = index;
        at(0x27);
        index = flags.right(index, 2, 4, false);
        at(0x2a);
        rows = 0xbabababau;
        at(0x2f);
        stride = record;
        poison(0x31, 4);
        at(0x33);
        index = saved_stride;
        at(0x35);
        index = flags.logic(index & 3u, 4);
        poison(0x38, 1);
        saved_stride = pop(0x3a);
    }

    rows = read(0x3b, pool + offsetof(DataArray, in_use_bits));
    at(0x3e);
    index = datum;
    at(0x40);
    index = flags.right(index, 5u, 4, true);
    at(0x43);
    rows += index * 4u;
    at(0x46);
    index = datum;
    at(0x48);
    index = flags.logic(index & 31u, 4);
    at(0x4b);
    stride = 1u;
    at(0x50);
    stride = flags.shift(stride, index & 0xffu, 4);
    index = read(0x52, rows);
    at(0x54);
    stride = ~stride;
    at(0x56);
    index = flags.logic(index & stride, 4);
    write(0x58, rows, index);
    write(0x5a, record, 0, 2);
    const auto next_free = read(0x5f, pool + offsetof(DataArray, next_index));
    flags.minus(datum, next_free, 4);
    at(0x62);
    if (flags.sf != flags.of) write(0x64, pool + offsetof(DataArray, next_index), datum);

    rows = read(0x67, pool + offsetof(DataArray, first_unallocated));
    at(0x6a);
    datum = flags.increment(datum, 4, false);
    at(0x6b);
    flags.minus(datum, rows, 4);
    at(0x6d);
    if (flags.zf) {
        rows = read(0x6f, pool + offsetof(DataArray, datum_size));
        for (;;) {
            stride = read(0x72, pool + offsetof(DataArray, first_unallocated));
            at(0x75);
            record = flags.minus(record, rows, 4);
            at(0x77);
            stride = flags.increment(stride, 4, true);
            at(0x78);
            index = stride;
            at(0x7a);
            flags.logic(index, 4);
            write(0x7c, pool + offsetof(DataArray, first_unallocated), stride);
            at(0x7f);
            if (flags.zf || flags.sf != flags.of) break;
            flags.minus(read(0x81, record, 2), 0u, 2);
            at(0x85);
            if (!flags.zf) break;
        }
    }
    rows = read(0x87, pool + offsetof(DataArray, actual_count));
    stride = pop(0x8a);
    at(0x8b);
    rows = flags.increment(rows, 4, true);
    record = pop(0x8c);
    write(0x8d, pool + offsetof(DataArray, actual_count), rows);
    datum = pop(0x90);
    at(0x91);
    state.pop();
}

} // namespace halo2::native_observed_datum_delete
