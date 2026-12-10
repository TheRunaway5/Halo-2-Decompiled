// Validate native TU1.5 campaign DOF pixel-shader combiner builder (20F10)
// against its source body in source_campaign_dof_recipe_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_dof_shader_apply.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_dof_shader_apply_detail;

namespace {
constexpr std::uint32_t d3d_dev = 0x10010000u;
constexpr std::uint32_t scratch = 0x10030000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    if (target == 0x1349e0u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 4u; // cdecl
    } else if (target == 0x4044b0u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 4u;
    } else {
        s.required(site, target, tail);
        return;
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x21200u);
    m.put(scratch, 0u);

    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x46a0ccu, fbits(0.5f));
    m.put(0x46a148u, fbits(255.0f));
    m.put(0x411568u, d3d_dev);
    for (std::uint32_t off = 0u; off < 0x100u; off += 4u)
        m.put(0x491788u + off, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < 0x100u; off += 4u)
        m.put(0x491788u - 0x100u + off, std::uint32_t(rng()));
    for (std::uint32_t off = 0x920u; off < 0x940u; off += 4u)
        m.put(d3d_dev + off, 0u);

    random_abi(rng, c, stack);
    const bool backward = (shape == 4u);
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    if (c.abi.x87_depth > 5u) c.abi.x87_depth = 0u;

    std::mt19937_64 frng(rng());
    auto set_f = [&](unsigned idx, std::uint32_t bits_val) { c.abi.xmm[idx][0] = bits_val; };

    switch (shape) {
    case 0: // focus_pos_with_blur
        set_f(0, fbits((n & 16u) ? 0.5f : 1.5f));
        set_f(3, fbits((n & 32u) ? 0.4f : 1.5f));
        break;
    case 1: // focus_pos_no_blur
        set_f(0, fbits(0.75f));
        set_f(3, fbits((n & 16u) ? 0.0f : -0.5f));
        break;
    case 2: // focus_nonpos_with_blur
        set_f(0, fbits((n & 16u) ? 0.0f : -0.5f));
        set_f(3, fbits(0.6f));
        break;
    case 3: // focus_nonpos_no_blur
        set_f(0, fbits(-0.25f));
        set_f(3, fbits(0.0f));
        break;
    case 4: // backward_zero_fill
        set_f(0, fbits(0.3f));
        set_f(3, fbits(0.3f));
        break;
    case 5: // negative scaled focus clamp (< 0) and > 1 clamp
        m.put(0x46a0ccu, fbits((n & 16u) ? -0.5f : 2.0f));
        set_f(0, fbits(0.5f));
        set_f(3, fbits(0.2f));
        break;
    case 6: // special floats
        set_f(0, special_float(frng));
        set_f(3, special_float(frng));
        break;
    case 7: // randomized
        set_f(0, fbits(float(int(pick(300u)) - 100) / 100.0f));
        set_f(3, fbits(float(int(pick(300u)) - 100) / 100.0f));
        break;
    default: // fault injection
        set_f(0, fbits(0.5f));
        set_f(3, fbits(0.5f));
        {
            const std::uint32_t drops[]{0x46a0d0u, 0x491788u, 0x411568u, d3d_dev + 0x924u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20f10(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_20f10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_DOF_SHADER_APPLY");
    std::mt19937 rng(0x20f10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
