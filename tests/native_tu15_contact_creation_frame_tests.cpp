#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_contact_creation_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080000u, manager = 0x62000000u, event = 0x62000100u;
constexpr Word first = 0x63000000u, second = 0x63000100u, properties = 0x63000200u, point = 0x63000300u;
constexpr Word left = 0x64000000u, right = 0x64000100u, listener = 0x65000000u;
constexpr Word velocity = 0x66000000u, output = 0x67000000u, row = 0x67000100u;
constexpr Word table = 0x68000000u, world_owner = 0x69000000u, callbacks = 0x6a000000u;

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected contact tail call");
    const bool caller_clean = target == 0x322440u || target == 0x31fe70u;
    const bool pair = caller_clean || target == 0x325f80u || target == 0x7010u;
    auto h = mix(entry_hash(s, target), site);
    const auto word = [&](Word offset) { return r(s.memory, s.gp[4] + offset, 4); };
    const auto put = [&](Word at, Word value) { w(s.memory, s.observe, site, at, 4, value); };
    const Word one = word(4), two = pair ? word(8) : 0;
    log_call(mix(mix(mix(h, word(0)), one), two));
    if (policy == 255) throw std::runtime_error("Interrupted contact callback");
    if (target == 0x325f80u) {
        put(one, output);
        put(two, row);
    } else if (target == 0x7010u) {
        for (unsigned i = 0; i < 4; ++i)
            put(two + i * 4, r(s.memory, velocity + (site == 0x31f242u ? 0 : 16) + i * 4, 4));
        if (policy & 16) put(first + 12, first + 0x40);
    } else if (caller_clean) {
        put(two + 16, target == 0x31fe70u ? one : 0);
        if (policy & 8) put(two + 32, 1);
        if (policy & 32) put(two + 28, 0x7fc12345u);
    } else if (target == 0x7020u || target == 0x7028u) {
        // A callback can clear itself or replace the whole backing list.
        const auto offset = site == 0x31e8e0u ? 0xb4u : 0x60u;
        if (policy & 2) put(left + offset, callbacks + 64);
        if (policy & 4) put(r(s.memory, left + offset, 4) + 4 * s.gp[7], 0);
        if (policy & 8) put(left + offset + 4, 2);
    } else if (target != 0x317350u && target != 0x7030u) {
        throw std::runtime_error("Unrecognized contact fixture call");
    }
    s.pop();
    if (!caller_clean) s.gp[4] += pair ? 8 : 4;
    s.gp[0] = 0xbeef0123u;
    s.gp[1] ^= 0xcafed00du;
    s.gp[2] += 17;
    s.flags.logic(policy, 4);
}

#include "observed.inc"

void init(Case &c, std::mt19937 &rng, Word n) {
    random_abi(rng, c, stack);
    c.full_observation = true;
    c.policy = n >= 128 && n % 17 == 0 ? 255 : n & 63;
    c.memory.put(stack - 0x100, rng());
    c.memory.put(stack, rng());
}

Word list_case(Case &c, std::mt19937 &rng, Word n) {
    init(c, rng, n);
    c.memory.put(stack + 4, left);
    c.memory.put(stack + 8, event);
    c.memory.put(event + 16, rng());
    for (Word offset : {0x60u, 0xb4u}) {
        c.memory.put(left + offset, callbacks);
        c.memory.put(left + offset + 4, n == 14 ? 5u : n % 8);
    }
    c.memory.put(listener, table);
    c.memory.put(table, 0x7020);
    c.memory.put(table + 8, 0x7028);
    for (unsigned i = 0; i < 24; ++i)
        c.memory.put(callbacks + i * 4, i % 3 == 1 || (n % 7 == 3 && !i) ? 0u : listener);
    return callbacks;
}
Word creation_case(Case &c, std::mt19937 &rng, Word n) {
    init(c, rng, n);
    auto &m = c.memory;
    c.abi.gp[1] = manager;
    m.put(stack + 4, first); m.put(stack + 8, second);
    m.put(stack + 12, properties); m.put(stack + 16, point);
    for (Word i = 0; i < 0x90; i += 4) m.put(stack - 0x90 + i, rng());
    m.put(manager, table); m.put(manager + 8, world_owner);
    m.put(manager + 0xa4, n % 9 == 0 ? 251u : n % 5 == 0 ? 250u : n % 3);
    const auto finite = [&] {return u(float(int(rng() % 4097) - 2048) / 128.f);};
    for (auto body : {first, second}) {
        m.put(body + 12, n & (body == first ? 1 : 2) ? body + 0x40 : 0);
        m.put(body + 0x4c, 0);
        m.put(body + 0x20, body == first ? left : right);
        m.put(body + 0x60, body == first ? left : right);
    }
    m.put(properties + 0x30, finite());
    for (Word i = 0; i < 32; i += 4) {
        m.put(point + i, finite()); m.put(velocity + i, finite());
        m.put(output + i, rng()); m.put(row + i, rng());
    }
    for (auto entity : {left, right}) {
        m.put(entity + 0x3c, entity + 0x80);
        m.put(entity + 0x4c, finite()); m.put(entity + 0x50, finite());
        m.put(entity + 0x64, n & (entity == left ? 2 : 4));
        m.put(entity + 0x80, table); m.put(entity + 0xac, finite());
    }
    m.put(table + 8, 0x7030u); m.put(table + 0x58, 0x7010u);
    for (auto address : {0x46a35cu, 0x41f118u, 0x46a0d0u, 0x46a16cu}) m.put(address, finite());
    return row;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, world::run_31f1b0, world::create, creation_case, 0x322d20u);
        sites += exercise_observed(count, totals, selected, world::run_31e8b0, world::world, list_case, 0x322440u);
        sites += exercise_observed(count, totals, selected, world::run_31c2e0, world::body, list_case, 0x31fe70u);
        sites += exercise_observed(count, totals, selected, world::run_31e7d0, world::constraint, list_case, 0x322360u);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
