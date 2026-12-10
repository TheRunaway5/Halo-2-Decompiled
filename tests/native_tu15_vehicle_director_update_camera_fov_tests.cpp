// Validate native TU1.5 vehicle director camera and FOV updater (245400).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_director_update_camera_fov.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_director_update_camera_fov_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kFovRet = 0x10050004u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_sound_x87_detail::single_spill(x, status);
}
long double native_fcos(long double x, std::uint16_t &status) {
    return owner::x87_fcos(x, status);
}
long double native_fsin(long double x, std::uint16_t &status) {
    return owner::x87_fsin(x, status);
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0xcdcf0u) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    const std::uint32_t vec_ptr = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t fx = r(s.memory, vec_ptr, 4);
    const std::uint32_t fy = r(s.memory, vec_ptr + 4u, 4);
    const std::uint32_t fz = r(s.memory, vec_ptr + 8u, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ fx ^ fy ^ fz ^ std::uint32_t(hash));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void update_pose_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x245060u);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    const std::uint32_t cam = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t fx = r(s.memory, s.gp[0], 4);
    const std::uint32_t fy = r(s.memory, s.gp[0] + 4u, 4);
    const std::uint32_t fz = r(s.memory, s.gp[0] + 8u, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, 0x245060u, kScratch, 4, acc ^ cam ^ fx ^ fy ^ fz ^ s.gp[1] ^ std::uint32_t(hash));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void query_fov_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x189f20u);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, 0x189f20u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    s.xmm[0] = _mm_set_ss(std::bit_cast<float>(r(s.memory, kFovRet, 4)));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_245060(WorldState &s) { update_pose_stub(s); }
static void run_189f20(WorldState &s) { query_fov_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t players_tbl = 0x10010000u;
    constexpr std::uint32_t players_data = 0x10012000u;
    constexpr std::uint32_t mapping = 0x10018000u;
    constexpr std::uint32_t ctrl_g = 0x10020000u;
    constexpr std::uint32_t game_g = 0x10030000u;
    constexpr std::uint32_t cam_defs = 0x10032000u;
    constexpr std::uint32_t director = 0x10034000u;
    constexpr std::uint32_t cam_out = 0x10036000u;
    constexpr std::uint32_t fov_cache = 0x10038000u;

    m.put(stack, 0x245560u);
    m.put(stack + 4u, fov_cache);
    m.put(stack + 8u, director);
    m.put(stack + 12u, cam_out);

    m.put(0x4f54f4u, players_tbl);
    m.put(players_tbl + 0x44u, players_data);
    m.put(0x4f54f0u, mapping);
    m.put(0x4f9b54u, ctrl_g);
    m.put(0x4ecc1cu, game_g);
    m.put(game_g + 0xf4u, cam_defs);
    m.put(cam_defs + 0x18u, std::bit_cast<std::uint32_t>(0.05f));
    m.put(cam_defs + 0x1cu, std::bit_cast<std::uint32_t>(1000.0f));
    m.put(0x47da8cu, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x56d324u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x56d328u, std::bit_cast<std::uint32_t>(2.0f));
    m.put(0x46a458u, std::bit_cast<std::uint32_t>(0.25f));
    m.put(kScratch, std::uint32_t(rng()));

    std::uint32_t user_idx = pick(4u);
    std::uint16_t player_slot = std::uint16_t(pick(8u));
    std::uint32_t player_datum = (0xe000u << 16u) | player_slot;
    std::uint32_t unit_datum = (0xa000u << 16u) | pick(64u);
    float raw_fov = 1.2f;
    float prev_fov = 1.0f;

    if (shape == 0u) {
        // invalid user (-1) -> note ctrl_g + (-1 * 0x94) must be mapped too!
        user_idx = 0xffffffffu;
        player_slot = 0xffffu; // 0xffffffff & 0xffff = 0xffff!
        raw_fov = 1.2f;
        prev_fov = 1.2f;
    } else if (shape == 1u) {
        player_datum = 0xffffffffu;
        player_slot = 0xffffu;
        raw_fov = 1.3f;
        prev_fov = 0.9f;
    } else if (shape == 2u) {
        raw_fov = 0.2f; // < min_fov (0.5f)
        prev_fov = 1.0f;
    } else if (shape == 3u) {
        raw_fov = 3.0f; // > max_fov (2.0f)
        prev_fov = 1.0f;
    } else if (shape == 4u) {
        raw_fov = 1.25f;
        prev_fov = 0.8f; // in range + adjust + changed
    } else if (shape == 5u) {
        unit_datum = 0xffffffffu;
        raw_fov = 1.25f;
        prev_fov = 1.25f; // in range + no adjust + unchanged
    }

    m.put(director, user_idx);
    if (user_idx != 0xffffffffu)
        m.put(mapping + 0xcu + user_idx * 4u, player_datum);
    const std::uint32_t p_entry = players_data + std::uint32_t(player_slot) * 0x21cu;
    m.put(p_entry + 0x2cu, unit_datum);

    const std::uint32_t c_entry = ctrl_g + user_idx * 0x94u;
    const float yaw = float(int(rng() % 628) - 314) * 0.01f;
    const float pitch = float(int(rng() % 300) - 150) * 0.01f;
    m.put(c_entry + 0x24u, std::bit_cast<std::uint32_t>(yaw));
    m.put(c_entry + 0x28u, std::bit_cast<std::uint32_t>(pitch));

    m.put(cam_out + 0x1cu, 0u);
    m.put(cam_out + 0x20u, 0u);
    m.put(cam_out + 0x28u, 0u);
    m.put(cam_out + 0x90u, 0u);
    m.put(cam_out + 0xa4u, 0u);
    m.put(fov_cache, std::bit_cast<std::uint32_t>(prev_fov));
    m.put(kFovRet, std::bit_cast<std::uint32_t>(raw_fov));

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_245400(v); },
        route,
        [](auto &v) { update_pose_stub(v); },
        [](auto &v) { query_fov_stub(v); });
}
void reference(WorldState &s) { original::run_245400(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_DIRECTOR_UPDATE_CAMERA_FOV");
    std::mt19937 rng(0x245400u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x4f54f4u, 0x4ecc1cu};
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
