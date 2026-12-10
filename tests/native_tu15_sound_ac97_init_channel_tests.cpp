// Validate native TU1.5 AC97 channel initializer (38F104).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_init_channel.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_init_channel_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x3879cbu) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x3879cbu) {
        const std::uint32_t sz = r(s.memory, s.gp[4], 4);
        s.gp[4] += 16u;
        if (sz == 0x100u) s.gp[0] = (policy == 0u) ? 0u : 0x20022000u;
        else s.gp[0] = (policy == 2u) ? 0u : 0x20024000u;
    } else if (target == 0x389920u) {
        s.gp[4] += 4u;
        s.gp[0] = 0x01234000u;
    }
}
static void run_38efea(WorldState &s) { log_call(entry_hash(s, 0x38efeau)); s.pop(); }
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
    m.put(stack + 4u, (shape == 1u) ? (std::uint32_t(rng()) & ~1u) : (std::uint32_t(rng()) | 1u));
    m.put(stack + 8u, std::uint32_t(rng()));
    m.put(stack + 0xcu, std::uint32_t(rng()));
    m.put(0x41b7bcu, 0x389920u);
    for (std::uint32_t off = 0u; off < 0x30u; off += 4u) m.put(ch + off, 0u);
    if (shape == 4u) m.drop(0x41b7bcu);
    if (shape == 5u) m.denied_write = ch + 0x18u;
    random_abi(rng, c, stack);
    c.abi.gp[1] = ch;
    c.policy = (shape == 0u) ? 0u : (shape == 2u ? 2u : (shape == 6u ? 3u : 1u));
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f104(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_38efea(v); });
}
void reference(WorldState &s) { original::run_38f104(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_INIT_CHANNEL");
    std::mt19937 rng(0x38f104u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
