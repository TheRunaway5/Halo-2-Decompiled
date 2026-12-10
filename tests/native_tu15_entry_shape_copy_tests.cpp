// Validate native TU1.5 entry shape copy (C39B0) against its source bodies in
// native_light_shape and source_map_world_support. Covers kind 0 unscaled,
// kind 0 scaled (including NaN / -0.0f / finite floats), non-zero kind
// (positive & negative sign extension), both DF directions, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_entry_shape_copy.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_entry_shape_copy_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t entry_base = 0x10000000u;
constexpr std::uint32_t record_base = 0x10010000u;
constexpr std::uint32_t light_state_base = 0x10020000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 16u;
    const auto stack = 0x20010000u + pick(64u) * 4u;
    const bool backward = (shape == 4u || shape == 9u);

    for (std::uint32_t at = entry_base; at < entry_base + 0x90u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = record_base; at < record_base + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = light_state_base; at < light_state_base + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t entry = entry_base + 4u * pick(4u);
    const std::uint32_t record = record_base + (backward ? 0x100u : 4u * pick(16u));
    const std::uint32_t light_state = light_state_base + 4u * pick(4u);

    m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(light_state + 0x18u, std::bit_cast<std::uint32_t>(2.0f));
    m.put(light_state + 0x1cu, std::bit_cast<std::uint32_t>(3.0f));

    std::mt19937_64 wide(rng());
    switch (shape) {
    case 0u: // kind == 0, current_scale == neutral -> simple_unscaled
        m.put(entry + 0x3cu, 0u, 2);
        m.put(light_state + 0x1cu, std::bit_cast<std::uint32_t>(1.0f));
        break;
    case 1u: // kind == 0, current_scale != neutral -> simple_scaled
        m.put(entry + 0x3cu, 0u, 2);
        m.put(entry + 0x68u, std::bit_cast<std::uint32_t>(5.0f));
        break;
    case 2u: // kind > 0 -> shaped
        m.put(entry + 0x3cu, 1u + pick(8u), 2);
        break;
    case 3u: // kind < 0 (tests sign extension) -> shaped
        m.put(entry + 0x3cu, 0x8000u + pick(8u), 2);
        break;
    case 4u: // backward DF=1, simple_scaled
        m.put(entry + 0x3cu, 0u, 2);
        m.put(entry + 0x68u, std::bit_cast<std::uint32_t>(2.5f));
        break;
    case 5u: // kind == 0, NaN current_scale (unordered -> PF=1 -> scales!)
        m.put(entry + 0x3cu, 0u, 2);
        m.put(light_state + 0x1cu, 0x7fc00001u);
        m.put(entry + 0x68u, 0x7fc00002u);
        break;
    case 6u: // kind == 0, NaN base_scale & NaN entry+0x68 (ordered_mul_ss)
        m.put(entry + 0x3cu, 0u, 2);
        m.put(light_state + 0x18u, 0x7fc00003u);
        m.put(entry + 0x68u, 0x7fc00004u);
        break;
    case 7u: // kind == 0, -0.0f == +0.0f -> simple_unscaled
        m.put(entry + 0x3cu, 0u, 2);
        m.put(light_state + 0x1cu, 0x80000000u);
        m.put(0x46a0e8u, 0x00000000u);
        break;
    case 8u: // kind == 0, special floats
        m.put(entry + 0x3cu, 0u, 2);
        m.put(entry + 0x68u, special_float(wide));
        m.put(light_state + 0x18u, special_float(wide));
        m.put(light_state + 0x1cu, special_float(wide));
        break;
    case 9u: // backward DF=1, shaped
        m.put(entry + 0x3cu, 3u, 2);
        break;
    case 15u: { // memory fault injection
        m.put(entry + 0x3cu, 0u, 2);
        const std::uint32_t targets[]{entry, record, light_state, 0x46a0e8u};
        m.drop(targets[pick(4u)]);
        break;
    }
    default: // kind == 0 finite random floats
        m.put(entry + 0x3cu, 0u, 2);
        m.put(entry + 0x68u, 0x3f400000u + (std::uint32_t(rng()) & 0x007fffffu));
        m.put(light_state + 0x18u, 0x3f800000u + (std::uint32_t(rng()) & 0x007fffffu));
        m.put(light_state + 0x1cu, 0x40000000u + (std::uint32_t(rng()) & 0x007fffffu));
        break;
    }

    m.put(stack, 0xc30000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[6] = entry;
    c.abi.gp[2] = record;
    c.abi.gp[3] = light_state;
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_c39b0(v); });
}
void reference(WorldState &s) { original::run_c39b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_ENTRY_SHAPE_COPY");
    std::mt19937 rng(0xc39b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
