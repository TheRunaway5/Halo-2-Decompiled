// Validate native TU1.5 sound permutation mouth-amplitude sample reader (21F860).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_sound_perm_mouth_sample_read.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_perm_mouth_sample_read_detail;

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
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t tags = 0x20020000u;
    constexpr std::uint32_t sdef = 0x20021000u;
    constexpr std::uint32_t gestalt = 0x20022000u;
    constexpr std::uint32_t pranges = 0x20023000u;
    constexpr std::uint32_t perms = 0x20024000u;
    constexpr std::uint32_t extras = 0x20025000u;
    constexpr std::uint32_t eblock = 0x20026000u;
    constexpr std::uint32_t chunks = 0x20027000u;
    constexpr std::uint32_t samples = 0x20028000u;

    const auto tag_slot = pick(7u) | 1u;
    const auto sound_datum = (pick(0xffffu) << 16u) | tag_slot;
    const std::int16_t first_pr = 2;
    const std::int16_t pr_off = static_cast<std::int16_t>(pick(3u));
    const std::int16_t pr_idx = first_pr + pr_off;
    const std::uint32_t pr_ptr = pranges + std::uint32_t(pr_idx) * 12u;
    const std::int16_t first_perm = 1;
    const std::int16_t perm_cnt = 4;
    const std::int16_t perm_idx = (shape == 0u) ? -1 : ((shape == 1u) ? 5 : static_cast<std::int16_t>(pick(4u)));
    const std::int16_t extra_idx = 2;
    const std::int8_t chunk_idx = 1;

    std::int16_t sample_idx = static_cast<std::int16_t>(pick(6u));
    if (shape == 3u) sample_idx = -3;
    else if (shape == 4u) sample_idx = 20;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x21f999u);
    m.put(stack + 4u, std::uint32_t(std::int32_t(sample_idx)));

    m.put(0x4f0414u, tags);
    m.put(tags + (tag_slot << 4u) + 8u, sdef);
    m.put(sdef + 8u, static_cast<std::uint16_t>(first_pr), 2);
    m.put(sdef + 0xeu, static_cast<std::uint16_t>(extra_idx), 2);

    m.put(0x52d664u, gestalt);
    m.put(gestalt + 0x24u, pranges);
    m.put(gestalt + 0x2cu, perms);
    m.put(gestalt + 0x54u, extras);
    m.put(pr_ptr + 8u, static_cast<std::uint16_t>(first_perm), 2);
    m.put(pr_ptr + 0xau, static_cast<std::uint16_t>(perm_cnt), 2);

    m.put(extras + std::uint32_t(extra_idx) * 0x2cu + 4u, eblock);
    m.put(eblock + 4u, samples);
    m.put(eblock + 0xcu, chunks);

    const std::uint32_t abs_perm = std::uint32_t(first_perm + (perm_idx >= 0 && perm_idx < perm_cnt ? perm_idx : 0));
    m.put(perms + (abs_perm << 4u) + 5u, static_cast<std::uint8_t>(chunk_idx), 1);

    const std::uint32_t chunk_ptr = chunks + (std::uint32_t(chunk_idx) << 4u);
    m.put(chunk_ptr + 0u, 0x20u);
    m.put(chunk_ptr + 4u, (shape == 2u) ? 0u : 8u);
    for (std::uint32_t i = 0; i < 16u; ++i)
        m.put(samples + 0x20u + i, static_cast<std::uint8_t>(10u + pick(240u)), 1);
    m.put(0x46a0c4u, std::bit_cast<std::uint32_t>(1.0f / 255.0f));

    if (shape == 9u) m.drop(0x4f0414u);
    else if (shape == 10u) m.drop(0x52d664u);
    else if (shape == 11u) m.drop(samples + 0x20u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = sound_datum;
    c.abi.gp[1] = (c.abi.gp[1] & 0xffff0000u) | (static_cast<std::uint16_t>(perm_idx));
    c.abi.gp[2] = (c.abi.gp[2] & 0xffff0000u) | (static_cast<std::uint16_t>(pr_off));
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21f860(v); });
}
void reference(WorldState &s) { original::run_21f860(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_PERM_MOUTH_SAMPLE_READ");
    std::mt19937 rng(0x21f860u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
