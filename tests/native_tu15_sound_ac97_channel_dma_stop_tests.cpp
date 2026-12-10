// Validate native TU1.5 sound AC97 channel DMA stop helper (38EDC5).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_channel_dma_stop.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_channel_dma_stop_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x383d70u && target != 0x383d92u) throw std::runtime_error("unexpected dispatch target");
    w(s.memory, s.observe, target, kScratch, 4, s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stop_action_stub(WorldState &s, std::uint32_t site, std::uint32_t address, unsigned n, std::uint64_t value) {
    SourcePhysicsContactRecordStore row{site, address, {}, std::vector<std::byte>(n)};
    for (unsigned i = 0u; i < n; ++i) row.written[i] = std::byte(value >> (i * 8u));
    s.memory.write(address, row.written);
    if (s.observe) s.observe(row);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void cold_start_stop_action(M &memory, const O &observe, std::uint32_t site, std::uint32_t address,
                                   unsigned n, std::uint64_t value) {
    SourcePhysicsContactRecordStore row{site, address, {}, std::vector<std::byte>(n)};
    for (unsigned i = 0u; i < n; ++i) row.written[i] = std::byte(value >> (i * 8u));
    memory.write(address, row.written);
    if (observe) observe(row);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38edf3u);

    constexpr std::uint32_t ch = 0x10020000u;
    const std::uint32_t ch_idx = pick(3u);
    const std::uint32_t offsets[]{0x00u, 0x10u, 0x70u};
    m.put(ch, ch_idx);
    for (std::uint32_t i = 0u; i < 3u; ++i) {
        m.put(0x390b94u + i * 4u, offsets[i]);
        m.put(0xfec0010bu + offsets[i], std::uint32_t(rng()) & 0xffu, 1);
    }
    m.put(kScratch, 0u);
    if (n % 5u == 4u) m.drop((n & 1u) ? ch : 0x390b94u);

    random_abi(rng, c, stack);
    c.abi.gp[1] = ch;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38edc5(v); },
        route, stop_action_stub);
}
void reference(WorldState &s) { original::run_38edc5(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_CHANNEL_DMA_STOP");
    std::mt19937 rng(0x38edc5u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
