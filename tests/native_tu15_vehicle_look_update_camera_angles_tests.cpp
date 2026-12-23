// Validate native TU1.5 vehicle look update_camera_angles (18A300).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_look_update_camera_angles.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_look_update_camera_angles_detail;
namespace logic = halo2::native_vehicle_look_update_camera_angles;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }

static std::uint64_t native_read64(const SourcePhysicsContactMemory &memory, std::uint32_t address) {
    std::array<std::byte, 8> bytes; memory.read(address, bytes); std::uint64_t result = 0;
    for (unsigned i = 0; i < 8; ++i) result |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return result;
}
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
static std::uint64_t native_double_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::double_spill(x, status);
}
static long double native_fcos(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fcos(x, status);
}
static long double native_fsin(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fsin(x, status);
}
static long double native_fpatan(long double y, long double x) {
    std::uint16_t dummy = 0;
    return halo2::native_tu15_x87::fpatan(y, x, dummy);
}

static void run_11f7e0(WorldState &s) {
    log_call(entry_hash(s, 0x11f7e0u));
    if (policy == 7u) throw std::runtime_error("Child fault");
    s.pop();
    const float r = ((policy & 3u) == 0u) ? -0.35f : (((policy & 3u) == 1u) ? 0.0f : 0.45f);
    s.xmm[0] = _mm_set_ss(r);
}
static void run_bad60(WorldState &s) {
    log_call(entry_hash(s, 0xbad60u));
    s.pop();
    const std::uint32_t out_fwd = r(s.memory, s.gp[4] + 4u, 4);
    s.gp[4] += 12u;
    if (out_fwd != 0u) {
        w(s.memory, s.observe, 0x18a3e0u, out_fwd + 0u, 4, 0x3f4ccccdu); // 0.8f
        w(s.memory, s.observe, 0x18a3e0u, out_fwd + 4u, 4, 0x3f19999au); // 0.6f
        w(s.memory, s.observe, 0x18a3e0u, out_fwd + 8u, 4, 0x00000000u);
    }
    s.gp[0] = 1u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x11f7e0u) { run_11f7e0(s); return; }
    if (target == 0xbad60u) { run_bad60(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x189fd0u) {
        // Populate SeatCameraQuery at esi (gp[6])
        const std::uint32_t q = s.gp[6];
        w(s.memory, s.observe, 0x18a34bu, q + 0u, 4, 0x00010002u);
        const std::uint32_t seat = (policy == 0u) ? 0xffffu : 0u;
        w(s.memory, s.observe, 0x18a34bu, q + 4u, 2, seat);
        w(s.memory, s.observe, 0x18a34bu, q + 8u, 4, (policy == 0u || policy == 1u) ? 0u : 0x2002a000u);
        s.gp[0] = (policy == 0u) ? 0u : 1u;
    } else {
        s.gp[0] = (policy & 1u) ? 1u : 0u;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put64(Memory &m, std::uint32_t addr, std::uint64_t v) {
    m.put(addr, std::uint32_t(v & 0xffffffffu));
    m.put(addr + 4u, std::uint32_t(v >> 32u));
}
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
std::uint32_t rand_f32(std::mt19937 &rng, bool allow_special) {
    if (allow_special) {
        std::mt19937_64 f(rng());
        return special_float(f);
    }
    const float v = float(int(rng() % 401) - 200) * 0.05f;
    return std::bit_cast<std::uint32_t>(v);
}

std::uint32_t small_f32(std::mt19937 &rng) {
    const float v = float(int(rng() % 201) - 100) * 0.1f; // [-10.0, 10.0]
    return std::bit_cast<std::uint32_t>(v);
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t k = 0; k < 0x60u; ++k) m.put(stack - 0xc0u + k * 4u, small_f32(rng));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    c.abi.x87_depth = std::uint32_t(rng() % 3u);

    const std::uint32_t look_tbl = 0x20020000u;
    const std::uint32_t gcfg = 0x20021000u;
    const std::uint32_t prof = 0x20023000u;
    const std::uint32_t veh_def = 0x20024000u;
    const std::uint32_t objs = 0x20025000u;
    const std::uint32_t obj_data = 0x20026000u;
    const std::uint32_t obj_inst = 0x20027000u;
    const std::uint32_t tags = 0x20028000u;
    const std::uint32_t seat_arr = 0x20029000u;
    const std::uint32_t seat_params = 0x2002a000u;
    const std::uint32_t tglob = 0x2002b000u;
    for (std::uint32_t k = 0; k < 0x100u; ++k) m.put(look_tbl + k * 4u, small_f32(rng));
    fill_words(m, gcfg, 0x80u, rng);
    for (std::uint32_t k = 0; k < 0x40u; ++k) m.put(prof + k * 4u, small_f32(rng));
    fill_words(m, veh_def, 0x100u, rng);
    for (std::uint32_t k = 0; k < 0x80u; ++k) m.put(obj_inst + k * 4u, small_f32(rng));
    for (std::uint32_t k = 0; k < 0x80u; ++k) m.put(seat_arr + k * 4u, small_f32(rng));
    for (std::uint32_t k = 0; k < 0x10u; ++k) m.put(seat_params + k * 4u, small_f32(rng));
    fill_words(m, tglob, 0x10u, rng);

    const unsigned shape = n % 12u;
    const std::uint32_t idx = (shape % 4u);
    c.abi.gp[0] = idx;
    c.policy = (shape == 0u) ? 0u : ((shape == 1u) ? 1u : ((shape == 11u && n % 19u == 18u) ? 7u : (2u + (shape % 2u))));
    m.put(stack + 4u, small_f32(rng)); // delta_yaw
    m.put(stack + 8u, small_f32(rng)); // delta_pitch

    const std::uint32_t look = look_tbl + 0x14u + idx * logic::kPlayerLookStride;
    m.put(look + 0x10u, small_f32(rng)); // yaw in [-10, 10]
    m.put(look + 0x14u, small_f32(rng)); // pitch
    m.put(look + 0x30u, (shape >= 6u) ? 1u : 0u, 1); // auto_level_active
    m.put(look + 0x80u, 0xbf490fdbu);
    m.put(look + 0x84u, 0x3f490fdbu);

    m.put(logic::kPlayerLookTablePtrAddr, look_tbl);
    m.put(logic::kGlobalsPtrAddr, gcfg);
    m.put(gcfg + 0xf4u, prof);
    m.put(prof + 0x5cu, 0x3f800000u);

    m.put(logic::kObjectHeaderArrayPtrAddr, objs);
    m.put(objs + 0x44u, obj_data);
    m.put(obj_data + 2u * 12u + 8u, obj_inst);
    m.put(obj_inst + 0x0u, 0x00010003u);
    m.put(obj_inst + 0x84u, (shape >= 5u) ? 0x3f800000u : 0x00000000u); // vel_z check
    m.put(obj_inst + 0x88u, small_f32(rng));
    m.put(obj_inst + 0x8cu, small_f32(rng));
    m.put(obj_inst + 0x90u, small_f32(rng));

    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(tags + 3u * 16u + 8u, veh_def);
    m.put(veh_def + 0x1ccu, seat_arr);
    m.put(seat_arr + 0x8u, 0u); // node_idx
    if (shape == 1u || shape == 2u) {
        m.put(seat_arr + 0x88u, 0x00000000u);
        m.put(seat_arr + 0x8cu, 0x00000000u);
    } else {
        m.put(seat_arr + 0x88u, 0xbf800000u);
        m.put(seat_arr + 0x8cu, 0x3f800000u);
    }

    if (shape == 4u) {
        m.put(seat_params + 0x08u, 0x00000000u); // auto_level = 0
        m.put(seat_params + 0x0cu, 0x00000000u);
        m.put(seat_params + 0x10u, 0x00000000u);
    } else {
        m.put(seat_params + 0x08u, (shape >= 6u) ? 0x3f000000u : 0x00000000u);
        m.put(seat_params + 0x0cu, 0xbf000000u);
        m.put(seat_params + 0x10u, 0x3f000000u);
    }

    m.put(logic::kGameTimeGlobalsPtrAddr, tglob);
    m.put(tglob + 0x0u, 1u, 1);
    m.put(tglob + 0x4u, 0x3d088889u);

    m.put(logic::kDefaultPitchMinAddr, 0xbf490fdbu);
    m.put(logic::kDefaultPitchMaxAddr, 0x3f490fdbu);
    m.put(logic::kPiAddr, 0x40490fdbu);
    m.put(logic::kTwoPiAltAddr, 0x40c90fdbu);
    m.put(logic::kTwoPiAddr, 0x40c90fdbu);
    m.put(logic::kMinSpeedThresholdAddr, 0x3dcccccd);
    put64(m, logic::kLevelingElevationRadAddr, std::bit_cast<std::uint64_t>(0.01));
    m.put(logic::kOneFloatAddr, 0x3f800000u);
    m.put(logic::kPitchAccelScaleAddr, 0x3f800000u);
    m.put(logic::kPitchAutoReturnRateAddr, 0x3f000000u);
    m.put(logic::kPitchClampStepNegAddr, 0xbf800000u);
    m.put(logic::kPitchClampStepPosAddr, 0x3f800000u);

    if (n % 29u == 28u) m.drop(logic::kObjectHeaderArrayPtrAddr);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18a300(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_18a300(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_LOOK_UPDATE_CAMERA_ANGLES");
    std::mt19937 rng(0x18a300u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
