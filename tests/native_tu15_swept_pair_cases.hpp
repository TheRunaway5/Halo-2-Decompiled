#pragma once
#include "halo2/source_runtime_memory.hpp"

namespace swept_test {
using Word = std::uint32_t;
constexpr Word shape = 0x14000000, child = shape + 0x100, points = shape + 0x200;
constexpr Word table = 0x41c3d0, child_table = 0x461fe0;
constexpr Word route = 0x307988, masks = 0x3079a4;
constexpr Word support[]{0x3077f0, 0x2e7d90, 0x306790};
constexpr Word features[]{0x3079c0, 0x3070f0, 0x3067d0};
constexpr Word center[]{0x3077c0, 0x2e7e10, 0x306750};
enum class Fault { none, child_owner, child_data, alias, zero, branch, sign, threshold };

template<class Number>
void prepare(halo2::SourceRuntimeMemory &bank, Word seed, Number number, Fault fault = Fault::none,
             Word alias = 0) {
    using A = halo2::SourceRuntimeMemory::Access;
    const auto mount = [&](Word address, Word bytes) {
        bank.mount(address, std::vector<std::byte>(bytes), A::ReadWrite, "swept shape");
    };
    const auto put = [&](Word address, Word value) { bank.write(address, std::as_bytes(std::span(&value, 1))); };
    const Word mode = seed % 3;
    mount(shape, 0x34);
    put(shape, table);
    put(shape + 0x30, child);
    mount(child, 0x38);
    put(child, child_table);
    for (Word i = 0; i < 4; ++i) {
        put(shape + 16 + 4*i, number());
        put(child + 16 + 4*i, number());
        put(child + 32 + 4*i, number());
    }
    for (Word slot : {0x14u,0x30u,0x34u,0x38u,0x3cu}) mount(table + slot, 4);
    put(table + 0x14, 0xab4b0);
    put(table + 0x30, 0x2e5db0);
    put(table + 0x34, 0x2e5e20);
    put(table + 0x38, 0x2e5da0);
    put(table + 0x3c, 0x1cb030);
    for (Word slot : {0x30u,0x34u,0x38u}) mount(child_table + slot, 4);
    put(child_table + 0x30, fault == Fault::child_owner ? 0x777777 : support[mode]);
    put(child_table + 0x34, features[mode]);
    put(child_table + 0x38, center[mode]);
    if (fault != Fault::threshold) mount(0x46a0e8, 4);
    if (mode == 0) {
        const Word count = 1 + seed / 3 % 8;
        const Word length = fault == Fault::child_data ? 40 : count * 48;
        put(child + 0x30, fault == Fault::alias ? alias : points);
        put(child + 0x34, fault == Fault::zero ? 0 : count);
        mount(points, length);
        for (Word i = 0; i < length; i += 4) put(points + i, number());
        constexpr Word paths[]{0x3078dd,0x307904,0x30791c,0x307925,0x3078bf,0x3078e6,0x3078b0};
        constexpr std::uint8_t codes[]{0,0,1,6,2,6,6,6,3,6,6,6,6,4,5};
        for (Word i = 0; i < std::size(paths); ++i) {
            mount(route + 4*i, 4);
            put(route + 4*i, fault == Fault::branch && i == 4 ? paths[1] : paths[i]);
        }
        for (Word i = 1; i < std::size(codes); ++i) {
            mount(masks + i, 1);
            bank.write(masks + i, std::as_bytes(std::span(codes + i, 1)));
        }
    } else if (mode == 2 && fault != Fault::sign) {
        mount(0x41d2f0, 128);
        for (Word i = 0; i < 128; i += 4) put(0x41d2f0 + i, number());
    }
}
} // namespace swept_test
