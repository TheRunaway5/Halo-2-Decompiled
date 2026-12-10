// Validate native TU1.5 player targeting input & aim-assist lead update (1AD4F0)
// against its original body in source_targeting_input_tu15_reference.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_targeting_input_update.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_targeting_input_update_detail;

namespace {
constexpr std::uint32_t lead_out = 0x10010000u;
constexpr std::uint32_t result_out = 0x10010100u;
constexpr std::uint32_t players_glob = 0x10011000u;
constexpr std::uint32_t players_arr = 0x10012000u;
constexpr std::uint32_t players_data = 0x10013000u;
constexpr std::uint32_t control_glob = 0x10014000u;
constexpr std::uint32_t objects_arr = 0x10015000u;
constexpr std::uint32_t objects_data = 0x10016000u;
constexpr std::uint32_t target_obj_mem = 0x10017000u;
constexpr std::uint32_t mode_slot = 0x10018000u;
constexpr std::uint32_t scratch = 0x10018100u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void mock_1af490(WorldState &s) {
    const auto hash = entry_hash(s, 0x1af490u);
    log_call(hash);
    w(s.memory, s.observe, 0x1af490u, scratch, 4, std::uint32_t(hash));
    const std::uint32_t unit_datum = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t out_vec = r(s.memory, s.gp[4] + 8u, 4);
    s.pop();
    s.gp[4] += 8u;
    const float base = (unit_datum & 1u) ? 2.5f : -1.25f;
    w(s.memory, s.observe, 0x1af490u, out_vec + 0u, 4, fbits(base));
    w(s.memory, s.observe, 0x1af490u, out_vec + 4u, 4, fbits(base + 1.0f));
    w(s.memory, s.observe, 0x1af490u, out_vec + 8u, 4, fbits(base * 0.5f));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch + 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t cfg = r(s.memory, mode_slot, 4);

    if (target == 0x158290u) {
        s.pop();
        s.gp[0] = (cfg & 3u); // 0, 1, or 2
    } else if (target == 0xcdbb0u) {
        s.pop();
        s.gp[0] = 0x11110002u;
    } else if (target == 0x1adc90u) {
        s.pop();
        s.gp[4] += 4u;
        s.gp[0] = (cfg & 4u) ? 0u : 1u;
    } else if (target == 0xbcf70u) {
        s.pop();
        s.gp[0] = 0x22220003u;
    } else if (target == 0xcdcf0u) {
        s.pop();
        s.gp[4] += 4u;
        s.gp[0] = std::uint32_t(random());
    } else if (target == 0x1adf60u) {
        const std::uint32_t assist_out = r(s.memory, s.gp[4] + 20u, 4);
        s.pop();
        s.gp[4] += 20u;
        const bool ok = (cfg & 8u) == 0u;
        s.gp[0] = ok ? 1u : 0u;
        if (ok) {
            const std::uint32_t tgt_datum = (cfg & 128u) ? 0xffffffffu : 0x33330005u;
            w(s.memory, s.observe, target, assist_out + 0x00u, 4, tgt_datum);
            w(s.memory, s.observe, target, assist_out + 0x04u, 4, 0x00000007u);
            w(s.memory, s.observe, target, assist_out + 0x28u, 1, (cfg & 32u) ? 1u : 0u);
            const float dx = (cfg & 16u) ? 0.0f : 3.0f;
            const float dy = (cfg & 16u) ? 0.0f : 4.0f;
            w(s.memory, s.observe, target, assist_out + 0x2cu, 4, fbits(dx));
            w(s.memory, s.observe, target, assist_out + 0x30u, 4, fbits(dy));
            w(s.memory, s.observe, target, assist_out + 0x34u, 4, fbits(1.5f));
            const float mag = (cfg & 64u) ? 0.5f : 0.0f;
            const float aut = (cfg & 256u) ? 0.4f : 0.0f;
            w(s.memory, s.observe, target, assist_out + 0x4cu, 4, fbits(mag));
            w(s.memory, s.observe, target, assist_out + 0x50u, 4, fbits(aut));
            w(s.memory, s.observe, target, assist_out + 0x54u, 4, fbits(0.75f));
            w(s.memory, s.observe, target, assist_out + 0x74u, 1, (cfg & 512u) ? 2u : 0u);
        }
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
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static long double native_fcos(long double x, std::uint16_t &s) { return owner::x87_fcos(x, s); }
static long double native_fsin(long double x, std::uint16_t &s) { return owner::x87_fsin(x, s); }
static std::uint32_t native_single_spill(long double x, std::uint16_t &s) { return owner::x87_single_spill(x, s); }
static void run_1af490(WorldState &s) { mock_1af490(s); }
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
    for (std::uint32_t at = stack - 0x120u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1ad400u);
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);

    m.put(0x4f54f0u, players_glob);
    m.put(0x4f54f4u, players_arr);
    m.put(players_arr + 0x44u, players_data);
    m.put(0x4f9b54u, control_glob);
    m.put(0x4ecbd0u, objects_arr);
    m.put(objects_arr + 0x44u, objects_data);
    m.put(0x474c24u, static_cast<std::uint16_t>((pick(2u) == 0u) ? 0u : 0xffffu), 2);
    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x46a0ecu, fbits(1e-4f));

    for (std::uint32_t off = 0u; off < 0x10u; off += 4u) m.put(lead_out + off, 0u);
    for (std::uint32_t off = 0u; off < 0x28u; off += 4u) m.put(result_out + off, 0u);

    std::uint32_t user_idx = pick(2u);
    const std::uint32_t p_idx = 1u;
    const std::uint32_t p_datum = (0x0100u << 16u) | p_idx;
    m.put(players_glob + 0x0cu + user_idx * 4u, p_datum);

    // Populate both p_idx (valid user) and 0xffff (invalid user_idx == -1) player slots
    auto init_prec = [&](std::uint32_t idx, std::uint32_t unit_datum) {
        const std::uint32_t rec = players_data + idx * 0x21cu;
        m.put(rec + 0x2cu, unit_datum);
        m.put(rec + 0xc0u, static_cast<std::uint8_t>(2u), 1);
    };
    init_prec(p_idx, 0x04000001u);
    init_prec(0xffffu, 0xffffffffu);

    // Control slot for user_idx and for 0xffffffffu (wrapping arithmetic in 32-bit)
    auto init_ctrl = [&](std::uint32_t uidx) {
        const std::uint32_t base = control_glob + uidx * 0x94u;
        m.put(base + 0x24u, fbits(0.4f));
        m.put(base + 0x28u, fbits(0.2f));
        m.put(base + 0x42u, static_cast<std::uint16_t>(1u), 2);
    };
    init_ctrl(user_idx);
    init_ctrl(0xffffffffu);

    // Target object datum 0x33330005u -> index 5
    const std::uint32_t tgt_hdr = objects_data + 5u * 12u;
    m.put(tgt_hdr + 3u, static_cast<std::uint8_t>(0u), 1); // biped
    m.put(tgt_hdr + 8u, target_obj_mem);
    m.put(target_obj_mem + 0x13cu, 0x55550001u);

    std::uint32_t cfg = 0u;
    switch (shape) {
    case 0: // unsupported_camera_mode
        cfg = 2u;
        break;
    case 1: // aim_params_unavailable
        cfg = (pick(2u) ? 1u : 0u) | 4u;
        break;
    case 2: // no_aim_target_acquired
        cfg = 8u;
        break;
    case 3: // lead_degenerate_zero (horiz_sq <= eps, no commit)
        cfg = 16u;
        break;
    case 4: // lead_computed_non_unit_target
        cfg = 64u | 512u;
        m.put(tgt_hdr + 3u, static_cast<std::uint8_t>(4u), 1); // non-unit
        break;
    case 5: // lead_computed_unit_target (autoaim commit)
        cfg = 256u;
        m.put(tgt_hdr + 3u, static_cast<std::uint8_t>(pick(2u)), 1); // biped or vehicle
        break;
    case 6: // lead_computed_unit_target (lock_flag commit, camera valid)
        cfg = 32u | 1u;
        m.put(0x474c24u, static_cast<std::uint16_t>(1u), 2);
        break;
    case 7: // invalid_user_no_camera_adjust (user_idx = -1, unit_b = -1)
        user_idx = 0xffffffffu;
        cfg = 64u | 128u;
        break;
    default: // fault injection
        cfg = 64u;
        {
            const std::uint32_t drops[]{0x4f54f4u, 0x4f9b54u, 0x46a0d0u, 0x4ecbd0u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(mode_slot, cfg);
    m.put(stack + 4u, lead_out);

    random_abi(rng, c, stack);
    c.abi.gp[0] = user_idx;
    c.abi.gp[3] = result_out;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1ad4f0(v); },
        dispatch_child,
        mock_1af490);
}
bool native_with_observation(WorldState &s) {
    owner::run_native(s, dispatch_child, mock_1af490);
    return true;
}
void reference(WorldState &s) { original::run_1ad4f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TARGETING_INPUT_UPDATE");
    std::mt19937 rng(0x1ad4f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    std::set<std::uint32_t> visited;
    for (unsigned n = 0; n < cases; ++n) {
        auto c = author(rng, n);
        if (mode == "full-observation") {
            if (!compare_instruction_interruptions(n, c, native_with_observation, reference, t, visited)) return 1;
        } else if (!compare(n, c, native, reference, t)) return 1;
    }
    if (mode == "full-observation") {
        if (cases >= 120 && visited.size() != 208) throw std::runtime_error("Incomplete targeting instruction coverage");
    } else if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
