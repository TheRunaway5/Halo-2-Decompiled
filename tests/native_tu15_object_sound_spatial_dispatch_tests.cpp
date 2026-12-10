// Validate native TU1.5 object sound spatial dispatch and plane occlusion (18C1F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_object_sound_spatial_dispatch.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_sound_spatial_dispatch_detail;

namespace {
constexpr std::uint32_t kModeFlag = 0x10050000u;
constexpr std::uint32_t kScratch = 0x10050004u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0x1902e0u) {
        // (stack: obj_handle, &use_simple, &env_idx); stdcall pops 12 + 4 = 16 bytes
        const std::uint32_t obj = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t p_simple = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t p_env = r(s.memory, s.gp[4] + 0xcu, 4);
        const std::uint32_t mode = r(s.memory, kModeFlag, 4);
        if (mode == 1u) {
            // keep use_simple = 1
        } else if (mode == 2u) {
            w(s.memory, s.observe, 0x1902e0u, p_simple, 1, 0u);
            w(s.memory, s.observe, 0x1902e0u, p_env, 4, 0xffffffffu);
        } else if (mode == 3u) {
            w(s.memory, s.observe, 0x1902e0u, p_simple, 1, 0u);
            w(s.memory, s.observe, 0x1902e0u, p_env, 4, 2u); // inactive slot
        } else {
            w(s.memory, s.observe, 0x1902e0u, p_simple, 1, 0u);
            w(s.memory, s.observe, 0x1902e0u, p_env, 4, 1u); // active slot
        }
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, 0x1902e0u, kScratch, 4, acc ^ obj ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u;
        return;
    }
    if (target == 0x18c3e0u) {
        // Simple dispatch: 1 stack arg -> pops 4 + 4 = 8 bytes
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, 0x18c3e0u, kScratch, 4, a0 ^ s.gp[2] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == 0x18c090u) {
        // Spatial prepare: 2 stack args -> pops 8 + 4 = 12 bytes
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, 0x18c090u, kScratch, 4, a0 ^ a1 ^ s.gp[6] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
        return;
    }
    if (target == 0x18c130u) {
        // Spatial emit: 6 stack args -> pops 24 + 4 = 28 bytes
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a2 = r(s.memory, s.gp[4] + 0xcu, 4);
        const std::uint32_t a3 = r(s.memory, s.gp[4] + 0x10u, 4);
        w(s.memory, s.observe, 0x18c130u, kScratch, 4, a0 ^ a2 ^ a3 ^ s.gp[7] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 28u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010500u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t tag_table = 0x10010000u;
    constexpr std::uint32_t tag_data = 0x10012000u;
    constexpr std::uint32_t occ_data = 0x10014000u;
    constexpr std::uint32_t env_table = 0x10016000u;
    constexpr std::uint32_t bsp_globals = 0x10018000u;
    constexpr std::uint32_t bsp_block = 0x1001a000u;
    constexpr std::uint32_t sound_pos = 0x1001c000u;

    const std::uint16_t sound_tag_idx = std::uint16_t(1u + pick(15u));
    const std::uint32_t sound_tag = (std::uint32_t(rng()) << 16u) | sound_tag_idx;
    const std::uint16_t occ_tag_idx = 20u;
    const std::uint32_t occ_tag = (std::uint32_t(rng()) << 16u) | occ_tag_idx;
    const std::uint32_t obj_handle = (shape == 0u) ? 0xffffffffu : (std::uint32_t(rng()) & 0x7fffffffu);

    m.put(stack, 0x18c3d4u);
    m.put(stack + 4u, obj_handle);
    m.put(stack + 8u, sound_tag);
    m.put(stack + 0xcu, fbits(0.5f + float(pick(8u)) * 0.125f));

    m.put(0x4f0414u, tag_table);
    m.put(tag_table + std::uint32_t(sound_tag_idx) * 16u + 8u, tag_data);
    m.put(tag_table + std::uint32_t(occ_tag_idx) * 16u + 8u, occ_data);
    m.put(tag_data, (shape == 1u) ? 4u : 0u, 1);

    m.put(0x4f2c50u, env_table);
    // env slot 1 (active): base = env_table + 1*72 + 0x88 = env_table + 0xd0
    const std::uint32_t env1 = env_table + 72u + 0x88u;
    m.put(env1 + 0x6u, 1u, 1); // active_flag (+0x8e)
    m.put(env1 + 0x18u, fbits(0.0f)); // normal.x
    m.put(env1 + 0x1cu, fbits(0.0f)); // normal.y
    m.put(env1 + 0x20u, fbits(1.0f)); // normal.z
    m.put(env1 + 0x30u, fbits(1.0f)); // origin.x
    m.put(env1 + 0x34u, fbits(2.0f)); // origin.y
    m.put(env1 + 0x38u, fbits(3.0f)); // origin.z
    // env slot 2 (inactive)
    const std::uint32_t env2 = env_table + 2u * 72u + 0x88u;
    m.put(env2 + 0x6u, 0u, 1);

    m.put(0x474d08u, std::uint32_t(rng()));
    m.put(0x474ce8u, std::uint32_t(rng()));
    m.put(0x4ecc1cu, bsp_globals);
    m.put(bsp_globals + 0xc0u, (shape == 5u) ? 0u : 1u);
    m.put(bsp_globals + 0xc4u, bsp_block);
    m.put(0x14u, 0xffffffffu); // mapped for shape==5 (bsp_empty reads [0 + 0x14])
    m.put(bsp_block + 0x14u, (shape == 4u || shape == 6u) ? 0xffffffffu : occ_tag);

    m.put(0x46a18cu, fbits(0.25f)); // threshold
    m.put(0x46a0e8u, fbits(0.0f));  // zero

    for (std::uint32_t off = 0u; off < 0x18u; off += 4u)
        m.put(occ_data + off, std::uint32_t(rng()));

    // sound_pos.z relative to origin.z = 3.0f determines signed_dist:
    float sz = 3.1f; // middle band (|0.1| <= 0.25)
    if (shape == 8u) sz = 5.0f;       // positive (+2.0 > 0.25)
    else if (shape == 9u) sz = 1.0f;  // negative (-2.0 < -0.25)
    m.put(sound_pos + 0x0u, fbits(1.5f));
    m.put(sound_pos + 0x4u, fbits(2.5f));
    m.put(sound_pos + 0x8u, fbits(sz));

    std::uint32_t qmode = 0u; // active env 1
    if (shape == 2u) qmode = 1u;      // query keeps simple=1
    else if (shape == 3u) qmode = 3u; // env 2 inactive
    else if (shape == 4u) qmode = 2u; // env = -1
    m.put(kModeFlag, qmode);
    m.put(kScratch, 0u);

    if (shape >= 10u) {
        const std::uint32_t drops[]{0x4f0414u, env_table, bsp_globals, occ_data};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[3] = sound_pos;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18c1f0(v); }, route);
}
void reference(WorldState &s) { original::run_18c1f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_SOUND_SPATIAL_DISPATCH");
    std::mt19937 rng(0x18c1f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 7u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
