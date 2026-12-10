// Validate native TU1.5 unit airborne falling scream trigger (E6B30) against
// its source body in physics_live_support. Covers negative/zero/boundary/long
// signed airborne ticks, velocity speed-squared boundary and overflow/NaN
// ordering, dual-NaN scalar add/mul operand order, preserved XMM upper lanes,
// and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_unit_airborne_scream.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_airborne_scream_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static std::array<std::uint32_t, 3> velocity_override{};
static bool use_velocity_override{};

static void run_bc200(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xbc200u);
    const std::uint32_t out_ptr = s.gp[1];
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    if (use_velocity_override) {
        w(s.memory, s.observe, 0xbc201u, out_ptr + 0u, 4, velocity_override[0]);
        w(s.memory, s.observe, 0xbc202u, out_ptr + 4u, 4, velocity_override[1]);
        w(s.memory, s.observe, 0xbc203u, out_ptr + 8u, 4, velocity_override[2]);
    } else {
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        const float vx = float(int(h & 0x3fu) - 32) * 0.25f;
        const float vy = float(int((h >> 6u) & 0x3fu) - 32) * 0.25f;
        const float vz = float(int((h >> 12u) & 0x3fu) - 32) * 0.25f;
        w(s.memory, s.observe, 0xbc201u, out_ptr + 0u, 4, u(vx));
        w(s.memory, s.observe, 0xbc202u, out_ptr + 4u, 4, u(vy));
        w(s.memory, s.observe, 0xbc203u, out_ptr + 8u, 4, u(vz));
    }
    s.gp[0] = 0x11223344u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_e72e0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xe72e0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 12u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0xa5a5a5a5u;
    s.gp[2] = h ^ 0x5a5a5a5au;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 12u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t obj_hdr_mem = 0x10200000u;
constexpr std::uint32_t obj_data_mem = 0x10210000u;
constexpr std::uint32_t unit_mem = 0x10220000u;
constexpr std::uint32_t gtime_mem = 0x10230000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 12u;
    const auto stack = 0x20040000u + std::uint32_t(rng() % 16u) * 4u;
    original::use_velocity_override = false;

    for (auto at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_hdr_mem; at < obj_hdr_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_data_mem; at < obj_data_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = unit_mem; at < unit_mem + 0x400u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = gtime_mem; at < gtime_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t slot = 1u + (rng() % 5u);
    const std::uint32_t handle = (0xe123u << 16u) | slot;
    m.put(0x4ecbd0u, obj_hdr_mem);
    m.put(obj_hdr_mem + 0x44u, obj_data_mem);
    m.put(obj_data_mem + slot * 12u + 0x08u, unit_mem);
    m.put(0x51df54u, gtime_mem);
    m.put(gtime_mem + 0x04u, u(1.0f / 30.0f));
    m.put(0x46a178u, u(0.25f));
    m.put(0x46a0d0u, u(4.0f));

    std::uint8_t ticks = 20u;
    if (shape == 0u) {
        ticks = 0u;
    } else if (shape == 1u) {
        // Negative signed byte (-10 = 0xf6) -> must sign-extend, NOT zero-extend to 246!
        ticks = 0xf6u;
    } else if (shape == 2u) {
        // Exact boundary: 10 * 0.025 == 0.25 -> zf=1 -> short_airborne!
        ticks = 10u;
        m.put(gtime_mem + 0x04u, u(0.025f));
    } else if (shape == 3u) {
        // Long airborne, slow velocity -> slow_fall
        ticks = 30u;
        original::use_velocity_override = true;
        original::velocity_override = {u(0.5f), u(0.5f), u(0.5f)};
    } else if (shape == 4u) {
        // Exact speed-squared boundary: 1^2 + 1^2 + 0^2 == 2.0 vs threshold 2.0 -> zf=1 -> slow_fall
        ticks = 30u;
        m.put(0x46a0d0u, u(2.0f));
        original::use_velocity_override = true;
        original::velocity_override = {u(0.0f), u(1.0f), u(1.0f)};
    } else if (shape == 5u) {
        // Fast fall -> triggers e72e0
        ticks = 30u;
        original::use_velocity_override = true;
        original::velocity_override = {u(2.0f), u(3.0f), u(-4.0f)};
    } else if (shape == 6u) {
        // Dual-NaN velocity components -> tests ordered_add_ss(xmm1, xmm2) at e6b95 and e6ba0!
        ticks = 30u;
        original::use_velocity_override = true;
        original::velocity_override = {0x7fc00101u, 0x7fc00102u, 0x7fc00103u};
    } else if (shape == 7u) {
        // NaN dt_per_tick -> tests ordered_mul_ss(xmm0, dt) at e6b58 and preserves xmm0 upper lanes!
        ticks = 30u;
        m.put(gtime_mem + 0x04u, 0x7fc00202u);
    } else if (shape == 8u) {
        // Special floats on dt and velocity
        std::mt19937_64 fp_rng(rng());
        ticks = static_cast<std::uint8_t>(rng() & 0xffu);
        m.put(gtime_mem + 0x04u, special_float(fp_rng));
        original::use_velocity_override = true;
        original::velocity_override = {special_float(fp_rng), special_float(fp_rng), special_float(fp_rng)};
    } else if (shape == 9u) {
        // Memory faults at diverse points
        ticks = 30u;
        const auto pick = rng() % 4u;
        if (pick == 0u) m.drop(obj_hdr_mem);
        else if (pick == 1u) m.drop(unit_mem);
        else if (pick == 2u) m.drop(gtime_mem);
        else m.drop(0x46a0d0u);
    } else {
        ticks = static_cast<std::uint8_t>(rng() & 0x7fu);
    }

    m.put(unit_mem + 0x39au, ticks, 1);

    random_abi(rng, c, stack);
    c.abi.gp[6] = handle; // ESI = unit handle
    m.put(stack + 0x00u, 0xfeedfaceu);
    return c;
}

void reference(WorldState &s) { original::run_e6b30(s); }

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_e6b30(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0xbc200u: original::run_bc200(v); break;
            case 0xe72e0u: original::run_e72e0(v); break;
            default: throw std::logic_error("unexpected E6B30 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_AIRBORNE_SCREAM");
    std::mt19937 rng(0xe6b30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
