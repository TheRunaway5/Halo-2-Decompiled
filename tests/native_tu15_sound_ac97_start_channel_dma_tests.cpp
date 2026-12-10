// Validate native TU1.5 AC97 channel DMA start (38F0AA).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_start_channel_dma.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_start_channel_dma_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void cold_start_action(M &memory, const O &observe, std::uint32_t site, std::uint32_t address, unsigned n, std::uint64_t value) {
    SourcePhysicsContactRecordStore row{site, address, {}, std::vector<std::byte>(n)};
    for (unsigned i = 0; i < n; ++i) row.written[i] = std::byte(value >> (i * 8u));
    memory.write(address, row.written);
    if (observe) observe(row);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x383d92u) throw std::runtime_error("Child rejected");
    s.pop();
}
static void run_38efea(WorldState &s) { log_call(entry_hash(s, 0x38efeau)); s.pop(); }
static void run_38eeb5(WorldState &s) { log_call(entry_hash(s, 0x38eeb5u)); s.pop(); s.gp[4] += 4u; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t ch = 0x20020000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38f200u);
    const bool halted = (shape == 1u || shape == 3u);
    const bool has_off = (shape == 2u || shape == 3u);
    m.put(stack + 4u, has_off ? (pick(0x1000u) & ~1u) : 0xffffffffu);
    const std::uint32_t ctype = pick(3u);
    const std::uint32_t off = ctype * 0x10u;
    m.put(ch + 0u, ctype);
    m.put(0x390b94u + ctype * 4u, off);
    m.put(0xfec00106u + off, halted ? 1u : 0u, 1);
    m.put(0xfec0010bu + off, 0u, 1);
    if (shape == 4u) m.drop(0xfec00106u + off);
    if (shape == 5u) m.denied_write = 0xfec0010bu + off;
    random_abi(rng, c, stack);
    c.abi.gp[1] = ch;
    c.policy = (shape == 6u) ? 3u : pick(3u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f0aa(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_38efea(v); },
        [](auto &v) { original::run_38eeb5(v); });
}
void reference(WorldState &s) { original::run_38f0aa(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_START_CHANNEL_DMA");
    std::mt19937 rng(0x38f0aau + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
