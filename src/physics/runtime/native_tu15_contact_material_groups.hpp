#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_contact_material_groups {

// Find the signed material group and publish its mapped contact only when
// the selected entry belongs to the requested authored layer.
template<bool Literal, class State>
void find(State &state) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &value = g[eax];
    auto &mapping = g[ecx];
    auto &index = g[edx];
    auto &match = g[ebp];
    auto &count = g[esi];
    auto &row = g[edi];
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return port.read(pc, address, width);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t word) {
        at(pc);
        native_crt_stack::push(state, pc, word);
    };
    const auto signed_byte = [](std::uint32_t word) {
        return std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(word)));
    };

    index = read(0x184b90u, 0x4f0414u);
    at(0x184b96u); value = flags.logic(value & 0xffffu, 4u);
    at(0x184b9bu); value = flags.shift(value, 4u, 4u);
    at(0x184b9eu); mapping = flags.logic(mapping & 0xffffu, 4u);
    push(0x184ba4u, count);
    push(0x184ba5u, row);
    row = read(0x184ba6u, index + value + 8u);
    at(0x184baau); value = 3u * mapping;
    mapping = read(0x184badu, 0x4ecbd0u);
    index = read(0x184bb3u, mapping + 0x44u);
    value = read(0x184bb6u, index + value * 4u + 8u);
    mapping = sx16(read(0x184bbau, value + 0x11au, 2u));
    index = sx16(read(0x184bc1u, value + 0x118u, 2u));
    at(0x184bc8u); mapping = flags.plus(mapping, value, 4u);
    at(0x184bcau); value = 0x66666667u;
    at(0x184bcfu);
    const auto product = std::int64_t(std::bit_cast<std::int32_t>(index)) * std::int64_t(value);
    value = std::uint32_t(product);
    index = std::uint32_t(std::uint64_t(product) >> 32u);
    flags.cf = flags.of = product != std::bit_cast<std::int32_t>(value);
    at(0x184bd1u); index = flags.right(index, 2u, 4u, true);
    at(0x184bd4u); value = index;
    at(0x184bd6u); value = flags.right(value, 31u, 4u, false);
    at(0x184bd9u); value = flags.plus(value, index, 4u);
    index = read(0x184bdbu, stack + 0x14u);
    port.store(0x184bdfu, g[ebx], 4u, 0xffffffffu);
    port.store(0x184be5u, index, 4u, 0xffffffffu);
    count = read(0x184bebu, row + 0x70u);
    at(0x184beeu); index = flags.logic(0u, 4u);
    at(0x184bf0u); flags.logic(count, 4u);
    at(0x184bf2u);
    if (!flags.zf && flags.sf == flags.of) {
        row = read(0x184bf4u, row + 0x74u);
        push(0x184bf7u, match);
        at(0x184bf8u);
        for (;;) {
            match = signed_byte(read(0x184c00u, row + 5u, 1u));
            flags.minus(match, read(0x184c04u, stack + 0x10u), 4u);
            at(0x184c08u);
            if (flags.zf) break;
            at(0x184c0au); index = flags.increment(index, 4u, false);
            at(0x184c0bu); row = flags.plus(row, 0x10u, 4u);
            at(0x184c0eu); flags.minus(index, count, 4u);
            at(0x184c10u);
            if (flags.sf == flags.of) {
                match = port.pop(0x184c12u);
                row = port.pop(0x184c13u);
                count = port.pop(0x184c14u);
                port.ret(0x184c15u, 12u);
                return;
            }
        }

        at(0x184c18u); flags.logic(index, 4u);
        port.store(0x184c1au, g[ebx], 4u, index);
        at(0x184c1cu);
        bool mapped = false;
        if (flags.sf != flags.of) {
            at(0x184c1eu); value = flags.logic(0u, 4u);
            at(0x184c20u);
        } else {
            at(0x184c22u); value = flags.increment(value, 4u, true);
            at(0x184c23u); flags.minus(index, value, 4u);
            at(0x184c25u);
            mapped = flags.zf || flags.sf != flags.of;
        }
        if (!mapped) {
            at(0x184c27u); flags.minus(value, index, 4u);
            at(0x184c29u);
            mapped = flags.zf;
        }
        if (mapped) {
            state.set(ecx, read(0x184c2bu, mapping + index, 1u), 1u);
            at(0x184c2eu); flags.minus(mapping & 0xffu, 0xffu, 1u);
            at(0x184c31u);
            if (!flags.zf) {
                at(0x184c33u); value = signed_byte(mapping);
                mapping = read(0x184c36u, row + 0xcu);
                index = signed_byte(read(0x184c39u, mapping + 8u * value + 6u, 1u));
                flags.minus(index, read(0x184c3eu, stack + 0x14u), 4u);
                at(0x184c42u);
                if (flags.zf) {
                    mapping = read(0x184c44u, stack + 0x18u);
                    port.store(0x184c48u, mapping, 4u, value);
                }
            }
        }
        match = port.pop(0x184c4au);
    }
    row = port.pop(0x184c4bu);
    count = port.pop(0x184c4cu);
    port.ret(0x184c4du, 12u);
}

// Build the per-instance contact lookup from the authored model, then map
// each material entry to its group. The last byte holds the default group.
template<bool Literal, class State>
void build(State &state) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &tag = g[eax];
    auto &object = g[ecx];
    auto &table = g[edx];
    auto &group = g[ebx];
    auto &output = g[ebp];
    auto &address = g[esi];
    auto &group_offset = g[edi];
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return port.read(pc, address, width);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };

    object = read(0x184a70u, 0x4ecbd0u);
    table = read(0x184a76u, object + 0x44u);
    at(0x184a79u); tag = flags.logic(tag & 0xffffu, 4u);
    at(0x184a7eu); tag *= 3u;
    object = read(0x184a81u, table + 4u * tag + 8u);
    tag = read(0x184a85u, object);
    table = read(0x184a87u, 0x4f0414u);
    at(0x184a8du); tag = flags.logic(tag & 0xffffu, 4u);
    at(0x184a92u); tag = flags.shift(tag, 4u, 4u);
    tag = read(0x184a95u, table + tag + 8u);
    tag = read(0x184a99u, tag + 0x38u);
    at(0x184a9cu); flags.minus(tag, 0xffffffffu, 4u);
    push(0x184a9fu, output);
    output = read(0x184aa0u, g[esp] + 8u);
    port.store(0x184aa4u, output, 4u, 0u);
    port.store(0x184aabu, output + 0x104u, 1u, 0xffu);
    at(0x184ab2u);
    bool found = !flags.zf;
    if (found) {
        at(0x184ab8u); tag = flags.logic(tag & 0xffffu, 4u);
        at(0x184abdu); tag = flags.shift(tag, 4u, 4u);
        tag = read(0x184ac0u, table + tag + 8u);
        tag = read(0x184ac4u, tag + 0x24u);
        at(0x184ac7u); flags.minus(tag, 0xffffffffu, 4u);
        at(0x184acau);
        found = !flags.zf;
    }
    if (!found) {
        at(0x184b7fu); tag = output;
        output = port.pop(0x184b81u);
        port.ret(0x184b82u, 4u);
        return;
    }

    at(0x184ad0u); tag = flags.logic(tag & 0xffffu, 4u);
    at(0x184ad5u); tag = flags.shift(tag, 4u, 4u);
    push(0x184ad8u, group);
    push(0x184ad9u, address);
    address = read(0x184adau, table + tag + 8u);
    tag = read(0x184adeu, object + 0xb4u);
    object = read(0x184ae4u, 0x52be5cu);
    at(0x184aeau); tag = flags.logic(tag & 0xffffu, 4u);
    at(0x184aefu); table = 5u * tag;
    tag = read(0x184af2u, address + 0xc8u);
    push(0x184af8u, group_offset);
    group_offset = read(0x184af9u, object + 0x44u);
    at(0x184afcu); table = flags.shift(table, 5u, 4u);
    at(0x184affu); table = flags.plus(table, group_offset, 4u);
    port.store(0x184b01u, output, 4u, tag);
    at(0x184b04u); tag = flags.logic(0xffffffffu, 4u);
    at(0x184b07u); group_offset = output + 4u;
    at(0x184b0au); object = 64u;
    port.fill_cells(0x184b0fu, 4u);
    tag = read(0x184b11u, table + 0x74u);
    at(0x184b14u); group = flags.logic(0u, 4u);
    at(0x184b16u); flags.logic(tag, 4u);
    port.store(0x184b18u, g[esp] + 0x14u, 4u, address);
    at(0x184b1cu);
    if (!flags.zf && flags.sf == flags.of) {
        at(0x184b1eu); group_offset = flags.logic(0u, 4u);
        do {
            tag = read(0x184b20u, table + 0x70u);
            address = read(0x184b23u, tag + group_offset + 0x4cu);
            at(0x184b27u); object = flags.logic(0u, 4u);
            at(0x184b29u); flags.logic(address, 4u);
            at(0x184b2bu);
            if (!flags.zf && flags.sf == flags.of) {
                at(0x184b2du);
                do {
                    tag = read(0x184b30u, tag + group_offset + 0x48u);
                    const auto material = std::bit_cast<std::int8_t>(std::uint8_t(read(0x184b34u, tag + object, 1u)));
                    tag = std::uint32_t(material);
                    at(0x184b38u); flags.minus(tag, 0xffffffffu, 4u);
                    at(0x184b3bu);
                    if (!flags.zf) {
                        address = read(0x184b3du, g[esp] + 0x14u);
                        address = read(0x184b41u, address + 0x3cu);
                        at(0x184b44u); tag *= 9u;
                        at(0x184b47u); tag = flags.shift(tag, 4u, 4u);
                        const auto slot = std::bit_cast<std::int16_t>(std::uint16_t(read(0x184b4au, address + tag, 2u)));
                        address = std::uint32_t(slot);
                        at(0x184b4eu); flags.minus(address, 0xffffffffu, 4u);
                        at(0x184b51u);
                        if (flags.zf) {
                            port.store(0x184b59u, output + 0x104u, 1u, group);
                        } else {
                            port.store(0x184b53u, output + address + 4u, 1u, group);
                            at(0x184b57u);
                        }
                    }
                    tag = read(0x184b5fu, table + 0x70u);
                    address = read(0x184b62u, tag + group_offset + 0x4cu);
                    at(0x184b66u); object = flags.increment(object, 4u, false);
                    at(0x184b67u); flags.minus(object, address, 4u);
                    at(0x184b69u);
                } while (flags.sf != flags.of);
            }
            tag = read(0x184b6bu, table + 0x74u);
            at(0x184b6eu); group = flags.increment(group, 4u, false);
            at(0x184b6fu); group_offset = flags.plus(group_offset, 0x60u, 4u);
            at(0x184b72u); flags.minus(group, tag, 4u);
            at(0x184b74u);
        } while (flags.sf != flags.of);
    }
    group_offset = port.pop(0x184b76u);
    address = port.pop(0x184b77u);
    group = port.pop(0x184b78u);
    at(0x184b79u); tag = output;
    output = port.pop(0x184b7bu);
    port.ret(0x184b7cu, 4u);
}

} // namespace halo2::native_tu15_contact_material_groups
