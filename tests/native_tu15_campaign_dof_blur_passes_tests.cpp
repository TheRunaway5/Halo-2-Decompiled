// Validate native TU1.5 campaign DOF multi-pass blur driver (21180)
// against its source body in source_campaign_dof_recipe_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_dof_blur_passes.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_dof_blur_passes_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void run_shader_mock(WorldState &s) {
    const auto hash = entry_hash(s, 0x20f10u);
    log_call(hash);
    w(s.memory, s.observe, 0x20f10u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.pop();
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    for (int i = 0; i < 4; ++i) s.xmm[i] = _mm_set_ss(std::bit_cast<float>(std::uint32_t(random())));
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch + 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    if (target == 0x14f40u) {
        s.pop();
    } else if (target == 0x34a80u) {
        s.pop();
        s.gp[4] += 0x2cu; // 11 pushed dwords (stdcall)
        for (int i = 0; i < 5; ++i) s.xmm[i] = _mm_set_ss(std::bit_cast<float>(std::uint32_t(random())));
    } else if (target == 0x35190u) {
        s.pop();
        s.gp[4] += 8u; // 2 pushed dwords (stdcall)
    } else {
        s.required(site, target, tail);
        return;
    }
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_20f10(WorldState &s) { run_shader_mock(s); }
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
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x21100u);
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);

    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x46a11cu, fbits(0.5f));
    m.put(0x411570u, 0x100u | pick(0x100u));

    for (std::uint32_t p = 0x40eeb0u; p < 0x40f0e0u; p += 4u)
        m.put(p, std::uint32_t(rng()));

    const std::uint32_t init_surf = 0x10u + pick(4u);
    const std::uint32_t src_surf = 0x20u + pick(4u);
    std::uint32_t dst_surf = (pick(2u) == 0u) ? 0xffffffffu : (0x30u + pick(4u));
    std::uint32_t final_surf = 0xffffffffu;
    std::uint8_t apply_shader = 0u;
    float pass_count = 0.0f;
    const float weight = 0.75f;
    const float decay_t = 0.25f;
    const std::uint32_t blend_mode = pick(8u);

    switch (shape) {
    case 0: // no_passes_keep_source
        pass_count = (pick(2u) == 0u) ? 0.0f : -1.0f;
        final_surf = (pick(2u) == 0u) ? 0xffffffffu : init_surf;
        apply_shader = 0u;
        break;
    case 1: // shader_only_copy_final
        pass_count = 0.0f;
        apply_shader = 1u;
        final_surf = 0x40u + pick(4u);
        break;
    case 2: // single_fractional_pass
        pass_count = 0.25f + float(pick(4u)) * 0.2f;
        apply_shader = static_cast<std::uint8_t>(pick(2u));
        final_surf = (pick(2u) == 0u) ? 0xffffffffu : 0x40u;
        break;
    case 3: // multi_pass_clamped (2 passes)
        pass_count = 1.5f + float(pick(3u)) * 0.25f;
        apply_shader = static_cast<std::uint8_t>(pick(2u));
        final_surf = 0x44u;
        break;
    case 4: // multi_pass_clamped (3 passes, default dst_surf)
        pass_count = 2.5f;
        dst_surf = 0xffffffffu;
        apply_shader = 1u;
        final_surf = src_surf;
        break;
    case 5: // special floats on pass_count/weight/decay
        pass_count = (pick(2u) == 0u) ? 1.0f : 0.0f;
        apply_shader = static_cast<std::uint8_t>(pick(2u));
        final_surf = 0x48u;
        break;
    default: // fault injection
        pass_count = 1.5f;
        apply_shader = 1u;
        final_surf = 0x48u;
        {
            const std::uint32_t drops[]{0x46a0d0u, 0x46a11cu, 0x411570u, 0x40eec8u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(stack + 0x04u, fbits(pass_count));
    m.put(stack + 0x08u, fbits(weight));
    m.put(stack + 0x0cu, fbits(decay_t));
    m.put(stack + 0x10u, src_surf);
    m.put(stack + 0x14u, dst_surf);
    m.put(stack + 0x18u, final_surf);
    m.put(stack + 0x1cu, apply_shader, 1);
    m.put(stack + 0x20u, blend_mode);
    m.put(stack + 0x24u, fbits(0.5f));
    m.put(stack + 0x28u, fbits(0.75f));

    random_abi(rng, c, stack);
    c.abi.gp[0] = init_surf;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_21180(v); },
        dispatch_child,
        run_shader_mock);
}
void reference(WorldState &s) { original::run_21180(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_DOF_BLUR_PASSES");
    std::mt19937 rng(0x21180u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
