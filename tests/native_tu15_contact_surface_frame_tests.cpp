#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_contact_surface_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, first = 0x62000000u, second = 0x62001000u;
constexpr Word array = 0x65000000u, owners = 0x66000000u;
constexpr Word bank = 0x67000000u, entries = 0x68000000u;
constexpr Word definition = 0x69000000u, shape = 0x6a000000u, table = 0x70000000u;

// The reference and replacement both stop at the real child ABI.
void child(WorldState &s, Word pc, Word size) {
    auto h = entry_hash(s, pc);
    for (Word i = 0; i <= size; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += size;
}
constexpr Word contact = 0x63000000u, object = 0x63001000u, other = 0x63002000u;
constexpr Word outputs = 0x64000000u, surface = 0x7ffe0000u, material = 0x73000000u;
constexpr Word data = 0x72000000u;

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || target != 0xabc010u) throw std::logic_error("Unexpected virtual call");
    child(s, target, 0);
    const Word mode = policy % 16;
    switch (site) {
        case 0x18460e: s.gp[0] = policy & 1u ? 0x17 : 9; break;
        case 0x18461d: s.gp[0] = mode < 5 ? 0x18 : 8; break;
        case 0x27e68d: s.gp[0] = mode & 1u ? 0x18 : 6; break;
        case 0x27e69c: s.gp[0] = mode == 6 ? 7 : 0x18; break;
        case 0x27e6af: s.gp[0] = mode == 9 || !(mode & 1u) ? 0xabcd000fu : 0x18; break;
        default: throw std::logic_error("Unexpected dispatch site");
    }
    s.gp[1] = ~s.gp[1];
    s.gp[2] = site;
    s.xmm[0] = _mm_set1_ps(-17.f);
}
void run_1f1de0(WorldState &s) {
    const auto first_call = r(s.memory, s.gp[4], 4) == 0x185a30;
    child(s, 0x1f66d0, 0);
    constexpr Word index[] = {2, 0xffff, 0x8001, 3, 0};
    w(s.memory, s.observe, 0x1f66d0, s.gp[0], 2, first_call ? index[policy % 16] : 0x4321);
}
void run_1d2c70(WorldState &s) {
    child(s, 0x1d7530, 0);
    s.gp[0] = policy % 16 == 9 ? ~0u : 0xbbaa0001u;
}
void run_31b950(WorldState &s) {
    auto h = entry_hash(s, 0x31f4e0);
    for (Word i = 0; i <= 12; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    s.pop();
    s.gp[0] ^= 0xf0000000u;
}
#include "observed.inc"

Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 41 == 0 ? ~0u : n;
    auto &m = c.memory;
    for (Word offset = 0; offset < 160; offset += 4) m.put(stack - 96 + offset, rng());
    m.put(table + 0x14, 0xabc010u);
    m.put(0x52be5c, array);
    m.put(array + 0x44, owners);
    return top;
}

Word surface_case(Case &c, std::mt19937 &rng, Word n) {
    const auto top = setup(c, rng, n);
    auto &m = c.memory;
    const Word mode = n % 16;
    c.abi.gp[0] = mode == 8 ? 0 : object;
    c.abi.gp[1] = first;
    c.abi.gp[3] = n % 9 == 1 ? top - 8 : outputs;
    m.put(top + 4, n % 19 == 2 ? top - 4 : outputs + 4);
    m.put(top + 8, n % 19 == 4 ? outputs + 4 : outputs + 8);
    for (Word i = 0; i != 12; i += 4) m.put(outputs + i, rng());
    m.put(first + 0x30, second);
    for (auto addr : {first, second}) {
        m.put(addr, table);
        m.put(addr + 8, mode == 5 ? surface : mode == 6 ? 0xffff0040u : mode == 7 ? 0 : 16);
    }
    for (auto addr : {surface, 0xffff0040u}) {
        m.put(addr + 6, rng(), 2);
        m.put(addr + 12, rng());
        m.put(addr + 16, rng());
    }
    m.put(0x4ecc1c, data);
    m.put(data + 0x150, 3);
    m.put(data + 0x154, material);
    for (auto addr : {0u, material, material + 0xb4 * 2}) {
        m.put(addr + 0x1c, rng());
        m.put(addr + 0x20, rng());
    }
    m.put(owners + 160 + 8, 0xbeef0002u);
    m.put(0x4ecbd0, bank);
    m.put(bank + 0x44, entries);
    m.put(entries + 24 + 3, mode == 10 ? 7 : mode == 11 || mode == 12 ? 12 : 0, 1);
    m.put(entries + 24 + 8, definition);
    m.put(definition, 0xcdcd0002u);
    m.put(definition + 0x10a, n & 1 ? 0xff : 0x7b, 1);
    m.put(0x4f0414, shape);
    m.put(shape + 32 + 8, data);
    m.put(data + 0x280, rng());
    m.put(data + 0xf0, rng());
    m.put(object + 0x4c, rng());
    m.put(object + 0x50, rng());
    m.put(0x55d728, rng(), 2);
    m.put(0x46a0d0, n % 8 ? rng() : 0x7f800001u);
    constexpr Word missing[] = {table + 0x14, 0x1c, data + 0x150, 0x4ecbd0, outputs,
                                definition + 0x10a, 0x55d728, object + 0x50};
    return missing[n % 8];
}

Word contact_case(Case &c, std::mt19937 &rng, Word n) {
    const auto top = setup(c, rng, n);
    auto &m = c.memory;
    const Word mode = n % 16;
    m.put(top + 4, contact);
    m.put(contact + 4, rng());
    m.put(contact + 8, first);
    m.put(contact + 12, second);
    m.put(contact + 16, rng());
    for (auto addr : {first, second}) {
        const bool left = addr == first;
        const auto node = left ? object : other;
        const auto detail = left ? shape : shape + 0x100;
        const Word length = (n / (left ? 13 : 5)) % 4;
        m.put(addr, detail);
        for (Word i = 0; i < length; ++i)
            m.put(addr + i * 0x80 + 12, addr + (i + 1) * 0x80);
        const Word last = addr + length * 0x80;
        m.put(last + 12, 0);
        m.put(last + 0x18, mode == (left ? 0 : 1) ? 2 : 1);
        m.put(last + 0x20, mode == (left ? 2 : 3) ? 0 : node);
        m.put(node + 0x48, mode == (left ? 4 : 5) ? 0 : 1, 1);
        m.put(detail, table);
        m.put(detail + 0x1a, mode == 8 ? 0x40 : 0xe0, 1);
        m.put(detail + 0x1b, mode == 10 ? 0 : 0x80, 1);
    }
    for (Word i : {1u, 0xffffu})
        m.put(owners + 160 * i + 4, mode == 7 ? 1u << 18 : 0xaaaa0000u);
    for (Word i = 0; i != 16; i += 4) m.put(0x56e6c0 + i, rng());
    m.put(0x56e6d0, (rng() & ~1u) | (n & 1u));
    constexpr Word missing[] = {first + 12, table + 0x14, contact + 8, object + 0x48, 0x56e6c4,
                                0x56e6d0, owners + 164};
    return missing[n % 7];
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, world::run_184600, world::surface_values,
                                   surface_case, 0x185a00);
        sites += exercise_observed(count, totals, selected, world::run_27e610, world::shape_contact,
                                   contact_case, 0x282080);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
