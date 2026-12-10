// Validate native TU1.5 sound-to-listener squared distance (12A930) against
// its source body in source_sound_listener_selection_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_listener_squared_distance.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_listener_squared_distance_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
namespace x87 = halo2::native_sound_x87_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static std::uint32_t native_single_spill(long double x, std::uint16_t &s) { return x87::single_spill(x, s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t sound_ptr = 0x10010000u;
constexpr std::uint32_t globals_ptr = 0x10020000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x12aa40u);

    m.put(0x4f2c50u, globals_ptr);
    m.put(0x45695cu, fbits(1e9f));

    const std::uint32_t lidx = pick(4u);
    const std::uint32_t lptr = globals_ptr + 0x88u + lidx * 0x48u;
    m.put(lptr + 0x30u, fbits(10.0f));
    m.put(lptr + 0x34u, fbits(20.0f));
    m.put(lptr + 0x38u, fbits(5.0f));

    m.put(sound_ptr + 0x0cu, fbits(13.0f));
    m.put(sound_ptr + 0x10u, fbits(24.0f));
    m.put(sound_ptr + 0x14u, fbits(3.0f));
    m.put(sound_ptr + 0x30u, fbits(4.0f));

    std::uint8_t mode_packed = 0x10u; // mode 1
    std::uint8_t shape_type = 0u;
    switch (shape) {
    case 0: // mode_zero_distance
        mode_packed = static_cast<std::uint8_t>(pick(16u)); // high nibble 0
        break;
    case 1: // mode_other_vector_length
        mode_packed = static_cast<std::uint8_t>(((2u + pick(13u)) << 4u) | pick(16u));
        break;
    case 2: // point_3d_squared_distance
        mode_packed = static_cast<std::uint8_t>(0x10u | pick(16u));
        shape_type = 0u;
        break;
    case 3: // cylinder_xy_squared_distance (dz = 5 - 3 = 2 in [0, 4])
        mode_packed = static_cast<std::uint8_t>(0x10u | pick(16u));
        shape_type = static_cast<std::uint8_t>(1u + pick(3u));
        break;
    case 4: // cylinder_out_of_height (dz < 0 or dz > height)
        mode_packed = static_cast<std::uint8_t>(0x10u | pick(16u));
        shape_type = 1u;
        m.put(sound_ptr + 0x14u, (pick(2u) == 0u) ? fbits(8.0f) : fbits(-2.0f));
        break;
    case 5: // special floats
        {
            std::mt19937_64 frng(rng());
            mode_packed = 0x10u;
            shape_type = static_cast<std::uint8_t>(pick(2u));
            m.put(sound_ptr + 0x14u, special_float(frng));
        }
        break;
    default: // fault injection
        mode_packed = 0x10u;
        shape_type = static_cast<std::uint8_t>(pick(2u));
        {
            const std::uint32_t drops[]{0x4f2c50u, lptr + 0x38u, sound_ptr + 0x14u, sound_ptr + 0x30u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(sound_ptr + 2u, shape_type, 1);
    m.put(sound_ptr + 3u, mode_packed, 1);

    random_abi(rng, c, stack);
    c.abi.gp[1] = sound_ptr;
    c.abi.gp[2] = lidx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_12a930(v); });
}
void reference(WorldState &s) { original::run_12a930(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_LISTENER_SQUARED_DISTANCE");
    std::mt19937 rng(0x12a930u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
