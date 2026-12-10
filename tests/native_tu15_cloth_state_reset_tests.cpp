// Validate native TU1.5 cloth vertex state reset (11AB10).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_cloth_state_reset.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cloth_state_reset_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void sync_cloth_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x11a160u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("sync fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x11a160u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_11a160(WorldState &s) { sync_cloth_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ctbl = 0x20020000u;
    constexpr std::uint32_t cdata = 0x20030000u;
    constexpr std::uint32_t tags = 0x20021000u;
    constexpr std::uint32_t cdef = 0x20022000u;
    constexpr std::uint32_t vbuf = 0x20023000u;
    constexpr std::uint32_t dnorm = 0x20024000u;
    constexpr std::uint32_t dorig = 0x20025000u;
    const auto cslot = pick(3u) | 1u;
    const auto tslot = pick(7u) | 1u;
    const std::uint32_t inst = cdata + cslot * 0x1258u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x11a104u);
    m.put(stack + 4u, (pick(0xffffu) << 16u) | cslot);

    m.put(0x4ecc08u, ctbl);
    m.put(ctbl + 0x44u, cdata);
    m.put(0x4f0414u, tags);
    m.put(tags + (tslot << 4u) + 8u, cdef);
    m.put(inst + 0x4u, (pick(0xffffu) << 16u) | tslot);
    for (std::uint32_t off = 0x10u; off < 0x200u; off += 4u) m.put(inst + off, 0u);

    const std::uint32_t vcnt = (shape == 0u) ? 0u : (1u + pick(4u));
    m.put(cdef + 0x4cu, vcnt);
    m.put(cdef + 0x50u, vbuf);
    for (unsigned i = 0; i < vcnt; ++i) {
        m.put(vbuf + i * 0x14u + 0u, std::uint32_t(rng()));
        m.put(vbuf + i * 0x14u + 4u, std::uint32_t(rng()));
        m.put(vbuf + i * 0x14u + 8u, std::uint32_t(rng()));
    }

    m.put(0x474d0cu, dnorm);
    m.put(dnorm + 0u, std::uint32_t(rng()));
    m.put(dnorm + 4u, std::uint32_t(rng()));
    m.put(dnorm + 8u, std::uint32_t(rng()));
    m.put(0x474ce8u, dorig);
    m.put(dorig + 0u, std::uint32_t(rng()));
    m.put(dorig + 4u, std::uint32_t(rng()));
    m.put(dorig + 8u, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 6u) m.drop(0x4ecc08u);
    else if (shape == 7u) m.drop(cdef + 0x4cu);
    else if (shape == 8u) m.drop(0x474ce8u);

    random_abi(rng, c, stack);
    c.policy = (shape == 5u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_11ab10(v); },
        [](auto &v) { sync_cloth_stub(v); });
}
void reference(WorldState &s) { original::run_11ab10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CLOTH_STATE_RESET");
    std::mt19937 rng(0x11ab10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
