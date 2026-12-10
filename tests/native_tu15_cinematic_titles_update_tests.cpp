// Validate native TU1.5 cinematic globals and chapter titles update (13F160)
// against its source body in source_workshop_titles_tu15_generated.cpp.
#include "campaign/native_tu15_cinematic_titles_update.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_cinematic_titles_update_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t cin_base = 0x10000000u;
constexpr std::uint32_t gt_base = 0x10010000u;
constexpr std::uint32_t scen_base = 0x10020000u;
constexpr std::uint32_t titles_data_base = 0x10030000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    const float dt = 1.0f / 30.0f;
    m.put(0x51df50u, cin_base);
    m.put(0x51df54u, gt_base);
    m.put(0x4ecc20u, scen_base);
    m.put(0x46a0d0u, fbits(1.0f));
    m.put(gt_base + 4u, fbits(dt));

    const std::uint32_t num_titles = 4u;
    m.put(scen_base + 0x1f0u, num_titles);
    m.put(scen_base + 0x1f4u, titles_data_base);
    for (std::uint32_t i = 0u; i < num_titles; ++i) {
        m.put(titles_data_base + i * 0x24u + 0x1cu, fbits(1.0f + float(i) * 0.5f));
        m.put(titles_data_base + i * 0x24u + 0x20u, fbits(0.5f));
    }

    // Defaults: idle
    m.put(cin_base + 0x00u, fbits(0.0f));
    m.put(cin_base + 0x04u, 0u, 1);
    m.put(cin_base + 0x18u, 0u);
    m.put(cin_base + 0x1cu, fbits(0.0f));
    for (std::uint32_t k = 0u; k < 4u; ++k) {
        m.put(cin_base + 0x08u + k * 4u, 0xffffu, 2);
        m.put(cin_base + 0x0au + k * 4u, 0u, 2);
    }

    switch (shape) {
    case 0: // null_cinematic_globals (cin == 0, map address 0x18)
        m.put(0x51df50u, 0u);
        m.put(0x18u, 0u);
        break;
    case 1: // countdown_expired (active, rem <= dt)
        m.put(cin_base + 0x18u, 1u);
        m.put(cin_base + 0x1cu, fbits(0.01f));
        break;
    case 2: // letterbox_fade_in_clamped (+ active countdown not expired)
        m.put(cin_base + 0x18u, 1u);
        m.put(cin_base + 0x1cu, fbits(2.0f));
        m.put(cin_base + 0x00u, fbits(0.99f));
        m.put(cin_base + 0x04u, 1u, 1);
        break;
    case 3: // letterbox_fade_in_partial
        m.put(cin_base + 0x00u, fbits(0.25f));
        m.put(cin_base + 0x04u, 1u, 1);
        break;
    case 4: // letterbox_fade_out_clamped
        m.put(cin_base + 0x00u, fbits(0.01f));
        m.put(cin_base + 0x04u, 0u, 1);
        break;
    case 5: // letterbox_fade_out_partial
        m.put(cin_base + 0x00u, fbits(0.5f));
        m.put(cin_base + 0x04u, 0u, 1);
        break;
    case 6: // title_expired + out-of-range title (> count-1)
        m.put(cin_base + 0x08u + 0u * 4u, 0u, 2);
        m.put(cin_base + 0x0au + 0u * 4u, 60u, 2); // 61 * (1/30) > 1.5s -> expires
        m.put(cin_base + 0x08u + 1u * 4u, 10u, 2); // >= count -> clamped, ignored
        break;
    case 7: // title_continuing + negative slot
        m.put(cin_base + 0x08u + 2u * 4u, static_cast<std::uint16_t>(pick(num_titles)), 2);
        m.put(cin_base + 0x0au + 2u * 4u, static_cast<std::uint16_t>(pick(20u)), 2);
        m.put(cin_base + 0x08u + 3u * 4u, 0xfffdu, 2); // negative
        break;
    case 8: // idle_slots (letterbox == 0, showing == 0, all slots invalid/OOB)
        m.put(cin_base + 0x08u + 0u * 4u, 7u, 2); // >= count -> skipped
        break;
    case 9: // mixed countdown + letterbox + multiple titles (some expire, some continue)
        m.put(cin_base + 0x18u, 1u);
        m.put(cin_base + 0x1cu, fbits(0.5f));
        m.put(cin_base + 0x00u, fbits(0.4f));
        m.put(cin_base + 0x04u, pick(2u), 1);
        for (std::uint32_t k = 0u; k < 4u; ++k) {
            m.put(cin_base + 0x08u + k * 4u, static_cast<std::uint16_t>(pick(6u)), 2);
            m.put(cin_base + 0x0au + k * 4u, static_cast<std::uint16_t>(pick(120u)), 2);
        }
        break;
    default: // fault injection
        m.put(cin_base + 0x18u, 1u);
        m.put(cin_base + 0x04u, 1u, 1);
        m.put(cin_base + 0x08u, 0u, 2);
        {
            const std::uint32_t drops[]{0x51df50u, 0x51df54u, 0x4ecc20u, titles_data_base + 0x20u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(stack, 0x13f000u);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_13f160(v); });
}
void reference(WorldState &s) { original::run_13f160(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CINEMATIC_TITLES_UPDATE");
    std::mt19937 rng(0x13f160u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 9u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
