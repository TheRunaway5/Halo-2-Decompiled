// Validate native TU1.5 sound SDK alloc_mapping_range (38A407).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_alloc_mapping_range.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_alloc_mapping_range_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_383d40(WorldState &s) {
    log_call(mix(entry_hash(s, 0x383d40u), 0x38a463u));
    s.pop();
    const std::uint32_t node = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    s.gp[0] = node;
}
static void run_38a2dd(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38a2ddu), 0x38a480u));
    s.pop();
    const std::uint32_t entry = r(s.memory, s.gp[4], 4);
    const std::uint32_t start = r(s.memory, s.gp[4] + 4u, 2);
    const std::uint32_t count = r(s.memory, s.gp[4] + 8u, 2);
    const std::uint32_t after = r(s.memory, s.gp[4] + 12u, 4);
    s.gp[4] += 16u;
    const std::uint32_t next = r(s.memory, after, 4);
    w(s.memory, s.observe, 0x38a2ddu, entry, 4, next);
    w(s.memory, s.observe, 0x38a2ddu, entry + 4u, 4, after);
    w(s.memory, s.observe, 0x38a2ddu, next + 4u, 4, entry);
    w(s.memory, s.observe, 0x38a2ddu, after, 4, entry);
    w(s.memory, s.observe, 0x38a2ddu, entry + 8u, 2, start);
    w(s.memory, s.observe, 0x38a2ddu, entry + 0xau, 2, count);
    w(s.memory, s.observe, 0x38a2ddu, entry + 0xcu, 4, 0u);
    s.gp[0] = entry;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x383d40u) { run_383d40(s); return; }
    if (target == 0x38a2ddu) { run_38a2dd(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 32u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t pool = 0x30001000u;
    const std::uint32_t ctr = 0x30001800u;
    const std::uint32_t n1 = 0x30002000u;
    const std::uint32_t n2 = 0x30002020u;
    const std::uint32_t n3 = 0x30002040u;
    const std::uint32_t spare = 0x30002060u;
    fill_words(m, pool, 0x10u, rng);
    fill_words(m, n1, 0x20u, rng);
    c.abi.gp[1] = pool;
    m.put(pool + 0x1cu, ctr);
    m.put(ctr, 100u);
    m.put(pool + 0xcu, spare);
    m.put(pool + 0x10u, spare);
    m.put(spare, pool + 0xcu);
    m.put(spare + 4u, pool + 0xcu);

    const std::uint32_t head = pool + 4u;
    const unsigned shape = n % 7u;
    m.put(stack + 4u, std::uint32_t(rng()));
    if (shape == 0u) {
        m.put(pool + 0x18u, 0u);
        m.put(stack + 8u, 4u);
    } else if (shape == 1u) {
        m.put(pool + 0x18u, n1);
        m.put(n1 + 0xau, 4u, 2);
        m.put(stack + 8u, 8u); // largest too small
    } else if (shape == 2u) {
        m.put(pool + 0x18u, n1);
        m.put(n1 + 0xau, 16u, 2);
        m.put(head, head);
        m.put(head + 4u, head); // empty active list
        m.put(stack + 8u, 4u);
    } else if (shape == 3u) {
        m.put(pool + 0x18u, n1);
        m.put(head, n1); m.put(head + 4u, n1);
        m.put(n1, head); m.put(n1 + 4u, head);
        m.put(n1 + 0xau, 16u, 2); m.put(n1 + 0xcu, 1u); // all in-use
        m.put(stack + 8u, 4u);
    } else {
        m.put(head, n1); m.put(head + 4u, n3);
        m.put(n1, n2); m.put(n1 + 4u, head);
        m.put(n2, n3); m.put(n2 + 4u, n1);
        m.put(n3, head); m.put(n3 + 4u, n2);
        m.put(n1 + 8u, 0u, 2);  m.put(n1 + 0xau, 20u, 2); m.put(n1 + 0xcu, 0u);
        m.put(n2 + 8u, 20u, 2); m.put(n2 + 0xau, 12u, 2); m.put(n2 + 0xcu, (shape == 4u) ? 1u : 0u);
        m.put(n3 + 8u, 32u, 2); m.put(n3 + 0xau, 8u, 2);  m.put(n3 + 0xcu, 0u);
        m.put(pool + 0x18u, n1);
        m.put(stack + 8u, (shape == 5u) ? 8u : ((shape == 6u) ? 20u : 15u));
    }
    if ((n % 31u) == 30u && shape >= 4u) m.denied_write = ctr;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a407(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_38a407(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_ALLOC_MAPPING_RANGE");
    std::mt19937 rng(0x38a407u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
