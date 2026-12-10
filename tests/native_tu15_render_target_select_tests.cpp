// Validate native TU1.5 render target select and viewport configure (14BA0)
// against its source body in source_particle_target_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_render_target_select.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_render_target_select_detail;

namespace {
constexpr std::uint32_t surf_pool = 0x10010000u;
constexpr std::uint32_t shadow_obj = 0x10020000u;
constexpr std::uint32_t shadow_src = 0x10021000u;
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t active_id_slot = 0x10030010u;

constexpr std::uint32_t jump_pcs[]{
    0x14bc5u, 0x14bdbu, 0x14bebu, 0x14bf6u, 0x14c01u, 0x14c17u, 0x14c2cu, 0x14c41u,
    0x14c6eu, 0x14c75u, 0x14c89u, 0x14c90u, 0x14c97u, 0x14c9bu, 0x14caau, 0x14cb8u,
    0x14cc6u, 0x14cd4u, 0x14ce2u, 0x14cf0u, 0x14cfeu, 0x14d05u, 0x14d13u, 0u,
};

std::uint32_t canon_branch(std::uint32_t p, halo2::SourcePhysicsContactImage image) {
    if (image == halo2::SourcePhysicsContactImage::MapPack11) return p;
    for (std::uint32_t pc : jump_pcs) {
        if (p == pc) return p;
    }
    throw std::runtime_error("Unbound TU1.5 contact dispatch target");
}

void stub_ret(WorldState &s, std::uint32_t tag, std::uint32_t cleanup, std::uint32_t eax_override, bool use_eax) {
    const auto hash = entry_hash(s, tag);
    log_call(hash);
    w(s.memory, s.observe, tag, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = use_eax ? eax_override : std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + cleanup;
}

void first_child(WorldState &s) { stub_ret(s, 0x1dcd0u, 0u, shadow_src, true); }
void at_child(WorldState &s) { stub_ret(s, 0x1dd00u, 0u, surf_pool + 0x100u, true); }
void bind_child(WorldState &s) { stub_ret(s, 0x1cd10u, 4u, 0u, false); }
void active_child(WorldState &s) {
    const std::uint32_t id = r(s.memory, active_id_slot, 4);
    stub_ret(s, 0x25940u, 0u, id, true);
}

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    if (target == 0x407c00u) {
        const std::uint32_t desc = s.gp[6]; // ESI = &desc (esp+0x2c)
        w(s.memory, s.observe, 0x407c00u, desc + 0x14u, 4, 320u);
        w(s.memory, s.observe, 0x407c00u, desc + 0x18u, 4, 240u);
        s.gp[4] += 4u;
    } else if (target == 0x32cc0cu) {
        const auto val = static_cast<std::int32_t>(s.fp.st(0));
        s.fp.pop();
        s.gp[0] = static_cast<std::uint32_t>(val);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    } else if (target == 0x4021e0u) {
        s.gp[4] += 8u; // ret 4
    } else {
        s.required(site, target, tail);
        return;
    }
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t canonical_branch(std::uint32_t p, SourcePhysicsContactImage image) {
    return canon_branch(p, image);
}
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static void run_1dcd0(WorldState &s) { first_child(s); }
static void run_1dd00(WorldState &s) { at_child(s); }
static void run_1cd10(WorldState &s) { bind_child(s); }
static void run_25940(WorldState &s) { active_child(s); }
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
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x15000u);
    m.put(scratch, 0u);

    // Populate all 24 jump table entries (0..22 real cases + 23 -> 0 required).
    for (std::uint32_t i = 0u; i < 24u; ++i) {
        m.put(0x14f10u + i, static_cast<std::uint8_t>(i), 1);
        m.put(0x14eb0u + i * 4u, jump_pcs[i]);
    }
    for (std::uint32_t a : {0x515e3cu, 0x515e40u, 0x515e44u, 0x515e50u, 0x515e58u, 0x515e60u,
                            0x515e70u, 0x515e74u, 0x515e78u, 0x515e7cu, 0x515e80u, 0x515e84u, 0x515e88u}) {
        m.put(a, surf_pool + pick(16u) * 0x20u);
    }
    m.put(0x515e64u, shadow_obj);
    for (std::uint32_t off = 0u; off < 0x20u; off += 4u) {
        m.put(shadow_obj + off, std::uint32_t(rng()));
        m.put(shadow_src + off, std::uint32_t(rng()));
    }

    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x46a4b0u, fbits(0.5f));
    m.put(0x473628u, fbits(0.75f));
    m.put(0x491e68u, static_cast<std::uint16_t>(10u + pick(20u)), 2);
    m.put(0x491e6au, static_cast<std::uint16_t>(16u + pick(20u)), 2);
    m.put(0x491e6cu, static_cast<std::uint16_t>(400u + pick(80u)), 2);
    m.put(0x491e6eu, static_cast<std::uint16_t>(560u + pick(80u)), 2);

    std::uint16_t target_id = static_cast<std::uint16_t>(n % 23u);
    std::uint16_t vp_mode = 0u;
    std::uint32_t active_id = target_id;
    std::uint8_t fs_flag = 0u;
    std::uint8_t bypass = 0u;

    switch (shape) {
    case 0: // required_zero_target
        target_id = 23u;
        break;
    case 1: // viewport_fixed_128
        vp_mode = 2u;
        break;
    case 2: // viewport_surface_desc (non-standard id != active_id)
        target_id = static_cast<std::uint16_t>(3u + pick(14u));
        active_id = 99u;
        break;
    case 3: // viewport_fullscreen_640x480
        target_id = static_cast<std::uint16_t>(pick(3u));
        active_id = target_id;
        fs_flag = 1u;
        break;
    case 4: // viewport_scaled_unclamped (min <= cur <= 1.0)
        target_id = 1u;
        active_id = 99u;
        fs_flag = 1u;
        bypass = 0u;
        m.put(0x473628u, fbits(0.75f));
        break;
    case 5: // viewport_scaled_clamped_min (min > cur)
        target_id = 2u;
        active_id = 99u;
        fs_flag = 1u;
        bypass = 0u;
        m.put(0x473628u, fbits(0.25f));
        break;
    case 6: // viewport_scaled_clamped_max (cur > 1.0)
        target_id = 0x12u;
        active_id = 99u;
        fs_flag = 1u;
        bypass = 0u;
        m.put(0x473628u, fbits(1.5f));
        break;
    case 7: // viewport_scaled_default_one (bypass != 0 or fs_flag == 0)
        target_id = 0u;
        active_id = 99u;
        fs_flag = (n & 16u) ? 1u : 0u;
        bypass = 1u;
        break;
    case 8:
    case 9:
    case 10: // sweep all 23 jump cases
        target_id = static_cast<std::uint16_t>((n * 7u) % 23u);
        active_id = target_id;
        fs_flag = 0u;
        break;
    default: // fault injection
        target_id = 0u;
        {
            const std::uint32_t drops[]{0x14f10u, 0x14eb0u, 0x515e3cu, 0x491e22u, 0x46a0d0u};
            m.drop(drops[pick(5u)]);
        }
        break;
    }

    m.put(0x491e22u, vp_mode, 2);
    m.put(0x491e27u, fs_flag, 1);
    m.put(0x515edcu, bypass, 1);
    m.put(active_id_slot, active_id);
    m.put(stack + 4u, target_id, 2);
    m.put(stack + 8u, static_cast<std::uint16_t>(pick(6u)), 2);

    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 6u && shape != 11u) c.abi.x87_depth = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_14ba0(v); },
        canon_branch, first_child, at_child, bind_child, active_child, dispatch_child);
}
void reference(WorldState &s) { original::run_14ba0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_TARGET_SELECT");
    std::mt19937 rng(0x14ba0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    SourcePhysicsContactRuntimeServices::RequiredOwner route =
        [](auto &memory, const auto &call, auto &abi, const auto &observe) {
            const SourcePhysicsWorldRuntimeServices services;
            WorldState child_state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
            child_state.load(abi);
            const auto hash = entry_hash(child_state, call.instruction ^ call.target ^ (call.tail ? 1u : 0u));
            log_call(hash);
            w(child_state.memory, child_state.observe, call.instruction, scratch, 4, std::uint32_t(hash));
            std::mt19937_64 random(hash);
            child_state.gp[0] = std::uint32_t(random());
            child_state.gp[1] = std::uint32_t(random());
            child_state.gp[2] = std::uint32_t(random());
            child_state.flags.load(std::uint32_t(random()) & 0x8d5u);
            abi = child_state.save();
        };
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t, false, route)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
