// Validate native TU1.5 weapon HUD telemetry snapshot builder (1055F0)
// against its source body in source_weapon_hud_tu15_generated.cpp.
#include "gameplay/weapons/native_tu15_weapon_hud_snapshot.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_weapon_hud_snapshot_detail;

namespace {
constexpr std::uint32_t obj_arr = 0x10010000u;
constexpr std::uint32_t obj_data = 0x10011000u;
constexpr std::uint32_t tags_base = 0x10020000u;
constexpr std::uint32_t weap_obj = 0x10030000u;
constexpr std::uint32_t weap_def = 0x10040000u;
constexpr std::uint32_t mag_defs = 0x10042000u;
constexpr std::uint32_t trig_defs = 0x10043000u;
constexpr std::uint32_t tgt_obj = 0x10050000u;
constexpr std::uint32_t tgt_def = 0x10051000u;
constexpr std::uint32_t model_def = 0x10052000u;
constexpr std::uint32_t node_defs = 0x10053000u;
constexpr std::uint32_t out_hud = 0x10060000u;
constexpr std::uint32_t gt_base = 0x10070000u;
constexpr std::uint32_t scratch = 0x10080000u;
constexpr std::uint32_t cfg_slot = 0x10080010u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    const std::uint32_t cfg = r(s.memory, cfg_slot, 4);
    std::mt19937_64 random(hash);
    std::uint32_t cleanup = 0u;
    if (target == 0x1059c0u) {
        s.gp[0] = 32u + (std::uint32_t(random()) & 0x3fu);
        cleanup = 8u;
    } else if (target == 0x10b330u) {
        s.gp[0] = (cfg == 2u) ? 1u : 0u;
        cleanup = 8u;
    } else if (target == 0xbcdf0u) {
        s.gp[0] = tgt_obj;
        cleanup = 4u;
    } else if (target == 0xbad60u) {
        const std::uint32_t out_mat = s.gp[3]; // EBX = esp+0x30 (after 3 pushes = pre+0x24 -> +0x54..+0x5c? Wait: 0x105869 reads esp+0x84!)
        w(s.memory, s.observe, 0xbad60u, out_mat + 0x48u, 4, fbits(1.5f));
        w(s.memory, s.observe, 0xbad60u, out_mat + 0x4cu, 4, fbits(2.5f));
        w(s.memory, s.observe, 0xbad60u, out_mat + 0x50u, 4, fbits(3.5f));
        s.gp[0] = 1u;
        cleanup = 12u;
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + cleanup;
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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x120u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x105500u);
    m.put(scratch, 0u);

    const std::uint32_t weap_idx = 1u + pick(8u);
    const std::uint32_t weap_datum = (0x1234u << 16u) | weap_idx;
    const std::uint32_t weap_tag_idx = 2u;
    const std::uint32_t tgt_tag_idx = 4u;
    const std::uint32_t mdl_tag_idx = 6u;

    m.put(0x4ecbd0u, obj_arr);
    m.put(obj_arr + 0x44u, obj_data);
    m.put(obj_data + weap_idx * 12u + 8u, weap_obj);
    m.put(0x4f0414u, tags_base);
    m.put(tags_base + weap_tag_idx * 16u + 8u, weap_def);
    m.put(tags_base + tgt_tag_idx * 16u + 8u, tgt_def);
    m.put(tags_base + mdl_tag_idx * 16u + 8u, model_def);

    m.put(0x51df54u, gt_base);
    m.put(gt_base + 2u, static_cast<std::uint16_t>(30u), 2);
    m.put(0x46a0c4u, fbits(1.0f / 255.0f));
    m.put(0x46a0ccu, fbits(1.5f));
    m.put(0x46a0d0u, fbits(1.0f));

    m.put(weap_obj + 0x00u, (0x0100u << 16u) | weap_tag_idx);
    m.put(weap_obj + 0x16cu, static_cast<std::uint8_t>(pick(8u)), 1);
    m.put(weap_obj + 0x16eu, static_cast<std::uint8_t>(pick(8u)), 1);
    m.put(weap_obj + 0x175u, static_cast<std::uint8_t>(pick(256u)), 1);
    m.put(weap_obj + 0x177u, static_cast<std::uint8_t>(1u), 1);
    m.put(weap_obj + 0x180u, fbits(0.25f));
    m.put(weap_obj + 0x184u, fbits(0.5f));
    m.put(weap_obj + 0x194u, 0x00020003u);
    m.put(weap_obj + 0x20eu, static_cast<std::uint16_t>(15u), 2);
    static constexpr std::uint16_t mag_states[]{0u, 1u, 2u, 5u, 6u, 7u};
    m.put(weap_obj + 0x224u, mag_states[pick(6u)], 2);
    m.put(weap_obj + 0x22cu, static_cast<std::uint16_t>(8u), 2);
    m.put(weap_obj + 0x234u, mag_states[pick(6u)], 2);
    m.put(weap_obj + 0x23cu, static_cast<std::uint16_t>(4u), 2);

    for (std::uint32_t i = 0u; i < 2u; ++i) {
        m.put(mag_defs + i * 0x5cu + 0x0au, static_cast<std::uint16_t>(30u), 2);
        m.put(mag_defs + i * 0x5cu + 0x0cu, static_cast<std::uint16_t>(60u), 2);
    }

    m.put(tgt_obj + 0x00u, (0x0200u << 16u) | tgt_tag_idx);
    m.put(tgt_def + 0x38u, (0x0300u << 16u) | mdl_tag_idx);
    m.put(model_def + 0x68u, 4u);
    m.put(model_def + 0x6cu, node_defs);
    m.put(node_defs + 1u * 0x1cu, 0x11223344u);

    const bool backward = (shape == 6u);
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t p = out_hud;
    for (std::uint32_t i = 0u; i < 0x10u; ++i, p += step) m.put(p, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < 0x40u; off += 4u) m.put(out_hud + off, std::uint32_t(rng()));

    std::uint32_t mag_cnt = 0u;
    std::uint32_t trig_cnt = 0u;
    std::uint16_t btype = 0u;
    std::uint8_t bstate = 0u;
    std::uint16_t fl18 = 0u;
    std::uint32_t cfg = 0u;

    switch (shape) {
    case 0: // no_mags_no_tracking
        mag_cnt = 0u; trig_cnt = 0u;
        break;
    case 1: // mags_populated_only
        mag_cnt = 2u; trig_cnt = 0u;
        break;
    case 2: // tracking_acquire_ready
        mag_cnt = 1u; trig_cnt = 1u; btype = 5u; bstate = 0u; cfg = 2u;
        break;
    case 3: // tracking_locking_with_marker
        mag_cnt = 1u; trig_cnt = 1u; btype = 5u; bstate = 5u;
        break;
    case 4: // tracking_locked_on
        mag_cnt = 0u; trig_cnt = 1u; btype = 5u; bstate = 6u;
        break;
    case 5: // secondary_charge_ready
        mag_cnt = 0u; trig_cnt = 1u; btype = 2u; bstate = 2u; fl18 = 1u;
        break;
    case 6: // backward_zero_fill
        mag_cnt = 0u; trig_cnt = 0u;
        break;
    default: // fault injection
        mag_cnt = 1u; trig_cnt = 1u; btype = 5u; bstate = 5u;
        {
            const std::uint32_t drops[]{0x4ecbd0u, weap_obj + 0x180u, weap_def + 0x2c0u, 0x51df54u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(weap_def + 0x2c0u, mag_cnt);
    m.put(weap_def + 0x2c4u, mag_defs);
    m.put(weap_def + 0x2c8u, trig_cnt);
    m.put(weap_def + 0x2ccu, trig_defs);
    m.put(trig_defs + 6u, btype, 2);
    m.put(trig_defs + 0x18u, fl18, 2);
    m.put(weap_obj + 0x20cu, bstate, 1);
    m.put(cfg_slot, cfg);

    m.put(stack + 4u, weap_datum);
    m.put(stack + 8u, out_hud);

    random_abi(rng, c, stack);
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    if (c.abi.x87_depth > 6u && shape != 7u) c.abi.x87_depth = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1055f0(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_1055f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WEAPON_HUD_SNAPSHOT");
    std::mt19937 rng(0x1055f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
