// Validate native TU1.5 unit emotion target/blend setter (1110D0) against
// its source bodies in source_unit_cinematic_tu15_generated.cpp and
// physics_live_support_tu15_generated.cpp.
#include "campaign/native_tu15_unit_emotion_set.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_emotion_set_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t obj_arr_base = 0x10000000u;
constexpr std::uint32_t obj_data_base = 0x10010000u;
constexpr std::uint32_t obj_base = 0x10020000u;
constexpr std::uint32_t gt_base = 0x10040000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    const std::uint32_t obj_idx = pick(32u);
    const std::uint32_t unit_datum = (pick(0x10000u) << 16u) | obj_idx;
    const std::uint32_t obj_ptr = obj_base + pick(8u) * 0x800u;
    const std::int16_t cin_off = static_cast<std::int16_t>(0x380 + static_cast<int>(pick(8u) * 0x10u));
    const std::uint32_t state = obj_ptr + static_cast<std::uint32_t>(static_cast<std::int32_t>(cin_off));

    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_data_base);
    m.put(obj_data_base + obj_idx * 12u + 8u, obj_ptr);
    m.put(obj_ptr + 0x33eu, static_cast<std::uint16_t>(cin_off), 2);
    m.put(0x51df54u, gt_base);
    m.put(gt_base + 2u, static_cast<std::uint16_t>(30u + pick(31u)), 2);
    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x46a270u, fbits(255.0f));

    for (std::uint32_t off = 0x5cu; off < 0xa0u; off += 4u) m.put(state + off, std::uint32_t(rng()));
    m.put(state + 0x6cu, static_cast<std::uint16_t>(rng() & 0xffffu), 2);

    std::uint32_t handle = (pick(0xfffeu) << 16u) | pick(0x10000u); // active (hi != 0xffff)
    std::int16_t emotion = static_cast<std::int16_t>(pick(13u));
    float weight = float(pick(100u)) * 0.01f;
    float trans = 0.0f;

    switch (shape) {
    case 0: // inactive_channel
        handle = 0xffff0000u | pick(0x10000u);
        break;
    case 1: // valid_timed
        trans = 0.05f + float(pick(200u)) * 0.01f;
        break;
    case 2: // clear_timed (emotion == -1 or >= 13)
        emotion = (n & 16u) ? static_cast<std::int16_t>(-1) : static_cast<std::int16_t>(13 + pick(8u));
        trans = 0.1f + float(pick(100u)) * 0.02f;
        break;
    case 3: // valid_immediate_unclamped (0..255)
        weight = float(pick(100u)) * 0.009f;
        trans = (n & 16u) ? 0.0f : -0.25f;
        break;
    case 4: // valid_immediate_clamped (>1.0f or negative/NaN)
        weight = (n & 16u) ? (1.2f + float(pick(50u)) * 0.1f) : -0.5f;
        trans = 0.0f;
        break;
    case 5: // clear_immediate (emotion == -1)
        emotion = static_cast<std::int16_t>(-1);
        trans = 0.0f;
        break;
    case 6: // clear_immediate (emotion >= 13, mapped slot)
        emotion = static_cast<std::int16_t>(13 + pick(8u));
        trans = -1.0f;
        break;
    case 7: // NaN transition -> immediate, valid emotion (also negative emotion -2)
        if (n & 16u) {
            emotion = static_cast<std::int16_t>(-2);
            weight = 0.5f;
        }
        break;
    default: // fault injection
        trans = 0.5f;
        break;
    }

    m.put(state + 0x5cu, handle);
    m.put(stack + 0x0u, 0x1110b2u);
    m.put(stack + 0x4u, shape == 7u ? 0x7fc00123u : fbits(trans));

    if (shape == 8u) {
        const std::uint32_t drops[]{0x4ecbd0u, obj_ptr + 0x33eu, state + 0x5cu, 0x51df54u};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = unit_datum;
    c.abi.gp[6] = (c.abi.gp[6] & 0xffff0000u) | (static_cast<std::uint32_t>(static_cast<std::uint16_t>(emotion)));
    std::uint32_t lane0 = fbits(weight);
    std::memcpy(&c.abi.xmm[0], &lane0, 4);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1110d0(v); });
}
void reference(WorldState &s) { original::run_1110d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_EMOTION_SET");
    std::mt19937 rng(0x1110d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
