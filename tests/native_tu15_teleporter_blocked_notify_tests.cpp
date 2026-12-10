// Validate native TU1.5 teleporter blocked object notify (B2CD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/world/native_tu15_teleporter_blocked_notify.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_teleporter_blocked_notify_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0xb8180u || site != 0xb2d2du)
        throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("notify fault");
    std::uint32_t acc = r(s.memory, kScratch, 4);
    for (std::uint32_t off = 4u; off <= 0x24u; off += 4u)
        acc ^= r(s.memory, s.gp[4] + off, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 28u; // ret 24
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t tbl = 0x20020000u;
    constexpr std::uint32_t data = 0x20021000u;
    constexpr std::uint32_t obj = 0x20030000u;
    const auto slot = pick(7u) | 1u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a6d1fu);

    m.put(0x4ecbd0u, tbl);
    m.put(tbl + 0x44u, data);
    m.put(data + slot * 12u + 8u, obj);
    m.put(obj + 0x13cu, (shape == 1u) ? 0xffffffffu : (pick(0xffffu) << 16u) | 1u);
    m.put(0x4db6b0u, 0x20040000u + pick(16u) * 4u);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 7u) m.drop(0x4ecbd0u);
    else if (shape == 8u) m.drop(obj + 0x13cu);
    else if (shape == 9u) m.drop(0x4db6b0u);

    random_abi(rng, c, stack);
    c.abi.gp[1] = (shape == 0u) ? 0xffffffffu : ((pick(0xffffu) << 16u) | slot);
    c.policy = (shape == 6u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_b2cd0(v); }, route);
}
void reference(WorldState &s) { original::run_b2cd0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TELEPORTER_BLOCKED_NOTIFY");
    std::mt19937 rng(0xb2cd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
