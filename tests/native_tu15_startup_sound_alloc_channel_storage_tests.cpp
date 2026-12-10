// Validate native TU1.5 startup sound channel storage allocator (220550).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_startup_sound_alloc_channel_storage.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_startup_sound_alloc_channel_storage_detail;

namespace {
constexpr std::uint32_t kTable = 0x20020000u;
constexpr std::uint32_t kArena = 0x20022000u;
constexpr std::uint32_t kSoundState = 0x20024000u;

void stub_11f5e0(WorldState &s) {
    const auto hash = entry_hash(s, 0x11f5e0u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("alloc table fault");
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 5u) ? 0u : kTable;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall ret 8
}

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 3u && target == 0x166a80u) throw std::runtime_error("account fault");
    if (policy == 4u && target == 0x32c075u) throw std::runtime_error("clock fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += (target == 0x166a80u) ? 8u : 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_11f5e0(WorldState &s) { stub_11f5e0(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t pc, bool b) {
    stub_dispatch(s, target, pc, b);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x220660u);

    if (shape == 1u) {
        // state_null: (base + off + 3) & ~3 == 0
        m.put(0x51db00u, 0u);
        m.put(0x51db04u, 0u);
    } else {
        m.put(0x51db00u, kArena + pick(4u));
        m.put(0x51db04u, pick(128u));
    }
    for (std::uint32_t at = kArena; at < kArena + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = kTable; at < kTable + 0x40u; at += 4u) m.put(at, 0u);
    m.put(0x4f2c50u, kSoundState);
    m.put(kSoundState + 0x7cu, std::uint32_t(rng()));
    m.put(0x52d668u, 0u);
    m.put(0x52d66cu, 0u);

    if (shape == 7u) m.drop(0x51db04u);
    random_abi(rng, c, stack);
    if (shape == 0u) c.policy = 5u;      // table_null
    else if (shape == 2u) c.policy = 2u; // alloc table fault
    else if (shape == 3u) c.policy = 3u; // account fault
    else if (shape == 4u) c.policy = 4u; // clock fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_220550(v); },
        [](auto &v) { stub_11f5e0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_220550(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_STARTUP_SOUND_ALLOC_CHANNEL_STORAGE");
    std::mt19937 rng(0x220550u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
