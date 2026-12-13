#pragma once

#include "physics/runtime/native_tu15_crt_exception_flags.hpp"

namespace halo2::native_tu15_crt_exception {

struct RecordCause {
    std::uint32_t test, branch, record, flags, status;
    std::uint8_t exception, cause;
    std::uint32_t code;
};
inline constexpr RecordCause record_causes[]{
    {0x32e530u, 0x32e534u, 0x32e536u, 0x32e539u, 0x32e53cu, 0x10u, 1u, 0xc000008fu},
    {0x32e543u, 0x32e546u, 0x32e548u, 0x32e54bu, 0x32e54fu, 2u, 2u, 0xc0000093u},
    {0x32e556u, 0x32e558u, 0x32e55au, 0x32e55du, 0x32e561u, 1u, 4u, 0xc0000091u},
    {0x32e568u, 0x32e56bu, 0x32e56du, 0x32e570u, 0x32e574u, 4u, 8u, 0xc000008eu},
    {0x32e57bu, 0x32e57eu, 0x32e580u, 0x32e583u, 0x32e587u, 8u, 0x10u, 0xc0000090u},
};

struct RecordEnable {
    std::uint32_t control, record, align, invert, mix, select, store;
    int shift;
    unsigned bit;
};
inline constexpr RecordEnable record_enables[]{
    {0x32e591u, 0x32e593u, 0x32e596u, 0x32e599u, 0x32e59bu, 0x32e5a0u, 0x32e5a3u, 4, 0x10u},
    {0x32e5a6u, 0x32e5a8u, 0x32e5abu, 0x32e5adu, 0x32e5afu, 0x32e5b3u, 0x32e5b6u, 1, 8u},
    {0x32e5b9u, 0x32e5bbu, 0x32e5beu, 0x32e5c0u, 0x32e5c2u, 0x32e5c5u, 0x32e5c8u, -1, 4u},
    {0x32e5cbu, 0x32e5cdu, 0x32e5d0u, 0x32e5d3u, 0x32e5d5u, 0x32e5d8u, 0x32e5dau, -3, 2u},
    {0x32e5ddu, 0x32e5dfu, 0x32e5e2u, 0x32e5e5u, 0x32e5e7u, 0x32e5eau, 0x32e5ecu, -5, 1u},
};

struct RecordStatus {
    std::uint32_t test, branch, record, store;
    std::uint8_t status, flag;
};
inline constexpr RecordStatus record_statuses[]{
    {0x32e5f4u, 0x32e5f6u, 0x32e5f8u, 0x32e5fbu, 1u, 0x10u},
    {0x32e5ffu, 0x32e601u, 0x32e603u, 0x32e606u, 4u, 8u},
    {0x32e60au, 0x32e60cu, 0x32e60eu, 0x32e611u, 8u, 4u},
    {0x32e615u, 0x32e617u, 0x32e619u, 0x32e61cu, 0x10u, 2u},
    {0x32e61fu, 0x32e621u, 0x32e623u, 0x32e626u, 0x20u, 1u},
};

template<class Frame>
void record_control_word(Frame &p) {
    auto &g = p.gp;
    auto &flags = p.flags;
    g[eax] = p.read(0x32e629u, g[esi], 4);
    p.at(0x32e62bu); g[ecx] = 0xc00u;
    p.at(0x32e630u); g[eax] = flags.logic(g[eax] & g[ecx], 4);
    p.at(0x32e632u);
    if (flags.zf) {
        g[eax] = p.read(0x32e668u, g[ebp] + 8u, 4);
        modify(p, 0x32e66bu, g[eax], 4, [&](auto value) { return flags.logic(value & ~3u, 4); });
    } else {
        p.at(0x32e634u); flags.minus(g[eax], 0x400u, 4);
        p.at(0x32e639u);
        if (flags.zf) {
            g[eax] = p.read(0x32e65au, g[ebp] + 8u, 4);
            g[ecx] = p.read(0x32e65du, g[eax], 4);
            p.at(0x32e65fu); g[ecx] = flags.logic(g[ecx] & ~2u, 4);
            p.at(0x32e662u); g[ecx] = flags.logic(g[ecx] | g[ebx], 4);
            p.store(0x32e664u, g[eax], 4, g[ecx]);
            p.at(0x32e666u);
        } else {
            p.at(0x32e63bu); flags.minus(g[eax], 0x800u, 4);
            p.at(0x32e640u);
            if (flags.zf) {
                g[eax] = p.read(0x32e64eu, g[ebp] + 8u, 4);
                g[ecx] = p.read(0x32e651u, g[eax], 4);
                p.at(0x32e653u); g[ecx] = flags.logic(g[ecx] & ~1u, 4);
                p.at(0x32e656u); g[ecx] = flags.logic(g[ecx] | g[edi], 4);
                p.at(0x32e658u);
                p.store(0x32e664u, g[eax], 4, g[ecx]);
                p.at(0x32e666u);
            } else {
                p.at(0x32e642u); flags.minus(g[eax], g[ecx], 4);
                p.at(0x32e644u);
                if (flags.zf) {
                    g[eax] = p.read(0x32e646u, g[ebp] + 8u, 4);
                    modify(p, 0x32e649u, g[eax], 4, [&](auto value) { return flags.logic(value | 3u, 4); });
                    p.at(0x32e64cu);
                }
            }
        }
    }
    g[eax] = p.read(0x32e66eu, g[esi], 4);
    p.at(0x32e670u); g[ecx] = 0x300u;
    p.at(0x32e675u); g[eax] = flags.logic(g[eax] & g[ecx], 4);
    p.at(0x32e677u);
    if (flags.zf) {
        g[eax] = p.read(0x32e699u, g[ebp] + 8u, 4);
        g[ecx] = p.read(0x32e69cu, g[eax], 4);
        p.at(0x32e69eu); g[ecx] = flags.logic(g[ecx] & 0xffffffebu, 4);
        p.at(0x32e6a1u); g[ecx] = flags.logic(g[ecx] | 8u, 4);
        p.store(0x32e6a4u, g[eax], 4, g[ecx]);
        return;
    }
    p.at(0x32e679u); flags.minus(g[eax], 0x200u, 4);
    p.at(0x32e67eu);
    if (flags.zf) {
        g[eax] = p.read(0x32e68cu, g[ebp] + 8u, 4);
        g[ecx] = p.read(0x32e68fu, g[eax], 4);
        p.at(0x32e691u); g[ecx] = flags.logic(g[ecx] & 0xffffffe7u, 4);
        p.at(0x32e694u); g[ecx] = flags.logic(g[ecx] | 4u, 4);
        p.at(0x32e697u);
        p.store(0x32e6a4u, g[eax], 4, g[ecx]);
        return;
    }
    p.at(0x32e680u); flags.minus(g[eax], g[ecx], 4);
    p.at(0x32e682u);
    if (flags.zf) {
        g[eax] = p.read(0x32e684u, g[ebp] + 8u, 4);
        modify(p, 0x32e687u, g[eax], 4, [&](auto value) { return flags.logic(value & 0xffffffe3u, 4); });
        p.at(0x32e68au);
    }
}

template<class Frame>
void restore_record_control_word(Frame &p) {
    auto &g = p.gp;
    auto &flags = p.flags;
    constexpr RecordStatus disables[]{
        {0x32e70eu, 0x32e712u, 0, 0x32e714u, 0x10u, 1u},
        {0x32e717u, 0x32e71bu, 0, 0x32e71du, 8u, 4u},
        {0x32e720u, 0x32e724u, 0, 0x32e726u, 4u, 8u},
        {0x32e729u, 0x32e72du, 0, 0x32e72fu, 2u, 0x10u},
        {0x32e732u, 0x32e735u, 0, 0x32e737u, 1u, 0x20u},
    };
    for (const auto &mask : disables) {
        flags.logic(p.read(mask.test, g[eax] + 8u, 1) & mask.status, 1);
        p.at(mask.branch);
        if (!flags.zf)
            modify(p, mask.store, g[esi], 4, [&](auto value) { return flags.logic(value & ~unsigned(mask.flag), 4); });
    }
    g[ecx] = p.read(0x32e73au, g[eax], 4);
    p.at(0x32e73cu); g[ecx] = flags.logic(g[ecx] & 3u, 4);
    p.at(0x32e73fu); g[ecx] = flags.minus(g[ecx], 0, 4);
    p.at(0x32e742u); g[edx] = 0xfffff3ffu;
    p.at(0x32e747u);
    if (flags.zf)
        modify(p, 0x32e77au, g[esi], 4, [&](auto value) { return flags.logic(value & g[edx], 4); });
    else {
        p.at(0x32e749u); g[ecx] = flags.increment(g[ecx], 4, true);
        p.at(0x32e74au);
        if (flags.zf) {
            g[ecx] = p.read(0x32e768u, g[esi], 4);
            p.at(0x32e76au); g[ecx] = flags.logic(g[ecx] & ~0x800u, 4);
            p.at(0x32e770u); g[ecx] = flags.logic(g[ecx] | 0x400u, 4);
            p.store(0x32e776u, g[esi], 4, g[ecx]);
            p.at(0x32e778u);
        } else {
            p.at(0x32e74cu); g[ecx] = flags.increment(g[ecx], 4, true);
            p.at(0x32e74du);
            if (flags.zf) {
                g[ecx] = p.read(0x32e758u, g[esi], 4);
                p.at(0x32e75au); g[ecx] = flags.logic(g[ecx] & ~0x400u, 4);
                p.at(0x32e760u); g[ecx] = flags.logic(g[ecx] | 0x800u, 4);
                p.at(0x32e766u);
                p.store(0x32e776u, g[esi], 4, g[ecx]);
                p.at(0x32e778u);
            } else {
                p.at(0x32e74fu); g[ecx] = flags.increment(g[ecx], 4, true);
                p.at(0x32e750u);
                if (flags.zf) {
                    modify(p, 0x32e752u, g[esi] + 1u, 1, [&](auto value) { return flags.logic(value | 0xcu, 1); });
                    p.at(0x32e756u);
                }
            }
        }
    }
    g[ecx] = p.read(0x32e77cu, g[eax], 4);
    p.at(0x32e77eu); g[ecx] = flags.right(g[ecx], 2, 4, false);
    p.at(0x32e781u); g[ecx] = flags.logic(g[ecx] & 7u, 4);
    p.at(0x32e784u); g[ecx] = flags.minus(g[ecx], 0, 4);
    p.at(0x32e787u);
    if (flags.zf) {
        g[ecx] = p.read(0x32e79fu, g[esi], 4);
        p.at(0x32e7a1u); g[ecx] = flags.logic(g[ecx] & g[edx], 4);
        p.at(0x32e7a3u); g[ecx] = flags.logic(g[ecx] | 0x300u, 4);
        p.store(0x32e7a9u, g[esi], 4, g[ecx]);
        return;
    }
    p.at(0x32e789u); g[ecx] = flags.increment(g[ecx], 4, true);
    p.at(0x32e78au);
    if (flags.zf) {
        g[ecx] = p.read(0x32e793u, g[esi], 4);
        p.at(0x32e795u); g[ecx] = flags.logic(g[ecx] & g[edx], 4);
        p.at(0x32e797u); g[ecx] = flags.logic(g[ecx] | 0x200u, 4);
        p.at(0x32e79du);
        p.store(0x32e7a9u, g[esi], 4, g[ecx]);
        return;
    }
    p.at(0x32e78cu); g[ecx] = flags.increment(g[ecx], 4, true);
    p.at(0x32e78du);
    if (flags.zf) {
        modify(p, 0x32e78fu, g[esi], 4, [&](auto value) { return flags.logic(value & g[edx], 4); });
        p.at(0x32e791u);
    }
}

template<bool Literal, class State, class Read64, class Spill, class ReadStatus, class Clear, class Raise>
void exception_record(State &state, Read64 read64, Spill spill, ReadStatus read_status, Clear clear, Raise raise) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(0x32e511u, g[ebp]);
    p.at(0x32e512u); g[ebp] = g[esp];
    const auto record_argument = g[ebp] + 8u;
    const auto mask_argument = g[ebp] + 0x10u;
    g[ecx] = p.read(0x32e514u, record_argument, 4);
    p.at(0x32e517u); g[eax] = flags.logic(0, 4);
    p.store(0x32e519u, g[ecx] + 4u, 4, g[eax]);
    g[ecx] = p.read(0x32e51cu, record_argument, 4);
    p.store(0x32e51fu, g[ecx] + 8u, 4, g[eax]);
    g[ecx] = p.read(0x32e522u, record_argument, 4);
    p.push(0x32e525u, g[ebx]);
    p.at(0x32e526u); g[ebx] = flags.logic(0, 4);
    p.store(0x32e528u, g[ecx] + 0xcu, 4, g[eax]);
    g[ecx] = (g[ecx] & 0xffffff00u) | p.read(0x32e52bu, mask_argument, 1);
    p.push(0x32e52eu, g[esi]);
    p.at(0x32e52fu); g[ebx] = flags.increment(g[ebx], 4, false);
    for (const auto &cause : record_causes) {
        p.at(cause.test); flags.logic(g[ecx] & cause.exception, 1);
        if (cause.test == 0x32e530u) p.push(0x32e533u, g[edi]);
        p.at(cause.branch);
        if (!flags.zf) {
            g[eax] = p.read(cause.record, record_argument, 4);
            modify(p, cause.flags, g[eax] + 4u, 4, [&](auto value) { return flags.logic(value | cause.cause, 4); });
            p.store(cause.status, mask_argument, 4, cause.code);
        }
    }
    g[esi] = p.read(0x32e58eu, g[ebp] + 0xcu, 4);
    for (const auto &bit : record_enables) {
        g[ecx] = p.read(bit.control, g[esi], 4);
        g[eax] = p.read(bit.record, record_argument, 4);
        p.at(bit.align);
        g[ecx] = bit.shift > 0 ? flags.shift(g[ecx], unsigned(bit.shift), 4) :
                                 flags.right(g[ecx], unsigned(-bit.shift), 4, false);
        p.at(bit.invert); g[ecx] = ~g[ecx];
        g[ecx] = flags.logic(g[ecx] ^ p.read(bit.mix, g[eax] + 8u, 4), 4);
        if (bit.bit == 0x10u) p.push(0x32e59eu, 2u);
        if (bit.bit == 8u) g[edi] = p.pop(0x32e5b2u);
        p.at(bit.select); g[ecx] = flags.logic(g[ecx] & bit.bit, 4);
        modify(p, bit.store, g[eax] + 8u, 4, [&](auto value) { return flags.logic(value ^ g[ecx], 4); });
    }
    p.call(0x32e5efu, 0x32e5f4u, 0x32ecd2u, read_status);
    for (const auto &bit : record_statuses) {
        p.at(bit.test); flags.logic(g[eax] & bit.status, 1);
        p.at(bit.branch);
        if (!flags.zf) {
            auto &record = g[bit.status == 0x20u ? eax : ecx];
            record = p.read(bit.record, record_argument, 4);
            modify(p, bit.store, record + 0xcu, 4, [&](auto value) { return flags.logic(value | bit.flag, 4); });
        }
    }
    record_control_word(p);
    g[eax] = p.read(0x32e6a6u, record_argument, 4);
    g[ecx] = p.read(0x32e6a9u, g[ebp] + 0x14u, 4);
    p.at(0x32e6acu); g[ecx] = flags.shift(g[ecx], 5, 4);
    g[ecx] = flags.logic(g[ecx] ^ p.read(0x32e6afu, g[eax], 4), 4);
    p.at(0x32e6b1u); g[ecx] = flags.logic(g[ecx] & 0x1ffe0u, 4);
    modify(p, 0x32e6b7u, g[eax], 4, [&](auto value) { return flags.logic(value ^ g[ecx], 4); });
    g[eax] = p.read(0x32e6b9u, record_argument, 4);
    modify(p, 0x32e6bcu, g[eax] + 0x20u, 4, [&](auto value) { return flags.logic(value | g[ebx], 4); });
    g[eax] = p.read(0x32e6bfu, record_argument, 4);
    g[ecx] = p.read(0x32e6c2u, g[eax] + 0x20u, 4);
    p.at(0x32e6c5u); g[ecx] = flags.logic(g[ecx] & 0xffffffe3u, 4);
    p.at(0x32e6c8u); g[ecx] = flags.logic(g[ecx] | g[edi], 4);
    p.store(0x32e6cau, g[eax] + 0x20u, 4, g[ecx]);
    g[eax] = p.read(0x32e6cdu, g[ebp] + 0x18u, 4);
    load_double(p, 0x32e6d0u, g[eax], read64);
    g[eax] = p.read(0x32e6d2u, record_argument, 4);
    spill_double(p, 0x32e6d5u, g[eax] + 0x10u, spill);
    g[eax] = p.read(0x32e6d8u, record_argument, 4);
    modify(p, 0x32e6dbu, g[eax] + 0x60u, 4, [&](auto value) { return flags.logic(value | g[ebx], 4); });
    g[eax] = p.read(0x32e6deu, record_argument, 4);
    g[ecx] = p.read(0x32e6e1u, g[eax] + 0x60u, 4);
    p.at(0x32e6e4u); g[ecx] = flags.logic(g[ecx] & 0xffffffe3u, 4);
    p.at(0x32e6e7u); g[ecx] = flags.logic(g[ecx] | g[edi], 4);
    g[edi] = p.read(0x32e6e9u, g[ebp] + 0x1cu, 4);
    p.store(0x32e6ecu, g[eax] + 0x60u, 4, g[ecx]);
    load_double(p, 0x32e6efu, g[edi], read64);
    g[eax] = p.read(0x32e6f1u, record_argument, 4);
    spill_double(p, 0x32e6f4u, g[eax] + 0x50u, spill);
    p.call(0x32e6f7u, 0x32e6fcu, 0x32ecddu, clear);
    p.at(0x32e6fcu); g[eax] = record_argument;
    p.push(0x32e6ffu, g[eax]);
    p.push(0x32e700u, g[ebx]);
    p.push(0x32e701u, 0u);
    p.at(0x32e703u); state.push(0x32e703u, physics_step_detail::r(state.memory, mask_argument, 4));
    p.call(0x32e706u, 0x32e70bu, 0x2dbf1eu, raise);
    g[eax] = p.read(0x32e70bu, record_argument, 4);
    restore_record_control_word(p);
    load_double(p, 0x32e7abu, g[eax] + 0x50u, read64);
    spill_double(p, 0x32e7aeu, g[edi], spill);
    g[edi] = p.pop(0x32e7b0u);
    g[esi] = p.pop(0x32e7b1u);
    g[ebx] = p.pop(0x32e7b2u);
    g[ebp] = p.pop(0x32e7b3u);
    p.ret(0x32e7b4u, 0);
}
} // namespace halo2::native_tu15_crt_exception
