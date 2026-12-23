// Validate native TU1.5 campaign camera mode frame step (1723D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_step_camera_mode_frame.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_step_camera_mode_frame_detail;
namespace logic = halo2::native_campaign_camera_step_camera_mode_frame;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == logic::kTickActiveModeTarget) {
        const std::uint32_t slot = s.gp[5];
        const std::uint32_t mode = r(s.memory, slot + 0x4u, 4);
        const std::uint32_t cur = r(s.memory, mode + 0x4u, 4);
        w(s.memory, s.observe, site, mode + 0x4u, 4, cur ^ 0x10203040u);
    } else if (target == logic::kInvertRelativeTransformTarget) {
        const std::uint32_t src = s.gp[1];
        const std::uint32_t dst = s.gp[0];
        for (std::uint32_t i = 0u; i < 13u; ++i) {
            const float val = std::bit_cast<float>(r(s.memory, src + i * 4u, 4));
            w(s.memory, s.observe, site, dst + i * 4u, 4, std::bit_cast<std::uint32_t>(i == 0u ? val : -val));
        }
    } else if (target == logic::kMultiplyRelativeTransformTarget) {
        const std::uint32_t dst = s.pop();
        const std::uint32_t lhs = s.gp[2];
        const std::uint32_t rhs = s.gp[1];
        for (std::uint32_t i = 0u; i < 13u; ++i) {
            const float a = std::bit_cast<float>(r(s.memory, lhs + i * 4u, 4));
            const float b = std::bit_cast<float>(r(s.memory, rhs + i * 4u, 4));
            const float out = (i == 0u) ? ((a == 1.0f && b == 1.0f) ? 1.0f : (a * b)) : (a * 0.5f + b * 0.5f);
            w(s.memory, s.observe, site, dst + i * 4u, 4, std::bit_cast<std::uint32_t>(out));
        }
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }
float pick_f(std::mt19937 &rng, float lo, float hi) {
    const float t = float(rng() & 0xffffu) / 65535.0f;
    return lo + (hi - lo) * t;
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    for (std::uint32_t a = stack - 0xc0u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));

    const std::uint32_t player_idx = rng() & 3u;
    const std::uint32_t slot = player_idx * logic::layout::kCameraSlotStride + logic::globals::kCameraSlotsBase;
    const std::uint32_t mode = 0x530000u;
    const std::uint32_t ident = 0x531000u;

    m.put(logic::globals::kWeightClampMax, fbits(1.0f));
    m.put(logic::globals::kIdentityTransformPtr, ident);
    m.put(logic::globals::kFloatOne, fbits(1.0f));

    for (int i = -16; i < 32; ++i) {
        m.put(ident + std::uint32_t(i * 4), fbits(i == 0 ? ((n % 3u == 0u) ? 1.0f : 1.25f) : pick_f(rng, -1.0f, 1.0f)));
    }
    for (int i = -48; i < 64; ++i) {
        m.put(mode + std::uint32_t(i * 4), fbits(pick_f(rng, -2.0f, 2.0f)));
    }
    for (int i = -48; i < 0x360 / 4; ++i) {
        m.put(slot + std::uint32_t(i * 4), fbits(pick_f(rng, -3.0f, 3.0f)));
    }

    m.put(slot + 0x4u, mode);

    const unsigned path = n & 3u;
    std::uint32_t mode_flags = 0u;
    std::uint8_t prev_rel = 0u;
    std::uint32_t prev_handle = 0x100u;
    std::uint32_t cur_handle = 0x100u;
    if (path == 0u) {
        mode_flags = 0u;
    } else if (path == 1u) {
        mode_flags = 0x1u | ((n & 8u) ? 0x8u : 0u);
        prev_rel = 0u;
    } else if (path == 2u) {
        mode_flags = 0x41u | ((n & 8u) ? 0x8u : 0u);
        prev_rel = 1u;
        cur_handle = prev_handle;
    } else {
        const unsigned sub = (n >> 2u) % 3u;
        if (sub == 0u) {
            mode_flags = 0x41u;
            prev_rel = 0u;
        } else if (sub == 1u) {
            mode_flags = 0x01u;
            prev_rel = 1u;
        } else {
            mode_flags = 0x41u;
            prev_rel = 1u;
            cur_handle = 0x200u;
        }
        if (n & 16u) mode_flags |= 0x8u;
    }

    m.put(mode, mode_flags);
    m.put(slot + 0xb6u, prev_rel, 1);
    m.put(slot + 0x8cu, prev_handle);
    m.put(mode + 0x84u, cur_handle);
    m.put(mode + 0x88u, fbits(0.25f));
    m.put(mode + 0x50u, fbits((n % 5u == 0u) ? 1.0f : pick_f(rng, 0.5f, 2.0f)));
    m.put(slot + 0x14cu, fbits((n % 5u == 0u) ? 1.0f : pick_f(rng, 0.5f, 2.0f)));

    for (std::uint32_t k = 0u; k < 6u; ++k) {
        const std::uint8_t wf = std::uint8_t((rng() + k) & 3u);
        m.put(mode + 0x8cu + k, wf, 1);
        m.put(slot + 0x9cu + k * 4u, fbits(pick_f(rng, -0.5f, 1.8f)));
        m.put(mode + 0x94u + k * 4u, fbits(pick_f(rng, 0.0f, 1.0f)));
    }

    m.put(stack, 0x172cf0u);
    m.put(stack + 4u, player_idx);
    random_abi(rng, c, stack);
    if (n % 19u == 0u) c.abi.eflags |= 0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1723d0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_STEP_CAMERA_MODE_FRAME");
    std::mt19937 rng(0x1723d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_1723d0, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x530000u);
    if (!compare(cases, fc, native, original::run_1723d0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
