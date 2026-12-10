// Validate native TU1.5 weighted sound permutation selector (21FB20).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_perm_select_weighted.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_perm_select_weighted_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t sound_def = 0x10010000u;
    constexpr std::uint32_t gestalt = 0x10012000u;
    constexpr std::uint32_t pr_base = 0x10014000u;
    constexpr std::uint32_t perms_base = 0x10016000u;
    constexpr std::uint32_t mask_addr = 0x10018000u;
    constexpr std::uint32_t rng_addr = 0x10018010u;
    constexpr std::uint32_t wrapped_addr = 0x10018020u;

    const std::int16_t first_pr = 2;
    const std::int16_t pr_idx = std::int16_t(pick(4u));
    const std::uint32_t pr_ptr = pr_base + std::uint32_t(first_pr + pr_idx) * 12u;

    const std::uint16_t first_perm = 4u;
    const std::uint16_t perm_count = (shape == 3u) ? 1u : std::uint16_t(2u + pick(6u));
    const std::uint32_t full_mask = (1u << perm_count) - 1u;

    m.put(sound_def + 0x8u, std::uint16_t(first_pr), 2);
    m.put(0x52d664u, gestalt);
    m.put(gestalt + 0x24u, pr_base);
    m.put(gestalt + 0x2cu, perms_base);

    m.put(pr_ptr + 0x8u, first_perm, 2);
    m.put(pr_ptr + 0xau, perm_count, 2);

    // Float constants matching Halo 2 TU1.5 data segment:
    m.put(0x46a160u, std::bit_cast<std::uint32_t>(1.0f / 65535.0f));
    m.put(0x46a0ccu, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a0c8u, std::bit_cast<std::uint32_t>(4294967296.0f));

    for (std::uint32_t i = 0; i < 16u; ++i) {
        std::uint16_t skip = 0u;
        if (shape == 1u) skip = 50000u;      // >= 0.5, invert to ~0.237
        else if (shape == 5u) skip = 65535u; // 1.0 -> always skip until retries exhausted
        else skip = std::uint16_t(pick(10000u));
        m.put(perms_base + ((std::uint32_t(first_perm) + i) << 4u) + 2u, skip, 2);
    }

    std::uint32_t init_mask = 0u;
    if (shape == 2u || shape == 3u) init_mask = full_mask; // triggers reset
    else if (shape == 4u) init_mask = full_mask & ~1u;     // one bit left -> wraps on pick!
    else init_mask = (std::uint32_t(rng()) & full_mask) & ~1u;
    m.put(mask_addr, init_mask);
    m.put(rng_addr, std::uint32_t(rng()));
    m.put(wrapped_addr, std::uint8_t(rng() & 0xffu), 1);

    const std::uint32_t last_played = (shape == 2u) ? std::uint32_t(pick(perm_count)) : 0xffffffffu;
    const std::uint32_t out_wrap = (shape == 4u || (n & 1u)) ? wrapped_addr : 0u;
    const std::uint32_t invert = (shape == 1u) ? 1u : 0u;

    m.put(stack, 0x21fc8fu);
    m.put(stack + 4u, last_played);
    m.put(stack + 8u, rng_addr);
    m.put(stack + 0xcu, out_wrap);
    m.put(stack + 0x10u, invert);

    if (shape >= 6u) {
        const std::uint32_t drops[]{sound_def, 0x52d664u, mask_addr, rng_addr};
        m.drop(drops[shape - 6u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = sound_def;
    c.abi.gp[1] = (c.abi.gp[1] & ~0xffffu) | std::uint16_t(pr_idx);
    c.abi.gp[6] = mask_addr;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21fb20(v); });
}
void reference(WorldState &s) { original::run_21fb20(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_PERM_SELECT_WEIGHTED");
    std::mt19937 rng(0x21fb20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
