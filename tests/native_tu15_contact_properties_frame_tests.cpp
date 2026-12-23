#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_contact_properties_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, pair_data = 0x62000000u, left_body = 0x62001000u;
constexpr Word right_body = 0x62002000u, pool = 0x64000000u, records = 0x65000000u;
constexpr Word grown = 0x66000000u, sub = 0x67000000u, members = 0x68000000u;

// Check the complete child ABI, including the return word. Returning children
// are allowed to clobber volatile registers and replace the caller's table.
void child(WorldState &s, Word pc, Word args, Word clean) {
    auto h = entry_hash(s, pc);
    for (Word i = 0; i <= args; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += clean;
    s.gp[0] = policy;
    s.gp[1] = ~pc;
    s.gp[2] = pc;
}
void run_1d3fc0(WorldState &s) { child(s, 0x1d8880, 8, 8); }
void run_2295f0(WorldState &s) {
    const auto member = s.gp[7] & 0xffff;
    child(s, 0x22def0, 4, 4);
    if ((policy & 8) && !member)
        w(s.memory, s.observe, 0x22def0, members + 64 + 2, 2, 1);
    s.gp[0] = 0xabcdef00u | Word(member == policy % 5);
}
void run_1d40b0(WorldState &s) {
    child(s, 0x1d8970, 8, 8);
    const auto count = r(s.memory, left_body + 0x8c, 4);
    w(s.memory, s.observe, 0x1d8970, left_body + 0x8c, 4, count - 1);
}
void run_2df710(WorldState &s) {
    child(s, 0x2e31e0, 12, 0);
    w(s.memory, s.observe, 0x2e31e0, left_body + 0x88, 4, grown);
}
void run_1d2df0(WorldState &s) {
    const auto dest = s.gp[0];
    child(s, 0x1d76b0, 36, 36);
    w(s.memory, s.observe, 0x1d76b0, dest + 68, 1, policy % 3 ? 0x20 : 0);
}
void run_1dc1a0(WorldState &s) { child(s, 0x1e0a60, 12, 12); }
#include "observed.inc"

Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 41 == 0 ? ~0u : n;
    for (Word i = 0; i < 224; i += 4) c.memory.put(stack - 128 + i, rng());
    c.memory.put(pool + 0x44, records);
    return top;
}
void properties(Case &c, Word body, Word key, Word n) {
    const Word data = body + 256;
    c.memory.put(body + 0x30, data);
    c.memory.put(body + 0x34, n % 5 ? n % 4 : ~0u);
    for (Word i = 0; i < 4; ++i) {
        c.memory.put(data + 8 * i, (n / 3) % 4 == i ? key : key + 1);
        c.memory.put(data + 8 * i + 4, 0x12340001u + i);
    }
}
Word notify_case(Case &c, std::mt19937 &rng, Word n) {
    const auto top = setup(c, rng, n);
    auto &m = c.memory;
    m.put(top + 4, pair_data);
    m.put(pair_data + 8, left_body);
    m.put(pair_data + 12, n % 17 ? right_body : left_body);
    m.put(pair_data + 16, n & 1 ? left_body : right_body);
    m.put(0x52be5c, pool);
    properties(c, left_body, 0x2001, n);
    properties(c, right_body, 0x2001, n + 1);
    for (Word i = 0; i <= 4; ++i) m.put(records + 160 * i + 4, n / 2 + i, 1);
    constexpr Word faults[] = {0x52be5c, pair_data + 12, left_body + 256, right_body + 0x34, pool + 0x44};
    return faults[n % 5];
}
Word find_case(Case &c, std::mt19937 &rng, Word n) {
    const auto top = setup(c, rng, n);
    c.abi.gp[0] = left_body;
    auto &m = c.memory;
    m.put(left_body + 32, n % 7 ? 0x99440001u : ~0u);
    m.put(0x52d690, sub);
    m.put(0x52d68c, pool);
    m.put(sub + 0x44, members);
    m.put(members + 64 + 2, n % 13 ? n % 8 : 0xffff, 2);
    for (Word i = 0; i < 8; ++i) m.put(members + 64 + 4 * i + 4, 0x99880000u | i);
    constexpr Word faults[] = {0x52d690, 0x52d68c, members + 66, members + 68, left_body + 32};
    return n % 6 ? faults[n % 5] : top + 4;
}
Word append_case(Case &c, std::mt19937 &rng, Word n) {
    const Word top = setup(c, rng, n);
    const Word count = n % 3 ? 28 + n % 4 : n % 28;
    auto &m = c.memory;
    m.put(top + 4, left_body);
    m.put(top + 32, right_body);
    m.put(left_body + 8, 0x14000001u);
    m.put(left_body + 0x8c, count);
    m.put(left_body + 0x90, ((n & 1) ? count + 4 : count / 2) | (rng() & 0x80000000u));
    m.put(left_body + 0x88, records);
    m.put(left_body + 0x70, members);
    m.put(0x4ecbd0, sub);
    m.put(sub + 0x44, pool);
    m.put(pool + 15, n % 5 ? n & 32 : n & 15, 1);
    m.put(0x45695c, n % 19 ? 0x7f7fffff : 0x7fc12345);
    properties(c, right_body, 0x2002, n + 3);
    for (Word i = 0; i <= count; ++i) {
        const Word value = n % 7 ? 0x40100000u - i * 65536 : rng();
        m.put(records + 72 * i + 48, value);
        m.put(records + 72 * i + 68, rng(), 1);
        m.put(grown + 72 * i + 68, rng(), 1);
    }
    constexpr Word faults[] = {left_body + 0x88, left_body + 0x8c, 0x4ecbd0, 0x45695c, records + 48, right_body + 0x34};
    return faults[n % 6];
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, world::run_27e2d0, world::notify_pair,
                                   notify_case, 0x281d40);
        sites += exercise_observed(count, totals, selected, world::run_1d8e50, world::find_member,
                                   find_case, 0x1dd710);
        sites += exercise_observed(count, totals, selected, world::run_1d3df0, world::append_contact,
                                   append_case, 0x1d86b0);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
