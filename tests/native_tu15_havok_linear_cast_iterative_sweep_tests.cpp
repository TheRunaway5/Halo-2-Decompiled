// Validate native TU1.5 Havok iterative linear cast sweep (308CA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_linear_cast_iterative_sweep.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_linear_cast_iterative_sweep_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kClosestPointsTarget = 0x520010u;
constexpr std::uint32_t kCollectorAddTarget = 0x520020u;
constexpr std::uint32_t kStartCollectorAddTarget = 0x520030u;
constexpr std::uint32_t kCopyTransformTarget = 0x2f1da0u;
constexpr std::uint32_t kScenarioCfg = 0x10050100u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::single_spill(x, status);
}
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));

    if (target == kClosestPointsTarget) {
        // thiscall(agent=ECX, bodyA, bodyB, input, collector), RET 16
        const std::uint32_t col = r(s.memory, s.gp[4] + 16u, 4);
        const std::uint32_t call_idx = r(s.memory, kScenarioCfg, 4);
        w(s.memory, s.observe, target, kScenarioCfg, 4, call_idx + 1u);
        const std::uint32_t scen = r(s.memory, kScenarioCfg + 4u, 4);

        if (call_idx == 0u) {
            if (scen == 0u) {
                w(s.memory, s.observe, target, col + 8u, 1, 0u); // initial_miss
            } else {
                w(s.memory, s.observe, target, col + 8u, 1, 1u);
                const float init_dist = std::bit_cast<float>(r(s.memory, kScenarioCfg + 8u, 4));
                const float nx = std::bit_cast<float>(r(s.memory, kScenarioCfg + 12u, 4));
                w(s.memory, s.observe, target, col + 0x1cu, 4, std::bit_cast<std::uint32_t>(init_dist));
                w(s.memory, s.observe, target, col + 0x20u, 4, std::bit_cast<std::uint32_t>(nx));
                w(s.memory, s.observe, target, col + 0x24u, 4, 0u);
                w(s.memory, s.observe, target, col + 0x28u, 4, 0u);
                w(s.memory, s.observe, target, col + 0x10u, 4, std::bit_cast<std::uint32_t>(1.0f));
                w(s.memory, s.observe, target, col + 0x14u, 4, std::bit_cast<std::uint32_t>(2.0f));
                w(s.memory, s.observe, target, col + 0x18u, 4, std::bit_cast<std::uint32_t>(3.0f));
            }
        } else {
            const float step_dist = std::bit_cast<float>(r(s.memory, kScenarioCfg + 16u, 4));
            const float step_nx = std::bit_cast<float>(r(s.memory, kScenarioCfg + 20u, 4));
            w(s.memory, s.observe, target, col + 8u, 1, 1u);
            w(s.memory, s.observe, target, col + 0x1cu, 4, std::bit_cast<std::uint32_t>(step_dist));
            w(s.memory, s.observe, target, col + 0x20u, 4, std::bit_cast<std::uint32_t>(step_nx));
            w(s.memory, s.observe, target, col + 0x24u, 4, 0u);
            w(s.memory, s.observe, target, col + 0x28u, 4, 0u);
            w(s.memory, s.observe, target, col + 0x10u, 4, std::bit_cast<std::uint32_t>(0.5f));
            w(s.memory, s.observe, target, col + 0x14u, 4, std::bit_cast<std::uint32_t>(0.25f));
            w(s.memory, s.observe, target, col + 0x18u, 4, std::bit_cast<std::uint32_t>(0.125f));
        }
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 20u;
    } else if (target == kCopyTransformTarget) {
        // thiscall(dst=ECX, src=[ESP+4]), RET 4
        const std::uint32_t dst = s.gp[1];
        const std::uint32_t src = r(s.memory, s.gp[4] + 4u, 4);
        for (std::uint32_t off = 0; off < 0x40u; off += 4u) {
            w(s.memory, s.observe, target, dst + off, 4, r(s.memory, src + off, 4));
        }
        s.gp[0] = dst;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else if (target == kCollectorAddTarget || target == kStartCollectorAddTarget) {
        // thiscall(col=ECX, hit=[ESP+4]), RET 4
        const std::uint32_t hit = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t f_word = r(s.memory, hit + 0xcu, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ f_word ^ target);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_2f1da0(WorldState &s) { dispatch_stub(s, kCopyTransformTarget, 0x308ebbu, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010a00u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x200u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t fs_base = 0x60200000u;
    const std::uint32_t agent = 0x10010000u;
    const std::uint32_t agent_vt = 0x10010040u;
    const std::uint32_t body_a = 0x10010100u;
    const std::uint32_t body_b = 0x10010200u;
    const std::uint32_t motion_a = 0x10010300u;
    const std::uint32_t input = 0x10010400u;
    const std::uint32_t cfg = 0x10010500u;
    const std::uint32_t collector = 0x10010600u;
    const std::uint32_t collector_vt = 0x10010640u;
    const std::uint32_t start_col = 0x10010700u;
    const std::uint32_t start_col_vt = 0x10010740u;

    for (std::uint32_t at = 0x10010000u; at < 0x10010900u; at += 4u) m.put(at, 0u);
    m.put(fs_base, 0x2001ffffu);
    m.put(kScratch, std::uint32_t(rng()));
    put_f32(m, 0x46a0e8u, 0.0f);

    m.put(agent, agent_vt);
    m.put(agent_vt + 8u, kClosestPointsTarget);
    m.put(body_a + 8u, motion_a);
    put_f32(m, motion_a + 0x50u, 1.0f);
    put_f32(m, motion_a + 0x54u, 2.0f);
    put_f32(m, motion_a + 0x58u, 3.0f);

    m.put(collector, collector_vt);
    m.put(collector_vt + 4u, kCollectorAddTarget);
    m.put(start_col, start_col_vt);
    m.put(start_col_vt + 4u, kStartCollectorAddTarget);

    m.put(input + 0xcu, cfg);
    put_f32(m, input + 8u, 0.5f);    // start tolerance
    put_f32(m, input + 0x24u, 1.0f); // cast radius add

    const unsigned scen = n % 10u;
    float init_dist = 0.2f, nx = -1.0f, path_x = 1.0f, max_extra = 0.0f;
    float stop_thresh = 0.3f, early_out = 1.0f;
    float step_dist = 0.05f, step_nx = -1.0f;
    std::uint32_t max_iters = 3u;
    std::uint32_t start_col_arg = (n & 1u) ? start_col : 0u;

    if (scen == 0u) { // initial_miss
    } else if (scen == 1u) { // non_approaching (init_dist + dot >= 0)
        init_dist = 1.0f; nx = 0.5f; path_x = 1.0f;
    } else if (scen == 2u) { // projected_miss (dot + max_extra >= 0)
        init_dist = -2.0f; nx = -0.1f; path_x = 1.0f; max_extra = 0.5f;
    } else if (scen == 3u) { // direct_fraction_miss (fraction >= early_out)
        init_dist = 0.2f; nx = -0.4f; path_x = 1.0f; stop_thresh = 0.5f; early_out = 0.3f;
    } else if (scen == 4u) { // direct_fraction_hit
        init_dist = 0.1f; nx = -1.0f; path_x = 1.0f; stop_thresh = 0.5f; early_out = 0.9f;
    } else if (scen == 5u) { // zero_distance_hit (init_dist <= 0)
        init_dist = -0.1f; nx = -1.0f; path_x = 1.0f; stop_thresh = 0.5f; early_out = 0.9f;
    } else if (scen == 6u) { // iterative_abort (step dot >= 0)
        init_dist = 0.5f; nx = -1.0f; path_x = 2.0f; stop_thresh = 0.1f; early_out = 0.9f;
        step_dist = 0.1f; step_nx = 0.5f; max_iters = 3u;
    } else if (scen == 7u) { // iterative_abort (step distance not closing / exceeds early_out)
        init_dist = 0.5f; nx = -1.0f; path_x = 2.0f; stop_thresh = 0.1f; early_out = 0.3f;
        step_dist = 0.4f; step_nx = -1.0f; max_iters = 3u;
    } else if (scen == 8u) { // iterative_hit (converges within stop_thresh)
        init_dist = 0.5f; nx = -1.0f; path_x = 2.0f; stop_thresh = 0.1f; early_out = 0.95f;
        step_dist = 0.05f; step_nx = -1.0f; max_iters = 3u;
    } else { // iterative_hit (0 iterations or hits max_iters)
        init_dist = 0.5f; nx = -1.0f; path_x = 2.0f; stop_thresh = 0.01f; early_out = 0.95f;
        step_dist = 0.05f; step_nx = -1.0f; max_iters = (n & 2u) ? 0u : 2u;
    }

    put_f32(m, input + 0x10u, path_x);
    put_f32(m, input + 0x14u, 0.0f);
    put_f32(m, input + 0x18u, 0.0f);
    put_f32(m, input + 0x1cu, 0.0f);
    put_f32(m, input + 0x20u, max_extra);
    put_f32(m, cfg + 0x18u, stop_thresh);
    m.put(cfg + 0x1cu, max_iters);
    put_f32(m, collector + 4u, early_out);

    m.put(kScenarioCfg, 0u);
    m.put(kScenarioCfg + 4u, scen);
    put_f32(m, kScenarioCfg + 8u, init_dist);
    put_f32(m, kScenarioCfg + 12u, nx);
    put_f32(m, kScenarioCfg + 16u, step_dist);
    put_f32(m, kScenarioCfg + 20u, step_nx);

    m.put(stack, 0x309100u);
    m.put(stack + 4u, body_a);
    m.put(stack + 8u, body_b);
    m.put(stack + 0xcu, input);
    m.put(stack + 0x10u, collector);
    m.put(stack + 0x14u, start_col_arg);

    random_abi(rng, c, stack);
    c.abi.gp[1] = agent;
    c.abi.fs_base = fs_base;
    if (c.abi.x87_depth > 3u) c.abi.x87_depth = 3u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_308ca0(v); }, route);
}
void reference(WorldState &s) { original::run_308ca0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_LINEAR_CAST_ITERATIVE_SWEEP");
    std::mt19937 rng(0x308ca0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x60200000u, 0x10010000u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
