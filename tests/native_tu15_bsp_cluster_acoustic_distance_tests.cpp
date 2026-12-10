// Validate native TU1.5 BSP cluster acoustic distance query (253070)
// against its source body in source_sound_listener_selection_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_bsp_cluster_acoustic_distance.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_bsp_cluster_acoustic_distance_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void entry_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x2531e0u);
    log_call(hash);
    w(s.memory, s.observe, 0x2531e0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (std::uint32_t(random()) & 0xffu);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_2531e0(WorldState &s) { entry_child(s); }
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
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x253200u);
    m.put(scratch, 0u);

    const std::uint32_t bsp = 0x10010000u;
    const std::uint32_t packed_tbl = 0x10011000u;
    const std::uint32_t packed_data = 0x10012000u;
    const std::uint32_t count = 8u;

    std::mt19937_64 frng(rng());
    const bool special = (shape == 6u);
    m.put(0x46a148u, fbits(1.0f));
    m.put(0x46a26cu, special ? special_float(frng) : fbits(100.0f));
    m.put(0x46a2d8u, special ? special_float(frng) : fbits(1.0f / 253.0f));
    m.put(0x46a2d4u, special ? special_float(frng) : fbits(0.5f));

    m.put(bsp + 0x9cu, count);
    m.put(bsp + 0x224u, 1u);
    m.put(bsp + 0x228u, packed_tbl);
    m.put(packed_tbl + 4u, special ? special_float(frng) : fbits(2.0f));
    m.put(packed_tbl + 8u, special ? special_float(frng) : fbits(25.0f));
    m.put(packed_tbl + 0x28u, packed_data);
    for (std::uint32_t i = 0u; i < 64u; ++i)
        m.put(packed_data + i, static_cast<std::uint8_t>(1u + pick(253u)), 1);

    random_abi(rng, c, stack);
    c.abi.gp[2] = bsp;

    std::uint32_t ca = pick(count);
    std::uint32_t cb = pick(count);
    if (ca == cb) cb = (ca + 1u) % count;

    auto set_entry = [&](std::uint8_t val) {
        const std::uint32_t lo = std::min(ca, cb);
        const std::uint32_t hi = std::max(ca, cb);
        const std::uint32_t idx = (count - 1u) * lo - (lo * (lo + 1u)) / 2u + hi - 1u;
        m.put(packed_data + idx, val, 1);
    };

    switch (shape) {
    case 0: // same_cluster_zero
        cb = ca;
        break;
    case 1: // packed_table_zero
        set_entry(0u);
        break;
    case 2: // packed_table_max
        set_entry(0xffu);
        break;
    case 3: // packed_table_interpolated (a < b)
        if (ca > cb) std::swap(ca, cb);
        set_entry(static_cast<std::uint8_t>(1u + pick(253u)));
        break;
    case 4: // packed_table_interpolated (a > b)
        if (ca < cb) std::swap(ca, cb);
        set_entry(static_cast<std::uint8_t>(1u + pick(253u)));
        break;
    case 5: // fallback_byte_table
        m.put(bsp + 0x224u, (n & 8u) ? 0u : 0xffffffffu);
        break;
    case 6: // special floats
        if (n & 8u) m.put(bsp + 0x224u, 0u);
        else set_entry(static_cast<std::uint8_t>(1u + pick(253u)));
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{0x46a148u, bsp, packed_tbl, packed_data};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    c.abi.gp[0] = ca;
    c.abi.gp[1] = cb;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_253070(v); }, entry_child);
}
void reference(WorldState &s) { original::run_253070(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BSP_CLUSTER_ACOUSTIC_DISTANCE");
    std::mt19937 rng(0x253070u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
