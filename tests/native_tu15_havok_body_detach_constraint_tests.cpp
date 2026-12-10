// Validate native TU1.5 Havok rigid-body constraint detach helper (315D10).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_body_detach_constraint.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_body_detach_constraint_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool tail) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x316dc0u) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t body = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, 0x316dc0u, kScratch, 4, body ^ s.gp[1] ^ (tail ? 1u : 0u) ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // tail-called callee returns to caller (RET 4)
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t body = 0x10020000u;
    constexpr std::uint32_t arr = 0x10030010u; // arr-4 in same page for -1 fallback
    const std::uint32_t target = 0x20000000u | (std::uint32_t(rng()) & 0xffffu);

    m.put(stack, 0x315d58u);
    m.put(stack + 4u, target);
    m.put(kScratch, 0u);
    m.put(arr - 4u, std::uint32_t(rng()));

    const std::uint32_t world = (shape & 1u) ? 0x10060000u : 0u;
    m.put(body + 0x08u, world);
    m.put(body + 0x88u, arr);

    if (shape < 2u) {
        m.put(body + 0x8cu, 0u);
    } else {
        const std::uint32_t count = 1u + pick(6u);
        m.put(body + 0x8cu, count);
        for (std::uint32_t i = 0u; i < count; ++i)
            m.put(arr + i * 4u, target ^ (i + 1u));
        if (shape == 4u || shape == 5u) {
            m.put(arr + pick(count) * 4u, target);
        }
        if (shape == 6u) {
            m.drop((n & 1u) ? body : arr);
        }
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = body;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_315d10(v); }, dispatch_stub);
}
void reference(WorldState &s) { original::run_315d10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_BODY_DETACH_CONSTRAINT");
    std::mt19937 rng(0x315d10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
