// Validate native TU1.5 effect lights update-all loop (C35D0) against
// its source body in source_effect_light_view_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_lights_update_all.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_lights_update_all_detail;

namespace {
constexpr std::uint32_t arr_base = 0x10000000u;
constexpr std::uint32_t data_base = 0x10010000u;
constexpr std::uint32_t bitmap_base = 0x10080000u;
constexpr std::uint32_t scratch = 0x10090000u;

void find_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x16ea60u);
    log_call(hash);
    const std::uint32_t first_idx = r(s.memory, scratch, 4);
    w(s.memory, s.observe, 0x16ea60u, scratch + 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = first_idx;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}

void update_child(WorldState &s) {
    const auto hash = entry_hash(s, 0xc3300u);
    log_call(hash);
    const std::uint32_t count = r(s.memory, scratch + 8u, 4);
    w(s.memory, s.observe, 0xc3300u, scratch + 8u, 4, count + 1u);
    w(s.memory, s.observe, 0xc3300u, scratch + 12u + (count & 7u) * 4u, 4, s.gp[2]);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_16ea60(WorldState &s) { find_child(s); }
static void run_c3300(WorldState &s) { update_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    m.put(0x4ecbdcu, arr_base);
    m.put(arr_base + 0x24u, 0x110u);
    m.put(arr_base + 0x44u, data_base);
    m.put(arr_base + 0x48u, bitmap_base);
    m.put(scratch + 4u, 0u);
    m.put(scratch + 8u, 0u);

    auto setup_slot = [&](std::uint32_t idx, std::uint16_t salt, std::uint8_t flags, bool active) {
        m.put(data_base + idx * 0x110u + 0u, salt, 2);
        m.put(data_base + idx * 0x110u + 2u, flags, 1);
        const std::uint32_t word_addr = bitmap_base + (idx >> 5u) * 4u;
        std::uint32_t wv = m.get(word_addr, 4);
        if (active) wv |= (1u << (idx & 31u));
        else wv &= ~(1u << (idx & 31u));
        m.put(word_addr, wv);
    };

    for (std::uint32_t w_idx = 0; w_idx < 4u; ++w_idx) m.put(bitmap_base + w_idx * 4u, 0u);

    switch (shape) {
    case 0: // empty_no_first_bit
        m.put(scratch, 0xffffffffu);
        m.put(arr_base + 0x38u, 0u);
        break;
    case 1: // empty_sentinel_first_datum (idx = 0xffff, salt = -1)
        m.put(scratch, 0xffffu);
        m.put(arr_base + 0x38u, 0x10000u);
        m.put(data_base + 0xffffu * 0x110u, 0xffffu, 2);
        break;
    case 2: // single_skipped_past_bound (idx = 3, flags bit 1 clear, limit = 4 or negative -1)
        m.put(scratch, 3u);
        m.put(arr_base + 0x38u, (n & 16u) ? 0xffffffffu : 4u);
        setup_slot(3u, static_cast<std::uint16_t>(1u + pick(100u)), static_cast<std::uint8_t>(rng() & 0xfdu), true);
        break;
    case 3: // single_updated_scan_exhausted (idx = 2, bit 1 set, limit = 38, no more bits)
        m.put(scratch, 2u);
        m.put(arr_base + 0x38u, 38u);
        setup_slot(2u, static_cast<std::uint16_t>(1u + pick(100u)), static_cast<std::uint8_t>((rng() & 0xffu) | 2u), true);
        break;
    case 4: // multi_iterated across word boundary (0, 5, 33, 66)
        m.put(scratch, 0u);
        m.put(arr_base + 0x38u, 70u);
        setup_slot(0u, 0x1001u, 0x02u, true);
        setup_slot(5u, 0x2002u, 0x00u, true);
        setup_slot(33u, 0x3003u, 0x07u, true);
        setup_slot(66u, 0x4004u, 0x02u, true);
        break;
    case 5: // multi_iterated random subset
    case 6: {
        const std::uint32_t limit = 8u + pick(40u);
        const std::uint32_t first = pick(6u);
        m.put(scratch, first);
        m.put(arr_base + 0x38u, limit);
        setup_slot(first, static_cast<std::uint16_t>(1u + pick(500u)), static_cast<std::uint8_t>(rng() & 0xffu), true);
        for (std::uint32_t j = first + 1u; j < limit; ++j) {
            if ((rng() & 7u) == 0u) {
                setup_slot(j, static_cast<std::uint16_t>(1u + pick(500u)), static_cast<std::uint8_t>(rng() & 0xffu), true);
            }
        }
        break;
    }
    case 7: // multi_sentinel_terminated (0xfffe -> 0xffff with salt 0xffff)
        m.put(scratch, 0xfffeu);
        m.put(arr_base + 0x38u, 0x10000u);
        m.put(bitmap_base + (0xfffeu >> 5u) * 4u, 0u);
        setup_slot(0xfffeu, 0x1234u, 0x02u, true);
        setup_slot(0xffffu, 0xffffu, 0x02u, true);
        break;
    default: // fault injection
        m.put(scratch, 1u);
        m.put(arr_base + 0x38u, 10u);
        setup_slot(1u, 0x1111u, 0x02u, true);
        {
            const std::uint32_t drops[]{0x4ecbdcu, data_base + 0x110u, bitmap_base};
            m.drop(drops[pick(3u)]);
        }
        break;
    }

    m.put(stack + 0u, 0x0c0000u);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_c35d0(v); },
                         find_child, update_child);
}
void reference(WorldState &s) { original::run_c35d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_LIGHTS_UPDATE_ALL");
    std::mt19937 rng(0xc35d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
