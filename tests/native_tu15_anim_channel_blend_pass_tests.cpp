// Validate native TU1.5 animation channel blend pass (288E70).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_anim_channel_blend_pass.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_anim_channel_blend_pass_detail;

namespace {
constexpr std::uint32_t kRotDecodeFn = 0x00289901u;
constexpr std::uint32_t kTransDecodeFn = 0x00289902u;
constexpr std::uint32_t kScaleDecodeFn = 0x00289903u;

std::uint32_t rsqrt_service(std::uint32_t bits) {
    return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(std::bit_cast<float>(bits)))));
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == kRotDecodeFn && site == 0x288f3bu) {
        if (policy == 5u) throw std::runtime_error("rot decode fault");
        const float sign = (policy == 3u) ? -1.0f : 1.0f;
        w(s.memory, s.observe, target, 0x510f10u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, target, 0x510f14u, 4, std::bit_cast<std::uint32_t>(sign * 0.6f));
        w(s.memory, s.observe, target, 0x510f18u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, target, 0x510f1cu, 4, std::bit_cast<std::uint32_t>(sign * 0.8f));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == kTransDecodeFn && site == 0x289097u) {
        if (policy == 6u) throw std::runtime_error("trans decode fault");
        w(s.memory, s.observe, target, 0x510f20u, 4, std::bit_cast<std::uint32_t>(1.5f));
        w(s.memory, s.observe, target, 0x510f24u, 4, std::bit_cast<std::uint32_t>(-2.0f));
        w(s.memory, s.observe, target, 0x510f28u, 4, std::bit_cast<std::uint32_t>(3.0f));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == kScaleDecodeFn && site == 0x2891dfu) {
        if (policy == 7u) throw std::runtime_error("scale decode fault");
        w(s.memory, s.observe, target, 0x510f2cu, 4, std::bit_cast<std::uint32_t>(1.25f));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static std::uint32_t source_estimate(WorldState &s, std::uint32_t input) {
    if (!s.services.reciprocal_sqrt)
        throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
    return s.services.reciprocal_sqrt(input);
}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t ctx = 0x20020000u;
    constexpr std::uint32_t nmask = 0x20021000u;
    constexpr std::uint32_t nmap = 0x20022000u;
    constexpr std::uint32_t xforms = 0x20023000u;
    constexpr std::uint32_t rmask = 0x20024000u;
    constexpr std::uint32_t tmask = 0x20025000u;
    constexpr std::uint32_t smask = 0x20026000u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x289300u);

    // Sign-bit mask at 0x48c7e0 (16 bytes)
    m.put(0x48c7e0u, 0x80000000u);
    m.put(0x48c7e4u, 0x80000000u);
    m.put(0x48c7e8u, 0x80000000u);
    m.put(0x48c7ecu, 0x80000000u);

    // Globals 0x510f10..0x510fa4
    for (std::uint32_t at = 0x510f10u; at <= 0x510fa4u; at += 4u) m.put(at, 0u);
    const std::uint32_t ncnt = (shape == 0u) ? 0u : 12u;
    m.put(0x510f3cu, ncnt);
    m.put(0x510f40u, 6u); // dst_count = 6
    m.put(0x510f50u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x510f58u, ctx);
    m.put(0x510f64u, kRotDecodeFn);
    m.put(0x510f68u, kTransDecodeFn);
    m.put(0x510f6cu, kScaleDecodeFn);
    m.put(0x510f70u, rmask);
    m.put(0x510f74u, tmask);
    m.put(0x510f78u, smask);
    m.put(0x510f7cu, xforms);

    m.put(ctx + 0xcu, nmap);
    m.put(ctx + 0x14u, nmask);
    m.put(ctx + 0x18u, std::bit_cast<std::uint32_t>(1.5f)); // root Z scale
    // Node mask: enable nodes 0, 1, 2, 3, 9 (leave 4 disabled!)
    m.put(nmask + 0u, 0x0000020fu);
    // Node map: node 0->0, 1->1, 2->-1 (invalid), 3->7 (>=dst_count), 9->3
    for (unsigned i = 0; i < 16u; ++i) m.put(nmap + i * 2u, 0xffffu, 2);
    m.put(nmap + 0u * 2u, 0u, 2);
    m.put(nmap + 1u * 2u, 1u, 2);
    m.put(nmap + 2u * 2u, 0xffffu, 2);
    m.put(nmap + 3u * 2u, 7u, 2);
    m.put(nmap + 9u * 2u, 3u, 2);

    // Channel masks (2 bytes for 12 nodes): shape 1 = all zero, else byte0=0x1f (nodes 0..4), byte1=0x02 (node 9)
    const std::uint8_t b0 = (shape == 1u) ? 0u : 0x1fu;
    const std::uint8_t b1 = (shape == 1u) ? 0u : (shape == 2u ? 0u : 0x02u);
    m.put(rmask + 0u, b0, 1); m.put(rmask + 1u, b1, 1);
    m.put(tmask + 0u, b0, 1); m.put(tmask + 1u, b1, 1);
    m.put(smask + 0u, b0, 1); m.put(smask + 1u, b1, 1);

    for (unsigned i = 0; i < 6u; ++i) {
        const std::uint32_t x = xforms + i * 0x20u;
        m.put(x + 0u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(x + 4u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(x + 8u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(x + 12u, std::bit_cast<std::uint32_t>(1.0f));
        m.put(x + 16u, std::bit_cast<std::uint32_t>(float(i)));
        m.put(x + 20u, std::bit_cast<std::uint32_t>(float(i) * 0.5f));
        m.put(x + 24u, std::bit_cast<std::uint32_t>(float(i) * -0.5f));
        m.put(x + 28u, std::bit_cast<std::uint32_t>(1.0f));
    }

    if (shape == 9u) m.drop(0x510f3cu);
    else if (shape == 10u) m.drop(ctx);
    else if (shape == 11u) m.drop(xforms);

    random_abi(rng, c, stack);
    c.reciprocal_sqrt = rsqrt_service;
    if (shape == 3u) c.policy = 3u; // negative dot shortest-arc flip!
    else if (shape == 6u) c.policy = 5u; // rot fault
    else if (shape == 7u) c.policy = 6u; // trans fault
    else if (shape == 8u) c.policy = 7u; // scale fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_288e70(v); }, route);
}
void reference(WorldState &s) { original::run_288e70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_ANIM_CHANNEL_BLEND_PASS");
    std::mt19937 rng(0x288e70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
