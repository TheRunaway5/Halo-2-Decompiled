// Validate native TU1.5 sound listener cluster audibility check (2287B0)
// against its source body in source_sound_listener_selection_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_listener_audible_check.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_listener_audible_check_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t dist_slot = 0x10030010u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void dist_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x253070u);
    log_call(hash);
    w(s.memory, s.observe, 0x253070u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t bits = r(s.memory, dist_slot, 4);
    s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static void run_253070(WorldState &s) { dist_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x228900u);
    m.put(scratch, 0u);

    const std::uint32_t listeners = 0x10010000u;
    const std::uint32_t source = 0x10011000u;
    const std::uint32_t bsp = 0x10012000u;
    const std::uint32_t lst_idx = pick(4u);
    const std::uint32_t lst_entry = listeners + 0x88u + lst_idx * 0x48u;

    m.put(0x4f2c50u, listeners);
    m.put(0x4ecc18u, bsp);
    m.put(0x46a26cu, fbits(10.0f));
    m.put(dist_slot, fbits(5.0f));

    m.put(source + 0x00u, 0u, 1);
    m.put(source + 0x03u, static_cast<std::uint8_t>((pick(16u) << 4) | 1u), 1);
    m.put(source + 0x28u, 1u);
    m.put(source + 0x2cu, 2u, 2);

    m.put(lst_entry + 0x00u, 2u);
    m.put(lst_entry + 0x04u, 5u, 2);

    std::uint32_t scale_bits = fbits(1.0f);
    std::uint32_t ecx_val = lst_idx;
    std::mt19937_64 frng(rng());

    switch (shape) {
    case 0: // invalid_listener_rejected
        ecx_val = 0xffffffffu;
        break;
    case 1: // source_flag_exempt
        m.put(source + 0x00u, static_cast<std::uint8_t>(1u | (pick(127u) << 1)), 1);
        break;
    case 2: // source_class_exempt
        m.put(source + 0x03u, static_cast<std::uint8_t>((pick(16u) << 4) | (pick(2u) ? 0u : 2u)), 1);
        break;
    case 3: // source_cluster_invalid_rejected
        m.put(source + 0x2cu, 0xffffu, 2);
        break;
    case 4: // listener_cluster_invalid_rejected
        m.put(lst_entry + 0x04u, 0xffffu, 2);
        break;
    case 5: // same_bsp_audible
        m.put(lst_entry + 0x00u, 1u);
        break;
    case 6: // same_cluster_audible
        m.put(lst_entry + 0x04u, 2u, 2);
        break;
    case 7: // acoustic_within_threshold_audible (dist * scale < 10.0)
        m.put(dist_slot, fbits(4.0f));
        scale_bits = fbits(2.0f);
        break;
    case 8: // acoustic_exceeded_rejected (dist * scale >= 10.0)
        m.put(dist_slot, fbits(6.0f));
        scale_bits = fbits(2.0f);
        break;
    case 9: // special float NaN/Inf/subnormal stress
        m.put(dist_slot, special_float(frng));
        scale_bits = special_float(frng);
        m.put(0x46a26cu, special_float(frng));
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{source, 0x4f2c50u, listeners, 0x4ecc18u, 0x46a26cu};
            m.drop(drops[pick(5u)]);
        }
        break;
    }

    m.put(stack + 4u, scale_bits);
    random_abi(rng, c, stack);
    c.abi.gp[1] = ecx_val;
    c.abi.gp[2] = source;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2287b0(v); }, dist_child);
}
void reference(WorldState &s) { original::run_2287b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_LISTENER_AUDIBLE_CHECK");
    std::mt19937 rng(0x2287b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 7u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
