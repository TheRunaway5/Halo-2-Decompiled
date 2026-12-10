// Validate native TU1.5 sound permutation played-bitmask writer (21FF70).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_perm_write_played_mask.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_perm_write_played_mask_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t globals = 0x10010000u;
    constexpr std::uint32_t block = 0x10012000u;
    constexpr std::uint32_t tags = 0x10014000u;
    constexpr std::uint32_t classes_def = 0x10016000u;
    constexpr std::uint32_t class_entries = 0x10018000u;
    constexpr std::uint32_t sound_def = 0x1001a000u;
    constexpr std::uint32_t pitch_range = 0x1001c000u;
    constexpr std::uint32_t gestalt = 0x1001e000u;
    constexpr std::uint32_t bitmasks = 0x10020000u;

    const std::uint16_t slot = std::uint16_t(1u + pick(31u));
    const std::uint32_t tag_datum = (std::uint32_t(rng()) << 16u) | slot;
    const std::int8_t cls_idx = (n & 1u) ? std::int8_t(pick(8u)) : std::int8_t(-1);

    m.put(stack, 0x21fff3u);
    m.put(stack + 4u, sound_def);
    m.put(stack + 8u, std::uint32_t(rng()));

    const bool zero_block = (shape == 1u);
    m.put(0x4ecc1cu, globals);
    m.put(globals + 0xc0u, zero_block ? 0u : 1u);
    m.put(globals + 0xc4u, block);
    m.put(block + 0x4u, tag_datum);
    m.put(0x4u, tag_datum);

    m.put(0x4f0414u, tags);
    m.put(tags + (std::uint32_t(slot) << 4u) + 8u, classes_def);
    m.put(classes_def + 0x4u, class_entries + 0x100u);
    m.put(sound_def + 0x2u, std::uint8_t(cls_idx), 1);

    const bool disabled = (shape == 0u || shape == 1u);
    const std::uint8_t flg = std::uint8_t((rng() & 0xdfu) | (disabled ? 0x20u : 0u));
    const std::uint32_t entry_addr = (class_entries + 0x100u) + std::uint32_t(std::int32_t(cls_idx) * 0x5c);
    m.put(entry_addr + 0xau, flg, 1);

    const std::uint16_t bit_off = std::uint16_t(0x80u + pick(64u) * 8u);
    const std::int16_t perm_cnt = (shape == 2u) ? std::int16_t((n & 2u) ? 1 : 0)
        : ((shape == 3u) ? std::int16_t(2 + int(pick(22u))) : std::int16_t(25 + int(pick(8u))));
    m.put(pitch_range + 0x6u, bit_off, 2);
    m.put(pitch_range + 0xau, std::uint16_t(perm_cnt), 2);

    m.put(0x52d664u, gestalt);
    m.put(gestalt + 0x3cu, bitmasks);
    for (std::uint32_t off = 0; off < 0x100u; off += 4u)
        m.put(bitmasks + off, std::uint32_t(rng()));

    if (shape >= 5u) {
        const std::uint32_t drops[]{0x4ecc1cu, 0x52d664u, bitmasks};
        m.drop(drops[shape - 5u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[2] = pitch_range;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21ff70(v); });
}
void reference(WorldState &s) { original::run_21ff70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_PERM_WRITE_PLAYED_MASK");
    std::mt19937 rng(0x21ff70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
