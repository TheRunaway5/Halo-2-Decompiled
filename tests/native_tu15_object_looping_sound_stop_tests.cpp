// Validate native TU1.5 object looping sound stop (117560).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_object_looping_sound_stop.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_looping_sound_stop_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void detach_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x218190u);
    log_call(hash);
    w(s.memory, s.observe, 0x218190u, kScratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_218190(WorldState &s) { detach_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x117598u);

    constexpr std::uint32_t table = 0x10010000u;
    constexpr std::uint32_t entries = 0x10020000u;
    constexpr std::uint32_t obj = 0x10031000u;
    const std::uint16_t slot = std::uint16_t(1u + pick(63u));
    const std::uint32_t handle = (std::uint32_t(rng()) << 16u) | slot;

    m.put(0x4ecbd0u, table);
    m.put(table + 0x44u, entries);
    m.put(entries + std::uint32_t(slot) * 12u + 8u, obj);

    const std::int16_t snd_off = (n & 1u) ? std::int16_t(0x140) : std::int16_t(-0x80);
    m.put(obj + 0x342u, std::uint16_t(snd_off), 2);
    const std::uint32_t block = obj + std::uint32_t(std::int32_t(snd_off));
    m.put(block + 0x1cu, (shape == 0u || shape == 1u) ? 0xffffffffu : (std::uint32_t(rng()) & 0x7fffffffu));
    m.put(block + 0xcu, std::uint16_t(rng() | 1u), 2);
    m.put(kScratch, 0u);

    if (shape == 4u) {
        const std::uint32_t drops[]{0x4ecbd0u, entries, obj};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = handle;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_117560(v); }, detach_child);
}
void reference(WorldState &s) { original::run_117560(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOPING_SOUND_STOP");
    std::mt19937 rng(0x117560u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
