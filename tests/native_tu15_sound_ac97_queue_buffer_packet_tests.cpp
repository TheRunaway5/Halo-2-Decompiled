// Validate native TU1.5 AC97 channel PRD packet enqueuer (38EF59).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_queue_buffer_packet.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_queue_buffer_packet_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x383d92u) throw std::runtime_error("Child rejected");
    s.pop();
}
static void run_38edf4(WorldState &s) { log_call(entry_hash(s, 0x38edf4u)); s.pop(); s.gp[4] += 16u; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t ch = 0x20020000u, prd = 0x20021000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38f100u);
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(stack + 8u, std::uint32_t(rng()));
    m.put(ch + 0xcu, shape == 0u ? (std::uint32_t(rng()) & ~2u) : (std::uint32_t(rng()) | 2u));
    m.put(ch + 0x18u, prd);
    m.put(ch + 0x24u, pick(32u), 1);
    m.put(ch + 0x25u, pick(32u), 1);
    for (std::uint32_t off = 0u; off < 0x100u; off += 4u) m.put(prd + off, std::uint32_t(rng()));
    if (shape == 2u) m.drop(prd);
    if (shape == 3u) m.denied_write = ch + 0xcu;
    random_abi(rng, c, stack);
    c.abi.gp[1] = ch;
    c.policy = (shape == 4u) ? 3u : pick(3u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38ef59(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_38edf4(v); });
}
void reference(WorldState &s) { original::run_38ef59(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_QUEUE_BUFFER_PACKET");
    std::mt19937 rng(0x38ef59u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
