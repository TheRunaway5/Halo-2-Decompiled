// Validate native TU1.5 sound channel chunk readiness check (128970) against
// its source body in source_sound_chunk_readiness_tu15_generated.cpp.
#include "audio/native_tu15_sound_channel_chunk_ready.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_channel_chunk_ready_detail;

namespace {
constexpr std::uint32_t chan_base = 0x10000000u;
constexpr std::uint32_t tags_base = 0x10010000u;
constexpr std::uint32_t tag_def_base = 0x10020000u;
constexpr std::uint32_t gestalt_base = 0x10030000u;
constexpr std::uint32_t pr_base = 0x10040000u;
constexpr std::uint32_t perm_base = 0x10050000u;
constexpr std::uint32_t chunk_base = 0x10060000u;
constexpr std::uint32_t scratch = 0x10070000u;

void ready_child(WorldState &s) {
    auto hash = entry_hash(s, 0x21f260u);
    for (std::uint32_t k = 1u; k <= 3u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x21f260u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t low_bits = r(s.memory, scratch + 4u, 4) & 3u;
    s.gp[0] = (std::uint32_t(random()) & ~3u) | low_bits;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // ret 12
}

void pin_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x1293f0u);
    log_call(hash);
    w(s.memory, s.observe, 0x1293f0u, scratch + 8u, 4, std::uint32_t(hash));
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
static void run_21f260(WorldState &s) { ready_child(s); }
static void run_1293f0(WorldState &s) { pin_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t ch = chan_base + pick(16u) * 0x100u;
    const std::uint32_t tag_slot = (shape == 5u) ? (0x8000u + pick(16u)) : pick(64u);
    const std::uint32_t tag_datum = ((rng() & 0xffffu) << 16u) | tag_slot;
    const std::int16_t base_pr = 4;
    const std::int8_t pr_off = (shape == 4u) ? -2 : static_cast<std::int8_t>(pick(4u));
    const std::uint32_t pr_idx = static_cast<std::uint32_t>(base_pr + pr_off);
    const std::int16_t base_perm = 6;
    const std::int8_t perm_off = (shape == 4u) ? -3 : static_cast<std::int8_t>(pick(4u));
    const std::uint32_t perm_idx = static_cast<std::uint32_t>(base_perm + perm_off);
    const std::int16_t base_chunk = 8;
    const std::int16_t chunk_off = (shape == 4u) ? -4 : static_cast<std::int16_t>(pick(4u));

    m.put(scratch, 0u);
    m.put(scratch + 4u, n % 4u);
    m.put(scratch + 8u, 0u);
    m.put(0x4f0414u, tags_base);
    m.put(tags_base + tag_slot * 16u + 8u, tag_def_base);
    m.put(tag_def_base + 8u, static_cast<std::uint16_t>(base_pr), 2);
    m.put(0x52d664u, gestalt_base);
    m.put(gestalt_base + 0x24u, pr_base);
    m.put(gestalt_base + 0x2cu, perm_base);
    m.put(gestalt_base + 0x44u, chunk_base);
    m.put(pr_base + pr_idx * 12u + 8u, static_cast<std::uint16_t>(base_perm), 2);
    m.put(perm_base + perm_idx * 16u + 0xcu, static_cast<std::uint16_t>(base_chunk), 2);

    m.put(ch + 0xcu, tag_datum);
    m.put(ch + 0x9cu, static_cast<std::uint8_t>(pr_off), 1);
    m.put(ch + 0x9du, static_cast<std::uint8_t>(perm_off), 1);
    m.put(ch + 0x9eu, static_cast<std::uint16_t>(chunk_off), 2);
    m.put(stack + 0x0u, 0x123456u);
    m.put(stack + 0x4u, ch);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x4f0414u, ch + 0xcu, 0x52d664u, pr_base + pr_idx * 12u + 8u};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_128970(v); },
                         ready_child, pin_child);
}
void reference(WorldState &s) { original::run_128970(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CHANNEL_CHUNK_READY");
    std::mt19937 rng(0x128970u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
