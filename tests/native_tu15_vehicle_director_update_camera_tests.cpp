// Validate native TU1.5 vehicle director update_camera (247140).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_director_update_camera.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_director_update_camera_detail;
namespace logic = halo2::native_vehicle_director_update_camera;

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

static void run_247020(WorldState &s) {
    log_call(entry_hash(s, 0x247020u));
    s.pop();
    s.gp[0] = (policy & 1u) ? 0xffffffffu : 0x00010002u;
}
static void run_247090(WorldState &s) {
    log_call(entry_hash(s, 0x247090u));
    s.pop();
    s.gp[0] = (policy & 2u) ? 0xffffffffu : 0x00010002u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x247020u) { run_247020(s); return; }
    if (target == 0x247090u) { run_247090(s); return; }
    log_call(mix(entry_hash(s, target), site));
    if (policy == 7u && target == 0x30bd0u) throw std::runtime_error("Child fault");
    s.pop();
    switch (target) {
    case 0xbcdf0u:
        s.gp[4] += 4u;
        s.gp[0] = (policy == 0u) ? 0u : 0x20030000u;
        break;
    case 0x172200u:
        s.gp[0] = 0x20031000u;
        break;
    case 0x175380u:
        s.gp[0] = (policy & 1u) ? 1u : 0u;
        break;
    case 0x30bd0u:
        s.xmm[0] = _mm_set_ss(1.0f + float(policy & 3u) * 0.5f);
        break;
    case 0x11fa50u:
        s.gp[0] = (policy & 1u) ? 1u : 0u;
        break;
    default:
        break;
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

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x80u, 0x40u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    c.abi.x87_depth = std::uint32_t(rng() % 3u);

    const std::uint32_t state = 0x20020000u;
    const std::uint32_t out = 0x20021000u;
    const std::uint32_t frame = 0x20022000u;
    const std::uint32_t eg = 0x20023000u;
    const std::uint32_t objs = 0x20024000u;
    const std::uint32_t obj_data = 0x20025000u;
    const std::uint32_t obj_inst = 0x20026000u;
    const std::uint32_t tglob = 0x20027000u;
    const std::uint32_t pglob = 0x20028000u;
    const std::uint32_t pdata = 0x20029000u;
    const std::uint32_t wup = 0x2002a000u;
    const std::uint32_t live_obj = 0x20030000u;
    const std::uint32_t focus = 0x20031000u;
    fill_words(m, state, 0x40u, rng);
    fill_words(m, out, 0x40u, rng);
    fill_words(m, frame, 0x10u, rng);
    fill_words(m, obj_inst, 0x100u, rng);
    fill_words(m, live_obj, 0x100u, rng);
    fill_words(m, focus, 0x18u, rng);
    fill_words(m, pdata, 0x200u, rng);

    m.put(stack + 4u, state);
    m.put(stack + 8u, out);
    m.put(stack + 12u, frame);

    const unsigned shape = n % 12u;
    const bool sp = (n % 23u == 0u);
    c.policy = (shape == 0u) ? 0u : ((shape == 11u && n % 19u == 18u) ? 7u : (1u + (shape % 3u)));
    const std::uint32_t target = (shape == 1u || shape == 2u) ? 0xffffffffu : 0x00010002u;
    m.put(state + 0x00u, rand_f32(rng, sp));
    m.put(state + 0x04u, rand_f32(rng, sp));
    m.put(state + 0x08u, rand_f32(rng, sp));
    m.put(state + 0x0cu, rand_f32(rng, sp));
    m.put(state + 0x10u, rand_f32(rng, sp));
    m.put(state + 0x14u, rand_f32(rng, sp));
    m.put(state + 0x18u, rand_f32(rng, sp));
    m.put(state + 0x1cu, rand_f32(rng, sp));
    m.put(state + 0x20u, rand_f32(rng, sp));
    m.put(state + 0x24u, rand_f32(rng, sp));
    m.put(state + 0x28u, (shape == 3u) ? 0xbf800000u : ((shape == 4u) ? 0x3f800000u : rand_f32(rng, sp)));
    m.put(state + 0x2cu, (shape == 5u) ? 0xffffffffu : 0x00010000u);
    m.put(state + 0x34u, target);
    m.put(state + 0x38u, (shape == 6u) ? 0xbf800000u : 0x3f800000u);
    // round(30 * 0.5) == 15 -> 15 triggers tracked_target, 14 increments to 15, 0 stays in orbit!
    const std::uint32_t ticks = (shape == 7u || shape == 8u) ? 15u : ((shape == 9u) ? 14u : 0u);
    m.put(state + 0x3cu, ticks, 1);
    m.put(state + 0x3du, (shape == 8u) ? 0xffu : 0u, 1);

    m.put(frame + 0x8u, rand_f32(rng, sp));

    m.put(logic::kGameEngineGlobalsPtrAddr, eg);
    m.put(eg + 8u, (shape == 1u || shape == 5u) ? 2u : 1u);

    m.put(logic::kObjectHeaderArrayPtrAddr, objs);
    m.put(objs + 0x44u, obj_data);
    m.put(obj_data + 2u * 12u + 8u, obj_inst);
    m.put(obj_inst + 0x116u, 0x20u, 2);
    m.put(obj_inst + 0x20u, rand_f32(rng, sp));
    m.put(obj_inst + 0x24u, rand_f32(rng, sp));
    m.put(obj_inst + 0x28u, rand_f32(rng, sp));
    m.put(live_obj + 0xaau, (shape == 7u || shape == 9u) ? 0u : 2u, 1);
    m.put(live_obj + 0x348u, (shape == 9u) ? 0x8000u : 0x0u, 2);

    m.put(logic::kGameTimeGlobalsPtrAddr, tglob);
    m.put(tglob + 0x0u, (shape == 10u) ? 0u : 1u, 1);
    m.put(tglob + 0x1u, (shape == 11u) ? 1u : 0u, 1);
    m.put(tglob + 0x2u, 30u, 2);
    m.put(tglob + 0x4u, 0x3d088889u);
    m.put(tglob + 0x8u, 100u + (rng() % 50u));

    m.put(logic::kPlayersArrayPtrAddr, pglob);
    m.put(pglob + 0x44u, pdata);
    m.put(pdata + 0x24u, (shape == 6u) ? 0xffffffffu : 0u);

    fill_words(m, logic::kPlayerControlTableAddr, 0x40u, rng);
    fill_words(m, logic::kPlayerControlTableAddr - 0x40u, 0x40u, rng);
    m.put(logic::kLocalCameraTableFlagAddr, (shape % 2u), 2);
    m.put(logic::kInputControllerTableAddr, 1u);
    m.put(logic::kInputOverrideFlagAddr, (shape == 11u) ? 1u : 0u, 1);
    fill_words(m, logic::kInputOverrideStateAddr, 0x10u, rng);
    fill_words(m, logic::kInputSlotTableAddr, 0x20u, rng);
    m.put(logic::kInputOverrideStateAddr + 0x10u, 1u, 1);
    m.put(logic::kInputSlotTableAddr + 0x10u, 1u, 1);

    m.put(logic::kWorldUpVectorPtrAddr, wup);
    m.put(wup + 0u, 0x00000000u);
    m.put(wup + 4u, 0x00000000u);
    m.put(wup + 8u, 0x3f800000u);

    m.put(logic::kHalfSecondScaleAddr, 0x3f000000u);
    m.put(logic::kTransitionThresholdAddr, 0x3f400000u);
    m.put(logic::kMinZoomDistanceAddr, 0x40000000u);
    m.put(logic::kMpTransitionLimitAddr, 0x40800000u);
    m.put(logic::kTransitionBiasAddr, 0x3f000000u);

    for (std::uint32_t k = 0; k < 16u; ++k) m.put(focus + k * 4u, rand_f32(rng, sp));
    if (n % 31u == 30u) m.drop(logic::kObjectHeaderArrayPtrAddr);
    if (n % 37u == 36u) m.denied_write = out + 0x4cu;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_247140(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_247140(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_DIRECTOR_UPDATE_CAMERA");
    std::mt19937 rng(0x247140u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
