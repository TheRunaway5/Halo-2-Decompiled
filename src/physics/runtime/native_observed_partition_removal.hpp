#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_partition_removal_systems.hpp"

namespace halo2::native_observed_partition_removal {
namespace partition = native_partition_removal;
inline constexpr std::uint32_t tu15_entry = 0x1d30f0u, mappack_entry = 0x1ce830u;

// The two images share the frame layout and the complete traversal. The
// original frame spills the next reference over the object argument and
// reloads both arguments from the live stack after the child calls.
template<bool Literal, SourcePhysicsContactImage Image, class State, class Delete>
void remove(State &state, const Delete &erase) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    constexpr bool tu15 = Image == SourcePhysicsContactImage::TitleUpdate15;
    constexpr auto entry = tu15 ? tu15_entry : mappack_entry;
    constexpr auto target = tu15 ? 0x16e8a0u : 0x16d4c0u;
    constexpr auto none = partition::none;
    auto &[datum, row, pool, entries, stack, object, link, root] = state.gp;
    auto &flags = state.flags;
    const auto at = [&](unsigned offset) {
        if constexpr (Literal) state.instruction_literal(entry + offset);
        else if (state.services.instruction) state.services.instruction(entry + offset);
    };
    const auto read = [&](unsigned offset, std::uint32_t address, unsigned width = 4) {
        at(offset);
        return r(state.memory, address, width);
    };
    const auto write = [&](unsigned offset, std::uint32_t address, std::uint32_t value) {
        at(offset);
        w(state.memory, state.observe, entry + offset, address, 4, value);
    };
    const auto push = [&](unsigned offset, unsigned reg) {
        at(offset);
        native_crt_stack::push(state, entry + offset, state.gp[reg]);
    };
    const auto pop = [&](unsigned offset) {
        at(offset);
        return state.pop();
    };
    const auto release = [&](unsigned call, unsigned resume) {
        at(call);
        native_crt_stack::push(state, entry + call, entry + resume);
        erase(state, target, entry + call);
    };

    row = read(0x00, stack + 8u);
    datum = read(0x04, row);
    at(0x06);
    flags.minus(datum, none, 4);
    push(0x09, 5);
    object = read(0x0a, stack + 8u);
    at(0x0e);
    if (!flags.zf) {
        push(0x10, 3);
        push(0x11, 6);
        do {
            pool = read(0x12, root + offsetof(partition::ClusterPartition, references));
            link = read(0x15, pool + offsetof(partition::DataArray, data));
            at(0x18);
            row = datum;
            at(0x1a);
            row = flags.logic(row & 0xffffu, 4);
            const auto reference_stride = read(0x20, pool + offsetof(partition::DataArray, datum_size));
            row = flags.product(row, reference_stride);
            at(0x24);
            row = flags.plus(row, link, 4);
            const auto cluster = read(0x26, row + offsetof(partition::ClusterReference, cluster), 2);
            state.set(6, cluster, 2);
            row = read(0x2a, row + offsetof(partition::ClusterReference, next));
            write(0x2d, stack + 0x10u, row);
            release(0x31, 0x36);

            datum = read(0x36, root + offsetof(partition::ClusterPartition, heads));
            at(0x38);
            pool = partition::widen16(link & 0xffffu);
            at(0x3b);
            link = datum + pool * 4u;
            flags.minus(read(0x3e, link), none, 4);
            pool = read(0x41, root + offsetof(partition::ClusterPartition, entries));
            at(0x44);
            if (!flags.zf) {
                row = read(0x46, pool + offsetof(partition::DataArray, datum_size));
                entries = read(0x49, pool + offsetof(partition::DataArray, data));
                at(0x4c);
                for (;;) {
                    datum = read(0x50, link);
                    at(0x52);
                    datum = flags.logic(datum & 0xffffu, 4);
                    at(0x57);
                    datum = flags.product(datum, row);
                    at(0x5a);
                    datum = flags.plus(datum, entries, 4);
                    const auto owner = read(0x5c, datum + offsetof(partition::ClusterEntry, owner));
                    flags.minus(owner, object, 4);
                    at(0x5f);
                    if (flags.zf) {
                        entries = read(0x6b, datum + offsetof(partition::ClusterEntry, next));
                        datum = read(0x6e, link);
                        release(0x70, 0x75);
                        write(0x75, link, entries);
                        break;
                    }
                    at(0x61);
                    link = datum + offsetof(partition::ClusterEntry, next);
                    flags.minus(read(0x64, link), none, 4);
                    at(0x67);
                    if (flags.zf) {
                        at(0x69);
                        break;
                    }
                }
            }
            datum = read(0x77, stack + 0x10u);
            at(0x7b);
            flags.minus(datum, none, 4);
            at(0x7e);
        } while (!flags.zf);
        row = read(0x80, stack + 0x14u);
        link = pop(0x84);
        entries = pop(0x85);
    }
    write(0x86, row, none);
    object = pop(0x8c);
    at(0x8d);
    state.pop();
    stack += 8u;
}

} // namespace halo2::native_observed_partition_removal
