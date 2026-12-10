// Validate native TU1.5 departure roster machine-slot assignment (19DD10).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_departure_roster_machine_assign.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_departure_roster_machine_assign_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void stub_19dc50(WorldState &s) {
    const auto hash = entry_hash(s, 0x19dc50u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("find slot fault");
    const std::uint32_t id_ptr = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t id0 = r(s.memory, id_ptr, 4);
    std::mt19937_64 random(hash);
    if (policy == 4u || (id0 & 1u) != 0u) {
        s.gp[0] = 0xffffffffu;
    } else {
        s.gp[0] = id0 & 0xfu;
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall ret 4 + return addr
}

void stub_19dbf0(WorldState &s) {
    const auto hash = entry_hash(s, 0x19dbf0u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("alloc slot fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x19dbf0u, kScratch, 4, acc ^ s.gp[2] ^ s.gp[7] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random()) & 0xfu;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_19dc50(WorldState &s) { stub_19dc50(s); }
static void run_19dbf0(WorldState &s) { stub_19dbf0(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t pmap = 0x20020100u;
    constexpr std::uint32_t ptbl = 0x20021000u;
    constexpr std::uint32_t pdata = 0x20022000u;
    constexpr std::uint32_t dep_tbl = 0x20028000u;
    constexpr std::uint32_t pstride = 0x40u;

    for (std::uint32_t at = stack - 0x180u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x19de20u);
    m.put(stack + 4u, dep_tbl);

    m.put(0x4f54f0u, pmap);
    // Map machine_ids in both directions for DF=0 and DF=1 safety.
    for (std::uint32_t a = pmap - 0x80u; a < pmap + 0x100u; a += 4u) m.put(a, std::uint32_t(rng()));
    // Place deterministic 6-byte machine IDs (even/odd controls stub_19dc50).
    for (std::uint32_t k = 0u; k < 16u; ++k) {
        const std::uint32_t v = (shape == 1u) ? (k * 2u) : (k * 2u + (k & 1u));
        m.put(pmap + 0x30u + k * 6u, v);
        m.put(pmap + 0x30u + k * 6u + 4u, std::uint32_t(0x100u + k), 2);
    }

    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x24u, pstride);
    m.put(ptbl + 0x38u, (shape == 0u) ? 0u : 12u);
    m.put(ptbl + 0x44u, pdata);

    for (std::uint32_t i = 0u; i < 16u; ++i) {
        const std::uint32_t entry = pdata + i * pstride;
        const bool active = (shape != 0u) && (i % 3u != 0u);
        m.put(entry + 0x0u, active ? (0x8001u + i) : 0u, 2);
        const std::uint16_t midx = (i == 5u) ? 0xffffu : std::uint16_t(i & 0x7u);
        m.put(entry + 0x1au, midx, 2);
        m.put(dep_tbl + 0x385u + i * 0xa4u, 0xffu, 1);
    }
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 7u) m.drop(ptbl);

    random_abi(rng, c, stack);
    if (shape == 4u) c.abi.eflags |= 0x400u; // DF=1
    else c.abi.eflags &= ~0x400u;

    if (shape == 5u) c.policy = 2u;       // fault in 19dc50
    else if (shape == 6u) c.policy = 3u;  // fault in 19dbf0
    else if (shape == 2u) c.policy = 4u;  // force alloc path
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_19dd10(v); },
        [](auto &v) { stub_19dc50(v); },
        [](auto &v) { stub_19dbf0(v); });
}
void reference(WorldState &s) { original::run_19dd10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_DEPARTURE_ROSTER_MACHINE_ASSIGN");
    std::mt19937 rng(0x19dd10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
