// Validate native TU1.5 particle swarm flocking step loop (2C3840).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_particle_swarm_step_flocking.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_particle_swarm_step_flocking_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kPropsBase = 0x20023000u;
constexpr std::uint32_t kParticleData = 0x20021000u;

std::uint32_t rsqrt_service(std::uint32_t bits) {
    return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(std::bit_cast<float>(bits)))));
}

void stub_2c33a0(WorldState &s) {
    const auto hash = entry_hash(s, 0x2c33a0u);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t self = s.gp[2];
    const std::uint32_t nbr = (policy == 2u) ? 0u : ((self == kParticleData) ? (kParticleData + 0x40u) : kParticleData);
    s.gp[0] = nbr;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_2c3480(WorldState &s) {
    const auto hash = entry_hash(s, 0x2c3480u);
    log_call(hash);
    const std::uint32_t accel = s.gp[2];
    const float ax = std::bit_cast<float>(r(s.memory, accel, 4));
    w(s.memory, s.observe, 0x2c3480u, accel, 4, std::bit_cast<std::uint32_t>(ax + 1.5f));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall ret 8 + return addr
}

void stub_2c35e0(WorldState &s) {
    const auto hash = entry_hash(s, 0x2c35e0u);
    log_call(hash);
    const std::uint32_t accel = s.gp[1];
    const float ay = std::bit_cast<float>(r(s.memory, accel + 4u, 4));
    w(s.memory, s.observe, 0x2c35e0u, accel + 4u, 4, std::bit_cast<std::uint32_t>(ay - 0.75f));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall ret 8 + return addr
}

void stub_2c3730(WorldState &s) {
    const auto hash = entry_hash(s, 0x2c3730u);
    log_call(hash);
    if (policy == 7u) throw std::runtime_error("avoid fault");
    const std::uint32_t accel = s.gp[6];
    const float az = std::bit_cast<float>(r(s.memory, accel + 8u, 4));
    const float delta = (policy == 5u) ? 50.0f : 0.25f;
    w(s.memory, s.observe, 0x2c3730u, accel + 8u, 4, std::bit_cast<std::uint32_t>(az + delta));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall ret 4 + return addr
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0x176a40u && (site == 0x2c38a7u || site == 0x2c3946u)) {
        if (policy == 6u) throw std::runtime_error("eval init fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 24u; // stdcall ret 20 + return addr
        return;
    }
    if (target == 0x24ffe0u) {
        const std::uint32_t prop_off = s.gp[6] - kPropsBase;
        float val = 1.0f;
        if (prop_off == 0x7cu) val = (policy == 4u) ? 5.0f : 0.2f;       // min_speed
        else if (prop_off == 0x90u) val = (policy == 3u) ? 0.5f : 10.0f; // max_speed
        else if (prop_off == 0xa4u) val = (policy == 5u) ? 0.25f : 8.0f; // max_accel
        else if (prop_off == 0x2cu) val = (policy == 2u) ? 0.0f : 4.0f;  // target_radius
        else if (prop_off == 0x40u) val = 1.25f;                         // target_weight
        else if (prop_off == 0x18u) val = 0.8f;                          // cohesion_str
        else if (prop_off == 0x04u) val = 2.0f;                          // cohesion_rad
        else if (prop_off == 0x54u) val = 0.6f;                          // align_weight
        else if (prop_off == 0x68u) val = 1.5f;                          // avoid_dist
        s.xmm[0] = _mm_set_ss(val);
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
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t source_estimate(WorldState &s, std::uint32_t input) {
    if (!s.services.reciprocal_sqrt)
        throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
    return s.services.reciprocal_sqrt(input);
}
static void run_2c33a0(WorldState &s) { stub_2c33a0(s); }
static void run_2c3480(WorldState &s) { stub_2c3480(s); }
static void run_2c35e0(WorldState &s) { stub_2c35e0(s); }
static void run_2c3730(WorldState &s) { stub_2c3730(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto rflt = [&]() { return (float(int(rng() % 2001) - 1000)) * 0.005f; };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t ptbl = 0x20020000u;
    constexpr std::uint32_t def = 0x20022000u;
    constexpr std::uint32_t tgt = 0x20024000u;

    for (std::uint32_t at = stack - 0x140u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2c3e40u);
    const std::uint32_t head = (shape == 0u) ? 0xffffffffu : ((0x8200u << 16u) | 0u);
    m.put(stack + 4u, def);
    m.put(stack + 8u, tgt);
    m.put(stack + 12u, head);
    m.put(stack + 16u, std::bit_cast<std::uint32_t>(0.033333f));

    m.put(0x46a13cu, std::bit_cast<std::uint32_t>(0.2f));
    m.put(0x46a130u, std::bit_cast<std::uint32_t>(0.8f));

    m.put(0x52d714u, ptbl);
    m.put(ptbl + 0x44u, kParticleData);

    m.put(def + 0x8u, kPropsBase);
    m.put(def + 0x10u, 0x0001ffffu);

    m.put(tgt + 0x10u, std::bit_cast<std::uint32_t>(3.0f));
    m.put(tgt + 0x14u, std::bit_cast<std::uint32_t>(-2.0f));
    m.put(tgt + 0x18u, std::bit_cast<std::uint32_t>(1.5f));

    for (std::uint32_t i = 0u; i < 2u; ++i) {
        const std::uint32_t p = kParticleData + i * 0x40u;
        m.put(p + 0x4u, (i == 0u) ? ((0x8200u << 16u) | 1u) : 0xffffffffu);
        m.put(p + 0x1cu, std::bit_cast<std::uint32_t>(rflt()));
        m.put(p + 0x20u, std::bit_cast<std::uint32_t>(rflt()));
        m.put(p + 0x24u, std::bit_cast<std::uint32_t>(rflt()));
        const float vscale = (shape == 3u) ? 4.0f : ((shape == 4u) ? 0.1f : 1.0f);
        m.put(p + 0x28u, std::bit_cast<std::uint32_t>(vscale + rflt()));
        m.put(p + 0x2cu, std::bit_cast<std::uint32_t>(rflt()));
        m.put(p + 0x30u, std::bit_cast<std::uint32_t>(rflt()));
    }
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 8u) m.drop(ptbl);
    else if (shape == 9u) m.drop(tgt);

    random_abi(rng, c, stack);
    c.reciprocal_sqrt = rsqrt_service;
    c.abi.gp[2] = (shape == 1u) ? 0u : 0x20025000u; // owner_ctx (0 vs non-zero)
    if (shape == 2u) c.policy = 2u;       // no nearest + target_radius=0
    else if (shape == 3u) c.policy = 3u;  // max_speed clamp
    else if (shape == 4u) c.policy = 4u;  // min_speed clamp
    else if (shape == 5u) c.policy = 5u;  // max_accel clamp
    else if (shape == 6u) c.policy = 6u;  // fault in 176a40
    else if (shape == 7u) c.policy = 7u;  // fault in 2c3730
    else c.policy = 0u;                   // in-range
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2c3840(v); }, route,
        [](auto &v) { stub_2c33a0(v); },
        [](auto &v) { stub_2c3480(v); },
        [](auto &v) { stub_2c35e0(v); },
        [](auto &v) { stub_2c3730(v); });
}
void reference(WorldState &s) { original::run_2c3840(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PARTICLE_SWARM_STEP_FLOCKING");
    std::mt19937 rng(0x2c3840u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
