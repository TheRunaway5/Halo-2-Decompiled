// Validate native TU1.5 cloth spring constraint relaxation step (119E70).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_cloth_relax_constraints.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cloth_relax_constraints_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kClothData = 0x20030000u;

void sync_cloth_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x11a160u);
    log_call(hash);
    if (policy == 5u) throw std::runtime_error("sync fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x11a160u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void reset_cloth_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x11ab10u);
    log_call(hash);
    if (policy == 6u) throw std::runtime_error("reset fault");
    const std::uint32_t ch = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t inst = kClothData + (ch & 0xffffu) * 0x1258u;
    // Reset vertex 1 position back near vertex 0 so subsequent pass does not trigger reset again!
    w(s.memory, s.observe, 0x11ab10u, inst + 0x20u + 0x24u + 0u, 4, std::bit_cast<std::uint32_t>(1.0f));
    w(s.memory, s.observe, 0x11ab10u, inst + 0x20u + 0x24u + 4u, 4, std::bit_cast<std::uint32_t>(0.0f));
    w(s.memory, s.observe, 0x11ab10u, inst + 0x20u + 0x24u + 8u, 4, std::bit_cast<std::uint32_t>(0.0f));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_11a160(WorldState &s) { sync_cloth_stub(s); }
static void run_11ab10(WorldState &s) { reset_cloth_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ctbl = 0x20020000u;
    constexpr std::uint32_t tags = 0x20021000u;
    constexpr std::uint32_t cdef = 0x20022000u;
    constexpr std::uint32_t links = 0x20023000u;
    const auto cslot = pick(3u) | 1u;
    const auto tslot = pick(7u) | 1u;
    const std::uint32_t inst = kClothData + cslot * 0x1258u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x119bd7u);
    m.put(stack + 4u, (pick(0xffffu) << 16u) | cslot);

    m.put(0x4ecc08u, ctbl);
    m.put(ctbl + 0x44u, kClothData);
    m.put(0x4f0414u, tags);
    m.put(tags + (tslot << 4u) + 8u, cdef);
    m.put(0x46a0e4u, std::bit_cast<std::uint32_t>(3.0f));
    m.put(0x46a0ecu, std::bit_cast<std::uint32_t>(1.0e-4f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a0ccu, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x46a11cu, std::bit_cast<std::uint32_t>(2.0f));

    m.put(inst + 0x4u, (pick(0xffffu) << 16u) | tslot);
    // Exercise clamp-to-1 (shape 3), clamp-to-15 (shape 4), normal 2 iters
    std::int16_t base_it = 2;
    float spd = 0.0f;
    if (shape == 3u) { base_it = 0; spd = -2.0f; }
    else if (shape == 4u) { base_it = 10; spd = 5.0f; }
    m.put(cdef + 0x1eu, static_cast<std::uint16_t>(base_it), 2);
    m.put(inst + 0x1cu, std::bit_cast<std::uint32_t>(spd));

    // 4 vertices: v0=(0,0,0), v1=(1.5 or 20.0,0,0), v2=(1.5,1.2,0), v3=(0,1.2,0)
    const float vx[4]{0.0f, (shape == 2u) ? 20.0f : 1.5f, 1.5f, 0.0f};
    const float vy[4]{0.0f, 0.0f, 1.2f, 1.2f};
    const float vz[4]{0.0f, 0.0f, 0.0f, 0.0f};
    for (unsigned i = 0; i < 4u; ++i) {
        const std::uint32_t vp = inst + 0x20u + i * 0x24u;
        m.put(vp + 0u, std::bit_cast<std::uint32_t>(vx[i]));
        m.put(vp + 4u, std::bit_cast<std::uint32_t>(vy[i]));
        m.put(vp + 8u, std::bit_cast<std::uint32_t>(vz[i]));
    }
    // Pin bitmask: pin vertex 0 on odd n, vertex 2 on (n & 2) so all pin combos execute!
    std::uint32_t pin = (n & 1u ? 1u : 0u) | (n & 2u ? 4u : 0u);
    if (shape == 2u) pin = 0u;
    m.put(inst + 0x1220u, pin);

    const std::uint32_t lcnt = (shape == 0u) ? 0u : 3u;
    m.put(cdef + 0x64u, lcnt);
    m.put(cdef + 0x68u, links);
    const std::int16_t pairs[3][2]{{0, 1}, {1, 2}, {2, 3}};
    for (unsigned i = 0; i < 3u; ++i) {
        const std::uint32_t lp = links + i * 0x10u;
        m.put(lp + 4u, static_cast<std::uint16_t>(pairs[i][0]), 2);
        m.put(lp + 6u, static_cast<std::uint16_t>(pairs[i][1]), 2);
        m.put(lp + 8u, std::bit_cast<std::uint32_t>(1.0f));
    }
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 8u) m.drop(0x4ecc08u);
    else if (shape == 9u) m.drop(cdef + 0x1eu);
    else if (shape == 10u) m.drop(links);

    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    if (shape == 6u) c.policy = 5u; // sync fault
    else if (shape == 7u) { c.policy = 6u; m.put(inst + 0x20u + 0x24u, std::bit_cast<std::uint32_t>(20.0f)); } // reset fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_119e70(v); },
        [](auto &v) { sync_cloth_stub(v); },
        [](auto &v) { reset_cloth_stub(v); });
}
void reference(WorldState &s) { original::run_119e70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CLOTH_RELAX_CONSTRAINTS");
    std::mt19937 rng(0x119e70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
