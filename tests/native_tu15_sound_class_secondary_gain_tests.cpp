// Validate native TU1.5 sound class secondary gain query (21F7F0)
// against its source body in source_sound_gain_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_class_secondary_gain.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_class_secondary_gain_detail;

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
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x21f920u);

    const std::uint32_t scen = 0x10010000u;
    const std::uint32_t sglob = 0x10011000u;
    const std::uint32_t tags = 0x10012000u;
    const std::uint32_t cls_def = 0x10013000u;
    const std::uint32_t cls_data = 0x10014000u;
    const std::uint32_t sound_def = 0x10015000u;
    const std::uint32_t mix_glob = 0x10016000u;
    const std::uint32_t mix_entries = 0x10017000u;

    const std::uint32_t tag_idx = 1u + pick(8u);
    const std::uint32_t cls_idx = pick(6u);
    const std::uint32_t mix_idx = pick(6u);

    m.put(0x4ecc1cu, scen);
    m.put(scen + 0xc0u, (shape == 0u) ? 0u : 1u);
    m.put(scen + 0xc4u, sglob);
    m.put(sglob + 4u, (0x1234u << 16) | tag_idx);
    m.put(0x00000004u, (0x1234u << 16) | tag_idx);

    m.put(0x4f0414u, tags);
    m.put(tags + tag_idx * 16u + 8u, cls_def);
    m.put(cls_def + 4u, cls_data);

    std::mt19937_64 frng(rng());
    const bool special = (shape == 2u);
    m.put(cls_data + cls_idx * 0x5cu + 0x24u, special ? special_float(frng) : fbits(-3.25f));
    m.put(sound_def + 2u, static_cast<std::uint8_t>(cls_idx), 1);
    m.put(sound_def + 0xbu, static_cast<std::uint8_t>(mix_idx), 1);

    m.put(0x52d664u, mix_glob);
    m.put(mix_glob + 0xcu, mix_entries);
    m.put(mix_entries + mix_idx * 0x14u + 4u, special ? special_float(frng) : fbits(2.75f));

    if (shape == 4u) {
        const std::uint32_t drops[]{0x4ecc1cu, tags, cls_data, sound_def, mix_entries};
        m.drop(drops[pick(5u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[2] = sound_def;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21f7f0(v); });
}
void reference(WorldState &s) { original::run_21f7f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CLASS_SECONDARY_GAIN");
    std::mt19937 rng(0x21f7f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
