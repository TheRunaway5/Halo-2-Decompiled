// Validate native TU1.5 Havok high-frequency rigid-body deactivator (31E690)
// against its source bodies in source_physics_deactivation_tu15_generated.cpp
// and death_cycle_runtime_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_high_freq_deactivate.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_high_freq_deactivate_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t deact_base = 0x10010000u;
constexpr std::uint32_t body_base = 0x10020000u;
constexpr std::uint32_t motion_base = 0x10030000u;
constexpr std::uint32_t out_slot = 0x10040000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

template<class Mem>
void put_vec4(Mem &m, std::uint32_t addr, float x, float y, float z, float w) {
    m.put(addr + 0x0u, fbits(x));
    m.put(addr + 0x4u, fbits(y));
    m.put(addr + 0x8u, fbits(z));
    m.put(addr + 0xcu, fbits(w));
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1d9ba6u);
    m.put(stack + 4u, out_slot);
    m.put(stack + 8u, body_base);
    m.put(out_slot, 0xaau, 1);

    m.put(body_base + 0x3cu, motion_base);
    m.put(deact_base + 0x08u, fbits(1.5f)); // rot_scale_sq
    m.put(deact_base + 0x58u, fbits(0.1f)); // pos_threshold
    m.put(deact_base + 0x5cu, fbits(0.1f)); // rot_threshold

    put_vec4(m, deact_base + 0x30u, 1.0f, 2.0f, 3.0f, 0.0f);
    put_vec4(m, deact_base + 0x40u, 0.0f, 0.0f, 0.0f, 1.0f);

    switch (shape) {
    case 0: // should_deactivate (tiny pos & rot delta)
    case 1:
        put_vec4(m, motion_base + 0xb0u, 1.01f, 2.01f, 3.01f, 0.0f);
        put_vec4(m, motion_base + 0x30u, 0.005f, 0.005f, 0.005f, 0.999f);
        break;
    case 2: // kept_active_pos_exceeded
    case 3:
        put_vec4(m, motion_base + 0xb0u, 1.5f, 2.0f, 3.0f, 0.0f);
        put_vec4(m, motion_base + 0x30u, 0.0f, 0.0f, 0.0f, 1.0f);
        break;
    case 4: // kept_active_rot_exceeded (pos ok, rot large)
    case 5:
        put_vec4(m, motion_base + 0xb0u, 1.001f, 2.001f, 3.001f, 0.0f);
        put_vec4(m, motion_base + 0x30u, 0.2f, 0.1f, 0.0f, 0.97f);
        break;
    case 6: // NaN position or rotation -> kept active
        if (n & 16u) {
            m.put(motion_base + 0xb0u, 0x7fc00123u);
            m.put(motion_base + 0xb4u, fbits(2.0f));
            m.put(motion_base + 0xb8u, fbits(3.0f));
            m.put(motion_base + 0xbcu, fbits(0.0f));
            put_vec4(m, motion_base + 0x30u, 0.0f, 0.0f, 0.0f, 1.0f);
        } else {
            put_vec4(m, motion_base + 0xb0u, 1.0f, 2.0f, 3.0f, 0.0f);
            m.put(motion_base + 0x30u, 0x7fc00456u);
            m.put(motion_base + 0x34u, fbits(0.0f));
            m.put(motion_base + 0x38u, fbits(0.0f));
            m.put(motion_base + 0x3cu, fbits(1.0f));
        }
        break;
    default: // fault injection
        put_vec4(m, motion_base + 0xb0u, 1.0f, 2.0f, 3.0f, 0.0f);
        put_vec4(m, motion_base + 0x30u, 0.0f, 0.0f, 0.0f, 1.0f);
        {
            const std::uint32_t drops[]{body_base + 0x3cu, deact_base + 0x58u, motion_base + 0xb0u, deact_base + 0x5cu};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = deact_base;
    if (c.abi.x87_depth > 5u && shape != 7u) c.abi.x87_depth = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_31e690(v); });
}
void reference(WorldState &s) { original::run_31e690(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_HIGH_FREQ_DEACTIVATE");
    std::mt19937 rng(0x31e690u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
