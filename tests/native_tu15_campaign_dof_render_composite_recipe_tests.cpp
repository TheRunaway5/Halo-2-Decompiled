// Validate native TU1.5 campaign DOF render composite recipe (21A60).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_dof_render_composite_recipe.hpp"
#include <bit>
#include <cmath>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_dof_render_composite_recipe_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::single_spill(x, status);
}
std::uint64_t native_read64(const halo2::SourcePhysicsContactMemory &mem, std::uint32_t addr) {
    std::array<std::byte, 8> bytes{};
    mem.read(addr, bytes);
    std::uint64_t out = 0;
    for (unsigned i = 0; i < 8u; ++i) out |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return out;
}
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}
void put_f64(Memory &m, std::uint32_t addr, double v) {
    const auto bits = std::bit_cast<std::uint64_t>(v);
    m.put(addr, std::uint32_t(bits));
    m.put(addr + 4u, std::uint32_t(bits >> 32u));
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));

    if (target == 0x37cde8u) {
        // pow(st(1), st(0)) -> pop 1, replace st(0)
        const double exp_v = double(s.fp.st(0));
        const double base_v = double(s.fp.st(1));
        s.fp.pop();
        double res = 0.0;
        if (policy == 0u) res = -0.25;
        else if (policy == 1u) res = 1.5;
        else res = std::pow(base_v > 0.0 ? base_v : 0.5, exp_v);
        s.fp.st(0) = static_cast<long double>(res);
        s.fp.status &= ~0x200u;
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x34a80u) {
        // stdcall 11 args (44 bytes)
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 48u;
    } else if (target == 0x21180u) {
        // stdcall 10 args (40 bytes)
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 44u;
    } else if (target == 0x15760u) {
        // stdcall 1 arg (4 bytes)
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else if (target == 0x134ad0u || target == 0x4044b0u || target == 0x14f40u ||
               target == 0x1ccd0u || target == 0x222b0u) {
        // cdecl / register-calling (RET 0)
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_21180(WorldState &s) { dispatch_stub(s, 0x21180u, 0x21c02u, false); }
static void run_37cde8(WorldState &s) { dispatch_stub(s, 0x37cde8u, 0x21c32u, false); }
static void run_134ad0(WorldState &s) { dispatch_stub(s, 0x134ad0u, 0x21d15u, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x100u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    // Cover both forward and backward rep stosd around 0x491788!
    for (std::uint32_t at = 0x491600u; at < 0x492200u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = 0x40ee00u; at < 0x40ef20u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t dev = 0x10020000u;
    for (std::uint32_t at = dev; at < dev + 0xa00u; at += 4u) m.put(at, 0u);
    m.put(0x411568u, dev);
    m.put(0x411570u, std::uint32_t(rng()));
    m.put(0x4920d8u, 0x13u);

    put_f32(m, 0x46a0d0u, 1.0f);
    put_f32(m, 0x46a0e8u, 0.0f);
    put_f64(m, 0x46aa58u, 0.5);

    const unsigned scen = n % 6u;
    float near_w = 0.0f, far_w = 0.0f, depth_s = 0.25f;
    c.policy = 2u;
    if (scen == 0u) { // both_disabled
        near_w = (n & 8u) ? 0.0f : -0.5f;
        far_w = (n & 16u) ? 0.0f : -0.25f;
    } else if (scen == 1u) { // near_zero_pow
        near_w = 0.4f; far_w = 0.0f; c.policy = 0u;
    } else if (scen == 2u) { // near_clamped_pow
        near_w = 1.5f; far_w = 0.0f; c.policy = 1u;
    } else if (scen == 3u) { // near_scaled_pow
        near_w = 0.64f; far_w = 0.0f; c.policy = 2u;
    } else if (scen == 4u) { // far_only_active
        near_w = 0.0f; far_w = (n & 8u) ? 1.25f : 0.49f; c.policy = (n / 6u) % 3u;
    } else { // near_and_far_active
        near_w = (n & 8u) ? 0.8f : 1.2f; far_w = (n & 16u) ? 0.5f : 1.5f; c.policy = (n / 6u) % 3u;
    }

    m.put(stack, 0x22080u);
    put_f32(m, stack + 4u, near_w);
    put_f32(m, stack + 8u, far_w);
    put_f32(m, stack + 0xcu, depth_s);

    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21a60(v); }, route);
}
void reference(WorldState &s) { original::run_21a60(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_DOF_RENDER_COMPOSITE_RECIPE");
    std::mt19937 rng(0x21a60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x411568u, 0x491788u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
